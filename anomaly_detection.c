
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
    detector->window_time = 0;
    detector->window_packets = detector->window_bytes = 0;
    detector->source_count = 0;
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
    detector->window_packets++;
    detector->window_bytes += packet->size;

    size_t i = 0;
    while (i < detector->source_count && strcmp(detector->sources[i].ip, packet->src))
        i++;
    if (i < AD_MAX_SOURCE_IPS) {
        if (i == detector->source_count) {
            snprintf(detector->sources[i].ip, CQ_IP_LEN, "%s", packet->src);
            detector->sources[i].count = 0;
            detector->source_count++;
        }
        detector->sources[i].count++;
    }

    return true;
}

static void add_alert(AnomalyAlert *out, size_t max, int *n, AnomalyType type,
                      const char *ip, double value, double threshold)
{
    if ((size_t)*n >= max) return;
    AnomalyAlert *a = &out[(*n)++];
    a->type = type;
    snprintf(a->source_ip, CQ_IP_LEN, "%s", ip);
    a->measured_value = value;
    a->threshold = threshold;
}

int anomaly_tick(AnomalyDetector *d, double elapsed, AnomalyAlert *out, size_t max)
{
    if (d == NULL || !d->initialized || (out == NULL && max) ||
        !isfinite(elapsed) || elapsed < 0)
        return -1;
    d->window_time += elapsed;
    if (d->window_time < 1.0 - 1e-9)
        return -1;

    int n = 0;
    double pps = d->window_packets / d->window_time;
    double bps = d->window_bytes / d->window_time;
    if (pps > d->config.max_packets_per_second)
        add_alert(out, max, &n, ANOMALY_HIGH_PACKET_RATE, "", pps, d->config.max_packets_per_second);
    if (bps > d->config.max_bytes_per_second)
        add_alert(out, max, &n, ANOMALY_HIGH_TRAFFIC_VOLUME, "", bps, d->config.max_bytes_per_second);
    for (size_t i = 0; i < d->source_count; i++)
        if (d->sources[i].count > d->config.max_packets_per_source)
            add_alert(out, max, &n, ANOMALY_SOURCE_IP_ACTIVITY, d->sources[i].ip,
                      (double)d->sources[i].count, (double)d->config.max_packets_per_source);

    d->window_time = 0;
    d->window_packets = d->window_bytes = 0;
    d->source_count = 0;
    return n;
}
