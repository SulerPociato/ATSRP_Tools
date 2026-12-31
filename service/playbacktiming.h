#ifndef PLAYBACKTIMING_H
#define PLAYBACKTIMING_H

#include "driver/eventdriver.h"
#include "data/playbackoptions.h"

#include <QList>
#include <QtMath>
#include <QtGlobal>

quint64 playbackDelayMs(const QList<EventData> &events,
                        int index,
                        quint64 maximumDelayMs = 5000);
quint64 playbackDelayMs(const QList<EventData> &events,
                        int index,
                        const PlaybackOptions &options,
                        quint64 maximumDelayMs = 5000);

#endif // PLAYBACKTIMING_H
