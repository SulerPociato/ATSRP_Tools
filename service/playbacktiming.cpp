#include "playbacktiming.h"

quint64 playbackDelayMs(const QList<EventData> &events,
                        int index,
                        quint64 maximumDelayMs)
{
    if (index <= 0 || index >= events.size()) {
        return 0;
    }

    const quint64 previous = events.at(index - 1).timestamp;
    const quint64 current = events.at(index).timestamp;
    if (current <= previous) {
        return 0;
    }

    return qMin(current - previous, maximumDelayMs);
}

quint64 playbackDelayMs(const QList<EventData> &events,
                        int index,
                        const PlaybackOptions &options,
                        quint64 maximumDelayMs)
{
    const quint64 recorded =
        playbackDelayMs(events, index, maximumDelayMs);
    if (recorded == 0) {
        return 0;
    }
    const double speed = qBound(0.25, options.speed, 4.0);
    const quint64 scaled =
        static_cast<quint64>(qRound(recorded / speed));
    const quint64 extra =
        static_cast<quint64>(qBound(0, options.extraDelayMs, 5000));
    return qMin(scaled + extra, maximumDelayMs + extra);
}
