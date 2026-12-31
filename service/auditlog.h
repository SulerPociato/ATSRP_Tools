#ifndef AUDITLOG_H
#define AUDITLOG_H

#include <QString>
#include <QStringList>

namespace AuditLog {

bool append(const QString &action, const QString &detail = {});
QStringList tail(int maxLines = 50);
QString filePath();

}

#endif // AUDITLOG_H
