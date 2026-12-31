#include "playbacksafety.h"

#include "driver/eventanchor.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QGuiApplication>
#include <QStringList>
#include <QThread>

namespace {

PlaybackCheck makeCheck(const QString &id,
                        PlaybackCheckLevel level,
                        const QString &title,
                        const QString &detail = {},
                        bool allowTypedOverride = false)
{
    PlaybackCheck check;
    check.id = id;
    check.level = level;
    check.title = title;
    check.detail = detail;
    check.allowTypedOverride = allowTypedOverride;
    return check;
}

bool sameText(const QString &left, const QString &right)
{
    return !left.isEmpty() && !right.isEmpty()
        && left.compare(right, Qt::CaseInsensitive) == 0;
}

}

bool PlaybackAssessment::hasBlocking() const
{
    for (const PlaybackCheck &check : checks) {
        if (check.level == PlaybackCheckLevel::Block) return true;
    }
    return false;
}

bool PlaybackAssessment::needsConfirmation() const
{
    for (const PlaybackCheck &check : checks) {
        if (check.level == PlaybackCheckLevel::Confirm) return true;
    }
    return false;
}

bool PlaybackAssessment::needsTypedOverride() const
{
    bool hasBlocking = false;
    for (const PlaybackCheck &check : checks) {
        if (check.level != PlaybackCheckLevel::Block) continue;
        hasBlocking = true;
        if (!check.allowTypedOverride) return false;
    }
    return hasBlocking;
}

bool PlaybackAssessment::hasNonOverridableBlock() const
{
    for (const PlaybackCheck &check : checks) {
        if (check.level == PlaybackCheckLevel::Block
            && !check.allowTypedOverride) {
            return true;
        }
    }
    return false;
}

QString PlaybackAssessment::summary() const
{
    int blocking = 0;
    int confirming = 0;
    int warnings = 0;
    for (const PlaybackCheck &check : checks) {
        if (check.level == PlaybackCheckLevel::Block) ++blocking;
        if (check.level == PlaybackCheckLevel::Confirm) ++confirming;
        if (check.level == PlaybackCheckLevel::Warn) ++warnings;
    }
    if (blocking > 0) {
        return QStringLiteral("%1 项阻断，需要先处理").arg(blocking);
    }
    if (confirming > 0) {
        return QStringLiteral("%1 项需要确认").arg(confirming);
    }
    if (warnings > 0) {
        return QStringLiteral("%1 项提示").arg(warnings);
    }
    return QStringLiteral("环境检查通过");
}

