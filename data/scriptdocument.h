#ifndef SCRIPTDOCUMENT_H
#define SCRIPTDOCUMENT_H

#include "driver/eventdriver.h"
#include "data/scriptmetadata.h"

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

struct ScriptDocument
{
    int id = -1;
    QString name;
    QList<EventData> events;
    ScriptMetadata metadata;
    QStringList tags;
    QString hotkey;
    bool scheduled = false;
    QString scheduleTime;

    bool isValid(QString *error = nullptr) const;
};

QString eventTypeName(EventType type);
bool eventTypeFromName(const QString &name, EventType *type);
QJsonObject eventToJson(const EventData &event);
bool eventFromJson(const QJsonObject &json, EventData *event, QString *error);

QJsonObject scriptDocumentToJson(const ScriptDocument &document);
bool scriptDocumentFromJson(const QJsonObject &json,
                            ScriptDocument *document,
                            QString *error);

#endif // SCRIPTDOCUMENT_H
