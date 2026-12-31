#ifndef INPUTFILTERS_H
#define INPUTFILTERS_H

#include "driver/eventdriver.h"

#include <QList>

namespace InputFilters {

// Reserved global hotkeys are Ctrl+Alt+F9/F10. Their virtual-key codes must not
// be captured into a script, otherwise replay would trigger the hotkey again.
bool isHotkeyKey(int virtualKey);
bool isModifierKey(int virtualKey);

// Removes a trailing hotkey chord (modifiers + F9/F10) from a capture buffer.
// Only key events within `maxGapMs` of the newest event are removed, so ordinary
// trailing keyboard input is preserved.
QList<EventData> stripTrailingHotkeySequence(const QList<EventData> &events,
                                             quint64 maxGapMs = 1500);

// Starting a recording with Ctrl+Alt+F9 leaves the Ctrl/Alt key-up events just
// after the recording start. They are harmless on their own but still count as
// "hotkey keys" in scripts. Drop modifier releases inside the warm-up window.
QList<EventData> stripLeadingModifierReleases(const QList<EventData> &events,
                                              quint64 recordingStartMs,
                                              quint64 windowMs = 500);

// Mouse-move samples arrive ~100 times per second. Logging every sample would
// flood the activity page and slow the hook callback, so only every Nth move is
// logged. Non-move events are always logged.
bool shouldLogCapturedEvent(EventType type, int capturedCount);

}

#endif // INPUTFILTERS_H
