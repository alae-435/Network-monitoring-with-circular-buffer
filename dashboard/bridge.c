/* Pont entre le moteur C et l'interface Python (ctypes) */
#include <stdio.h>
#include <stdlib.h>
#include "../replay.h"
#include "../exports.h"
#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API
#endif

static ReplayEngine e;

API int db_start(const char *csv, int cap, int pol, double in, double out) {
    ReplayConfig c = { (size_t)cap, (OverflowPolicy)pol, in, out };
    replay_destroy(&e);
    if (cap <= 0 || !replay_init(&e, &c)) return 0;
    return replay_open_csv(&e, csv);
}
API int db_update(double dt) { return replay_update(&e, dt); }
API int db_rates(double in, double out) { return replay_set_rates(&e, in, out); }
API int db_capacity(int cap) { return cap > 0 && replay_set_capacity(&e, (size_t)cap); }
API void db_state(double *v) {
    const ReplayCounters *c = &e.counters;
    CQStats s;
    cq_stats(&e.queue, &s);
    double x[] = { s.count, s.capacity, e.queue.head, e.queue.tail, c->received, c->accepted,
        c->removed, c->rejected, c->overwritten, c->resized, c->parse_errors, s.bytes_retained,
        s.avg_size, s.per_protocol[0], s.per_protocol[1], s.per_protocol[2], s.per_protocol[3], e.eof };
    for (int i = 0; i < 18; i++) v[i] = x[i];
}
/* paquet i dans l'ordre FIFO, au format "ts,src,dst,proto,taille" */
API int db_packet(int i, char *buf, int len) {
    if (i < 0 || (size_t)i >= e.queue.count) return 0;
    const Packet *p = &e.queue.data[(e.queue.head + i) % e.queue.capacity];
    snprintf(buf, len, "%.6f,%s,%s,%s,%u", p->timestamp, p->src, p->dst,
             cq_protocol_name(p->protocol), (unsigned)p->size);
    return 1;
}
API int db_save(void) {
    CQStats s;
    cq_stats(&e.queue, &s);
    return export_configuration("configuration.csv", &e.config)
         & export_statistics("statistics.csv", &e.counters, &s)
         & export_queue_snapshot("queue_snapshot.csv", &e.queue);
}
/* ---------- tri sur une copie de la file ---------- */
#include "packet_sort.h"
static Packet *sorted;
static size_t sorted_n;

/* out = {temps_ms, comparaisons, déplacements, nombre de paquets} */
API int db_sort(int algo, int key, int desc, double *out) {
    SortStats s;
    free(sorted);
    sorted = psort_snapshot(&e.queue, &sorted_n);
    if (!psort_sort(sorted, sorted_n, (SortAlgo)algo, (SortKey)key, desc != 0, &s)) return 0;
    out[0] = s.time_ms; out[1] = (double)s.comparisons; out[2] = (double)s.moves; out[3] = (double)sorted_n;
    return 1;
}
API int db_sorted(int i, char *buf, int len) {
    if (i < 0 || (size_t)i >= sorted_n) return 0;
    const Packet *p = &sorted[i];
    snprintf(buf, len, "%.6f,%s,%s,%s,%u", p->timestamp, p->src, p->dst,
             cq_protocol_name(p->protocol), (unsigned)p->size);
    return 1;
}

/* alertes actives, séparées par '|' ; retourne le nombre total d'alertes */
API int db_alerts(char *buf, int len) {
    static const char *names[] = {"", "Debit eleve (paquets/s)", "Volume eleve (octets/s)", "IP source trop active"};
    int used = 0;
    buf[0] = '\0';
    for (size_t i = 0; i < e.alert_count && used < len; i++) {
        const AnomalyAlert *a = &e.alerts[i];
        used += snprintf(buf + used, len - used, "%s%s %s : %.0f (seuil %.0f)", i ? "|" : "",
                         names[a->type], a->source_ip, a->measured_value, a->threshold);
    }
    return (int)e.total_alerts;
}
