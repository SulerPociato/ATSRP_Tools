#ifndef TESTPATHS_H
#define TESTPATHS_H

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>

#include <memory>

// Test-only helpers. Every writable location used by the suite lives under the
// build directory so a test run can never touch the real user profile or the
// shared %TEMP% directory.
namespace TestPaths {

inline QString root()
{
    return QDir(QCoreApplication::applicationDirPath())
        .filePath(QStringLiteral("test-workdir"));
}

inline QString dataDir()
{
    return QDir(root()).filePath(QStringLiteral("data"));
}

inline QString tempBase()
{
    return QDir(root()).filePath(QStringLiteral("tmp"));
}

inline void prepareEnvironment()
{
    QDir().mkpath(dataDir());
    QDir().mkpath(tempBase());
    qputenv("ATSRP_DATA_DIR", dataDir().toLocal8Bit());

    // QSettings does not honour QStandardPaths::setTestModeEnabled() on
    // Windows, so redirect it explicitly to avoid writing HKCU.
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dataDir());
}

inline void reset()
{
    QDir(root()).removeRecursively();
    prepareEnvironment();
}

inline void cleanDatabase()
{
    const QString database = QDir(dataDir()).filePath(
        QStringLiteral("scripts.db"));
    QFile::remove(database);
    QFile::remove(database + QStringLiteral("-journal"));
    QFile::remove(database + QStringLiteral("-wal"));
    QFile::remove(database + QStringLiteral("-shm"));
    QSettings().clear();
}

inline std::unique_ptr<QTemporaryDir> makeTempDir(
    const QString &prefix = QStringLiteral("case"))
{
    QDir().mkpath(tempBase());
    return std::make_unique<QTemporaryDir>(
        QDir(tempBase()).filePath(prefix + QStringLiteral("-XXXXXX")));
}

}

#endif // TESTPATHS_H
