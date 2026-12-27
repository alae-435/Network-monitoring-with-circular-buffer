#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "packet_sort.h"

static int failures;
#define CHECK(x) do { if (!(x)) { printf("ECHEC ligne %d\n", __LINE__); failures++; } } while (0)

int main(void) {
    static const size_t sizes[] = {0, 1, 2, 7, 100, 500};
    for (int t = 0; t < 6; t++)
    for (int algo = 0; algo < 3; algo++)
    for (int key = 0; key < 2; key++)
    for (int desc = 0; desc < 2; desc++) {
        CircularQueue q;
        size_t len = sizes[t], cap = len ? len : 1, n;
        CHECK(cq_init(&q, cap, OVERFLOW_OVERWRITE));
        /* 3 paquets en trop : la file revient au début du tableau */
        for (size_t i = 0; len && i < len + 3; i++) {
            Packet p = { (double)((i * 37) % 11), "1.1.1.1", "2.2.2.2", PROTO_TCP, (uint32_t)((i * 53) % 7 + 1) };
            snprintf(p.src, sizeof p.src, "%zu", i);       /* identifiant d'arrivée */
            cq_enqueue(&q, &p);
        }
        size_t head = q.head;
        Packet *a = psort_snapshot(&q, &n);
        SortStats s;
        CHECK(n == len);
        CHECK(psort_sort(a, n, (SortAlgo)algo, (SortKey)key, desc, &s));
        for (size_t i = 1; i < n; i++) {
            double x = key ? a[i - 1].size : a[i - 1].timestamp, y = key ? a[i].size : a[i].timestamp;
            CHECK(desc ? x >= y : x <= y);
            if (x == y) CHECK(atoi(a[i - 1].src) < atoi(a[i].src));   /* stabilité */
        }
        CHECK(q.head == head && q.count == len);
        if (len) { Packet first; cq_peek(&q, &first); CHECK(atoi(first.src) == 3); }
        if (len > 1) CHECK(s.comparisons > 0);
        free(a);
        cq_destroy(&q);
    }
    CHECK(!psort_sort(NULL, 5, SORT_MERGE, KEY_SIZE, false, NULL));
    printf("test_packet_sort : %d echec(s)\n", failures);
    return failures != 0;
}
