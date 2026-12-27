
#ifndef REPLAY_H
#define REPLAY_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "csv_reader.h"
#include "file_circulaire/circular_queue.h"
#include "anomaly_detection.h"
#define REPLAY_MAX_ALERTS 4

typedef struct {
    size_t capacity;
    OverflowPolicy overflow_policy;
    double arrival_rate;
    double removal_rate;
} ReplayConfig;

typedef struct {
    uint64_t received;
    uint64_t accepted;
    uint64_t removed;
    uint64_t dropped;
    uint64_t parse_errors;
    uint64_t rejected;
    uint64_t overwritten;
    uint64_t resized;   /* retires lors d'un changement de capacite */
} ReplayCounters;

typedef struct {
    CircularQueue queue;
    CSVReader reader;

    ReplayConfig config;
    ReplayCounters counters;

    double arrival_accumulator;
    double removal_accumulator;

    bool paused;
    bool eof;
    bool initialized;

    AnomalyDetector anomaly;
    AnomalyAlert alerts[REPLAY_MAX_ALERTS];
    size_t alert_count;
    uint64_t total_alerts;

} ReplayEngine;

bool replay_init(ReplayEngine *engine, const ReplayConfig *config);
void replay_destroy(ReplayEngine *engine);

bool replay_open_csv(ReplayEngine *engine, const char *filename);
void replay_close_csv(ReplayEngine *engine);

void replay_pause(ReplayEngine *engine);
void replay_resume(ReplayEngine *engine);

bool replay_update(ReplayEngine *engine, double elapsed_seconds);

bool replay_set_rates(ReplayEngine *engine,
                      double arrival_rate,
                      double removal_rate);

bool replay_set_capacity(ReplayEngine *engine, size_t new_capacity);

void replay_get_counters(const ReplayEngine *engine,
                         ReplayCounters *counters);

void replay_get_queue_stats(const ReplayEngine *engine,
                            CQStats *stats);

#endif
