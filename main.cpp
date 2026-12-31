#include "mainwindow.h"
#include "service/headlessrunner.h"
#include "ui/apptheme.h"

#include <QApplication>
#include <QGuiApplication>
#include <QStyleHints>

#include <cstdio>

int main(int argc, char *argv[])
{
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    QApplication a(argc, argv);
    
    // 设置应用程序信息
    a.setApplicationName("ATSRP_Tool");
    a.setApplicationVersion("1.5.0");
    a.setOrganizationName("ATSRP");

    const QStringList arguments = a.arguments();
    const int runIndex = arguments.indexOf(QStringLiteral("--run"));
    if (runIndex >= 0) {
        if (!arguments.contains(QStringLiteral("--scheduled"))) {
            std::fprintf(stderr, "--run requires --scheduled\n");
            return HeadlessRunner::InvalidArguments;
        }
        if (runIndex + 1 >= arguments.size()) {
            std::fprintf(stderr, "--run requires a script id\n");
            return HeadlessRunner::InvalidArguments;
        }
        bool ok = false;
        const int scriptId = arguments.at(runIndex + 1).toInt(&ok);
        if (!ok || scriptId < 0) {
            std::fprintf(stderr, "invalid script id\n");
            return HeadlessRunner::InvalidArguments;
        }
        return HeadlessRunner::runScheduled(scriptId);
    }

    AppTheme::apply(a);
    QObject::connect(
        a.styleHints(), &QStyleHints::colorSchemeChanged,
        &a, [&a] { AppTheme::apply(a); });
    
    MainWindow w;
    w.show();
    
    return a.exec();
}
