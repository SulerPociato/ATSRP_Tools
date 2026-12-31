#include "coreservice.h"
#include "playbacktiming.h"
#include "inputfilters.h"
#include "auditlog.h"
#include "diagnostics.h"
#include "playbacksafety.h"
#include "data/datapaths.h"
#include "data/scriptfileservice.h"
#include <QCoreApplication>
#include <QDebug>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QThread>
#include <QTimer>
#include <windows.h>

#include "driver/windowhelpers.h"

#include <limits>

#ifdef max
#undef max
#endif
#ifdef min
#undef min
#endif

CoreService::CoreService(QObject *parent) 
    : QObject(parent), m_isRecording(false), m_playbackState(PlaybackState::Stopped)
{
    m_eventDriver = new EventDriver(this);
    m_scriptManager = new ScriptManager(this);
    m_playbackThread = new QThread(this);
    m_playbackWorker = new PlaybackWorker();
    
    m_playbackWorker->moveToThread(m_playbackThread);
    m_playbackThread->start();
    
    setupConnections();
    if (!m_scriptManager->backupPath().isEmpty()) {
        const QString message =
            QStringLiteral("数据库迁移前已备份: %1")
                .arg(QFileInfo(m_scriptManager->backupPath()).fileName());
        AuditLog::append(QStringLiteral("db.backup"),
                         QFileInfo(m_scriptManager->backupPath()).fileName());
        QTimer::singleShot(0, this, [this, message] {
            emit logMessage(message);
        });
    }
    if (!m_scriptManager->isDatabaseReady()) {
        QTimer::singleShot(0, this, [this] {
            const QString error =
                QString("数据库初始化失败: %1")
                    .arg(m_scriptManager->lastError());
            emit logMessage(error);
            emit userError(error);
        });
    }
}
CoreService::~CoreService()
{
    if (m_playbackThread->isRunning()) {
        m_playbackState = PlaybackState::Stopped;
        m_playbackWorker->setPlaybackState(PlaybackState::Stopped);
        m_playbackThread->quit();
        m_playbackThread->wait();
    }
    delete m_playbackWorker;
    m_playbackWorker = nullptr;
}

void CoreService::startRecording()
{
    if (m_isRecording) return;
    if (m_playbackState != PlaybackState::Stopped) {
        emit logMessage("请先停止当前回放再开始录制");
        return;
    }
    
    if (m_eventDriver->startCapture()) {
        m_capturedEvents.clear();
        m_capturedMoveCount = 0;
        m_recordingStartMs =
            static_cast<quint64>(QDateTime::currentMSecsSinceEpoch());
        m_pendingMetadata = PlaybackSafety::captureRecordingMetadata(
            m_captureHandle, m_captureTitle,
            QDateTime::currentDateTime(), 0);
        m_isRecording = true;
        emit recordingStarted();
        emit logMessage("开始录制...");
        AuditLog::append(
            QStringLiteral("record.start"),
            QStringLiteral("scope=%1 target=%2 fg=%3")
                .arg(m_captureHandle != 0 ? QStringLiteral("window")
                                          : QStringLiteral("desktop"),
                     m_pendingMetadata.targetProcess,
                     WindowHelpers::foregroundProcessName()));
    } else {
        emit logMessage("录制启动失败，请检查输入钩子权限");
    }
}

