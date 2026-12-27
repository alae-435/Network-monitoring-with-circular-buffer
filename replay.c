#include <stdio.h>
#include "replay.h"
#include <string.h>
#include <stdlib.h>
#include <math.h>
bool replay_init(ReplayEngine *engine, const ReplayConfig *config)
{
    if (engine == NULL || config == NULL)
        return false;

    if (config->capacity == 0 ||
        config->arrival_rate < 0 ||
        config->removal_rate < 0 ||
        !isfinite(config->arrival_rate) ||
        !isfinite(config->removal_rate))
        return false;

    if (config->overflow_policy != OVERFLOW_REJECT &&
    config->overflow_policy != OVERFLOW_OVERWRITE)
    return false;
    memset(engine, 0, sizeof(*engine));

    if (!cq_init(&engine->queue,
                 config->capacity,
                 config->overflow_policy))
        return false;

    engine->config = *config;
    engine->paused = false;
    engine->eof = false;
    engine->initialized = true;

    AnomalyConfig limits = {100.0, 100000.0, 20};
    anomaly_init(&engine->anomaly, &limits);

    return true;
}

void replay_destroy(ReplayEngine *engine)
{
    if (engine == NULL || !engine->initialized)
        return;

    replay_close_csv(engine);
    cq_destroy(&engine->queue);

    engine->initialized = false;
}

bool replay_open_csv(ReplayEngine *engine, const char *filename)
{
    if (engine == NULL || filename == NULL || !engine->initialized)
        return false;

    replay_close_csv(engine);

    if (!csv_reader_open(&engine->reader, filename))
        return false;

    engine->eof = false;
    engine->paused = false;
    engine->arrival_accumulator = 0.0;
    engine->removal_accumulator = 0.0;

    memset(&engine->counters, 0, sizeof(engine->counters));
    cq_clear(&engine->queue);
    anomaly_reset(&engine->anomaly);
    engine->alert_count = 0;
    engine->total_alerts = 0;

    return true;
}

void replay_close_csv(ReplayEngine *engine)
{
    if (engine == NULL)
        return;

    csv_reader_close(&engine->reader);
    engine->eof = false;
}

void replay_pause(ReplayEngine *engine)
{
    if (engine == NULL || !engine->initialized)
        return;

    engine->paused = true;
}

void replay_resume(ReplayEngine *engine)
{
    if (engine == NULL || !engine->initialized)
        return;

    engine->paused = false;
}

bool replay_set_rates(ReplayEngine *engine,
                      double arrival_rate,
                      double removal_rate)
{
    if (engine == NULL || !engine->initialized)
        return false;

    if (arrival_rate < 0 || removal_rate < 0 ||
        !isfinite(arrival_rate) || !isfinite(removal_rate))
        return false;

    engine->config.arrival_rate = arrival_rate;
    engine->config.removal_rate = removal_rate;

    return true;
}

bool replay_set_capacity(ReplayEngine *engine, size_t new_capacity)
{
    if (engine == NULL || !engine->initialized || new_capacity == 0)
        return false;

    size_t current_count = engine->queue.count;

    Packet *packets = NULL;

    if (current_count > 0) {
        packets = malloc(current_count * sizeof(Packet));

        if (packets == NULL)
            return false;

        cq_snapshot(&engine->queue, packets, current_count);
    }

    CircularQueue new_queue;

    if (!cq_init(&new_queue, new_capacity,
                 engine->config.overflow_policy)) {
        free(packets);
        return false;
    }

    size_t start = 0;

    if (current_count > new_capacity)
        start = current_count - new_capacity;

    for (size_t i = start; i < current_count; i++) {
        if (cq_enqueue(&new_queue, &packets[i]) == CQ_REJECTED) {
            cq_destroy(&new_queue);
            free(packets);
            return false;
        }
    }

    new_queue.overwritten = engine->queue.overwritten;
    new_queue.rejected = engine->queue.rejected;
    cq_destroy(&engine->queue);
engine->queue = new_queue;

engine->config.capacity = new_capacity;

if (current_count > new_capacity) {
    engine->counters.dropped += current_count - new_capacity;
    engine->counters.resized += current_count - new_capacity;
}

free(packets);

    return true;
}

bool replay_update(ReplayEngine *engine, double elapsed_seconds)
{
    if (engine == NULL || !engine->initialized)
        return false;

    if (elapsed_seconds < 0 || !isfinite(elapsed_seconds))
        return false;

    if (engine->paused)
        return true;

    if (!engine->reader.opened)
        return false;

    engine->arrival_accumulator +=
        engine->config.arrival_rate * elapsed_seconds;

    engine->removal_accumulator +=
        engine->config.removal_rate * elapsed_seconds;

    /* on traite à chaque fois l'événement le plus en retard */
    for (;;) {
        bool can_arrive = engine->arrival_accumulator >= 1.0 && !engine->eof;
        bool can_remove = engine->removal_accumulator >= 1.0;

        if (!can_arrive && !can_remove)
            break;

        if (!can_arrive ||
            (can_remove && engine->arrival_accumulator * engine->config.removal_rate <
                           engine->removal_accumulator * engine->config.arrival_rate)) {
            engine->removal_accumulator -= 1.0;
            if (cq_dequeue(&engine->queue, NULL))
                engine->counters.removed++;
            continue;
        }

        Packet packet;
        CSVReadStatus status =
            csv_reader_next(&engine->reader, &packet);

        engine->arrival_accumulator -= 1.0;

        if (status == CSV_READ_EOF) {
            engine->eof = true;
            engine->arrival_accumulator = 0.0;
            continue;
        }

        if (status == CSV_READ_INVALID) {
            engine->counters.parse_errors++;
            continue;
        }

        if (status == CSV_READ_ERROR)
            return false;

        engine->counters.received++;
        anomaly_process_packet(&engine->anomaly, &packet);

        CQStatus result = cq_enqueue(&engine->queue, &packet);

        if (result == CQ_OK) {
            engine->counters.accepted++;
        }
        else if (result == CQ_OVERWROTE) {
            engine->counters.accepted++;
            engine->counters.dropped++;
            engine->counters.overwritten++;
        }
        else if (result == CQ_REJECTED) {
            engine->counters.rejected++;
            engine->counters.dropped++;
        }
        else {
            return false;
        }
    }

    int found = anomaly_tick(&engine->anomaly, elapsed_seconds,
                             engine->alerts, REPLAY_MAX_ALERTS);
    if (found >= 0) {
        engine->alert_count = (size_t)found;
        engine->total_alerts += (uint64_t)found;
    }

    return true;
}

void replay_get_counters(const ReplayEngine *engine,
                         ReplayCounters *counters)
{
    if (engine == NULL || counters == NULL || !engine->initialized)
        return;

    *counters = engine->counters;
}

void replay_get_queue_stats(const ReplayEngine *engine,
                            CQStats *stats)
{
    if (engine == NULL || stats == NULL || !engine->initialized)
        return;

    cq_stats(&engine->queue, stats);
}
