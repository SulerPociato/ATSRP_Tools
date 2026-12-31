#ifndef SCRIPTMANAGER_H
#define SCRIPTMANAGER_H

#include <QObject>
#include <QList>
#include <QJsonObject>
#include <QJsonArray>
#include <QSqlDatabase>
#include "driver/eventdriver.h"
#include "data/scriptdocument.h"

class ScriptManager : public QObject
{
    Q_OBJECT

public:
    struct ScriptRecord {
        int id = -1;
        QString name;
        QStringList tags;
        QString hotkey;
        bool scheduled = false;
        QString scheduleTime;
    };

    enum class MigrationState {
        NotStarted,
        Ok,
        NoMetadata,
        ReadOnly,
        Failed
    };

    explicit ScriptManager(QObject *parent = nullptr);
    explicit ScriptManager(const QString &databasePath,
                           QObject *parent = nullptr);
    ~ScriptManager();

    // 脚本CRUD操作
    bool createScript(const QString &name, const QList<EventData> &events,
                      const ScriptMetadata &metadata = {},
                      const QStringList &tags = {},
                      const QString &hotkey = {});
    bool updateScript(int id, const QString &name,
                      const QList<EventData> &events,
                      const ScriptMetadata &metadata = {});
    bool deleteScript(int id);
    bool scriptNameExists(const QString &name, int excludeId = -1);
    QList<QPair<int, QString>> getAllScripts();
    QList<ScriptRecord> getScriptRecords();
    ScriptRecord getScriptRecord(int id);
    QList<EventData> getScriptEvents(int id);
    ScriptMetadata getScriptMetadata(int id);
    bool setScriptTags(int id, const QStringList &tags);
    bool setScriptHotkey(int id, const QString &hotkey);
    bool setScriptSchedule(int id, bool scheduled,
                           const QString &time);

    // JSON序列化/反序列化
    QJsonArray eventsToJson(const QList<EventData> &events);
    QList<EventData> jsonToEvents(const QJsonArray &jsonArray);

    // 数据库管理
    bool initializeDatabase();
    bool isDatabaseReady() const;
    bool isReadOnly() const;
    bool hasMetadataColumn() const;
    bool hasTagsColumn() const;
    bool hasHotkeyColumn() const;
    bool hasScheduleColumns() const;
    bool isSecureDeleteEnabled() const;
    MigrationState migrationState() const;
    QString backupPath() const;
    QString databasePath() const;
    QString lastError() const;

signals:
    void scriptCreated(int id, const QString &name);
    void scriptUpdated(int id);
    void scriptDeleted(int id);
    void databaseError(const QString &error);
    void databaseBackupCreated(const QString &path);

private:
    QSqlDatabase m_database;
    QString m_databasePath;
    QString m_databaseConnectionName;
    QString m_lastError;
    QString m_backupPath;
    bool m_databaseReady;
    bool m_readOnly = false;
    bool m_hasMetadata = false;
    bool m_hasTags = false;
    bool m_hasHotkey = false;
    bool m_hasSchedule = false;
    bool m_secureDelete = false;
    MigrationState m_migrationState = MigrationState::NotStarted;

    bool openDatabase();
    void closeDatabase();
    bool migrateSchema();
    bool backupDatabase(QString *path, QString *error);
    bool hasColumn(const QString &name);
};

#endif // SCRIPTMANAGER_H