void CoreService::stopRecording()
{
    if (!m_isRecording) return;
    
    m_eventDriver->stopCapture();
    m_isRecording = false;
    dropTrailingHotkeyEvents();
    if (!m_capturedEvents.isEmpty()) {
        m_pendingMetadata.durationMs =
            m_capturedEvents.last().timestamp
            - m_capturedEvents.first().timestamp;
        if (m_pendingMetadata.windowScoped
            && WindowHelpers::isWindowValid(m_pendingMetadata.targetHandle)) {
            m_pendingMetadata.targetTitle =
                WindowHelpers::windowTitle(m_pendingMetadata.targetHandle);
            m_pendingMetadata.targetRect =
                WindowHelpers::windowRect(m_pendingMetadata.targetHandle);
        }
    }
    emit recordingStopped();
    AuditLog::append(
        QStringLiteral("record.stop"),
        QStringLiteral("events=%1 moves=%2")
            .arg(m_capturedEvents.size())
            .arg(m_capturedMoveCount));
    emit logMessage(
        QString("录制结束，共捕获 %1 个事件（鼠标移动 %2 个）")
            .arg(m_capturedEvents.size())
            .arg(m_capturedMoveCount));
    if (m_autoSaveEnabled && !m_capturedEvents.isEmpty()) {
        QStringList names;
        for (const auto &script : m_scriptManager->getAllScripts()) {
            names.append(script.second);
        }
        const QString requested =
            QString("录制 %1").arg(
                QDateTime::currentDateTime().toString("yyyy-MM-dd HH-mm-ss"));
        saveRecording(ScriptFileService::uniqueName(requested, names));
    } else if (m_capturedEvents.isEmpty()) {
        emit logMessage("没有捕获到事件，未生成脚本");
        emit userError("本次录制没有捕获到事件，没有生成脚本。");
    }
}

void CoreService::dropTrailingHotkeyEvents()
{
    QList<EventData> filtered =
        InputFilters::stripLeadingModifierReleases(
            m_capturedEvents, m_recordingStartMs);
    filtered = InputFilters::stripTrailingHotkeySequence(filtered);
    const int removed = m_capturedEvents.size() - filtered.size();
    if (removed <= 0) return;
    m_capturedEvents = filtered;
    emit logMessage(
        QString("已忽略快捷键产生的 %1 个按键事件").arg(removed));
}

void CoreService::saveRecording(const QString &scriptName)
{
    if (m_capturedEvents.isEmpty()) {
        emit logMessage("没有事件可保存");
        return;
    }
    
    const int savedEventCount = m_capturedEvents.size();
    if (m_scriptManager->createScript(
            scriptName, m_capturedEvents, m_pendingMetadata)) {
        m_capturedEvents.clear();
        m_capturedMoveCount = 0;
        emit scriptListUpdated();
        emit recordingSaved();
        emit logMessage(QString("脚本 '%1' 保存成功").arg(scriptName));
        AuditLog::append(
            QStringLiteral("script.save"),
            QStringLiteral("events=%1 scope=%2")
                .arg(savedEventCount)
                .arg(m_pendingMetadata.windowScoped
                         ? QStringLiteral("window")
                         : QStringLiteral("desktop")));
    } else {
        const QString error =
            QString("脚本保存失败: %1").arg(m_scriptManager->lastError());
        emit logMessage(error);
        emit userError(error);
        AuditLog::append(QStringLiteral("script.save.fail"),
                         m_scriptManager->lastError());
    }
}

void CoreService::startPlayback(int scriptId)
{
    startPlayback(getScriptDocument(scriptId), false);
}

void CoreService::startPlayback(const ScriptDocument &document,
                                bool enforceStart)
{
    if (m_isRecording) {
        emit logMessage("请先停止当前录制再开始回放");
        return;
    }
    if (m_playbackState != PlaybackState::Stopped) {
        emit logMessage("回放正在进行中，请先停止当前回放");
        return;
    }
    if (document.events.isEmpty()) {
        emit logMessage("脚本为空或不存在");
        return;
    }
    
    m_currentPlaybackEvents = document.events;
    m_currentPlaybackName = document.name;
    m_currentPlaybackId = document.id;
    m_runStartedAt = QDateTime::currentDateTime();
    m_runSteps = QJsonArray();
    m_runStepTimer.start();
    m_lastRunReportPath.clear();
    m_reportWritten = false;

    m_playbackState = PlaybackState::Playing;
    ++m_playbackGeneration;
    const int generation = m_playbackGeneration;
    m_playbackWorker->setPlaybackOptions(m_playbackOptions);
    emit playbackStarted();
    emit logMessage(
        QString("开始回放脚本，共 %1 个事件").arg(document.events.size()));
    AuditLog::append(
        QStringLiteral("playback.start"),
        QStringLiteral("script=%1 target=%2 enforce=%3")
            .arg(document.id)
            .arg(document.metadata.targetProcess)
            .arg(enforceStart ? 1 : 0));
    
    // Wake a previous run (if it is still unwinding) and mark the new generation
    // before queueing the new playback, so stale finish/error signals are ignored.
    m_playbackWorker->beginPlayback(generation);
    QMetaObject::invokeMethod(
        m_playbackWorker,
        [worker = m_playbackWorker, events = document.events,
         driver = m_eventDriver, generation,
         metadata = document.metadata, enforceStart] {
            worker->playEvents(events, driver, generation,
                               metadata, enforceStart);
        },
        Qt::QueuedConnection);
}

