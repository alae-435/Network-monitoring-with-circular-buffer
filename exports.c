
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "exports.h"

/* ocerflow kaywli readable */
static const char *overflow_policy_name(OverflowPolicy policy)
{
    switch (policy) {
        case OVERFLOW_REJECT:
            return "REJECT";

        case OVERFLOW_OVERWRITE:
            return "OVERWRITE";

        default:
            return "UNKNOWN";
    }
}

/* kayexporte config dial replay */
bool export_configuration(
    const char *filename,
    const ReplayConfig *config)
{
    FILE *file;

    if (filename == NULL || config == NULL) {
        return false;
    }

    file = fopen(filename, "w");

    if (file == NULL) {
        return false;
    }

    fprintf(file, "parameter,value\n");

    fprintf(file, "capacity,%zu\n", config->capacity);

    fprintf(file, "overflow_policy,%s\n",
            overflow_policy_name(config->overflow_policy));

    fprintf(file, "arrival_rate,%.2f\n",
            config->arrival_rate);

    fprintf(file, "removal_rate,%.2f\n",
            config->removal_rate);

    if (fclose(file) != 0) {
        return false;
    }

    return true;
}

/* kayexporte statistics */
bool export_statistics(
    const char *filename,
    const ReplayCounters *counters,
    const CQStats *stats)
{
    FILE *file;
    int i;

    if (filename == NULL || counters == NULL || stats == NULL) {
        return false;
    }

    file = fopen(filename, "w");

    if (file == NULL) {
        return false;
    }

    fprintf(file, "category,metric,value\n");

    fprintf(file, "Replay,Received,%llu\n",
            (unsigned long long)counters->received);

    fprintf(file, "Replay,Accepted,%llu\n",
            (unsigned long long)counters->accepted);

    fprintf(file, "Replay,Removed,%llu\n",
            (unsigned long long)counters->removed);

    fprintf(file, "Replay,Dropped,%llu\n",
            (unsigned long long)counters->dropped);

    fprintf(file, "Replay,Parse Errors,%llu\n",
            (unsigned long long)counters->parse_errors);

    fprintf(file, "Replay,Rejected,%llu\nReplay,Overwritten,%llu\nReplay,Resized,%llu\n",
            (unsigned long long)counters->rejected,
            (unsigned long long)counters->overwritten,
            (unsigned long long)counters->resized);

    fprintf(file, "Queue,Count,%zu\n", stats->count);

    fprintf(file, "Queue,Capacity,%zu\n", stats->capacity);

    fprintf(file, "Queue,Occupancy,%.2f\n", stats->occupancy);

    fprintf(file, "Queue,Bytes Retained,%llu\n",
            (unsigned long long)stats->bytes_retained);

    fprintf(file, "Queue,Average Packet Size,%.2f\n",
            stats->avg_size);

    for (i = 0; i < PROTO_COUNT; i++) {
        fprintf(file, "Protocol,%s,%llu\n",
                cq_protocol_name((Protocol)i),
                (unsigned long long)stats->per_protocol[i]);
    }

    if (fclose(file) != 0) {
        return false;
    }

    return true;
}

bool export_queue_snapshot(
    const char *filename,
    const CircularQueue *queue)
{
    FILE *file;
    size_t i;

    if (filename == NULL || queue == NULL ||
        queue->data == NULL || queue->capacity == 0) {
        return false;
    }

    file = fopen(filename, "w");

    if (file == NULL) {
        return false;
    }

    fprintf(file, "timestamp,src,dst,protocol,size\n");
    for (i = 0; i < queue->count; i++) {

        size_t index = (queue->head + i) % queue->capacity;

        const Packet *packet = &queue->data[index];

        fprintf(file, "%.6f,%s,%s,%s,%llu\n",
                (double)packet->timestamp,
                packet->src,
                packet->dst,
                cq_protocol_name(packet->protocol),
                (unsigned long long)packet->size);
    }

    if (fclose(file) != 0) {
        return false;
    }

    return true;
}
