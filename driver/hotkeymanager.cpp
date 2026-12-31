#include "hotkeymanager.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <QCoreApplication>
#include <QKeyCombination>
#include <QKeySequence>

namespace {
constexpr int RecordHotkeyId = 0xA510;
constexpr int PlaybackHotkeyId = 0xA511;
}

HotkeyManager::HotkeyManager(QObject *parent)
    : QObject(parent)
{
}

HotkeyManager::~HotkeyManager()
{
    clearScriptHotkeys();
    if (m_registered) {
        UnregisterHotKey(nullptr, RecordHotkeyId);
        UnregisterHotKey(nullptr, PlaybackHotkeyId);
        if (QCoreApplication::instance()) {
            QCoreApplication::instance()->removeNativeEventFilter(this);
        }
    }
}

bool HotkeyManager::registerHotkeys()
{
    if (m_registered) return true;
    const UINT modifiers = MOD_CONTROL | MOD_ALT | MOD_NOREPEAT;
    if (!RegisterHotKey(nullptr, RecordHotkeyId, modifiers, VK_F9)) {
        emit errorOccurred(QStringLiteral(
            "无法注册录制快捷键 Ctrl+Alt+F9"));
        return false;
    }
    if (!RegisterHotKey(nullptr, PlaybackHotkeyId, modifiers, VK_F10)) {
        UnregisterHotKey(nullptr, RecordHotkeyId);
        emit errorOccurred(QStringLiteral(
            "无法注册回放快捷键 Ctrl+Alt+F10"));
        return false;
    }
    QCoreApplication::instance()->installNativeEventFilter(this);
    m_registered = true;
    return true;
}

bool HotkeyManager::isRegistered() const
{
    return m_registered;
}

bool HotkeyManager::validateSequence(const QString &sequence,
                                     QString *error)
{
    unsigned int modifiers = 0;
    unsigned int virtualKey = 0;
    return parseSequence(sequence, &modifiers, &virtualKey, error);
}

bool HotkeyManager::parseSequence(const QString &sequence,
                                  unsigned int *modifiers,
                                  unsigned int *virtualKey,
                                  QString *error)
{
    if (sequence.trimmed().isEmpty()) {
        if (error) *error = QStringLiteral("快捷键不能为空");
        return false;
    }
    const QKeySequence parsed(sequence);
    if (parsed.isEmpty() || parsed.count() != 1) {
        if (error) *error = QStringLiteral("只支持一个按键组合");
        return false;
    }

    const QKeyCombination combination = parsed[0];
    const Qt::KeyboardModifiers qtModifiers =
        combination.keyboardModifiers();
    if (!(qtModifiers & Qt::ControlModifier)
        || !(qtModifiers & Qt::AltModifier)) {
        if (error) *error = QStringLiteral("快捷键必须包含 Ctrl+Alt");
        return false;
    }
    if (qtModifiers & Qt::MetaModifier) {
        if (error) *error = QStringLiteral("不支持 Win 键组合");
        return false;
    }

    const int key = combination.key();
    unsigned int keyCode = 0;
    if (key >= Qt::Key_A && key <= Qt::Key_Z) {
        keyCode = static_cast<unsigned int>(
            'A' + (key - Qt::Key_A));
    } else if (key >= Qt::Key_0 && key <= Qt::Key_9) {
        keyCode = static_cast<unsigned int>(
            '0' + (key - Qt::Key_0));
    } else if (key >= Qt::Key_F1 && key <= Qt::Key_F12) {
        keyCode = static_cast<unsigned int>(
            VK_F1 + (key - Qt::Key_F1));
    } else {
        switch (key) {
        case Qt::Key_Space: keyCode = VK_SPACE; break;
        case Qt::Key_Return:
        case Qt::Key_Enter: keyCode = VK_RETURN; break;
        case Qt::Key_Escape: keyCode = VK_ESCAPE; break;
        case Qt::Key_Tab: keyCode = VK_TAB; break;
        case Qt::Key_Backspace: keyCode = VK_BACK; break;
        case Qt::Key_Delete: keyCode = VK_DELETE; break;
        case Qt::Key_Home: keyCode = VK_HOME; break;
        case Qt::Key_End: keyCode = VK_END; break;
        case Qt::Key_PageUp: keyCode = VK_PRIOR; break;
        case Qt::Key_PageDown: keyCode = VK_NEXT; break;
        case Qt::Key_Left: keyCode = VK_LEFT; break;
        case Qt::Key_Right: keyCode = VK_RIGHT; break;
        case Qt::Key_Up: keyCode = VK_UP; break;
        case Qt::Key_Down: keyCode = VK_DOWN; break;
        default: break;
        }
    }
    if (keyCode == 0) {
        if (error) *error = QStringLiteral(
            "只支持字母、数字、F1-F12 和常用导航键");
        return false;
    }
    if (keyCode == VK_F9 || keyCode == VK_F10) {
        if (error) *error = QStringLiteral("F9/F10 是保留快捷键");
        return false;
    }

    unsigned int winModifiers = MOD_CONTROL | MOD_ALT | MOD_NOREPEAT;
    if (qtModifiers & Qt::ShiftModifier) {
        winModifiers |= MOD_SHIFT;
    }
    if (modifiers) *modifiers = winModifiers;
    if (virtualKey) *virtualKey = keyCode;
    return true;
}

