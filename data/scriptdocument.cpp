#include "scriptdocument.h"

#include <QJsonArray>
#include <QJsonValue>

bool ScriptDocument::isValid(QString *error) const
{
    const QString trimmedName = name.trimmed();
    if (trimmedName.isEmpty()) {
        if (error) *error = QStringLiteral("脚本名称不能为空");
        return false;
    }
    if (events.isEmpty()) {
        if (error) *error = QStringLiteral("脚本至少需要一个事件");
        return false;
    }
    for (const EventData &event : events) {
        if (eventTypeName(event.type).isEmpty()) {
            if (error) *error = QStringLiteral("脚本包含未知事件类型");
            return false;
        }
        if (event.type == EventType::TEXT
            && event.text.trimmed().isEmpty()) {
            if (error) *error = QStringLiteral("文本步骤不能为空");
            return false;
        }
        if (event.type == EventType::TEXT && event.text.size() > 10000) {
            if (error) *error = QStringLiteral("单个文本步骤不能超过 10000 字符");
            return false;
        }
        if (event.type == EventType::COMMENT
            && event.text.trimmed().isEmpty()) {
            if (error) *error = QStringLiteral("注释步骤不能为空");
            return false;
        }
        if (event.type == EventType::KEY_TAP
            && (event.keyCode <= 0 || event.keyCode > 255)) {
            if (error) *error = QStringLiteral("按键步骤的 VK 必须在 1-255 之间");
            return false;
        }
        if (event.type == EventType::WAIT
            && (event.durationMs <= 0 || event.durationMs > 3600000)) {
            if (error) *error = QStringLiteral("等待步骤必须在 1-3600000 毫秒之间");
            return false;
        }
    }
    return true;
}

QString eventTypeName(EventType type)
{
    switch (type) {
    case EventType::MOUSE_MOVE: return QStringLiteral("MOUSE_MOVE");
    case EventType::MOUSE_LEFT_PRESS: return QStringLiteral("MOUSE_LEFT_PRESS");
    case EventType::MOUSE_LEFT_RELEASE: return QStringLiteral("MOUSE_LEFT_RELEASE");
    case EventType::MOUSE_RIGHT_PRESS: return QStringLiteral("MOUSE_RIGHT_PRESS");
    case EventType::MOUSE_RIGHT_RELEASE: return QStringLiteral("MOUSE_RIGHT_RELEASE");
    case EventType::MOUSE_MIDDLE_PRESS: return QStringLiteral("MOUSE_MIDDLE_PRESS");
    case EventType::MOUSE_MIDDLE_RELEASE: return QStringLiteral("MOUSE_MIDDLE_RELEASE");
    case EventType::MOUSE_WHEEL: return QStringLiteral("MOUSE_WHEEL");
    case EventType::KEY_PRESS: return QStringLiteral("KEY_PRESS");
    case EventType::KEY_RELEASE: return QStringLiteral("KEY_RELEASE");
    case EventType::KEY_TAP: return QStringLiteral("KEY_TAP");
    case EventType::TEXT: return QStringLiteral("TEXT");
    case EventType::COMMENT: return QStringLiteral("COMMENT");
    case EventType::WAIT: return QStringLiteral("WAIT");
    }
    return {};
}

bool eventTypeFromName(const QString &name, EventType *type)
{
    const struct {
        const char *name;
        EventType type;
    } mappings[] = {
        {"MOUSE_MOVE", EventType::MOUSE_MOVE},
        {"MOUSE_LEFT_PRESS", EventType::MOUSE_LEFT_PRESS},
        {"MOUSE_LEFT_RELEASE", EventType::MOUSE_LEFT_RELEASE},
        {"MOUSE_RIGHT_PRESS", EventType::MOUSE_RIGHT_PRESS},
        {"MOUSE_RIGHT_RELEASE", EventType::MOUSE_RIGHT_RELEASE},
        {"MOUSE_MIDDLE_PRESS", EventType::MOUSE_MIDDLE_PRESS},
        {"MOUSE_MIDDLE_RELEASE", EventType::MOUSE_MIDDLE_RELEASE},
        {"MOUSE_WHEEL", EventType::MOUSE_WHEEL},
        {"KEY_PRESS", EventType::KEY_PRESS},
        {"KEY_RELEASE", EventType::KEY_RELEASE},
        {"KEY_TAP", EventType::KEY_TAP},
        {"TEXT", EventType::TEXT},
        {"COMMENT", EventType::COMMENT},
        {"WAIT", EventType::WAIT},
    };
    for (const auto &mapping : mappings) {
        if (name == QLatin1String(mapping.name)) {
            if (type) *type = mapping.type;
            return true;
        }
    }
    return false;
}

