
#include <stdio.h>
#include <string.h>
#include <math.h>

#include "anomaly_detection.h"

bool anomaly_init(
    AnomalyDetector *detector,
    const AnomalyConfig *config
)
{
    if (detector == NULL || config == NULL)
        return false;

    if (!isfinite(config->max_packets_per_second) ||
        !isfinite(config->max_bytes_per_second) ||
        config->max_packets_per_second <= 0 ||
        config->max_bytes_per_second <= 0 ||
        config->max_packets_per_source == 0)
    {
        return false;
    }

    memset(detector, 0, sizeof(*detector));

    detector->config = *config;
    detector->initialized = true;

    return true;
}

void anomaly_reset(AnomalyDetector *detector)
{
    if (detector == NULL || !detector->initialized)
        return;

    detector->packet_count = 0;
    detector->total_bytes = 0;
}

void anomaly_destroy(AnomalyDetector *detector)
{
    if (detector == NULL)
        return;

    memset(detector, 0, sizeof(*detector));
}
bool anomaly_process_packet(
    AnomalyDetector *detector,
    const Packet *packet
)
{
    if (detector == NULL ||
        packet == NULL ||
        !detector->initialized)
        return false;

    if (packet->size == 0)
        return false;

    if (detector->packet_count == UINT64_MAX ||
        UINT64_MAX - detector->total_bytes < packet->size)
        return false;

    detector->packet_count++;
    detector->total_bytes += packet->size;

    return true;
}
