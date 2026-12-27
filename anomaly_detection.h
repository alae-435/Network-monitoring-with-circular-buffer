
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

    /* fenêtre d'une seconde de replay */
    double window_time;
    uint64_t window_packets, window_bytes;
    struct { char ip[CQ_IP_LEN]; size_t count; } sources[AD_MAX_SOURCE_IPS];
    size_t source_count;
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
/* A appeler avec le temps écoulé. Retourne -1 tant que la fenêtre d'1 s n'est pas
 * finie, sinon le nombre d'alertes écrites (au plus max). Les IP au-delà de
 * AD_MAX_SOURCE_IPS dans une fenêtre ne sont pas suivies. */
int anomaly_tick(AnomalyDetector *detector, double elapsed,
                 AnomalyAlert *alerts, size_t max);
#endif