void CoreService::pausePlayback()
{
    if (m_playbackState == PlaybackState::Playing) {
        m_playbackState = PlaybackState::Paused;
        m_playbackWorker->setPlaybackState(m_playbackState);
        emit playbackPaused();
        emit logMessage("回放已暂停");
    }
}

void CoreService::resumePlayback()
{
    if (m_playbackState == PlaybackState::Paused) {
        m_playbackState = PlaybackState::Playing;
        m_playbackWorker->setPlaybackState(m_playbackState);
        emit playbackResumed();
        emit logMessage("回放已恢复");
    }
}

void CoreService::stopPlayback()
{
    if (m_playbackState != PlaybackState::Stopped) {
        writeRunReport(QStringLiteral("stopped"));
        m_playbackState = PlaybackState::Stopped;
        m_playbackWorker->setPlaybackState(m_playbackState);
        emit playbackStopped();
        emit logMessage("回放已停止");
        AuditLog::append(QStringLiteral("playback.stop"));
    }
}

void CoreService::stepPlayback()
{
    if (m_playbackState == PlaybackState::Paused) {
        m_playbackWorker->stepForward();
        emit logMessage("单步执行");
    }
}

void CoreService::setPlaybackOptions(const PlaybackOptions &options)
{
    PlaybackOptions normalized = options;
    normalized.speed = qBound(0.25, normalized.speed, 4.0);
    normalized.loopCount = qBound(1, normalized.loopCount, 999);
    normalized.extraDelayMs = qBound(0, normalized.extraDelayMs, 5000);
    m_playbackOptions = normalized;
}

PlaybackOptions CoreService::playbackOptions() const
{
    return m_playbackOptions;
}

void CoreService::setAutoSaveEnabled(bool enabled)
{
    m_autoSaveEnabled = enabled;
}

void CoreService::setCaptureWindow(quintptr handle, const QString &title)
{
    m_captureHandle = handle;
    m_captureTitle = title;
    m_eventDriver->setTargetWindow(handle);
    if (handle != 0) {
        emit logMessage(QString("录制窗口: %1").arg(title));
    } else {
        emit logMessage("录制范围: 全部桌面");
    }
}

QList<QPair<int, QString>> CoreService::getScriptList()
{
    return m_scriptManager->getAllScripts();
}

bool CoreService::deleteScript(int scriptId)
{
    bool deleteSucceeded = false;
    if (m_scriptManager->deleteScript(scriptId)) {
        emit scriptListUpdated();
        emit logMessage(QString("脚本 %1 删除成功").arg(scriptId));
        AuditLog::append(QStringLiteral("script.delete"),
                         QStringLiteral("script=%1").arg(scriptId));
        deleteSucceeded = true;
    } else {
        const QString error =
            QString("脚本 %1 删除失败: %2")
                .arg(scriptId)
                .arg(m_scriptManager->lastError());
        emit logMessage(error);
        emit userError(error);
    }
    return deleteSucceeded;
}

QList<ScriptManager::ScriptRecord> CoreService::getScriptRecords() const
{
    return m_scriptManager->getScriptRecords();
}

ScriptDocument CoreService::getScriptDocument(int scriptId)
{
    ScriptDocument document;
    document.id = scriptId;
    const ScriptManager::ScriptRecord record =
        m_scriptManager->getScriptRecord(scriptId);
    document.name = record.name;
    document.tags = record.tags;
    document.hotkey = record.hotkey;
    document.scheduled = record.scheduled;
    document.scheduleTime = record.scheduleTime;
    document.events = m_scriptManager->getScriptEvents(scriptId);
    document.metadata = m_scriptManager->getScriptMetadata(scriptId);
    return document;
}

