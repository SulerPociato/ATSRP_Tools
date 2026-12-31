#include "datapaths.h"

#include <QDir>
#include <QStandardPaths>

namespace DataPaths {

QString dataDirectory()
{
    const QByteArray overrideDirectory = qgetenv("ATSRP_DATA_DIR");
    const QString directory = overrideDirectory.isEmpty()
        ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        : QString::fromLocal8Bit(overrideDirectory);
    QDir().mkpath(directory);
    return directory;
}

QString databasePath()
{
    return dataDirectory() + QStringLiteral("/scripts.db");
}

QString auditLogPath()
{
    return dataDirectory() + QStringLiteral("/audit.log");
}

QString diagnosticsPath()
{
    return dataDirectory() + QStringLiteral("/diagnostics.txt");
}

QString reportsDirectory()
{
    return dataDirectory() + QStringLiteral("/reports");
}

}
