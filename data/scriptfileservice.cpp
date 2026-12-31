#include "scriptfileservice.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSaveFile>
#include <QSet>

bool ScriptFileService::save(const ScriptDocument &document,
                             const QString &path,
                             QString *error)
{
    QString validationError;
    if (!document.isValid(&validationError)) {
        if (error) *error = validationError;
        return false;
    }

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error) *error = file.errorString();
        return false;
    }
    const QByteArray data =
        QJsonDocument(scriptDocumentToJson(document)).toJson(QJsonDocument::Indented);
    if (file.write(data) != data.size() || !file.commit()) {
        if (error) *error = file.errorString();
        return false;
    }
    return true;
}

bool ScriptFileService::load(const QString &path,
                             ScriptDocument *document,
                             QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = file.errorString();
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument json =
        QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !json.isObject()) {
        if (error) *error = QStringLiteral("JSON 解析失败: %1")
                                .arg(parseError.errorString());
        return false;
    }
    return scriptDocumentFromJson(json.object(), document, error);
}

QString ScriptFileService::uniqueName(const QString &requested,
                                      const QStringList &existingNames)
{
    QSet<QString> used;
    for (const QString &name : existingNames) {
        used.insert(name.trimmed().toCaseFolded());
    }

    const QString base = requested.trimmed().isEmpty()
        ? QStringLiteral("导入脚本")
        : requested.trimmed();
    if (!used.contains(base.toCaseFolded())) {
        return base;
    }
    for (int suffix = 2; ; ++suffix) {
        const QString candidate =
            QStringLiteral("%1 (%2)").arg(base).arg(suffix);
        if (!used.contains(candidate.toCaseFolded())) {
            return candidate;
        }
    }
}
