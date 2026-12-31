#ifndef PLAYBACKSAFETY_H
#define PLAYBACKSAFETY_H

#include "data/scriptdocument.h"
#include "data/scriptmetadata.h"
#include "driver/windowhelpers.h"

#include <QList>
#include <QString>

enum class PlaybackCheckLevel {
    Pass,
    Info,
    Warn,
    Confirm,
    Block
};

struct PlaybackCheck
{
    QString id;
    PlaybackCheckLevel level = PlaybackCheckLevel::Info;
    QString title;
    QString detail;
    bool allowTypedOverride = false;
};

struct PlaybackAssessment
{
    QList<PlaybackCheck> checks;

    bool hasBlocking() const;
    bool needsConfirmation() const;
    bool needsTypedOverride() const;
    bool hasNonOverridableBlock() const;
    QString summary() const;
};

struct PlaybackEnvironment
{
    quintptr foregroundHandle = 0;
    QString foregroundProcess;
    QString foregroundClass;
    QString foregroundTitle;
    QRect foregroundRect;
    QRect virtualGeometry;
    QString screenSignature;
    bool atsrpForeground = false;
    QList<WindowInfo> windows;
};

struct TargetResolution
{
    quintptr handle = 0;
    int matches = 0;
    int sameProcessWindows = 0;
    bool recordedHandleValid = false;
};

namespace PlaybackSafety {

PlaybackEnvironment captureEnvironment();

TargetResolution resolveTarget(const ScriptMetadata &metadata,
                               const PlaybackEnvironment &environment);
PlaybackAssessment evaluate(const ScriptDocument &document,
                            const PlaybackEnvironment &environment);
bool verifyInjectionStart(const ScriptMetadata &metadata,
                          const PlaybackEnvironment &environment,
                          QString *error = nullptr);
bool verifyInjectionStartNow(const ScriptMetadata &metadata,
                             QString *error = nullptr);
bool activateTarget(quintptr handle);
ScriptMetadata captureRecordingMetadata(quintptr targetHandle,
                                        const QString &targetTitle,
                                        const QDateTime &startedAt,
                                        quint64 durationMs);
bool isShellClass(const QString &windowClass);
int anchorCount(const QList<EventData> &events);
QPoint resolveEventPosition(const EventData &event,
                            const QRect &targetRect);
bool usesRelativeCoordinates(const QList<EventData> &events);

}

#endif // PLAYBACKSAFETY_H
