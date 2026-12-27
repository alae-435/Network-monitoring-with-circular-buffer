/* Tests : anomalies, CSV invalide, redimensionnement, entrées NULL */
#include <stdio.h>
#include "replay.h"
static int failures;
#define CHECK(x) do { if (!(x)) { printf("ECHEC ligne %d\n", __LINE__); failures++; } } while (0)

int main(void) {
    AnomalyDetector d;
    AnomalyConfig cfg = {5, 1000, 3};
    AnomalyAlert a[4];
    CHECK(anomaly_init(&d, &cfg));
    Packet p = {0, "1.1.1.1", "2.2.2.2", PROTO_TCP, 500};
    for (int i = 0; i < 10; i++) CHECK(anomaly_process_packet(&d, &p));
    CHECK(anomaly_tick(&d, 0.5, a, 4) == -1);
    CHECK(anomaly_tick(&d, 0.5, a, 4) == 3);
    CHECK(anomaly_tick(&d, 1.0, a, 4) == 0);

    FILE *f = fopen("test_bad.csv", "w");
    CHECK(f != NULL);
    if (!f) return 1;
    fputs("timestamp,src,dst,protocol,size\n1,1.1.1.1,2.2.2.2,TCP,-1\nnan,1.1.1.1,2.2.2.2,TCP,5\n"
          "1,abc,2.2.2.2,TCP,5\n1,1.1.1.1,2.2.2.2,TCP,10abc\n", f);
    for (int i = 0; i < 10; i++) fputs("1,1.1.1.1,2.2.2.2,UDP,100\n", f);
    fclose(f);

    ReplayEngine e;
    ReplayConfig rc = {4, OVERFLOW_REJECT, 100, 100};
    CHECK(replay_init(&e, &rc));
    CHECK(replay_open_csv(&e, "test_bad.csv"));
    CHECK(replay_update(&e, 1.0));
    CHECK(e.counters.parse_errors == 4 && e.counters.received == 10);
    CHECK(e.counters.rejected == 0);      /* arrivées et retraits alternés */
    CHECK(replay_set_rates(&e, 100, 0) && replay_open_csv(&e, "test_bad.csv") && replay_update(&e, 1.0));
    CHECK(replay_set_capacity(&e, 2) && e.queue.count == 2 && e.counters.resized == 2);
    replay_destroy(&e);
    remove("test_bad.csv");

    CircularQueue q;
    CHECK(!cq_init(&q, 4, (OverflowPolicy)9));
    CHECK(cq_is_empty(NULL) && !cq_is_full(NULL));
    printf("test_extra : %d echec(s)\n", failures);
    return failures != 0;
}
