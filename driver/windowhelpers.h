#ifndef WINDOWHELPERS_H
#define WINDOWHELPERS_H

#include <QList>
#include <QPoint>
#include <QRect>
#include <QString>

struct WindowInfo
{
    quintptr handle = 0;
    QString title;
    QString processName;
};

namespace WindowHelpers {

QList<WindowInfo> topLevelWindows();
quintptr rootWindow(quintptr handle);
quintptr foregroundRootWindow();
quintptr rootWindowAt(const QPoint &point);
bool isSameRoot(quintptr first, quintptr second);
QString processNameForWindow(quintptr handle);
QString windowClassName(quintptr handle);
QString windowTitle(quintptr handle);
QRect windowRect(quintptr handle);
bool isWindowValid(quintptr handle);
bool isOwnProcessWindow(quintptr handle);
QString foregroundProcessName();
QRect virtualDesktopGeometry();
QString screenSignature();
qreal dpiScaleForWindow(quintptr handle);

}

#endif // WINDOWHELPERS_H
