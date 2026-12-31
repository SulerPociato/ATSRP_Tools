#include "inputfilters.h"

namespace {

constexpr int MoveLogInterval = 25;

}

namespace InputFilters {

bool isHotkeyKey(int virtualKey)
{
    return virtualKey == VK_F9 || virtualKey == VK_F10;
}

bool isModifierKey(int virtualKey)
{
    switch (virtualKey) {
    case VK_CONTROL:
    case VK_LCONTROL:
    case VK_RCONTROL:
    case VK_MENU:
    case VK_LMENU:
    case VK_RMENU:
        return true;
    default:
        return false;
    }
}

QList<EventData> stripTrailingHotkeySequence(const QList<EventData> &events,
                                             quint64 maxGapMs)
{
    QList<EventData> filtered = events;
    if (filtered.isEmpty()) return filtered;

    const quint64 newest = filtered.last().timestamp;
    while (!filtered.isEmpty()) {
        const EventData &event = filtered.last();
        if (event.type != EventType::KEY_PRESS
            && event.type != EventType::KEY_RELEASE) {
            break;
        }
        if (!isHotkeyKey(event.keyCode)
            && !isModifierKey(event.keyCode)) {
            break;
        }
        if (newest >= event.timestamp
            && newest - event.timestamp > maxGapMs) {
            break;
        }
        filtered.removeLast();
    }
    return filtered;
}

bool shouldLogCapturedEvent(EventType type, int capturedCount)
{
    if (type != EventType::MOUSE_MOVE) return true;
    if (capturedCount <= 0) return true;
    return capturedCount % MoveLogInterval == 0;
}

QList<EventData> stripLeadingModifierReleases(const QList<EventData> &events,
                                              quint64 recordingStartMs,
                                              quint64 windowMs)
{
    if (recordingStartMs == 0) return events;

    QList<EventData> filtered;
    filtered.reserve(events.size());
    for (const EventData &event : events) {
        const bool isWarmupModifierRelease =
            event.type == EventType::KEY_RELEASE
            && isModifierKey(event.keyCode)
            && event.timestamp >= recordingStartMs
            && event.timestamp - recordingStartMs <= windowMs;
        if (!isWarmupModifierRelease) {
            filtered.append(event);
        }
    }
    return filtered;
}

}