namespace PlaybackSafety {

PlaybackEnvironment captureEnvironment()
{
    PlaybackEnvironment environment;
    environment.foregroundHandle = WindowHelpers::foregroundRootWindow();
    environment.foregroundProcess =
        WindowHelpers::foregroundProcessName();
    environment.foregroundClass =
        WindowHelpers::windowClassName(environment.foregroundHandle);
    environment.foregroundTitle =
        WindowHelpers::windowTitle(environment.foregroundHandle);
    environment.foregroundRect =
        WindowHelpers::windowRect(environment.foregroundHandle);
    environment.virtualGeometry = WindowHelpers::virtualDesktopGeometry();
    environment.screenSignature = WindowHelpers::screenSignature();
    environment.atsrpForeground =
        WindowHelpers::isOwnProcessWindow(environment.foregroundHandle);
    environment.windows = WindowHelpers::topLevelWindows();
    return environment;
}

TargetResolution resolveTarget(const ScriptMetadata &metadata,
                               const PlaybackEnvironment &environment)
{
    TargetResolution resolution;
    if (!metadata.windowScoped || metadata.targetProcess.isEmpty()) {
        return resolution;
    }
    resolution.recordedHandleValid =
        metadata.targetHandle != 0
        && WindowHelpers::isWindowValid(metadata.targetHandle);

    if (resolution.recordedHandleValid
        && sameText(WindowHelpers::processNameForWindow(metadata.targetHandle),
                    metadata.targetProcess)
        && (metadata.targetClass.isEmpty()
            || sameText(WindowHelpers::windowClassName(metadata.targetHandle),
                        metadata.targetClass))) {
        resolution.handle = metadata.targetHandle;
        resolution.matches = 1;
        for (const WindowInfo &window : environment.windows) {
            if (sameText(window.processName, metadata.targetProcess)) {
                ++resolution.sameProcessWindows;
            }
        }
        return resolution;
    }

    QList<quintptr> candidates;
    for (const WindowInfo &window : environment.windows) {
        if (!sameText(window.processName, metadata.targetProcess)) continue;
        if (!metadata.targetClass.isEmpty()
            && !sameText(WindowHelpers::windowClassName(window.handle),
                         metadata.targetClass)) {
            continue;
        }
        candidates.append(window.handle);
    }
    resolution.sameProcessWindows = candidates.size();
    resolution.matches = candidates.size();
    if (candidates.size() == 1) {
        resolution.handle = candidates.first();
    }
    return resolution;
}

PlaybackAssessment evaluate(const ScriptDocument &document,
                            const PlaybackEnvironment &environment)
{
    PlaybackAssessment assessment;
    const ScriptMetadata &metadata = document.metadata;
    const int anchors = anchorCount(document.events);

    if (!metadata.isValid() || anchors == 0) {
        assessment.checks.append(makeCheck(
            QStringLiteral("legacy"),
            PlaybackCheckLevel::Block,
            anchors == 0
                ? QStringLiteral("脚本没有逐事件窗口锚点")
                : QStringLiteral("脚本没有录制环境信息"),
            QStringLiteral(
                "旧脚本或导入脚本无法校验目标窗口。输入脚本名称可强制回放；"
                "建议重新录制以获得窗口保护。"),
            true));
    }

    bool shellPress = false;
    for (const EventData &event : document.events) {
        if (!EventAnchor::requiresCheck(event.type)) continue;
        if (isShellClass(event.windowClass)) {
            shellPress = true;
            break;
        }
    }
    if (shellPress) {
        assessment.checks.append(makeCheck(
            QStringLiteral("shell"),
            PlaybackCheckLevel::Block,
            QStringLiteral("脚本包含桌面/任务栏点击"),
            QStringLiteral(
                "桌面和任务栏的图标位置无法可靠校验。请打开目标窗口后，"
                "用“指定窗口”重新录制，或改用快捷键/URL。")));
    }

    if (!metadata.windowScoped) {
        assessment.checks.append(makeCheck(
            QStringLiteral("scope"),
            PlaybackCheckLevel::Warn,
            QStringLiteral("全部桌面录制，无法锁定单一窗口"),
            QStringLiteral(
                "回放会逐事件检查录制时的窗口进程；请确认桌面状态与录制时一致。")));
    } else if (metadata.targetProcess.isEmpty()) {
        assessment.checks.append(makeCheck(
            QStringLiteral("target-unknown"),
            PlaybackCheckLevel::Block,
            QStringLiteral("录制时没有识别到目标进程"),
            QStringLiteral("请重新录制该脚本。")));
    } else {
        const TargetResolution target =
            resolveTarget(metadata, environment);
        if (!target.recordedHandleValid) {
            assessment.checks.append(makeCheck(
                QStringLiteral("target-recreated"),
                PlaybackCheckLevel::Confirm,
                QStringLiteral("目标窗口已重新创建"),
                QStringLiteral("录制时的窗口句柄已失效，将按程序/窗口类型重新定位。")));
        }
        if (target.matches == 0) {
            assessment.checks.append(makeCheck(
                QStringLiteral("target-missing"),
                PlaybackCheckLevel::Block,
                QStringLiteral("没有找到目标窗口"),
                QStringLiteral("请先启动 %1，取消后重新点击回放。")
                    .arg(metadata.targetProcess.isEmpty()
                             ? QStringLiteral("目标程序")
                             : metadata.targetProcess)));
        } else if (target.matches > 1) {
            assessment.checks.append(makeCheck(
                QStringLiteral("target-ambiguous"),
                PlaybackCheckLevel::Block,
                QStringLiteral("同一程序有多个窗口"),
                QStringLiteral("%1 有 %2 个窗口，无法确定目标。请只保留录制时"
                               "的窗口后重试。")
                    .arg(metadata.targetProcess)
                    .arg(target.matches)));
        } else {
            assessment.checks.append(makeCheck(
                QStringLiteral("target"),
                PlaybackCheckLevel::Pass,
                QStringLiteral("目标窗口：%1").arg(metadata.targetProcess),
                metadata.targetTitle));
            const QRect currentRect =
                WindowHelpers::windowRect(target.handle);
            if (metadata.targetRect.isValid()
                && currentRect.isValid()
                && (currentRect != metadata.targetRect)) {
                const bool relative =
                    usesRelativeCoordinates(document.events);
                const bool positionOnly =
                    currentRect.size() == metadata.targetRect.size();
                assessment.checks.append(makeCheck(
                    QStringLiteral("geometry"),
                    relative && positionOnly
                        ? PlaybackCheckLevel::Info
                        : PlaybackCheckLevel::Confirm,
                    relative && positionOnly
                        ? QStringLiteral("目标窗口已移动，将按相对坐标换算")
                        : QStringLiteral("目标窗口位置或大小已变化"),
                    QStringLiteral("录制时 %1，当前 %2")
                        .arg(QStringLiteral("%1,%2 %3x%4")
                                 .arg(metadata.targetRect.x())
                                 .arg(metadata.targetRect.y())
                                 .arg(metadata.targetRect.width())
                                 .arg(metadata.targetRect.height()),
                             QStringLiteral("%1,%2 %3x%4")
                                 .arg(currentRect.x())
                                 .arg(currentRect.y())
                                 .arg(currentRect.width())
                                 .arg(currentRect.height()))));
            }
            if (!metadata.targetTitle.isEmpty()) {
                const QString currentTitle =
                    WindowHelpers::windowTitle(target.handle);
                if (!currentTitle.isEmpty()
                    && !sameText(metadata.targetTitle, currentTitle)) {
                    assessment.checks.append(makeCheck(
                        QStringLiteral("title"),
                        PlaybackCheckLevel::Info,
                        QStringLiteral("窗口标题与录制时不同"),
                        QStringLiteral("录制：%1；当前：%2")
                            .arg(metadata.targetTitle, currentTitle)));
                }
            }
        }
    }

    if (!metadata.screenSignature.isEmpty()
        && metadata.screenSignature != environment.screenSignature) {
        assessment.checks.append(makeCheck(
            QStringLiteral("display"),
            PlaybackCheckLevel::Confirm,
            QStringLiteral("显示器布局或缩放已变化"),
            QStringLiteral("录制时：%1；当前：%2")
                .arg(metadata.screenSignature,
                     environment.screenSignature)));
    }
    if (environment.atsrpForeground) {
        assessment.checks.append(makeCheck(
            QStringLiteral("atsrp"),
            PlaybackCheckLevel::Info,
            QStringLiteral("ATSRP 当前在前台"),
            QStringLiteral("开始回放时会先切到目标窗口。")));
    }
    if (anchors > 0) {
        assessment.checks.append(makeCheck(
            QStringLiteral("anchors"),
            PlaybackCheckLevel::Pass,
            QStringLiteral("%1 个按键/点击有窗口锚点").arg(anchors),
            QStringLiteral("每次按键或点击注入前都会校验窗口。")));
    }
    return assessment;
}

bool verifyInjectionStart(const ScriptMetadata &metadata,
                          const PlaybackEnvironment &environment,
                          QString *error)
{
    if (!metadata.windowScoped || metadata.targetProcess.isEmpty()) {
        return true;
    }
    if (!sameText(environment.foregroundProcess,
                  metadata.targetProcess)) {
        if (error) {
            *error = QStringLiteral("当前前台是 %1，不是 %2")
                         .arg(environment.foregroundProcess.isEmpty()
                                  ? QStringLiteral("未知")
                                  : environment.foregroundProcess,
                              metadata.targetProcess);
        }
        return false;
    }
    if (!metadata.targetClass.isEmpty()
        && !environment.foregroundClass.isEmpty()
        && !sameText(environment.foregroundClass,
                     metadata.targetClass)) {
        if (error) {
            *error = QStringLiteral("当前前台窗口类型与录制时不同");
        }
        return false;
    }
    if (metadata.targetHandle != 0
        && WindowHelpers::isWindowValid(metadata.targetHandle)
        && environment.foregroundHandle != metadata.targetHandle) {
        if (error) {
            *error = QStringLiteral("当前前台是同一程序的其他窗口");
        }
        return false;
    }
    return true;
}

bool verifyInjectionStartNow(const ScriptMetadata &metadata,
                             QString *error)
{
    if (!metadata.windowScoped || metadata.targetProcess.isEmpty()) {
        return true;
    }
    PlaybackEnvironment environment;
    environment.foregroundHandle = WindowHelpers::foregroundRootWindow();
    environment.foregroundProcess =
        WindowHelpers::foregroundProcessName();
    environment.foregroundClass =
        WindowHelpers::windowClassName(environment.foregroundHandle);
    return verifyInjectionStart(metadata, environment, error);
}

bool activateTarget(quintptr handle)
{
    const HWND hwnd = reinterpret_cast<HWND>(handle);
    if (!hwnd || !IsWindow(hwnd)) return false;

    const auto forceForeground = [hwnd]() {
        if (IsIconic(hwnd)) {
            ShowWindow(hwnd, SW_RESTORE);
        }
        const HWND foreground = GetForegroundWindow();
        const DWORD foregroundThread = foreground
            ? GetWindowThreadProcessId(foreground, nullptr)
            : 0;
        const DWORD currentThread = GetCurrentThreadId();
        const bool attached = foregroundThread != 0
            && foregroundThread != currentThread
            && AttachThreadInput(currentThread, foregroundThread, TRUE);
        if (attached) {
            // The Alt tap releases the foreground lock on some Windows
            // builds; it is the same workaround used by the manual E2E.
            keybd_event(VK_MENU, 0, 0, 0);
            keybd_event(VK_MENU, 0, KEYEVENTF_KEYUP, 0);
        }
        BringWindowToTop(hwnd);
        SetForegroundWindow(hwnd);
        SetFocus(hwnd);
        if (attached) {
            AttachThreadInput(currentThread, foregroundThread, FALSE);
        }
    };

    forceForeground();
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < 1200) {
        if (WindowHelpers::foregroundRootWindow() == handle) {
            return true;
        }
        QThread::msleep(50);
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        forceForeground();
    }
    return WindowHelpers::foregroundRootWindow() == handle;
}

