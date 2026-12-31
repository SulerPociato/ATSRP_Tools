#include "scriptmanager.h"
#include "scriptdocument.h"
#include "datapaths.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlError>
#include <QSqlQuery>
#include <QTime>
#include <QUuid>
#include <QVariantList>

namespace {

QString defaultDatabasePath()
{
    return DataPaths::databasePath();
}

QStringList normalizedTags(const QStringList &tags)
{
    QStringList result;
    for (const QString &tag : tags) {
        const QString value = tag.trimmed();
        if (!value.isEmpty() && !result.contains(value)) {
            result.append(value);
        }
    }
    return result;
}

QString tagsToStorage(const QStringList &tags)
{
    return QString::fromUtf8(
        QJsonDocument(QJsonArray::fromStringList(normalizedTags(tags)))
            .toJson(QJsonDocument::Compact));
}

QStringList tagsFromStorage(const QString &text)
{
    const QJsonDocument document = QJsonDocument::fromJson(text.toUtf8());
    if (document.isArray()) {
        QStringList result;
        for (const QJsonValue &value : document.array()) {
            const QString tag = value.toString().trimmed();
            if (!tag.isEmpty() && !result.contains(tag)) {
                result.append(tag);
            }
        }
        return result;
    }
    return normalizedTags(text.split(QLatin1Char(',')));
}

}

ScriptManager::ScriptManager(QObject *parent)
    : ScriptManager(defaultDatabasePath(), parent)
{
}

ScriptManager::ScriptManager(const QString &databasePath, QObject *parent)
    : QObject(parent)
    , m_databasePath(databasePath)
    , m_databaseConnectionName(
          QStringLiteral("scripts_%1").arg(
              QUuid::createUuid().toString(QUuid::WithoutBraces)))
    , m_databaseReady(false)
{
    m_databaseReady = initializeDatabase();
}

ScriptManager::~ScriptManager()
{
    closeDatabase();
}

bool ScriptManager::initializeDatabase()
{
    m_lastError.clear();
    m_databaseReady = false;
    m_readOnly = false;
    m_hasMetadata = false;
    m_hasTags = false;
    m_hasHotkey = false;
    m_hasSchedule = false;
    m_migrationState = MigrationState::NotStarted;
    if (!openDatabase()) {
        m_lastError = m_database.lastError().text();
        emit databaseError(m_lastError);
        return false;
    }

    QSqlQuery query(m_database);
    if (!query.exec(
            "CREATE TABLE IF NOT EXISTS scripts ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, "
            "name TEXT NOT NULL, "
            "events_json TEXT NOT NULL, "
            "metadata_json TEXT, "
            "tags TEXT NOT NULL DEFAULT '', "
            "hotkey TEXT NOT NULL DEFAULT '', "
            "scheduled INTEGER NOT NULL DEFAULT 0, "
            "schedule_time TEXT NOT NULL DEFAULT '', "
            "created_time DATETIME DEFAULT CURRENT_TIMESTAMP, "
            "updated_time DATETIME DEFAULT CURRENT_TIMESTAMP"
            ")")) {
        m_lastError = query.lastError().text();
        emit databaseError(m_lastError);
        return false;
    }

    if (!migrateSchema()) {
        return false;
    }

    m_databaseReady = true;
    return true;
}

