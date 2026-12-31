#include "scriptmetadata.h"

#include <QJsonArray>
#include <QJsonValue>

namespace {

QJsonArray rectToJson(const QRect &rect)
{
    return QJsonArray{rect.x(), rect.y(), rect.width(), rect.height()};
}

QRect rectFromJson(const QJsonValue &value)
{
    const QJsonArray array = value.toArray();
    if (array.size() != 4) return {};
    return QRect(array.at(0).toInt(), array.at(1).toInt(),
                 array.at(2).toInt(), array.at(3).toInt());
}

}

bool ScriptMetadata::isValid() const
{
    return recordedAt.isValid()
        || windowScoped
        || !targetProcess.isEmpty();
}

QJsonObject scriptMetadataToJson(const ScriptMetadata &metadata)
{
    QJsonObject json;
    json["windowScoped"] = metadata.windowScoped;
    json["targetProcess"] = metadata.targetProcess;
    json["targetClass"] = metadata.targetClass;
    json["targetTitle"] = metadata.targetTitle;
    json["targetHandle"] = QString::number(metadata.targetHandle);
    json["targetRect"] = rectToJson(metadata.targetRect);
    json["virtualGeometry"] = rectToJson(metadata.virtualGeometry);
    json["screenSignature"] = metadata.screenSignature;
    json["recordedAt"] = metadata.recordedAt.toString(Qt::ISODate);
    json["durationMs"] = QString::number(metadata.durationMs);
    return json;
}

bool scriptMetadataFromJson(const QJsonObject &json,
                            ScriptMetadata *metadata,
                            QString *error)
{
    if (!metadata) return false;
    ScriptMetadata parsed;
    parsed.windowScoped = json["windowScoped"].toBool();
    parsed.targetProcess = json["targetProcess"].toString();
    parsed.targetClass = json["targetClass"].toString();
    parsed.targetTitle = json["targetTitle"].toString();
    parsed.targetHandle =
        json["targetHandle"].toString().toULongLong();
    parsed.targetRect = rectFromJson(json["targetRect"]);
    parsed.virtualGeometry = rectFromJson(json["virtualGeometry"]);
    parsed.screenSignature = json["screenSignature"].toString();
    parsed.recordedAt = QDateTime::fromString(
        json["recordedAt"].toString(), Qt::ISODate);
    parsed.durationMs =
        json["durationMs"].toString().toULongLong();

    if (json.contains("targetHandle")
        && !json["targetHandle"].isString()) {
        if (error) *error = QStringLiteral("元数据 targetHandle 格式无效");
        return false;
    }
    if (json.contains("recordedAt")
        && !parsed.recordedAt.isValid()
        && !json["recordedAt"].toString().isEmpty()) {
        if (error) *error = QStringLiteral("元数据 recordedAt 格式无效");
        return false;
    }
    *metadata = parsed;
    return true;
}
