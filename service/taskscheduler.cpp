#include "taskscheduler.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QTime>

namespace {

bool runSchtasks(const QStringList &arguments, QString *error)
{
    QString executable = QStandardPaths::findExecutable(
        QStringLiteral("schtasks.exe"));
    if (executable.isEmpty()) {
        executable = QStringLiteral("schtasks.exe");
    }

    QProcess process;
    process.setProgram(executable);
    process.setArguments(arguments);
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.setCreateProcessArgumentsModifier(
        [](QProcess::CreateProcessArguments *args) {
            args->flags |= CREATE_NO_WINDOW;
        });
    process.start();
    if (!process.waitForStarted(5000)) {
        if (error) *error = QStringLiteral("无法启动 schtasks.exe");
        return false;
    }
    if (!process.waitForFinished(15000)) {
        process.kill();
        process.waitForFinished(2000);
        if (error) *error = QStringLiteral("schtasks.exe 超时");
        return false;
    }

    const QString output =
        QString::fromLocal8Bit(process.readAll()).trimmed();
    if (process.exitStatus() != QProcess::NormalExit
        || process.exitCode() != 0) {
        if (error) {
            *error = output.isEmpty()
                ? QStringLiteral("schtasks.exe 退出码 %1")
                      .arg(process.exitCode())
                : output;
        }
        return false;
    }
    return true;
}

} // namespace

namespace TaskScheduler {

QString taskName(int scriptId)
{
    return QStringLiteral("ATSRP_Tool_Scheduled_%1").arg(scriptId);
}

QStringList createDailyArguments(int scriptId,
                                 const QString &time,
                                 const QString &executable)
{
    const QString action = QStringLiteral("\"%1\" --run %2 --scheduled")
                               .arg(executable)
                               .arg(scriptId);
    return {
        QStringLiteral("/Create"),
        QStringLiteral("/TN"), taskName(scriptId),
        QStringLiteral("/TR"), action,
        QStringLiteral("/SC"), QStringLiteral("DAILY"),
        QStringLiteral("/ST"), time,
        QStringLiteral("/F"),
        QStringLiteral("/IT"),
        QStringLiteral("/RL"), QStringLiteral("LIMITED")};
}

QStringList deleteArguments(int scriptId)
{
    return {
        QStringLiteral("/Delete"),
        QStringLiteral("/TN"), taskName(scriptId),
        QStringLiteral("/F")};
}

bool taskExists(int scriptId, QString *error)
{
    return runSchtasks(
        {QStringLiteral("/Query"),
         QStringLiteral("/TN"), taskName(scriptId)},
        error);
}

bool createDailyTask(int scriptId, const QString &time,
                     const QString &executable,
                     QString *error)
{
    if (scriptId < 0) {
        if (error) *error = QStringLiteral("脚本 ID 无效");
        return false;
    }
    if (!QTime::fromString(time, QStringLiteral("HH:mm")).isValid()) {
        if (error) *error = QStringLiteral("定时时间格式必须为 HH:mm");
        return false;
    }
    if (!QFileInfo::exists(executable)) {
        if (error) *error = QStringLiteral("找不到应用程序: %1").arg(executable);
        return false;
    }
    return runSchtasks(
        createDailyArguments(scriptId, time, executable), error);
}

bool removeTask(int scriptId, QString *error)
{
    if (!taskExists(scriptId, nullptr)) {
        return true;
    }
    return runSchtasks(deleteArguments(scriptId), error);
}

} // namespace TaskScheduler