bool ScriptManager::migrateSchema()
{
    const bool needMetadata = !hasColumn(QStringLiteral("metadata_json"));
    const bool needTags = !hasColumn(QStringLiteral("tags"));
    const bool needHotkey = !hasColumn(QStringLiteral("hotkey"));
    const bool needScheduled = !hasColumn(QStringLiteral("scheduled"));
    const bool needScheduleTime = !hasColumn(QStringLiteral("schedule_time"));

    m_hasMetadata = !needMetadata;
    m_hasTags = !needTags;
    m_hasHotkey = !needHotkey;
    m_hasSchedule = !needScheduled && !needScheduleTime;

    if (!needMetadata && !needTags && !needHotkey
        && !needScheduled && !needScheduleTime) {
        QSqlQuery version(m_database);
        version.exec(QStringLiteral("PRAGMA user_version=4"));
        m_migrationState = MigrationState::Ok;
        return true;
    }

    QSqlQuery integrity(m_database);
    if (integrity.exec(QStringLiteral("PRAGMA integrity_check"))
        && integrity.next()) {
        const QString result = integrity.value(0).toString().toLower();
        if (result != QStringLiteral("ok")) {
            m_readOnly = true;
            m_migrationState = MigrationState::ReadOnly;
            m_lastError = QStringLiteral("数据库完整性检查失败: %1").arg(result);
            emit databaseError(m_lastError);
            return true;
        }
    }

    QString backup;
    QString backupError;
    if (!backupDatabase(&backup, &backupError)) {
        m_migrationState = MigrationState::NoMetadata;
        m_lastError = backupError;
        emit databaseError(
            QStringLiteral("数据库迁移备份失败，将以无元数据/无标签模式运行: %1")
                .arg(backupError));
        return true;
    }
    m_backupPath = backup;

    if (!m_database.transaction()) {
        m_migrationState = MigrationState::NoMetadata;
        m_lastError = m_database.lastError().text();
        emit databaseError(
            QStringLiteral("数据库迁移事务失败，将以无元数据/无标签模式运行: %1")
                .arg(m_lastError));
        return true;
    }

    const auto rollbackMigration = [this](const QString &message) {
        m_database.rollback();
        m_migrationState = MigrationState::NoMetadata;
        m_lastError = message;
        emit databaseError(
            QStringLiteral("数据库迁移失败，将以无元数据/无标签模式运行: %1")
                .arg(message));
    };

    QSqlQuery alter(m_database);
    if (needMetadata
        && !alter.exec(QStringLiteral(
            "ALTER TABLE scripts ADD COLUMN metadata_json TEXT"))) {
        rollbackMigration(alter.lastError().text());
        return true;
    }
    if (needTags
        && !alter.exec(QStringLiteral(
            "ALTER TABLE scripts ADD COLUMN tags TEXT NOT NULL DEFAULT ''"))) {
        rollbackMigration(alter.lastError().text());
        return true;
    }
    if (needHotkey
        && !alter.exec(QStringLiteral(
            "ALTER TABLE scripts ADD COLUMN hotkey TEXT NOT NULL DEFAULT ''"))) {
        rollbackMigration(alter.lastError().text());
        return true;
    }
    if (needScheduled
        && !alter.exec(QStringLiteral(
            "ALTER TABLE scripts ADD COLUMN scheduled INTEGER NOT NULL DEFAULT 0"))) {
        rollbackMigration(alter.lastError().text());
        return true;
    }
    if (needScheduleTime
        && !alter.exec(QStringLiteral(
            "ALTER TABLE scripts ADD COLUMN schedule_time TEXT NOT NULL DEFAULT ''"))) {
        rollbackMigration(alter.lastError().text());
        return true;
    }

    QSqlQuery version(m_database);
    version.exec(QStringLiteral("PRAGMA user_version=4"));
    if (!m_database.commit()) {
        rollbackMigration(m_database.lastError().text());
        return true;
    }

    m_hasMetadata = true;
    m_hasTags = true;
    m_hasHotkey = true;
    m_hasSchedule = true;
    m_migrationState = MigrationState::Ok;
    emit databaseBackupCreated(backup);
    return true;
}

bool ScriptManager::backupDatabase(QString *path, QString *error)
{
    const QFileInfo databaseInfo(m_databasePath);
    const QString directory = databaseInfo.absolutePath();
    const QString backupPath = QDir(directory).filePath(
        QStringLiteral("%1.bak-%2-%3")
            .arg(databaseInfo.fileName())
            .arg(QDateTime::currentDateTime().toString(
                QStringLiteral("yyyyMMdd-HHmmss-zzz")))
            .arg(QUuid::createUuid().toString(QUuid::WithoutBraces).left(8)));
    QString escapedPath = backupPath;
    escapedPath.replace(QLatin1Char('\''), QStringLiteral("''"));

    QSqlQuery vacuum(m_database);
    if (!vacuum.exec(
            QStringLiteral("VACUUM INTO '%1'").arg(escapedPath))) {
        // VACUUM INTO requires SQLite 3.27+. The database was just opened and
        // has no writes yet, so a file copy is a safe fallback.
        if (!QFile::copy(m_databasePath, backupPath)) {
            if (error) {
                *error = QStringLiteral("无法创建备份文件 %1: %2")
                             .arg(backupPath, vacuum.lastError().text());
            }
            return false;
        }
    }

    if (!QFileInfo::exists(backupPath)
        || QFileInfo(backupPath).size() <= 0) {
        if (error) *error = QStringLiteral("备份文件为空: %1").arg(backupPath);
        return false;
    }
    if (path) *path = backupPath;
    return true;
}