bool HotkeyManager::registerScriptHotkey(int scriptId,
                                         const QString &sequence,
                                         QString *error)
{
    if (sequence.trimmed().isEmpty()) {
        unregisterScriptHotkey(scriptId);
        return true;
    }
    if (!m_registered) {
        if (error) *error = QStringLiteral("全局快捷键不可用");
        return false;
    }

    unsigned int modifiers = 0;
    unsigned int virtualKey = 0;
    if (!parseSequence(sequence, &modifiers, &virtualKey, error)) {
        return false;
    }

    unregisterScriptHotkey(scriptId);
    const int hotkeyId = m_nextScriptHotkeyId++;
    if (!RegisterHotKey(nullptr, hotkeyId,
                        modifiers, virtualKey)) {
        if (error) *error = QStringLiteral(
            "快捷键已被占用或无法注册: %1").arg(sequence);
        return false;
    }
    m_scriptHotkeyIds.insert(scriptId, hotkeyId);
    m_hotkeyScriptIds.insert(hotkeyId, scriptId);
    return true;
}

void HotkeyManager::unregisterScriptHotkey(int scriptId)
{
    const auto iterator = m_scriptHotkeyIds.find(scriptId);
    if (iterator == m_scriptHotkeyIds.end()) return;
    const int hotkeyId = iterator.value();
    UnregisterHotKey(nullptr, hotkeyId);
    m_hotkeyScriptIds.remove(hotkeyId);
    m_scriptHotkeyIds.erase(iterator);
}

void HotkeyManager::clearScriptHotkeys()
{
    for (auto iterator = m_scriptHotkeyIds.constBegin();
         iterator != m_scriptHotkeyIds.constEnd(); ++iterator) {
        UnregisterHotKey(nullptr, iterator.value());
    }
    m_scriptHotkeyIds.clear();
    m_hotkeyScriptIds.clear();
}

int HotkeyManager::registeredScriptHotkeyCount() const
{
    return m_scriptHotkeyIds.size();
}

void HotkeyManager::setHotkeysEnabled(bool enabled)
{
    m_enabled = enabled;
}

bool HotkeyManager::hotkeysEnabled() const
{
    return m_enabled;
}

bool HotkeyManager::nativeEventFilter(const QByteArray &eventType,
                                      void *message,
                                      qintptr *result)
{
    Q_UNUSED(result);
    if (!m_enabled) return false;
    if (eventType != "windows_generic_MSG"
        && eventType != "windows_dispatcher_MSG") {
        return false;
    }
    auto *native = static_cast<MSG *>(message);
    if (!native || native->message != WM_HOTKEY) return false;

    if (native->wParam == RecordHotkeyId) {
        emit recordToggleRequested();
        return true;
    }
    if (native->wParam == PlaybackHotkeyId) {
        emit playbackToggleRequested();
        return true;
    }
    const auto iterator =
        m_hotkeyScriptIds.constFind(static_cast<int>(native->wParam));
    if (iterator != m_hotkeyScriptIds.constEnd()) {
        emit scriptHotkeyRequested(iterator.value());
        return true;
    }
    return false;
}