int CoreService::duplicateScript(int scriptId, QString *newName)
{
    const ScriptDocument document = getScriptDocument(scriptId);
    if (document.name.isEmpty() || document.events.isEmpty()) {
        emit userError(QStringLiteral("脚本不存在或没有事件"));
        return -1;
    }
    QStringList names;
    for (const auto &script : m_scriptManager->getAllScripts()) {
        names.append(script.second);
    }
    const QString baseName =
        QStringLiteral("%1 副本").arg(document.name);
    const QString unique = ScriptFileService::uniqueName(baseName, names);
    if (!m_scriptManager->createScript(
            unique, document.events, document.metadata,
            document.tags, QString())) {
        emit userError(m_scriptManager->lastError());
        return -1;
    }

    int createdId = -1;
    for (const auto &script : m_scriptManager->getAllScripts()) {
        if (script.second == unique) {
            createdId = script.first;
            break;
        }
    }
    if (newName) *newName = unique;
    emit scriptListUpdated();
    emit logMessage(QStringLiteral("已复制脚本为 '%1'").arg(unique));
    AuditLog::append(QStringLiteral("script.duplicate"),
                     QStringLiteral("source=%1 new=%2")
                         .arg(scriptId)
                         .arg(createdId));
    return createdId;
}

bool CoreService::setScriptTags(int scriptId, const QStringList &tags)
{
    if (!m_scriptManager->setScriptTags(scriptId, tags)) {
        emit userError(m_scriptManager->lastError());
        return false;
    }
    emit scriptListUpdated();
    emit logMessage(QStringLiteral("脚本标签已更新"));
    return true;
}

bool CoreService::setScriptHotkey(int scriptId, const QString &hotkey)
{
    if (!m_scriptManager->setScriptHotkey(scriptId, hotkey)) {
        emit userError(m_scriptManager->lastError());
        return false;
    }
    emit scriptListUpdated();
    emit logMessage(hotkey.isEmpty()
                        ? QStringLiteral("脚本快捷键已清除")
                        : QStringLiteral("脚本快捷键已更新"));
    return true;
}

bool CoreService::setScriptSchedule(int scriptId, bool scheduled,
                                    const QString &time)
{
    if (!m_scriptManager->setScriptSchedule(
            scriptId, scheduled, time)) {
        emit userError(m_scriptManager->lastError());
        return false;
    }
    emit scriptListUpdated();
    emit logMessage(scheduled
                        ? QStringLiteral("脚本定时任务已记录")
                        : QStringLiteral("脚本定时任务已清除"));
    return true;
}

QString CoreService::databasePath() const
{
    return m_scriptManager->databasePath();
}

QString CoreService::diagnosticsReport(const QString &hotkeyStatus) const
{
    DiagnosticsInput input;
    input.appVersion = QCoreApplication::applicationVersion();
    input.dataDirectory = QFileInfo(m_scriptManager->databasePath())
                              .absolutePath();
    input.databasePath = m_scriptManager->databasePath();
    input.databaseReady = m_scriptManager->isDatabaseReady();
    input.readOnly = m_scriptManager->isReadOnly();
    input.metadataColumn = m_scriptManager->hasMetadataColumn();
    switch (m_scriptManager->migrationState()) {
    case ScriptManager::MigrationState::NotStarted:
        input.migrationState = QStringLiteral("not-started");
        break;
    case ScriptManager::MigrationState::Ok:
        input.migrationState = QStringLiteral("ok");
        break;
    case ScriptManager::MigrationState::NoMetadata:
        input.migrationState = QStringLiteral("no-metadata");
        break;
    case ScriptManager::MigrationState::ReadOnly:
        input.migrationState = QStringLiteral("read-only");
        break;
    case ScriptManager::MigrationState::Failed:
        input.migrationState = QStringLiteral("failed");
        break;
    }
    input.backupPath = m_scriptManager->backupPath();
    input.scriptCount = m_scriptManager->getAllScripts().size();
    input.hotkeyStatus = hotkeyStatus;
    return Diagnostics::buildReport(input);
}

