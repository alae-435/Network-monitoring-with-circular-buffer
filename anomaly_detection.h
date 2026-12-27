
#ifndef ANOMALY_DETECTION_H
#define ANOMALY_DETECTION_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "file_circulaire/circular_queue.h"
#define AD_MAX_SOURCE_IPS 100

typedef enum {
    ANOMALY_NONE = 0,
    ANOMALY_HIGH_PACKET_RATE,
    ANOMALY_HIGH_TRAFFIC_VOLUME,
    ANOMALY_SOURCE_IP_ACTIVITY
} AnomalyType;

typedef struct {
    double max_packets_per_second;
    double max_bytes_per_second;
    size_t max_packets_per_source;
} AnomalyConfig;

typedef struct {
    AnomalyType type;
    char source_ip[CQ_IP_LEN];
    double measured_value;
    double threshold;
} AnomalyAlert;

typedef struct {
    AnomalyConfig config;

    uint64_t packet_count;
    uint64_t total_bytes;

    bool initialized;
} AnomalyDetector;

bool anomaly_init(
    AnomalyDetector *detector,
    const AnomalyConfig *config
);

void anomaly_reset(AnomalyDetector *detector);

void anomaly_destroy(AnomalyDetector *detector);
bool anomaly_process_packet(
    AnomalyDetector *detector,
    const Packet *packet
);
#endif
