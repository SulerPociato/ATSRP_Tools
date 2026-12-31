#include "eventdriver.h"
#include "eventanchor.h"
#include "windowhelpers.h"
#include <QTimer>
#include <QApplication>
#include <QDateTime>
#include <QThread>

// 如果x和y被定义为宏，取消定义它们
#ifdef x
#undef x
#endif
#ifdef y
#undef y
#endif

namespace {

bool belongsToCurrentProcess(HWND handle)
{
    DWORD processId = 0;
    if (!handle) return false;
    GetWindowThreadProcessId(handle, &processId);
    return processId == GetCurrentProcessId();
}

bool hotkeyChordDown()
{
    return (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0
        && (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
}

void applyWindowRelativePosition(EventData *event, quintptr targetWindow)
{
    if (!event || targetWindow == 0
        || !WindowHelpers::isWindowValid(targetWindow)) {
        return;
    }
    const QRect targetRect = WindowHelpers::windowRect(targetWindow);
    if (!targetRect.isValid()) return;
    event->relativeToWindow = true;
    event->windowOffset = event->position - targetRect.topLeft();
}

bool sendUnicodeText(const QString &text, QString *error)
{
    if (text.isEmpty()) {
        if (error) *error = QStringLiteral("文本步骤为空");
        return false;
    }
    for (const QChar character : text) {
        const ushort code = character.unicode();
        if (code == '\r') continue;
        if (code == '\n') {
            keybd_event(VK_RETURN, 0, 0, 0);
            keybd_event(VK_RETURN, 0, KEYEVENTF_KEYUP, 0);
            continue;
        }
        if (code == '\t') {
            keybd_event(VK_TAB, 0, 0, 0);
            keybd_event(VK_TAB, 0, KEYEVENTF_KEYUP, 0);
            continue;
        }

        INPUT inputs[2] = {};
        inputs[0].type = INPUT_KEYBOARD;
        inputs[0].ki.wScan = code;
        inputs[0].ki.dwFlags = KEYEVENTF_UNICODE;
        inputs[1].type = INPUT_KEYBOARD;
        inputs[1].ki.wScan = code;
        inputs[1].ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
        if (SendInput(2, inputs, sizeof(INPUT)) != 2) {
            if (error) *error = QStringLiteral("文本输入失败");
            return false;
        }
    }
    return true;
}

}

// 静态成员变量定义（在类外定义）
EventDriver* EventDriver::s_instance = nullptr;
HHOOK EventDriver::s_mouseHook = nullptr;
HHOOK EventDriver::s_keyboardHook = nullptr;

EventDriver::EventDriver(QObject *parent) 
    : QObject(parent), m_isCapturing(false), m_captureTimer(nullptr), 
      m_targetWindow(0), m_mouseHook(nullptr), m_keyboardHook(nullptr)
{
    m_captureTimer = new QTimer(this);
    connect(m_captureTimer, &QTimer::timeout, this, &EventDriver::onCaptureTimer);
    
    // 设置静态实例
    if (!s_instance) {
        s_instance = this;
    }
}

EventDriver::~EventDriver()
{
    stopCapture();
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

bool EventDriver::startCapture()
{
    if (m_isCapturing) return true;
    if (s_instance && s_instance != this && s_instance->m_isCapturing) {
        emit errorOccurred("另一个录制实例正在运行");
        return false;
    }
    s_instance = this;
    
    if (!setupGlobalHook()) {
        return false;
    }
    m_isCapturing = true;
    m_captureTimer->start(10); // 10ms采样率
    emit captureStarted();
    return true;
}

void EventDriver::stopCapture()
{
    if (m_isCapturing) {
        m_isCapturing = false;
        m_captureTimer->stop();
        removeGlobalHook();
        emit captureStopped();
    }
}

bool EventDriver::isCapturing() const
{
    return m_isCapturing;
}

void EventDriver::setTargetWindow(quintptr handle)
{
    m_targetWindow = handle;
}

bool EventDriver::playEvent(const EventData &event, QString *error)
{
    if (EventAnchor::requiresCheck(event.type)) {
        const EventAnchor::CurrentWindow current =
            (event.type == EventType::KEY_PRESS
             || event.type == EventType::KEY_RELEASE
             || event.type == EventType::KEY_TAP
             || event.type == EventType::TEXT)
                ? EventAnchor::captureForeground()
                : EventAnchor::captureAt(event.position);
        const bool expectedHandleValid =
            event.windowHandle != 0
            && WindowHelpers::isWindowValid(event.windowHandle);
        QString anchorError;
        if (!EventAnchor::verify(
                event, current, expectedHandleValid, &anchorError)) {
            if (error) *error = anchorError;
            return false;
        }
    }

    // 实现单个事件回放
    switch (event.type) {
    case EventType::MOUSE_MOVE:
        SetCursorPos(event.position.x(), event.position.y());
        break;
    case EventType::MOUSE_LEFT_PRESS:
        SetCursorPos(event.position.x(), event.position.y());
        mouse_event(MOUSEEVENTF_LEFTDOWN, event.position.x(), event.position.y(), 0, 0);
        break;
    case EventType::MOUSE_LEFT_RELEASE:
        SetCursorPos(event.position.x(), event.position.y());
        mouse_event(MOUSEEVENTF_LEFTUP, event.position.x(), event.position.y(), 0, 0);
        break;
    case EventType::MOUSE_RIGHT_PRESS:
        SetCursorPos(event.position.x(), event.position.y());
        mouse_event(MOUSEEVENTF_RIGHTDOWN, event.position.x(), event.position.y(), 0, 0);
        break;
    case EventType::MOUSE_RIGHT_RELEASE:
        SetCursorPos(event.position.x(), event.position.y());
        mouse_event(MOUSEEVENTF_RIGHTUP, event.position.x(), event.position.y(), 0, 0);
        break;
    case EventType::MOUSE_MIDDLE_PRESS:
        SetCursorPos(event.position.x(), event.position.y());
        mouse_event(MOUSEEVENTF_MIDDLEDOWN, event.position.x(), event.position.y(), 0, 0);
        break;
    case EventType::MOUSE_MIDDLE_RELEASE:
        SetCursorPos(event.position.x(), event.position.y());
        mouse_event(MOUSEEVENTF_MIDDLEUP, event.position.x(), event.position.y(), 0, 0);
        break;
    case EventType::MOUSE_WHEEL:
        SetCursorPos(event.position.x(), event.position.y());
        mouse_event(MOUSEEVENTF_WHEEL, event.position.x(), event.position.y(), 
                   event.wheelDelta * WHEEL_DELTA, 0);
        break;
    case EventType::KEY_PRESS:
        keybd_event(event.keyCode, 0, 0, 0);
        break;
    case EventType::KEY_RELEASE:
        keybd_event(event.keyCode, 0, KEYEVENTF_KEYUP, 0);
        break;
    case EventType::KEY_TAP:
        keybd_event(event.keyCode, 0, 0, 0);
        keybd_event(event.keyCode, 0, KEYEVENTF_KEYUP, 0);
        break;
    case EventType::TEXT:
        if (!sendUnicodeText(event.text, error)) {
            return false;
        }
        break;
    case EventType::COMMENT:
        break;
    case EventType::WAIT:
        // Timing is handled by PlaybackWorker so pause/stop stay responsive.
        break;
    default:
        // A corrupted database or an unknown future event must not be reported
        // as successfully played.
        return false;
    }
    return true;
}

bool EventDriver::playEventSequence(const QList<EventData> &events)
{
    for (const auto &event : events) {
        if (!playEvent(event)) {
            return false;
        }
        Sleep(10); // 事件间延迟，10毫秒
    }
    emit playbackFinished();
    return true;
}

void EventDriver::onCaptureTimer()
{
    // 定时捕获鼠标移动事件
    POINT cursorPos;
    ::GetCursorPos(&cursorPos);
    
    QPoint currentPos;
    currentPos.setX(cursorPos.x);
    currentPos.setY(cursorPos.y);
    
    if (currentPos == m_lastMousePos) return;
    m_lastMousePos = currentPos;

    // The timer samples the whole desktop, so it must apply the same scope
    // filter as the mouse hook: never record events over ATSRP itself or
    // outside the selected target window.
    if (!shouldCapturePoint(currentPos)) return;

    EventData event;
    event.type = EventType::MOUSE_MOVE;
    event.position = currentPos;
    applyWindowRelativePosition(&event, m_targetWindow);
    event.timestamp = QDateTime::currentMSecsSinceEpoch();
    event.description = QString("鼠标移动到 (%1, %2)").arg(currentPos.x()).arg(currentPos.y());
    const EventAnchor::CurrentWindow anchor =
        EventAnchor::captureAt(currentPos);
    event.windowProcess = anchor.process;
    event.windowClass = anchor.windowClass;
    event.windowHandle = anchor.handle;
    emit eventCaptured(event);
}

bool EventDriver::shouldCapturePoint(const QPoint &position) const
{
    POINT nativePoint{position.x(), position.y()};
    if (belongsToCurrentProcess(WindowFromPoint(nativePoint))) {
        return false;
    }
    if (m_targetWindow != 0
        && !WindowHelpers::isSameRoot(
            m_targetWindow,
            WindowHelpers::rootWindowAt(position))) {
        return false;
    }
    return true;
}

bool EventDriver::setupGlobalHook()
{
    if (m_targetWindow != 0
        && !IsWindow(reinterpret_cast<HWND>(m_targetWindow))) {
        emit errorOccurred("选择的录制窗口已关闭");
        return false;
    }
    // 设置鼠标钩子
    m_mouseHook = SetWindowsHookEx(WH_MOUSE_LL, mouseHookProc, GetModuleHandle(NULL), 0);
    if (!m_mouseHook) {
        emit errorOccurred(QString("无法设置鼠标钩子，错误代码: %1").arg(GetLastError()));
        return false;
    }
    
    // 设置键盘钩子
    m_keyboardHook = SetWindowsHookEx(WH_KEYBOARD_LL, keyboardHookProc, GetModuleHandle(NULL), 0);
    if (!m_keyboardHook) {
        UnhookWindowsHookEx(m_mouseHook);
        m_mouseHook = nullptr;
        emit errorOccurred(QString("无法设置键盘钩子，错误代码: %1").arg(GetLastError()));
        return false;
    }
    return true;
}

void EventDriver::removeGlobalHook()
{
    if (m_mouseHook) {
        UnhookWindowsHookEx(m_mouseHook);
        m_mouseHook = nullptr;
    }
    if (m_keyboardHook) {
        UnhookWindowsHookEx(m_keyboardHook);
        m_keyboardHook = nullptr;
    }
}

LRESULT CALLBACK EventDriver::mouseHookProc(int nCode, WPARAM wParam, LPARAM lParam)
{
    if (nCode >= 0 && s_instance && s_instance->m_isCapturing) {
        MSLLHOOKSTRUCT* mouseStruct = (MSLLHOOKSTRUCT*)lParam;
        QPoint pos(mouseStruct->pt.x, mouseStruct->pt.y);
        if (!s_instance->shouldCapturePoint(pos)) {
            return CallNextHookEx(NULL, nCode, wParam, lParam);
        }
        
        EventData event;
        event.position = pos;
        applyWindowRelativePosition(&event, s_instance->m_targetWindow);
        event.timestamp = QDateTime::currentMSecsSinceEpoch();
        const EventAnchor::CurrentWindow anchor =
            EventAnchor::captureHandleAt(pos);
        event.windowProcess = anchor.process;
        event.windowClass = anchor.windowClass;
        event.windowHandle = anchor.handle;
        
        switch (wParam) {
        case WM_LBUTTONDOWN:
            event.type = EventType::MOUSE_LEFT_PRESS;
            event.description = QString("鼠标左键按下 (%1, %2)").arg(pos.x()).arg(pos.y());
            break;
        case WM_LBUTTONUP:
            event.type = EventType::MOUSE_LEFT_RELEASE;
            event.description = QString("鼠标左键释放 (%1, %2)").arg(pos.x()).arg(pos.y());
            break;
        case WM_RBUTTONDOWN:
            event.type = EventType::MOUSE_RIGHT_PRESS;
            event.description = QString("鼠标右键按下 (%1, %2)").arg(pos.x()).arg(pos.y());
            break;
        case WM_RBUTTONUP:
            event.type = EventType::MOUSE_RIGHT_RELEASE;
            event.description = QString("鼠标右键释放 (%1, %2)").arg(pos.x()).arg(pos.y());
            break;
        case WM_MBUTTONDOWN:
            event.type = EventType::MOUSE_MIDDLE_PRESS;
            event.description = QString("鼠标中键按下 (%1, %2)").arg(pos.x()).arg(pos.y());
            break;
        case WM_MBUTTONUP:
            event.type = EventType::MOUSE_MIDDLE_RELEASE;
            event.description = QString("鼠标中键释放 (%1, %2)").arg(pos.x()).arg(pos.y());
            break;
        case WM_MOUSEWHEEL:
            {
                event.type = EventType::MOUSE_WHEEL;
                int delta = GET_WHEEL_DELTA_WPARAM(mouseStruct->mouseData);
                event.wheelDelta = delta / WHEEL_DELTA;
                event.description = QString("鼠标滚轮滚动 (%1, %2) 增量: %3")
                                   .arg(pos.x()).arg(pos.y()).arg(event.wheelDelta);
            }
            break;
        default:
            // 其他鼠标事件，继续传递
            break;
        }
        
        if (wParam != WM_MOUSEMOVE) { // 避免重复捕获移动事件
            emit s_instance->eventCaptured(event);
        }
    }
    
    return CallNextHookEx(NULL, nCode, wParam, lParam);
}

LRESULT CALLBACK EventDriver::keyboardHookProc(int nCode, WPARAM wParam, LPARAM lParam)
{
    if (nCode >= 0 && s_instance && s_instance->m_isCapturing) {
        KBDLLHOOKSTRUCT* keyboardStruct = (KBDLLHOOKSTRUCT*)lParam;
        // Ctrl+Alt+F9/F10 are the application hotkeys. Ignore the F9/F10 key
        // itself; the trailing modifiers are dropped in CoreService before the
        // recording is saved.
        if (hotkeyChordDown()
            && (keyboardStruct->vkCode == VK_F9
                || keyboardStruct->vkCode == VK_F10)) {
            return CallNextHookEx(NULL, nCode, wParam, lParam);
        }
        if (belongsToCurrentProcess(GetForegroundWindow())) {
            return CallNextHookEx(NULL, nCode, wParam, lParam);
        }
        if (s_instance->m_targetWindow != 0
            && !WindowHelpers::isSameRoot(
                s_instance->m_targetWindow,
                WindowHelpers::foregroundRootWindow())) {
            return CallNextHookEx(NULL, nCode, wParam, lParam);
        }
        
        EventData event;
        event.keyCode = keyboardStruct->vkCode;
        event.timestamp = QDateTime::currentMSecsSinceEpoch();
        const EventAnchor::CurrentWindow anchor =
            EventAnchor::captureForegroundHandle();
        event.windowProcess = anchor.process;
        event.windowClass = anchor.windowClass;
        event.windowHandle = anchor.handle;
        
        POINT cursorPos;
        ::GetCursorPos(&cursorPos);
        event.position = QPoint(cursorPos.x, cursorPos.y);
        
        if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) {
            event.type = EventType::KEY_PRESS;
            event.description = QString("按键按下: VK=%1").arg(event.keyCode);
            emit s_instance->eventCaptured(event);
        }
        else if (wParam == WM_KEYUP || wParam == WM_SYSKEYUP) {
            event.type = EventType::KEY_RELEASE;
            event.description = QString("按键释放: VK=%1").arg(event.keyCode);
            emit s_instance->eventCaptured(event);
        }
    }
    
    return CallNextHookEx(NULL, nCode, wParam, lParam);
}