bool CoreService::renameScript(int scriptId, const QString &name)
{
    ScriptDocument document = getScriptDocument(scriptId);
    if (document.events.isEmpty()) {
        emit userError("脚本不存在或没有事件");
        return false;
    }
    if (!m_scriptManager->updateScript(
            scriptId, name, document.events, document.metadata)) {
        emit userError(m_scriptManager->lastError());
        return false;
    }
    emit scriptListUpdated();
    emit logMessage(QString("脚本已重命名为 '%1'").arg(name.trimmed()));
    AuditLog::append(QStringLiteral("script.rename"),
                     QStringLiteral("script=%1").arg(scriptId));
    return true;
}

bool CoreService::overwriteScript(int scriptId,
                                  const QString &name,
                                  const QList<EventData> &events)
{
    const ScriptDocument existing = getScriptDocument(scriptId);
    if (!m_scriptManager->updateScript(
            scriptId, name, events, existing.metadata)) {
        emit userError(m_scriptManager->lastError());
        return false;
    }
    emit scriptListUpdated();
    emit logMessage(QString("脚本 '%1' 已覆盖保存").arg(name.trimmed()));
    return true;
}

bool CoreService::importScriptFile(const QString &path, QString *error)
{
    ScriptDocument document;
    QString localError;
    if (!ScriptFileService::load(path, &document, &localError)) {
        if (error) *error = localError;
        emit userError(localError);
        return false;
    }
    QStringList names;
    for (const auto &script : m_scriptManager->getAllScripts()) {
        names.append(script.second);
    }
    document.name = ScriptFileService::uniqueName(document.name, names);
    if (!m_scriptManager->createScript(
            document.name, document.events, document.metadata,
            document.tags, document.hotkey)) {
        if (error) *error = m_scriptManager->lastError();
        emit userError(m_scriptManager->lastError());
        return false;
    }
    emit scriptListUpdated();
    emit logMessage(QString("已导入脚本 '%1'").arg(document.name));
    AuditLog::append(QStringLiteral("script.import"));
    return true;
}

bool CoreService::exportScriptFile(int scriptId,
                                   const QString &path,
                                   QString *error)
{
    ScriptDocument document = getScriptDocument(scriptId);
    QString localError;
    if (document.events.isEmpty()
        || !ScriptFileService::save(document, path, &localError)) {
        if (localError.isEmpty()) localError = "脚本不存在";
        if (error) *error = localError;
        emit userError(localError);
        return false;
    }
    emit logMessage(QString("脚本已导出到 '%1'").arg(path));
    AuditLog::append(QStringLiteral("script.export"),
                     QStringLiteral("script=%1").arg(scriptId));
    return true;
}

bool CoreService::isRecording() const
{
    return m_isRecording;
}

bool CoreService::isPlaying() const
{
    return m_playbackState == PlaybackState::Playing;
}

bool CoreService::hasRecordingData() const
{
    return !m_capturedEvents.isEmpty();
}

PlaybackState CoreService::getPlaybackState() const
{
    return m_playbackState;
}

void CoreService::setupConnections()
{
    connect(m_eventDriver, &EventDriver::eventCaptured, 
            this, &CoreService::onEventCaptured);
    connect(m_eventDriver, &EventDriver::errorOccurred,
            this, [this](const QString &error) {
                emit logMessage(error);
                emit userError(error);
            });
    connect(m_scriptManager, &ScriptManager::databaseError,
            this, [this](const QString &error) {
                emit logMessage(error);
                emit userError(error);
            });
    connect(m_scriptManager, &ScriptManager::databaseBackupCreated,
            this, [this](const QString &path) {
                const QString message =
                    QStringLiteral("数据库迁移前已备份: %1")
                        .arg(QFileInfo(path).fileName());
                emit logMessage(message);
                AuditLog::append(QStringLiteral("db.backup"),
                                 QFileInfo(path).fileName());
            });
    connect(m_playbackWorker, &PlaybackWorker::playbackFinished,
            this, &CoreService::onPlaybackFinished);
    connect(m_playbackWorker, &PlaybackWorker::playbackProgress,
            this, &CoreService::onPlaybackProgress);
    connect(m_playbackWorker, &PlaybackWorker::playbackError,
            this, &CoreService::onPlaybackError);
}

