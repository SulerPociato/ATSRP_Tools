#include "auditlog.h"
#include "data/datapaths.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QTextStream>

namespace {

constexpr qint64 MaxAuditBytes = 1024 * 1024;
QMutex auditMutex;

QString sanitize(const QString &value)
{
    QString cleaned = value;
    cleaned.replace(QLatin1Char('\r'), QLatin1Char(' '));
    cleaned.replace(QLatin1Char('\n'), QLatin1Char(' '));
    cleaned.replace(QLatin1Char('\t'), QLatin1Char(' '));
    if (cleaned.size() > 300) cleaned = cleaned.left(300);
    return cleaned;
}

void rotateIfNeeded(const QString &path)
{
    const QFileInfo info(path);
    if (!info.exists() || info.size() < MaxAuditBytes) return;
    const QString previous = path + QStringLiteral(".1");
    QFile::remove(previous);
    QFile::rename(path, previous);
}

}

namespace AuditLog {

QString filePath()
{
    return DataPaths::auditLogPath();
}

bool append(const QString &action, const QString &detail)
{
    QMutexLocker locker(&auditMutex);
    const QString path = filePath();
    rotateIfNeeded(path);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append
                   | QIODevice::Text)) {
        return false;
    }
    const QString line = QStringLiteral("%1  %2  %3\n")
                             .arg(QDateTime::currentDateTime().toString(
                                      Qt::ISODate),
                                  sanitize(action),
                                  sanitize(detail));
    file.write(line.toUtf8());
    file.close();
    return true;
}

QStringList tail(int maxLines)
{
    QMutexLocker locker(&auditMutex);
    QFile file(filePath());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }
    const QStringList lines = QString::fromUtf8(file.readAll())
                                  .split(QLatin1Char('\n'),
                                         Qt::SkipEmptyParts);
    if (lines.size() <= maxLines) return lines;
    return lines.mid(lines.size() - maxLines);
}

}