bool ScriptManager::hasColumn(const QString &name)
{
    QSqlQuery query(m_database);
    if (!query.exec(QStringLiteral("PRAGMA table_info(scripts)"))) {
        return false;
    }
    while (query.next()) {
        if (query.value(1).toString().compare(
                name, Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
}

bool ScriptManager::isDatabaseReady() const
{
    return m_databaseReady;
}

bool ScriptManager::isReadOnly() const
{
    return m_readOnly;
}

bool ScriptManager::hasMetadataColumn() const
{
    return m_hasMetadata;
}

bool ScriptManager::hasTagsColumn() const
{
    return m_hasTags;
}

bool ScriptManager::hasHotkeyColumn() const
{
    return m_hasHotkey;
}

bool ScriptManager::hasScheduleColumns() const
{
    return m_hasSchedule;
}

bool ScriptManager::isSecureDeleteEnabled() const
{
    return m_secureDelete;
}

ScriptManager::MigrationState ScriptManager::migrationState() const
{
    return m_migrationState;
}

QString ScriptManager::backupPath() const
{
    return m_backupPath;
}

QString ScriptManager::databasePath() const
{
    return m_databasePath;
}

QString ScriptManager::lastError() const
{
    return m_lastError;
}

bool ScriptManager::createScript(const QString &name,
                                 const QList<EventData> &events,
                                 const ScriptMetadata &metadata,
                                 const QStringList &tags,
                                 const QString &hotkey)
{
    if (m_readOnly) {
        m_lastError = QStringLiteral("数据库处于只读模式，无法保存脚本");
        return false;
    }
    const QString normalizedName = name.trimmed();
    if (normalizedName.isEmpty()) {
        m_lastError = QStringLiteral("脚本名称不能为空");
        return false;
    }
    if (scriptNameExists(normalizedName)) {
        m_lastError = QStringLiteral("脚本名称已存在: %1").arg(normalizedName);
        return false;
    }

    const QString jsonString = QString::fromUtf8(
        QJsonDocument(eventsToJson(events)).toJson(QJsonDocument::Compact));

    QStringList columns{QStringLiteral("name"), QStringLiteral("events_json")};
    QVariantList values{normalizedName, jsonString};
    if (m_hasMetadata) {
        columns.append(QStringLiteral("metadata_json"));
        values.append(QString::fromUtf8(
            QJsonDocument(scriptMetadataToJson(metadata))
                .toJson(QJsonDocument::Compact)));
    }
    if (m_hasTags) {
        columns.append(QStringLiteral("tags"));
        values.append(tagsToStorage(tags));
    }
    if (m_hasHotkey) {
        columns.append(QStringLiteral("hotkey"));
        const QString normalizedHotkey = hotkey.trimmed();
        values.append(normalizedHotkey.isNull()
                          ? QStringLiteral("")
                          : normalizedHotkey);
    }

    QStringList placeholders;
    for (int i = 0; i < columns.size(); ++i) {
        placeholders.append(QStringLiteral("?"));
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("INSERT INTO scripts (%1) VALUES (%2)")
                      .arg(columns.join(QStringLiteral(", ")),
                           placeholders.join(QStringLiteral(", "))));
    for (const QVariant &value : values) {
        query.addBindValue(value);
    }

    if (query.exec()) {
        emit scriptCreated(query.lastInsertId().toInt(), normalizedName);
        return true;
    } else {
        m_lastError = query.lastError().text();
        emit databaseError(m_lastError);
        return false;
    }
}

bool ScriptManager::updateScript(int id, const QString &name,
                                 const QList<EventData> &events,
                                 const ScriptMetadata &metadata)
{
    if (m_readOnly) {
        m_lastError = QStringLiteral("数据库处于只读模式，无法更新脚本");
        return false;
    }
    const QString normalizedName = name.trimmed();
    if (normalizedName.isEmpty()) {
        m_lastError = QStringLiteral("脚本名称不能为空");
        return false;
    }
    if (scriptNameExists(normalizedName, id)) {
        m_lastError = QStringLiteral("脚本名称已存在: %1").arg(normalizedName);
        return false;
    }

    const QString jsonString = QString::fromUtf8(
        QJsonDocument(eventsToJson(events)).toJson(QJsonDocument::Compact));

    QSqlQuery query(m_database);
    if (m_hasMetadata) {
        const QString metadataString = QString::fromUtf8(
            QJsonDocument(scriptMetadataToJson(metadata))
                .toJson(QJsonDocument::Compact));
        query.prepare(
            "UPDATE scripts SET name = ?, events_json = ?, "
            "metadata_json = ?, updated_time = CURRENT_TIMESTAMP "
            "WHERE id = ?");
        query.addBindValue(normalizedName);
        query.addBindValue(jsonString);
        query.addBindValue(metadataString);
        query.addBindValue(id);
    } else {
        query.prepare(
            "UPDATE scripts SET name = ?, events_json = ?, "
            "updated_time = CURRENT_TIMESTAMP WHERE id = ?");
        query.addBindValue(normalizedName);
        query.addBindValue(jsonString);
        query.addBindValue(id);
    }

    if (query.exec()) {
        if (query.numRowsAffected() == 0) {
            m_lastError = QStringLiteral("脚本不存在: %1").arg(id);
            return false;
        }
        emit scriptUpdated(id);
        return true;
    } else {
        m_lastError = query.lastError().text();
        emit databaseError(m_lastError);
        return false;
    }
}

bool ScriptManager::scriptNameExists(const QString &name, int excludeId)
{
    QSqlQuery query(m_database);
    query.prepare(
        "SELECT 1 FROM scripts "
        "WHERE lower(trim(name)) = lower(trim(?)) AND id != ? LIMIT 1");
    query.addBindValue(name.trimmed());
    query.addBindValue(excludeId);
    return query.exec() && query.next();
}

bool ScriptManager::deleteScript(int id)
{
    if (m_readOnly) {
        m_lastError = QStringLiteral("数据库处于只读模式，无法删除脚本");
        return false;
    }
    QSqlQuery query(m_database);
    query.prepare("DELETE FROM scripts WHERE id = ?");
    query.addBindValue(id);

    if (query.exec()) {
        if (query.numRowsAffected() == 0) {
            m_lastError = QStringLiteral("脚本不存在: %1").arg(id);
            return false;
        }
        emit scriptDeleted(id);
        return true;
    } else {
        m_lastError = query.lastError().text();
        emit databaseError(m_lastError);
        return false;
    }
}

QList<QPair<int, QString>> ScriptManager::getAllScripts()
{
    QList<QPair<int, QString>> scripts;
    QSqlQuery query(
        "SELECT id, name FROM scripts "
        "ORDER BY created_time DESC, id DESC",
        m_database);
    if (query.lastError().isValid()) {
        m_lastError = query.lastError().text();
        return scripts;
    }
    while (query.next()) {
        scripts.append(qMakePair(
            query.value(0).toInt(), query.value(1).toString()));
    }
    return scripts;
}

QList<ScriptManager::ScriptRecord> ScriptManager::getScriptRecords()
{
    QList<ScriptRecord> records;
    QStringList columns{QStringLiteral("id"), QStringLiteral("name")};
    if (m_hasTags) columns.append(QStringLiteral("tags"));
    if (m_hasHotkey) columns.append(QStringLiteral("hotkey"));
    if (m_hasSchedule) {
        columns.append(QStringLiteral("scheduled"));
        columns.append(QStringLiteral("schedule_time"));
    }
    QSqlQuery query(
        QStringLiteral("SELECT %1 FROM scripts "
                       "ORDER BY created_time DESC, id DESC")
            .arg(columns.join(QStringLiteral(", "))),
        m_database);
    if (query.lastError().isValid()) {
        m_lastError = query.lastError().text();
        return records;
    }
    while (query.next()) {
        ScriptRecord record;
        record.id = query.value(0).toInt();
        record.name = query.value(1).toString();
        int column = 2;
        if (m_hasTags) {
            record.tags = tagsFromStorage(query.value(column++).toString());
        }
        if (m_hasHotkey) {
            record.hotkey = query.value(column).toString();
            ++column;
        }
        if (m_hasSchedule) {
            record.scheduled = query.value(column).toInt() != 0;
            record.scheduleTime = query.value(column + 1).toString();
        }
        records.append(record);
    }
    return records;
}

ScriptManager::ScriptRecord ScriptManager::getScriptRecord(int id)
{
    for (const ScriptRecord &record : getScriptRecords()) {
        if (record.id == id) return record;
    }
    return {};
}

bool ScriptManager::setScriptTags(int id, const QStringList &tags)
{
    if (m_readOnly) {
        m_lastError = QStringLiteral("数据库处于只读模式，无法修改标签");
        return false;
    }
    if (!m_hasTags) {
        m_lastError = QStringLiteral("当前数据库不支持标签");
        return false;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "UPDATE scripts SET tags = ?, updated_time = CURRENT_TIMESTAMP "
        "WHERE id = ?"));
    query.addBindValue(tagsToStorage(tags));
    query.addBindValue(id);
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        emit databaseError(m_lastError);
        return false;
    }
    if (query.numRowsAffected() == 0) {
        m_lastError = QStringLiteral("脚本不存在: %1").arg(id);
        return false;
    }
    emit scriptUpdated(id);
    return true;
}

bool ScriptManager::setScriptHotkey(int id, const QString &hotkey)
{
    if (m_readOnly) {
        m_lastError = QStringLiteral("数据库处于只读模式，无法修改快捷键");
        return false;
    }
    if (!m_hasHotkey) {
        m_lastError = QStringLiteral("当前数据库不支持快捷键");
        return false;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "UPDATE scripts SET hotkey = ?, updated_time = CURRENT_TIMESTAMP "
        "WHERE id = ?"));
    const QString normalizedHotkey = hotkey.trimmed();
    query.addBindValue(normalizedHotkey.isNull()
                           ? QStringLiteral("")
                           : normalizedHotkey);
    query.addBindValue(id);
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        emit databaseError(m_lastError);
        return false;
    }
    if (query.numRowsAffected() == 0) {
        m_lastError = QStringLiteral("脚本不存在: %1").arg(id);
        return false;
    }
    emit scriptUpdated(id);
    return true;
}