void CoreService::onEventCaptured(const EventData &event)
{
    if (m_isRecording) {
        EventData enriched = event;
        if (enriched.windowProcess.isEmpty()
            && enriched.windowHandle != 0) {
            enriched.windowProcess = WindowHelpers::processNameForWindow(
                enriched.windowHandle);
        }
        m_capturedEvents.append(enriched);
        if (enriched.type == EventType::MOUSE_MOVE) {
            ++m_capturedMoveCount;
        }
        if (InputFilters::shouldLogCapturedEvent(
                enriched.type, m_capturedEvents.size())) {
            emit logMessage(
                QString("捕获事件: %1").arg(enriched.description));
        }
    }
}

void CoreService::onPlaybackProgress(int current, int total)
{
    if (current <= 0 || m_currentPlaybackEvents.isEmpty()) {
        m_runStepTimer.restart();
        emit playbackProgressChanged(current, total);
        return;
    }

    const int eventIndex =
        (current - 1) % m_currentPlaybackEvents.size();
    const qint64 duration = m_runStepTimer.isValid()
        ? m_runStepTimer.restart()
        : 0;
    const QDateTime startedAt = QDateTime::currentDateTime()
                                    .addMSecs(-duration);
    QJsonObject step;
    step["index"] = current;
    step["loop"] = (current - 1) / m_currentPlaybackEvents.size() + 1;
    step["eventIndex"] = eventIndex + 1;
    step["type"] = eventTypeName(
        m_currentPlaybackEvents.at(eventIndex).type);
    step["startedAt"] = startedAt.toString(Qt::ISODate);
    step["durationMs"] = qMax<qint64>(0, duration);
    m_runSteps.append(step);
    emit playbackProgressChanged(current, total);
}

void CoreService::onPlaybackFinished(int generation)
{
    // A finish signal from a previous run must not stop the current playback.
    if (generation != m_playbackGeneration) return;
    if (m_playbackState == PlaybackState::Stopped) {
        return;
    }
    writeRunReport(QStringLiteral("ok"));
    m_playbackState = PlaybackState::Stopped;
    emit playbackStopped();
    emit logMessage("回放完成");
    AuditLog::append(QStringLiteral("playback.finish"));
}

void CoreService::onPlaybackError(int generation, const QString &error)
{
    if (generation != m_playbackGeneration) return;
    if (m_playbackState == PlaybackState::Stopped) return;
    writeRunReport(QStringLiteral("error"), error);
    m_playbackState = PlaybackState::Stopped;
    emit logMessage(error);
    emit userError(error);
    emit playbackStopped();
    AuditLog::append(QStringLiteral("playback.abort"), error);
}

void CoreService::writeRunReport(const QString &result,
                                 const QString &error)
{
    if (m_reportWritten) return;
    m_reportWritten = true;

    QJsonObject report;
    report["scriptId"] = m_currentPlaybackId;
    report["scriptName"] = m_currentPlaybackName;
    report["startedAt"] = m_runStartedAt.toString(Qt::ISODate);
    report["finishedAt"] = QDateTime::currentDateTime().toString(
        Qt::ISODate);
    report["result"] = result;
    if (!error.isEmpty()) report["error"] = error;
    report["steps"] = m_runSteps;

    QDir directory(DataPaths::reportsDirectory());
    if (!directory.exists() && !directory.mkpath(QStringLiteral("."))) {
        emit logMessage(QStringLiteral("无法创建运行报告目录"));
        return;
    }
    const QString fileName = QStringLiteral("%1-%2.json")
        .arg(QDateTime::currentDateTime().toString(
                 QStringLiteral("yyyyMMdd-HHmmss-zzz")))
        .arg(m_currentPlaybackId);
    const QString path = directory.filePath(fileName);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)
        || file.write(QJsonDocument(report).toJson(
               QJsonDocument::Compact)) < 0
        || !file.commit()) {
        emit logMessage(QStringLiteral("运行报告写入失败: %1").arg(path));
        return;
    }

    m_lastRunReportPath = path;
    emit logMessage(QStringLiteral("运行报告: %1").arg(path));
    emit runReportSaved(path);
    AuditLog::append(QStringLiteral("playback.report"), result);

    const QFileInfoList reports = directory.entryInfoList(
        {QStringLiteral("*.json")}, QDir::Files, QDir::Time);
    for (int index = 50; index < reports.size(); ++index) {
        QFile::remove(reports.at(index).absoluteFilePath());
    }
}

