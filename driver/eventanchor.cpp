#include "eventanchor.h"
#include "windowhelpers.h"

namespace EventAnchor {

CurrentWindow captureForeground()
{
    CurrentWindow window = captureForegroundHandle();
    if (window.handle != 0) {
        window.process = WindowHelpers::processNameForWindow(window.handle);
    }
    return window;
}

CurrentWindow captureAt(const QPoint &position)
{
    CurrentWindow window = captureHandleAt(position);
    if (window.handle != 0) {
        window.process = WindowHelpers::processNameForWindow(window.handle);
    }
    return window;
}

CurrentWindow captureForegroundHandle()
{
    const quintptr handle = WindowHelpers::foregroundRootWindow();
    CurrentWindow window;
    window.handle = handle;
    if (handle != 0) {
        window.windowClass = WindowHelpers::windowClassName(handle);
    }
    return window;
}

CurrentWindow captureHandleAt(const QPoint &position)
{
    const quintptr handle = WindowHelpers::rootWindowAt(position);
    CurrentWindow window;
    window.handle = handle;
    if (handle != 0) {
        window.windowClass = WindowHelpers::windowClassName(handle);
    }
    return window;
}

bool requiresCheck(EventType type)
{
    switch (type) {
    case EventType::KEY_PRESS:
    case EventType::KEY_RELEASE:
    case EventType::KEY_TAP:
    case EventType::TEXT:
    case EventType::MOUSE_LEFT_PRESS:
    case EventType::MOUSE_RIGHT_PRESS:
    case EventType::MOUSE_MIDDLE_PRESS:
    case EventType::MOUSE_WHEEL:
        return true;
    default:
        return false;
    }
}

bool verify(const EventData &event,
            const CurrentWindow &current,
            bool expectedHandleValid,
            QString *error)
{
    if (event.windowProcess.isEmpty()) {
        // Legacy event without an anchor; the script-level guard is the only
        // protection available.
        return true;
    }
    if (current.process.isEmpty()) {
        if (error) *error = QStringLiteral("无法识别当前窗口进程");
        return false;
    }
    if (current.process.compare(
            event.windowProcess, Qt::CaseInsensitive) != 0) {
        if (error) {
            *error = QStringLiteral("目标窗口已变化：期望 %1，当前 %2")
                         .arg(event.windowProcess, current.process);
        }
        return false;
    }
    if (!event.windowClass.isEmpty()
        && !current.windowClass.isEmpty()
        && current.windowClass.compare(
               event.windowClass, Qt::CaseInsensitive) != 0) {
        if (error) {
            *error = QStringLiteral("目标窗口类型已变化：期望 %1，当前 %2")
                         .arg(event.windowClass, current.windowClass);
        }
        return false;
    }
    if (expectedHandleValid && current.handle != 0
        && current.handle != event.windowHandle) {
        if (error) {
            *error = QStringLiteral(
                "目标窗口已变化：同一程序打开了另一个窗口");
        }
        return false;
    }
    return true;
}

}