bool ScriptManager::setScriptSchedule(int id, bool scheduled,
                                      const QString &time)
{
    if (m_readOnly) {
        m_lastError = QStringLiteral("数据库处于只读模式，无法修改定时任务");
        return false;
    }
    if (!m_hasSchedule) {
        m_lastError = QStringLiteral("当前数据库不支持定时任务");
        return false;
    }
    if (scheduled && !QTime::fromString(time, QStringLiteral("HH:mm")).isValid()) {
        m_lastError = QStringLiteral("定时时间格式必须为 HH:mm");
        return false;
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "UPDATE scripts SET scheduled = ?, schedule_time = ?, "
        "updated_time = CURRENT_TIMESTAMP WHERE id = ?"));
    query.addBindValue(scheduled ? 1 : 0);
    query.addBindValue(scheduled ? time : QStringLiteral(""));
    query.addBindValue(id);
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        emit databaseError(m_lastError);
        return false;
    }
    if (query.numRowsAffected() == 0) {
        m_lastError = QStringLiteral("脚本不存在: %1").arg(id);
        return false;
    }
    emit scriptUpdated(id);
    return true;
}

QList<EventData> ScriptManager::getScriptEvents(int id)
{
    QSqlQuery query(m_database);
    query.prepare("SELECT events_json FROM scripts WHERE id = ?");
    query.addBindValue(id);

    if (query.exec() && query.next()) {
        const QJsonDocument doc =
            QJsonDocument::fromJson(query.value(0).toString().toUtf8());
        if (doc.isArray()) {
            const QList<EventData> events = jsonToEvents(doc.array());
            for (const EventData &event : events) {
                if (eventTypeName(event.type).isEmpty()) {
                    m_lastError = QStringLiteral("脚本包含未知事件类型");
                    emit databaseError(m_lastError);
                    return {};
                }
            }
            return events;
        }
    }
    return {};
}