QString CoreService::lastRunReportPath() const
{
    return m_lastRunReportPath;
}

// PlaybackWorker实现
PlaybackWorker::PlaybackWorker(QObject *parent)
    : QObject(parent), m_playbackState(PlaybackState::Stopped), m_currentIndex(0),
      m_stepRequested(false)
{
}

void PlaybackWorker::beginPlayback(int generation)
{
    QMutexLocker locker(&m_mutex);
    m_generation = generation;
    m_playbackState = PlaybackState::Playing;
    m_stepRequested = false;
    m_condition.wakeAll();
}

void PlaybackWorker::setPlaybackState(PlaybackState state)
{
    QMutexLocker locker(&m_mutex);
    m_playbackState = state;
    m_condition.wakeAll(); // 唤醒等待的线程
}

void PlaybackWorker::setPlaybackOptions(const PlaybackOptions &options)
{
    QMutexLocker locker(&m_mutex);
    m_options = options;
}

void PlaybackWorker::stepForward()
{
    QMutexLocker locker(&m_mutex);
    m_stepRequested = true;
    m_condition.wakeAll();
}

void PlaybackWorker::playEvents(const QList<EventData> &events,
                                EventDriver *eventDriver)
{
    int generation = 0;
    {
        QMutexLocker locker(&m_mutex);
        generation = m_generation;
    }
    playEvents(events, eventDriver, generation, {}, false);
}

void PlaybackWorker::playEvents(const QList<EventData> &events,
                                EventDriver *eventDriver,
                                int generation)
{
    playEvents(events, eventDriver, generation, {}, false);
}

