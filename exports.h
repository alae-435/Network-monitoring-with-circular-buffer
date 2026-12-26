
#ifndef EXPORTS_H
#define EXPORTS_H

#include <stdbool.h>
#include "replay.h"

bool export_configuration(
    const char *filename,
    const ReplayConfig *config
);

bool export_statistics(
    const char *filename,
    const ReplayCounters *counters,
    const CQStats *stats
);

bool export_queue_snapshot(
    const char *filename,
    const CircularQueue *queue
);

#endif