QJsonObject eventToJson(const EventData &event)
{
    QJsonObject json;
    json["type"] = eventTypeName(event.type);
    json["x"] = event.position.x();
    json["y"] = event.position.y();
    json["keyCode"] = event.keyCode;
    json["wheelDelta"] = event.wheelDelta;
    json["durationMs"] = event.durationMs;
    json["timestamp"] = QString::number(event.timestamp);
    json["description"] = event.description;
    if (!event.text.isEmpty()) {
        json["text"] = event.text;
    }
    json["windowProcess"] = event.windowProcess;
    json["windowClass"] = event.windowClass;
    json["windowHandle"] = QString::number(event.windowHandle);
    json["relativeToWindow"] = event.relativeToWindow;
    if (event.relativeToWindow) {
        json["windowOffsetX"] = event.windowOffset.x();
        json["windowOffsetY"] = event.windowOffset.y();
    }
    return json;
}

bool eventFromJson(const QJsonObject &json, EventData *event, QString *error)
{
    if (!event) return false;
    EventType type;
    if (!eventTypeFromName(json["type"].toString(), &type)) {
        if (error) *error = QStringLiteral("未知事件类型: %1")
                                .arg(json["type"].toString());
        return false;
    }

    EventData parsed;
    parsed.type = type;
    parsed.position = QPoint(json["x"].toInt(), json["y"].toInt());
    parsed.keyCode = json["keyCode"].toInt();
    parsed.wheelDelta = json["wheelDelta"].toInt();
    parsed.durationMs = json["durationMs"].toInt();
    parsed.timestamp =
        json["timestamp"].toString().toULongLong();
    parsed.description = json["description"].toString();
    parsed.text = json["text"].toString();
    parsed.windowProcess = json["windowProcess"].toString();
    parsed.windowClass = json["windowClass"].toString();
    parsed.windowHandle = json["windowHandle"].toString().toULongLong();
    parsed.relativeToWindow = json["relativeToWindow"].toBool();
    if (parsed.relativeToWindow) {
        parsed.windowOffset = QPoint(
            json["windowOffsetX"].toInt(),
            json["windowOffsetY"].toInt());
    }
    *event = parsed;
    return true;
}

QJsonObject scriptDocumentToJson(const ScriptDocument &document)
{
    QJsonObject json;
    json["format"] = QStringLiteral("atsrp-script");
    json["version"] = 1;
    json["name"] = document.name.trimmed();

    QJsonArray events;
    for (const EventData &event : document.events) {
        events.append(eventToJson(event));
    }
    json["events"] = events;
    if (!document.tags.isEmpty()) {
        json["tags"] = QJsonArray::fromStringList(document.tags);
    }
    if (!document.hotkey.isEmpty()) {
        json["hotkey"] = document.hotkey;
    }
    if (document.metadata.isValid()) {
        json["metadata"] = scriptMetadataToJson(document.metadata);
    }
    return json;
}

bool scriptDocumentFromJson(const QJsonObject &json,
                            ScriptDocument *document,
                            QString *error)
{
    if (!document) return false;
    if (json["format"].toString() != QStringLiteral("atsrp-script")) {
        if (error) *error = QStringLiteral("不是 ATSRP 脚本文件");
        return false;
    }
    if (json["version"].toInt() != 1) {
        if (error) *error = QStringLiteral("不支持的脚本版本");
        return false;
    }
    if (!json["events"].isArray()) {
        if (error) *error = QStringLiteral("脚本缺少事件数组");
        return false;
    }

    ScriptDocument parsed;
    parsed.id = -1;
    parsed.name = json["name"].toString().trimmed();
    for (const QJsonValue &value : json["events"].toArray()) {
        if (!value.isObject()) {
            if (error) *error = QStringLiteral("事件格式无效");
            return false;
        }
        EventData event;
        if (!eventFromJson(value.toObject(), &event, error)) {
            return false;
        }
        parsed.events.append(event);
    }
    if (!parsed.isValid(error)) {
        return false;
    }
    if (json.contains("metadata")) {
        if (!json["metadata"].isObject()) {
            if (error) *error = QStringLiteral("元数据格式无效");
            return false;
        }
        if (!scriptMetadataFromJson(
                json["metadata"].toObject(), &parsed.metadata, error)) {
            return false;
        }
    }
    if (json.contains("tags")) {
        if (!json["tags"].isArray()) {
            if (error) *error = QStringLiteral("标签格式无效");
            return false;
        }
        for (const QJsonValue &value : json["tags"].toArray()) {
            const QString tag = value.toString().trimmed();
            if (!tag.isEmpty() && !parsed.tags.contains(tag)) {
                parsed.tags.append(tag);
            }
        }
    }
    parsed.hotkey = json["hotkey"].toString().trimmed();
    *document = parsed;
    return true;
}