ScriptMetadata captureRecordingMetadata(quintptr targetHandle,
                                        const QString &targetTitle,
                                        const QDateTime &startedAt,
                                        quint64 durationMs)
{
    ScriptMetadata metadata;
    metadata.recordedAt = startedAt;
    metadata.durationMs = durationMs;
    metadata.virtualGeometry = WindowHelpers::virtualDesktopGeometry();
    metadata.screenSignature = WindowHelpers::screenSignature();
    if (targetHandle != 0 && WindowHelpers::isWindowValid(targetHandle)) {
        metadata.windowScoped = true;
        metadata.targetHandle = targetHandle;
        metadata.targetProcess =
            WindowHelpers::processNameForWindow(targetHandle);
        metadata.targetClass =
            WindowHelpers::windowClassName(targetHandle);
        metadata.targetTitle =
            targetTitle.isEmpty()
                ? WindowHelpers::windowTitle(targetHandle)
                : targetTitle;
        metadata.targetRect = WindowHelpers::windowRect(targetHandle);
    }
    return metadata;
}

bool isShellClass(const QString &windowClass)
{
    static const QStringList shellClasses{
        QStringLiteral("Progman"),
        QStringLiteral("WorkerW"),
        QStringLiteral("Shell_TrayWnd"),
        QStringLiteral("Shell_SecondaryTrayWnd"),
        QStringLiteral("NotifyIconOverflowWindow")};
    for (const QString &shell : shellClasses) {
        if (windowClass.compare(shell, Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
}

int anchorCount(const QList<EventData> &events)
{
    int count = 0;
    for (const EventData &event : events) {
        if (!event.windowProcess.isEmpty()) ++count;
    }
    return count;
}

QPoint resolveEventPosition(const EventData &event,
                            const QRect &targetRect)
{
    if (event.relativeToWindow && targetRect.isValid()) {
        return targetRect.topLeft() + event.windowOffset;
    }
    return event.position;
}

bool usesRelativeCoordinates(const QList<EventData> &events)
{
    for (const EventData &event : events) {
        if (event.relativeToWindow) return true;
    }
    return false;
}

}
