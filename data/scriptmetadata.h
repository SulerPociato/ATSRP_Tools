#ifndef SCRIPTMETADATA_H
#define SCRIPTMETADATA_H

#include <QDateTime>
#include <QJsonObject>
#include <QRect>
#include <QString>

// Environment fingerprint recorded together with a script. It is deliberately
// not a security boundary on its own: window handles can be reused and page
// content is not captured. PlaybackSafety combines it with event-level anchors.
struct ScriptMetadata
{
    bool windowScoped = false;
    QString targetProcess;
    QString targetClass;
    QString targetTitle;
    quintptr targetHandle = 0;
    QRect targetRect;
    QRect virtualGeometry;
    QString screenSignature;
    QDateTime recordedAt;
    quint64 durationMs = 0;

    bool isValid() const;
};

QJsonObject scriptMetadataToJson(const ScriptMetadata &metadata);
bool scriptMetadataFromJson(const QJsonObject &json,
                            ScriptMetadata *metadata,
                            QString *error = nullptr);

#endif // SCRIPTMETADATA_H
