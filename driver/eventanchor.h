#ifndef EVENTANCHOR_H
#define EVENTANCHOR_H

#include "driver/eventdriver.h"

#include <QPoint>
#include <QString>

namespace EventAnchor {

struct CurrentWindow
{
    QString process;
    QString windowClass;
    quintptr handle = 0;
};

CurrentWindow captureForeground();
CurrentWindow captureAt(const QPoint &position);
// Lightweight variants for low-level hook callbacks: resolve only the window
// handle/class, avoiding OpenProcess/QueryFullProcessImageName inside a hook.
CurrentWindow captureForegroundHandle();
CurrentWindow captureHandleAt(const QPoint &position);

// Returns false when the event's recorded window anchor no longer matches the
// current window. `expectedHandleValid` is true when the recorded HWND still
// exists; in that case a different HWND is treated as "same app, wrong window".
bool verify(const EventData &event,
            const CurrentWindow &current,
            bool expectedHandleValid,
            QString *error = nullptr);

bool requiresCheck(EventType type);

}

#endif // EVENTANCHOR_H
