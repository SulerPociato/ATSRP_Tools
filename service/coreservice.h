#ifndef CORESERVICE_H
#define CORESERVICE_H

#include <QObject>
#include <QThread>
#include <QMutex>
#include <QWaitCondition>
#include <QDateTime>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonObject>
#include "driver/eventdriver.h"
#include "data/playbackoptions.h"
#include "data/scriptdocument.h"
#include "data/scriptmanager.h"
#include "data/scriptmetadata.h"

// 回放状态枚举
enum class PlaybackState {
    Stopped,
    Playing,
    Paused
};

class PlaybackWorker : public QObject
{
    Q_OBJECT

public:
    explicit PlaybackWorker(QObject *parent = nullptr);
    
public slots:
    void playEvents(const QList<EventData> &events, EventDriver *eventDriver);
    void playEvents(const QList<EventData> &events, EventDriver *eventDriver,
                    int generation);
    void playEvents(const QList<EventData> &events, EventDriver *eventDriver,
                    int generation, const ScriptMetadata &metadata,
                    bool enforceStart);
    void beginPlayback(int generation);
    void setPlaybackState(PlaybackState state);
    void setPlaybackOptions(const PlaybackOptions &options);
    void stepForward();

signals:
    void playbackProgress(int current, int total);
    void playbackFinished(int generation);
    void playbackError(int generation, const QString &error);

private:
    QList<EventData> m_events;
    PlaybackState m_playbackState;
    PlaybackOptions m_options;
    int m_currentIndex;
    int m_generation = 0;
    bool m_stepRequested;
    mutable QMutex m_mutex;
    QWaitCondition m_condition;
    
    PlaybackState getPlaybackState() const;
    bool waitForPlaybackDelay(quint64 delayMs, bool allowPausedStep,
                              int generation);
};

class CoreService : public QObject
{
    Q_OBJECT

public:
    explicit CoreService(QObject *parent = nullptr);
    ~CoreService();

    // 录制控制
    void startRecording();
    void stopRecording();
    void saveRecording(const QString &scriptName);

    // 回放控制
    void startPlayback(int scriptId);
    void startPlayback(const ScriptDocument &document,
                       bool enforceStart = false);
    void pausePlayback();
    void resumePlayback();
    void stopPlayback();
    void stepPlayback();
    void setPlaybackOptions(const PlaybackOptions &options);
    PlaybackOptions playbackOptions() const;
    void setAutoSaveEnabled(bool enabled);
    void setCaptureWindow(quintptr handle, const QString &title = {});
    // Removes a trailing Ctrl+Alt+F9/F10 chord from the pending recording so a
    // replayed script cannot trigger the application hotkey again.
    void dropTrailingHotkeyEvents();

    // 脚本管理
    QList<QPair<int, QString>> getScriptList();
    bool deleteScript(int scriptId);
    QList<ScriptManager::ScriptRecord> getScriptRecords() const;
    ScriptDocument getScriptDocument(int scriptId);
    int duplicateScript(int scriptId, QString *newName = nullptr);
    bool setScriptTags(int scriptId, const QStringList &tags);
    bool setScriptHotkey(int scriptId, const QString &hotkey);
    bool setScriptSchedule(int scriptId, bool scheduled,
                           const QString &time);
    bool renameScript(int scriptId, const QString &name);
    bool overwriteScript(int scriptId, const QString &name,
                         const QList<EventData> &events);
    bool importScriptFile(const QString &path, QString *error = nullptr);
    bool exportScriptFile(int scriptId, const QString &path,
                          QString *error = nullptr);

    // 状态查询
    bool isRecording() const;
    bool isPlaying() const;
    bool hasRecordingData() const;
    PlaybackState getPlaybackState() const;
    QString diagnosticsReport(const QString &hotkeyStatus = {}) const;
    QString databasePath() const;
    QString lastRunReportPath() const;

signals:
    void recordingStarted();
    void recordingStopped();
    void recordingSaved();
    void playbackStarted();
    void playbackPaused();
    void playbackResumed();
    void playbackStopped();
    void playbackProgressChanged(int current, int total);
    void runReportSaved(const QString &path);
    void scriptListUpdated();
    void logMessage(const QString &message);
    void userError(const QString &message);

private slots:
    void onEventCaptured(const EventData &event);
    void onPlaybackProgress(int current, int total);
    void onPlaybackFinished(int generation);
    void onPlaybackError(int generation, const QString &error);

private:
    EventDriver *m_eventDriver;
    ScriptManager *m_scriptManager;
    QThread *m_playbackThread;
    PlaybackWorker *m_playbackWorker;
    QList<EventData> m_capturedEvents;
    bool m_isRecording;
    PlaybackState m_playbackState;
    PlaybackOptions m_playbackOptions;
    bool m_autoSaveEnabled = true;
    int m_playbackGeneration = 0;
    int m_capturedMoveCount = 0;
    quint64 m_recordingStartMs = 0;
    quintptr m_captureHandle = 0;
    QString m_captureTitle;
    ScriptMetadata m_pendingMetadata;
    QList<EventData> m_currentPlaybackEvents;
    QString m_currentPlaybackName;
    int m_currentPlaybackId = -1;
    QDateTime m_runStartedAt;
    QElapsedTimer m_runStepTimer;
    QJsonArray m_runSteps;
    QString m_lastRunReportPath;
    bool m_reportWritten = false;

    void writeRunReport(const QString &result,
                        const QString &error = {});

    void setupConnections();
};

#endif // CORESERVICE_H
