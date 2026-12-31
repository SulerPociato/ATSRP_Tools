#ifndef SCRIPTFILESERVICE_H
#define SCRIPTFILESERVICE_H

#include "scriptdocument.h"

class ScriptFileService
{
public:
    static bool save(const ScriptDocument &document,
                     const QString &path,
                     QString *error = nullptr);
    static bool load(const QString &path,
                     ScriptDocument *document,
                     QString *error = nullptr);
    static QString uniqueName(const QString &requested,
                              const QStringList &existingNames);
};

#endif // SCRIPTFILESERVICE_H