ScriptMetadata ScriptManager::getScriptMetadata(int id)
{
    if (!m_hasMetadata) return {};
    QSqlQuery query(m_database);
    query.prepare("SELECT metadata_json FROM scripts WHERE id = ?");
    query.addBindValue(id);
    if (!query.exec() || !query.next()) return {};
    const QString jsonString = query.value(0).toString();
    if (jsonString.isEmpty()) return {};

    const QJsonDocument doc =
        QJsonDocument::fromJson(jsonString.toUtf8());
    if (!doc.isObject()) return {};
    ScriptMetadata metadata;
    QString error;
    if (!scriptMetadataFromJson(doc.object(), &metadata, &error)) {
        m_lastError = error;
        return {};
    }
    return metadata;
}

QJsonArray ScriptManager::eventsToJson(const QList<EventData> &events)
{
    QJsonArray jsonArray;
    for (const EventData &event : events) {
        jsonArray.append(eventToJson(event));
    }
    return jsonArray;
}

QList<EventData> ScriptManager::jsonToEvents(const QJsonArray &jsonArray)
{
    QList<EventData> events;
    for (const QJsonValue &jsonValue : jsonArray) {
        if (!jsonValue.isObject()) continue;
        const QJsonObject object = jsonValue.toObject();
        const QJsonValue typeValue = object["type"];
        if (typeValue.isString()) {
            EventData event;
            QString error;
            if (eventFromJson(object, &event, &error)) {
                events.append(event);
            }
            continue;
        }
        EventData event;
        const int rawType = typeValue.toInt();
        if (rawType < 0
            || rawType > static_cast<int>(EventType::COMMENT)) {
            continue;
        }
        event.type = static_cast<EventType>(rawType);
        event.position =
            QPoint(object["x"].toInt(), object["y"].toInt());
        event.keyCode = object["keyCode"].toInt();
        event.wheelDelta = object["wheelDelta"].toInt();
        event.durationMs = object["durationMs"].toInt();
        event.timestamp = object["timestamp"].toString().toULongLong();
        event.description = object["description"].toString();
        event.text = object["text"].toString();
        event.windowProcess = object["windowProcess"].toString();
        event.windowClass = object["windowClass"].toString();
        event.windowHandle =
            object["windowHandle"].toString().toULongLong();
        event.relativeToWindow =
            object["relativeToWindow"].toBool();
        if (event.relativeToWindow) {
            event.windowOffset = QPoint(
                object["windowOffsetX"].toInt(),
                object["windowOffsetY"].toInt());
        }
        events.append(event);
    }
    return events;
}

bool ScriptManager::openDatabase()
{
    if (m_database.isOpen()) {
        return true;
    }

    m_database =
        QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                  m_databaseConnectionName);
    m_database.setDatabaseName(m_databasePath);

    if (!m_database.open()) {
        return false;
    }

    QSqlQuery pragma(m_database);
    pragma.exec(QStringLiteral("PRAGMA busy_timeout=3000"));
    pragma.exec(QStringLiteral("PRAGMA secure_delete=ON"));
    if (pragma.exec(QStringLiteral("PRAGMA secure_delete"))
        && pragma.next()) {
        m_secureDelete = pragma.value(0).toInt() != 0;
    }
    return true;
}

void ScriptManager::closeDatabase()
{
    if (m_database.isOpen()) {
        m_database.close();
    }
    m_database = QSqlDatabase();
    if (!m_databaseConnectionName.isEmpty()
        && QSqlDatabase::contains(m_databaseConnectionName)) {
        QSqlDatabase::removeDatabase(m_databaseConnectionName);
    }
}
