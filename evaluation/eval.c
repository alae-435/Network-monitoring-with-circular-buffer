/* Compare la file circulaire du projet et une file a decalage */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../csv_reader.h"

typedef struct { Packet *d; size_t cap, n; OverflowPolicy pol; } Shift;

static void shift_pop(Shift *q, Packet *out) {
    *out = q->d[0];
    memmove(q->d, q->d + 1, --q->n * sizeof *q->d);
}
static CQStatus shift_push(Shift *q, const Packet *p) {
    CQStatus st = CQ_OK;
    Packet old;
    if (q->n == q->cap) {
        if (q->pol == OVERFLOW_REJECT) return CQ_REJECTED;
        shift_pop(q, &old);
        st = CQ_OVERWROTE;
    }
    q->d[q->n++] = *p;
    return st;
}
static double now_ns(void) {
    struct timespec t;
    timespec_get(&t, TIME_UTC);
    return t.tv_sec * 1e9 + t.tv_nsec;
}
static int same(const Packet *a, const Packet *b) {
    return a->timestamp == b->timestamp && a->size == b->size && a->protocol == b->protocol &&
           !strcmp(a->src, b->src) && !strcmp(a->dst, b->dst);
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "packets_5000.csv";
    static Packet pk[100000];
    CSVReader rd = {0};
    size_t n = 0;
    CSVReadStatus s;
    if (!csv_reader_open(&rd, path)) { fprintf(stderr, "Lecture impossible : %s\n", path); return 1; }
    while (n < 100000 && (s = csv_reader_next(&rd, &pk[n])) != CSV_READ_EOF && s != CSV_READ_ERROR)
        if (s == CSV_READ_OK) n++;
    csv_reader_close(&rd);

    FILE *res = fopen("evaluation/results.csv", "w"), *occ = fopen("evaluation/occupancy.csv", "w");
    if (!res || !occ || !n) return 1;
    fprintf(res, "scenario,policy,capacity,received,rejected,overwritten,removed,final,circ_enq_ns,circ_deq_ns,shift_enq_ns,shift_deq_ns,ok\n");
    fprintf(occ, "scenario,policy,capacity,step,occupancy\n");
    const char *names[] = {"nominal", "rafales", "surcharge"};
    const size_t caps[] = {8, 32, 128, 512, 1024, 4096};
    int failures = 0;

    for (int sc = 0; sc < 3; sc++)
    for (int pol = 0; pol < 2; pol++)
    for (int c = 0; c < 6; c++) {
        CircularQueue a;
        Shift b = { malloc(caps[c] * sizeof(Packet)), caps[c], 0, (OverflowPolicy)pol };
        if (!b.d || !cq_init(&a, caps[c], (OverflowPolicy)pol)) return 1;
        size_t next = 0, rej = 0, over = 0, rem = 0, enq = 0, deq = 0;
        double t[4] = {0};
        int ok = 1;
        for (size_t step = 0; next < n; step++) {
            int in = sc == 2 ? 6 : 3;
            if (sc == 1 && step % 500 < 50) in += 12;
            CQStatus x[15], y[15];
            int k = 0;
            while (k < in && next + k < n) k++;
            double t0 = now_ns();
            for (int i = 0; i < k; i++) x[i] = cq_enqueue(&a, &pk[next + i]);
            double t1 = now_ns();
            for (int i = 0; i < k; i++) y[i] = shift_push(&b, &pk[next + i]);
            double t2 = now_ns();
            t[0] += t1 - t0; t[2] += t2 - t1; enq += k; next += k;
            for (int i = 0; i < k; i++) {
                ok &= x[i] == y[i];
                rej += x[i] == CQ_REJECTED;
                over += x[i] == CQ_OVERWROTE;
            }
            Packet pa[4], pb[4];
            int m = a.count < 4 ? (int)a.count : 4;
            ok &= a.count == b.n;
            if (!ok) break;
            t0 = now_ns();
            for (int i = 0; i < m; i++) cq_dequeue(&a, &pa[i]);
            t1 = now_ns();
            for (int i = 0; i < m; i++) shift_pop(&b, &pb[i]);
            t2 = now_ns();
            t[1] += t1 - t0; t[3] += t2 - t1; deq += m; rem += m;
            for (int i = 0; i < m; i++) ok &= same(&pa[i], &pb[i]);
            if (step % 20 == 0) fprintf(occ, "%s,%d,%zu,%zu,%zu\n", names[sc], pol, caps[c], step, a.count);
        }
        for (size_t i = 0; ok && i < b.n; i++) ok &= same(&b.d[i], &a.data[(a.head + i) % a.capacity]);
        ok &= next == rej + over + rem + a.count;
        failures += !ok;
        fprintf(res, "%s,%s,%zu,%zu,%zu,%zu,%zu,%zu,%.1f,%.1f,%.1f,%.1f,%d\n", names[sc],
                pol ? "OVERWRITE" : "REJECT", caps[c], next, rej, over, rem, a.count,
                t[0] / enq, t[1] / deq, t[2] / enq, t[3] / deq, ok);
        cq_destroy(&a);
        free(b.d);
    }
    fclose(res); fclose(occ);
    printf("36 simulations, %d echec(s)\n", failures);
    return failures != 0;
}
