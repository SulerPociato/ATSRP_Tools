#include "headlessrunner.h"

#include "coreservice.h"
#include "playbacksafety.h"
#include "data/datapaths.h"
#include "data/scriptdocument.h"
#include "data/scriptmanager.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QEventLoop>
#include <QFileInfo>
#include <QLockFile>
#include <QTimer>

#include <cstdio>

namespace {

void report(const QString &message)
{
    const QByteArray text = message.toLocal8Bit();
    std::fprintf(stderr, "%s\n", text.constData());
}

} // namespace

namespace HeadlessRunner {

int runScheduled(int scriptId)
{
    QLockFile lock(
        DataPaths::dataDirectory() + QStringLiteral("/headless.lock"));
    lock.setStaleLockTime(0);
    if (!lock.tryLock(0)) {
        report(QStringLiteral("another scheduled playback is running"));
        return Busy;
    }

    CoreService service;
    auto *manager = service.findChild<ScriptManager *>();
    if (!manager || !manager->isDatabaseReady()) {
        report(QStringLiteral("database is not ready"));
        return PlaybackFailed;
    }

    const ScriptManager::ScriptRecord record =
        manager->getScriptRecord(scriptId);
    if (record.id < 0) {
        report(QStringLiteral("script %1 not found").arg(scriptId));
        return ScriptNotFound;
    }
    if (!record.scheduled) {
        report(QStringLiteral(
            "script %1 is not approved for scheduled playback")
                   .arg(scriptId));
        return NotApproved;
    }

    ScriptDocument document = service.getScriptDocument(scriptId);
    if (!document.metadata.windowScoped
        || document.metadata.targetProcess.isEmpty()) {
        report(QStringLiteral(
            "scheduled playback requires a window-scoped target"));
        return Unsafe;
    }

    const PlaybackEnvironment environment =
        PlaybackSafety::captureEnvironment();
    const PlaybackAssessment assessment =
        PlaybackSafety::evaluate(document, environment);
    if (assessment.hasBlocking()
        || assessment.needsConfirmation()
        || assessment.needsTypedOverride()) {
        report(assessment.summary());
        return Unsafe;
    }

    const TargetResolution target =
        PlaybackSafety::resolveTarget(document.metadata, environment);
    if (target.handle == 0) {
        report(QStringLiteral("target window not found"));
        return TargetUnavailable;
    }
    if (!PlaybackSafety::activateTarget(target.handle)) {
        report(QStringLiteral("target window could not be activated"));
        return TargetUnavailable;
    }

    document.metadata.targetHandle = target.handle;
    document.metadata.targetRect =
        WindowHelpers::windowRect(target.handle);
    QString startError;
    if (!PlaybackSafety::verifyInjectionStart(
            document.metadata,
            PlaybackSafety::captureEnvironment(),
            &startError)) {
        report(startError);
        return TargetUnavailable;
    }

    bool hadError = false;
    bool timedOut = false;
    QEventLoop loop;
    QObject::connect(&service, &CoreService::playbackStopped,
                     &loop, &QEventLoop::quit);
    QObject::connect(&service, &CoreService::userError,
                     &loop, [&hadError](const QString &message) {
                         hadError = true;
                         report(message);
                     });
    QTimer timeout;
    timeout.setSingleShot(true);
    QObject::connect(&timeout, &QTimer::timeout, &loop, [&timedOut, &loop] {
        timedOut = true;
        loop.quit();
    });
    timeout.start(10 * 60 * 1000);

    service.startPlayback(document, true);
    if (service.getPlaybackState() == PlaybackState::Stopped) {
        report(QStringLiteral("scheduled playback did not start"));
        return PlaybackFailed;
    }

    loop.exec();
    if (service.getPlaybackState() != PlaybackState::Stopped) {
        service.stopPlayback();
    }
    if (timedOut) {
        report(QStringLiteral("scheduled playback timed out"));
        return PlaybackFailed;
    }
    if (hadError) return PlaybackFailed;
    return Ok;
}

} // namespace HeadlessRunner
