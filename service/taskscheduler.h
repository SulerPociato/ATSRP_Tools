#ifndef TASKSCHEDULER_H
#define TASKSCHEDULER_H

#include <QString>
#include <QStringList>

namespace TaskScheduler {

QString taskName(int scriptId);
QStringList createDailyArguments(int scriptId,
                                 const QString &time,
                                 const QString &executable);
QStringList deleteArguments(int scriptId);

bool taskExists(int scriptId, QString *error = nullptr);
bool createDailyTask(int scriptId, const QString &time,
                     const QString &executable,
                     QString *error = nullptr);
bool removeTask(int scriptId, QString *error = nullptr);

} // namespace TaskScheduler

#endif // TASKSCHEDULER_H
