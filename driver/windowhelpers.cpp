#include "windowhelpers.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <QFileInfo>
#include <QGuiApplication>
#include <QScreen>
#include <QStringList>

#include <algorithm>

namespace {

struct WindowSearch
{
    QList<WindowInfo> windows;
    DWORD ownProcessId = GetCurrentProcessId();
};

QString processNameForHandle(HWND handle)
{
    DWORD processId = 0;
    GetWindowThreadProcessId(handle, &processId);
    if (processId == 0) return {};

    HANDLE process = OpenProcess(
        PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (!process) return {};
    wchar_t path[MAX_PATH] = {};
    DWORD size = MAX_PATH;
    QString name;
    if (QueryFullProcessImageNameW(process, 0, path, &size)) {
        name = QFileInfo(QString::fromWCharArray(path)).completeBaseName();
    }
    CloseHandle(process);
    return name;
}

BOOL CALLBACK collectWindow(HWND handle, LPARAM data)
{
    auto *search = reinterpret_cast<WindowSearch *>(data);
    if (!IsWindowVisible(handle) || GetWindow(handle, GW_OWNER) != nullptr) {
        return TRUE;
    }
    const int length = GetWindowTextLengthW(handle);
    if (length <= 0) return TRUE;

    DWORD processId = 0;
    GetWindowThreadProcessId(handle, &processId);
    if (processId == search->ownProcessId) return TRUE;

    wchar_t title[512] = {};
    GetWindowTextW(handle, title, 512);
    WindowInfo info;
    info.handle = reinterpret_cast<quintptr>(handle);
    info.title = QString::fromWCharArray(title).trimmed();
    info.processName = processNameForHandle(handle);
    if (!info.title.isEmpty()) {
        search->windows.append(info);
    }
    return TRUE;
}

HWND toHandle(quintptr handle)
{
    return reinterpret_cast<HWND>(handle);
}

HWND root(HWND handle)
{
    return handle ? GetAncestor(handle, GA_ROOT) : nullptr;
}

}

namespace WindowHelpers {

QList<WindowInfo> topLevelWindows()
{
    WindowSearch search;
    EnumWindows(collectWindow, reinterpret_cast<LPARAM>(&search));
    std::sort(search.windows.begin(), search.windows.end(),
              [](const WindowInfo &left, const WindowInfo &right) {
                  return left.title.localeAwareCompare(right.title) < 0;
              });
    return search.windows;
}

quintptr rootWindow(quintptr handle)
{
    return reinterpret_cast<quintptr>(root(toHandle(handle)));
}

quintptr foregroundRootWindow()
{
    return reinterpret_cast<quintptr>(root(GetForegroundWindow()));
}

quintptr rootWindowAt(const QPoint &point)
{
    POINT nativePoint{point.x(), point.y()};
    return reinterpret_cast<quintptr>(
        root(WindowFromPoint(nativePoint)));
}

bool isSameRoot(quintptr first, quintptr second)
{
    return first != 0 && first == second;
}

QString processNameForWindow(quintptr handle)
{
    return processNameForHandle(toHandle(handle));
}

QString windowClassName(quintptr handle)
{
    wchar_t name[256] = {};
    if (!GetClassNameW(toHandle(handle), name, 256)) return {};
    return QString::fromWCharArray(name);
}

QString windowTitle(quintptr handle)
{
    wchar_t title[512] = {};
    GetWindowTextW(toHandle(handle), title, 512);
    return QString::fromWCharArray(title).trimmed();
}

QRect windowRect(quintptr handle)
{
    const HWND hwnd = toHandle(handle);
    if (!hwnd || !IsWindow(hwnd) || IsIconic(hwnd)) return {};
    RECT rect{};
    if (!GetWindowRect(hwnd, &rect)) return {};
    return QRect(rect.left, rect.top,
                 rect.right - rect.left, rect.bottom - rect.top);
}

bool isWindowValid(quintptr handle)
{
    return handle != 0 && IsWindow(toHandle(handle));
}

bool isOwnProcessWindow(quintptr handle)
{
    DWORD processId = 0;
    GetWindowThreadProcessId(toHandle(handle), &processId);
    return processId != 0 && processId == GetCurrentProcessId();
}

QString foregroundProcessName()
{
    return processNameForHandle(root(GetForegroundWindow()));
}

QRect virtualDesktopGeometry()
{
    const int left = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int top = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int width = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int height = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (width <= 0 || height <= 0) {
        QRect united;
        for (QScreen *screen : QGuiApplication::screens()) {
            united = united.united(screen->geometry());
        }
        return united;
    }
    return QRect(left, top, width, height);
}

QString screenSignature()
{
    QStringList parts;
    const auto screens = QGuiApplication::screens();
    for (QScreen *screen : screens) {
        const QRect geometry = screen->geometry();
        parts.append(QStringLiteral("%1:%2,%3,%4x%5@%6")
                         .arg(screen->name())
                         .arg(geometry.x())
                         .arg(geometry.y())
                         .arg(geometry.width())
                         .arg(geometry.height())
                         .arg(screen->devicePixelRatio(), 0, 'f', 2));
    }
    parts.sort();
    return parts.join(QLatin1Char('|'));
}

qreal dpiScaleForWindow(quintptr handle)
{
    const QRect rect = windowRect(handle);
    if (!rect.isValid()) return 1.0;
    QScreen *screen = QGuiApplication::screenAt(rect.center());
    return screen ? screen->devicePixelRatio() : 1.0;
}

}
