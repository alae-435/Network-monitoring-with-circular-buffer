#ifndef PACKET_SORT_H
#define PACKET_SORT_H
#include "../file_circulaire/circular_queue.h"

typedef enum { SORT_BUBBLE, SORT_INSERTION, SORT_MERGE } SortAlgo;
typedef enum { KEY_TIMESTAMP, KEY_SIZE } SortKey;
typedef struct { double time_ms; uint64_t comparisons, moves; } SortStats;

/* Copie FIFO allouée (à libérer avec free) ; la file n'est pas modifiée. */
Packet *psort_snapshot(const CircularQueue *q, size_t *n);
/* Tri stable du tableau ; stats peut être NULL. */
bool psort_sort(Packet *a, size_t n, SortAlgo algo, SortKey key, bool desc, SortStats *stats);
#endif
