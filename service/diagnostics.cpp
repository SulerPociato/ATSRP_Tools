#include "diagnostics.h"
#include "auditlog.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QScreen>
#include <QSysInfo>

namespace {

QString sanitizePath(const QString &path)
{
    QString cleaned = path;
    const QString home = QDir::homePath();
    if (!home.isEmpty()) {
        cleaned.replace(home, QStringLiteral("%USERPROFILE%"),
                        Qt::CaseInsensitive);
    }
    return cleaned;
}

QString screenSummary()
{
    QStringList screens;
    for (QScreen *screen : QGuiApplication::screens()) {
        const QRect geometry = screen->geometry();
        screens.append(QStringLiteral("%1 %2x%3 @%4 dpr=%5")
                           .arg(screen->name())
                           .arg(geometry.width())
                           .arg(geometry.height())
                           .arg(geometry.x())
                           .arg(screen->devicePixelRatio(), 0, 'f', 2));
    }
    return screens.join(QStringLiteral("; "));
}

}

namespace Diagnostics {

QString buildReport(const DiagnosticsInput &input)
{
    QString report;
    report += QStringLiteral("ATSRP Tool diagnostics\n");
    report += QStringLiteral("generated=%1\n")
                  .arg(QDateTime::currentDateTime().toString(Qt::ISODate));
    report += QStringLiteral("version=%1\n").arg(input.appVersion);
    report += QStringLiteral("os=%1\n").arg(QSysInfo::prettyProductName());
    report += QStringLiteral("kernel=%1\n").arg(QSysInfo::kernelVersion());
    report += QStringLiteral("qt=%1\n").arg(QString::fromLatin1(qVersion()));
    report += QStringLiteral("dataDir=%1\n")
                  .arg(sanitizePath(input.dataDirectory));
    report += QStringLiteral("database=%1\n")
                  .arg(sanitizePath(input.databasePath));
    report += QStringLiteral("databaseReady=%1\n")
                  .arg(input.databaseReady ? QStringLiteral("yes")
                                           : QStringLiteral("no"));
    report += QStringLiteral("databaseReadOnly=%1\n")
                  .arg(input.readOnly ? QStringLiteral("yes")
                                      : QStringLiteral("no"));
    report += QStringLiteral("metadataColumn=%1\n")
                  .arg(input.metadataColumn ? QStringLiteral("yes")
                                            : QStringLiteral("no"));
    report += QStringLiteral("migrationState=%1\n")
                  .arg(input.migrationState);
    report += QStringLiteral("migrationBackup=%1\n")
                  .arg(input.backupPath.isEmpty()
                           ? QStringLiteral("none")
                           : sanitizePath(QFileInfo(input.backupPath)
                                              .fileName()));
    report += QStringLiteral("scripts=%1\n").arg(input.scriptCount);
    if (QFileInfo::exists(input.databasePath)) {
        report += QStringLiteral("databaseBytes=%1\n")
                      .arg(QFileInfo(input.databasePath).size());
    }
    report += QStringLiteral("screens=%1\n").arg(screenSummary());
    report += QStringLiteral("hotkeys=%1\n")
                  .arg(input.hotkeyStatus.isEmpty()
                           ? QStringLiteral("unknown")
                           : input.hotkeyStatus);

    report += QStringLiteral("\nrecent audit:\n");
    const QStringList lines = AuditLog::tail(50);
    if (lines.isEmpty()) {
        report += QStringLiteral("(none)\n");
    } else {
        for (const QString &line : lines) {
            report += line + QLatin1Char('\n');
        }
    }
    return report;
}

}