void PlaybackWorker::playEvents(const QList<EventData> &events,
                                EventDriver *eventDriver,
                                int generation,
                                const ScriptMetadata &metadata,
                                bool enforceStart)
{
    if (!eventDriver) {
        QMutexLocker locker(&m_mutex);
        if (m_generation == generation) {
            locker.unlock();
            emit playbackError(generation, QStringLiteral("事件驱动器无效"));
        }
        return;
    }

    PlaybackOptions options;
    {
        QMutexLocker locker(&m_mutex);
        // A newer playback generation has taken over; this queued run is stale.
        if (m_generation != generation) return;
        m_events = events;
        m_stepRequested = false;
        options = m_options;
    }

    if (enforceStart) {
        QString startError;
        if (!PlaybackSafety::verifyInjectionStartNow(
                metadata, &startError)) {
            emit playbackError(
                generation,
                QStringLiteral("回放前窗口校验失败: %1").arg(startError));
            return;
        }
    }

    const int loopCount = qBound(1, options.loopCount, 999);
    const quint64 total =
        static_cast<quint64>(events.size()) * loopCount;
    quint64 completed = 0;
    const auto currentTargetRect = [&metadata]() -> QRect {
        if (!metadata.windowScoped) return {};
        if (metadata.targetHandle != 0
            && WindowHelpers::isWindowValid(metadata.targetHandle)) {
            const QRect rect =
                WindowHelpers::windowRect(metadata.targetHandle);
            if (rect.isValid()) return rect;
        }
        return metadata.targetRect;
    };
    {
        QMutexLocker locker(&m_mutex);
        if (m_generation != generation) return;
        emit playbackProgress(0, static_cast<int>(qMin<quint64>(
            total, std::numeric_limits<int>::max())));
    }

    for (int loop = 0; loop < loopCount; ++loop) {
        m_currentIndex = 0;
        while (m_currentIndex < events.size()) {
            bool stepping = false;
            {
                QMutexLocker locker(&m_mutex);
                while (m_playbackState == PlaybackState::Paused
                       && !m_stepRequested) {
                    if (m_generation != generation) return;
                    m_condition.wait(&m_mutex);
                }
                if (m_generation != generation) return;
                if (m_playbackState == PlaybackState::Stopped) {
                    locker.unlock();
                    emit playbackFinished(generation);
                    return;
                }
                stepping =
                    m_playbackState == PlaybackState::Paused
                    && m_stepRequested;
                m_stepRequested = false;
            }

            const EventData &event = events.at(m_currentIndex);
            quint64 delay = 0;
            if (!stepping) {
                delay = playbackDelayMs(events, m_currentIndex, options);
                if (loop > 0 && m_currentIndex == 0) {
                    delay = static_cast<quint64>(
                        qBound(0, options.extraDelayMs, 5000));
                }
            }
            if (event.type == EventType::WAIT) {
                delay += static_cast<quint64>(
                    qBound(0, event.durationMs, 3600000));
            }
            if (!waitForPlaybackDelay(delay, stepping, generation)) {
                QMutexLocker locker(&m_mutex);
                if (m_generation != generation) return;
                if (m_playbackState == PlaybackState::Stopped) {
                    locker.unlock();
                    emit playbackFinished(generation);
                    return;
                }
                continue;
            }

            QString playError;
            EventData playbackEvent = event;
            if (playbackEvent.relativeToWindow) {
                playbackEvent.position = PlaybackSafety::resolveEventPosition(
                    event, currentTargetRect());
            }
            if (!eventDriver->playEvent(playbackEvent, &playError)) {
                QMutexLocker locker(&m_mutex);
                if (m_generation == generation) {
                    locker.unlock();
                    emit playbackError(
                        generation,
                        QStringLiteral("回放已停止（事件 %1）：%2")
                            .arg(m_currentIndex + 1)
                            .arg(playError));
                }
                return;
            }

            {
                QMutexLocker locker(&m_mutex);
                if (m_generation != generation) return;
                if (m_playbackState == PlaybackState::Stopped) {
                    locker.unlock();
                    emit playbackFinished(generation);
                    return;
                }
            }

            ++completed;
            emit playbackProgress(
                static_cast<int>(qMin<quint64>(
                    completed, std::numeric_limits<int>::max())),
                static_cast<int>(qMin<quint64>(
                    total, std::numeric_limits<int>::max())));
            ++m_currentIndex;
        }
        {
            QMutexLocker locker(&m_mutex);
            if (m_generation != generation) return;
            if (m_playbackState == PlaybackState::Stopped) {
                locker.unlock();
                emit playbackFinished(generation);
                return;
            }
        }
    }

    emit playbackFinished(generation);
}

PlaybackState PlaybackWorker::getPlaybackState() const
{
    QMutexLocker locker(&m_mutex);
    return m_playbackState;
}

bool PlaybackWorker::waitForPlaybackDelay(quint64 delayMs,
                                          bool allowPausedStep,
                                          int generation)
{
    if (delayMs == 0) {
        QMutexLocker locker(&m_mutex);
        return allowPausedStep
            || (m_playbackState == PlaybackState::Playing
                && m_generation == generation);
    }

    QElapsedTimer timer;
    timer.start();
    QMutexLocker locker(&m_mutex);
    while (m_generation == generation
           && (m_playbackState == PlaybackState::Playing
               || (allowPausedStep
                   && m_playbackState == PlaybackState::Paused))) {
        const qint64 remaining =
            static_cast<qint64>(delayMs) - timer.elapsed();
        if (remaining <= 0) {
            return true;
        }
        m_condition.wait(&m_mutex, static_cast<unsigned long>(remaining));
    }
    return false;
}
