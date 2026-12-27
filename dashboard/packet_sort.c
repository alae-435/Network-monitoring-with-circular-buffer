#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "packet_sort.h"

typedef struct { SortKey key; bool desc; SortStats *s; } Ctx;

/* vrai si a doit se trouver strictement après b */
static bool after(const Packet *a, const Packet *b, Ctx *c) {
    c->s->comparisons++;
    if (c->desc) { const Packet *t = a; a = b; b = t; }
    return c->key == KEY_SIZE ? a->size > b->size : a->timestamp > b->timestamp;
}
static void move(Packet *dst, const Packet *src, Ctx *c) { *dst = *src; c->s->moves++; }

static void bubble(Packet *a, size_t n, Ctx *c) {
    for (size_t end = n; end > 1; end--) {
        bool swapped = false;
        for (size_t i = 1; i < end; i++)
            if (after(&a[i - 1], &a[i], c)) {
                Packet t = a[i - 1];
                move(&a[i - 1], &a[i], c);
                move(&a[i], &t, c);
                swapped = true;
            }
        if (!swapped) break;
    }
}
static void insertion(Packet *a, size_t n, Ctx *c) {
    for (size_t i = 1; i < n; i++) {
        Packet v = a[i];
        size_t j = i;
        while (j > 0 && after(&a[j - 1], &v, c)) { move(&a[j], &a[j - 1], c); j--; }
        if (j != i) move(&a[j], &v, c);
    }
}
static void merge(Packet *a, Packet *tmp, size_t n, Ctx *c) {
    if (n < 2) return;
    size_t m = n / 2, i = 0, j = m, k = 0;
    merge(a, tmp, m, c);
    merge(a + m, tmp, n - m, c);
    while (i < m && j < n) move(&tmp[k++], after(&a[i], &a[j], c) ? &a[j++] : &a[i++], c);
    while (i < m) move(&tmp[k++], &a[i++], c);
    for (i = 0; i < k; i++) move(&a[i], &tmp[i], c);
}

static double now_ms(void) {
    struct timespec t;
    timespec_get(&t, TIME_UTC);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

Packet *psort_snapshot(const CircularQueue *q, size_t *n) {
    if (!n) return NULL;
    *n = 0;
    if (!q || !q->count) return NULL;
    Packet *a = malloc(q->count * sizeof *a);
    if (a) *n = cq_snapshot(q, a, q->count);
    return a;
}

bool psort_sort(Packet *a, size_t n, SortAlgo algo, SortKey key, bool desc, SortStats *stats) {
    if ((!a && n) || (unsigned)algo > SORT_MERGE || (unsigned)key > KEY_SIZE) return false;
    SortStats s = {0};
    Ctx c = { key, desc, &s };
    Packet *tmp = NULL;
    if (algo == SORT_MERGE && n > 1 && !(tmp = malloc(n * sizeof *tmp))) return false;
    double t0 = now_ms();
    if (algo == SORT_BUBBLE) bubble(a, n, &c);
    else if (algo == SORT_INSERTION) insertion(a, n, &c);
    else merge(a, tmp, n, &c);
    s.time_ms = now_ms() - t0;
    free(tmp);
    if (stats) *stats = s;
    return true;
}
