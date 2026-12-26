
#include <stdio.h>
#include <string.h>
#include "replay.h"

int test_dataset(const char *filename, uint64_t expected_packets)
{
    ReplayEngine engine;

    ReplayConfig config = {
        .capacity = 1000,
        .overflow_policy = OVERFLOW_OVERWRITE,
        .arrival_rate = 100000.0,
        .removal_rate = 0.0
    };

    printf("\nTesting dataset: %s\n", filename);

    if (!replay_init(&engine, &config)) {
        printf("ERROR: Initialization failed.\n");
        return 0;
    }

    if (!replay_open_csv(&engine, filename)) {
        printf("ERROR: Could not open dataset.\n");
        replay_destroy(&engine);
        return 0;
    }

    if (!replay_update(&engine, 1.0)) {
        printf("ERROR: Dataset processing failed.\n");
        replay_destroy(&engine);
        return 0;
    }

    ReplayCounters counters;
    CQStats stats;

    replay_get_counters(&engine, &counters);
    replay_get_queue_stats(&engine, &stats);

    printf("Received: %llu\n",
           (unsigned long long)counters.received);

    printf("Accepted: %llu\n",
           (unsigned long long)counters.accepted);

    printf("Dropped: %llu\n",
           (unsigned long long)counters.dropped);

    printf("Queue count: %zu\n", stats.count);
    printf("Queue capacity: %zu\n", stats.capacity);

    if (counters.received != expected_packets ||
        counters.accepted != expected_packets ||
        counters.parse_errors != 0 ||
        stats.count != 1000 ||
        stats.capacity != 1000) {

        printf("ERROR: Dataset verification failed.\n");
        replay_destroy(&engine);
        return 0;
    }

    printf("SUCCESS: All packets processed correctly.\n");

    uint64_t received_before = counters.received;

    if (!replay_update(&engine, 1.0)) {
        printf("ERROR: Update after EOF failed.\n");
        replay_destroy(&engine);
        return 0;
    }

    replay_get_counters(&engine, &counters);

    if (counters.received != received_before) {
        printf("ERROR: Packets were processed again after EOF.\n");
        replay_destroy(&engine);
        return 0;
    }

    printf("SUCCESS: EOF handled correctly.\n");

    replay_destroy(&engine);
    return 1;
}

int main(void)
{
    ReplayEngine engine;

    ReplayConfig invalid_config = {
        .capacity = 0,
        .overflow_policy = OVERFLOW_OVERWRITE,
        .arrival_rate = 100,
        .removal_rate = 0
    };

    printf("Test 1: Invalid configuration\n");

    if (replay_init(&engine, &invalid_config)) {
        printf("ERROR: Invalid configuration accepted.\n");
        replay_destroy(&engine);
        return 1;
    }

    printf("SUCCESS: Invalid configuration rejected.\n");

    ReplayConfig config = {
        .capacity = 1000,
        .overflow_policy = OVERFLOW_OVERWRITE,
        .arrival_rate = 10.0,
        .removal_rate = 4.0
    };

    printf("\nTest 2: Initialization\n");

    if (!replay_init(&engine, &config)) {
        printf("ERROR: Initialization failed.\n");
        return 1;
    }

    printf("SUCCESS: Replay engine initialized.\n");

    printf("\nTest 3: Nonexistent CSV\n");

    if (replay_open_csv(&engine, "file_that_does_not_exist.csv")) {
        printf("ERROR: Nonexistent file accepted.\n");
        replay_destroy(&engine);
        return 1;
    }

    printf("SUCCESS: Nonexistent file rejected.\n");

    printf("\nTest 4: Malformed CSV\n");

    if (!replay_set_rates(&engine, 10.0, 0.0) ||
        !replay_open_csv(&engine, "invalid_packets.csv") ||
        !replay_update(&engine, 1.0)) {
        printf("ERROR: Malformed CSV test failed.\n");
        replay_destroy(&engine);
        return 1;
    }

    ReplayCounters counters;
    replay_get_counters(&engine, &counters);

    printf("Received: %llu\n",
           (unsigned long long)counters.received);

    printf("Parse errors: %llu\n",
           (unsigned long long)counters.parse_errors);

    if (counters.parse_errors == 0) {
        printf("ERROR: Invalid row not detected.\n");
        replay_destroy(&engine);
        return 1;
    }

    printf("SUCCESS: Malformed row detected.\n");

    printf("\nTest 5: Pause and resume\n");

    if (!replay_open_csv(&engine, "packets_5000.csv")) {
        printf("ERROR: Could not open CSV.\n");
        replay_destroy(&engine);
        return 1;
    }

    replay_pause(&engine);

    if (!replay_update(&engine, 1.0)) {
        printf("ERROR: Paused update failed.\n");
        replay_destroy(&engine);
        return 1;
    }

    replay_get_counters(&engine, &counters);

    if (counters.received != 0) {
        printf("ERROR: Packets processed while paused.\n");
        replay_destroy(&engine);
        return 1;
    }

    printf("SUCCESS: No packets processed while paused.\n");

    replay_resume(&engine);

    if (!replay_update(&engine, 1.0)) {
        printf("ERROR: Resume failed.\n");
        replay_destroy(&engine);
        return 1;
    }

    replay_get_counters(&engine, &counters);

    printf("SUCCESS: Replay resumed. Received: %llu\n",
           (unsigned long long)counters.received);

    printf("\nTest 6: Arrival and removal rates\n");

    if (!replay_set_rates(&engine, 10.0, 4.0) ||
        !replay_open_csv(&engine, "packets_5000.csv") ||
        !replay_update(&engine, 1.0)) {
        printf("ERROR: Rate test failed.\n");
        replay_destroy(&engine);
        return 1;
    }

    replay_get_counters(&engine, &counters);

    printf("Received: %llu\n",
           (unsigned long long)counters.received);

    printf("Removed: %llu\n",
           (unsigned long long)counters.removed);

    if (counters.received != 10 || counters.removed != 4) {
        printf("ERROR: Rate verification failed.\n");
        replay_destroy(&engine);
        return 1;
    }

    printf("\nTest 7: Fractional arrival rate\n");

    if (!replay_set_rates(&engine, 0.5, 0.0) ||
        !replay_open_csv(&engine, "packets_5000.csv") ||
        !replay_update(&engine, 1.0)) {
        printf("ERROR: Fractional rate test failed.\n");
        replay_destroy(&engine);
        return 1;
    }

    replay_get_counters(&engine, &counters);

    printf("After 1 second: %llu packets\n",
           (unsigned long long)counters.received);

    if (!replay_update(&engine, 1.0)) {
        printf("ERROR: Second fractional update failed.\n");
        replay_destroy(&engine);
        return 1;
    }

    replay_get_counters(&engine, &counters);

    printf("After 2 seconds: %llu packets\n",
           (unsigned long long)counters.received);

    if (counters.received != 1) {
        printf("ERROR: Fractional rate verification failed.\n");
        replay_destroy(&engine);
        return 1;
    }

    printf("\nTest 8: Capacity reduction and FIFO\n");

    if (!replay_set_rates(&engine, 6000.0, 0.0) ||
        !replay_open_csv(&engine, "packets_5000.csv") ||
        !replay_update(&engine, 1.0)) {
        printf("ERROR: Capacity test failed.\n");
        replay_destroy(&engine);
        return 1;
    }

    CQStats stats;
    replay_get_queue_stats(&engine, &stats);

    printf("Before reduction: %zu packets\n", stats.count);

    if (!replay_set_capacity(&engine, 500)) {
        printf("ERROR: Capacity reduction failed.\n");
        replay_destroy(&engine);
        return 1;
    }

    replay_get_queue_stats(&engine, &stats);

    printf("After reduction: %zu packets\n", stats.count);
    printf("New capacity: %zu\n", stats.capacity);

    if (stats.count != 500 || stats.capacity != 500) {
        printf("ERROR: Capacity reduction verification failed.\n");
        replay_destroy(&engine);
        return 1;
    }

    Packet retained[500];

    for (size_t i = 0; i < 500; i++) {
        if (!cq_dequeue(&engine.queue, &retained[i])) {
            printf("ERROR: Could not read retained packets.\n");
            replay_destroy(&engine);
            return 1;
        }
    }

    for (size_t i = 1; i < 500; i++) {
        if (retained[i].timestamp < retained[i - 1].timestamp) {
            printf("ERROR: FIFO order incorrect.\n");
            replay_destroy(&engine);
            return 1;
        }
    }

    printf("SUCCESS: FIFO order preserved.\n");

    printf("\nTest 9: Capacity increase\n");

    if (!replay_open_csv(&engine, "packets_5000.csv") ||
        !replay_set_rates(&engine, 100.0, 0.0) ||
        !replay_update(&engine, 1.0)) {
        printf("ERROR: Capacity increase preparation failed.\n");
        replay_destroy(&engine);
        return 1;
    }

    replay_get_queue_stats(&engine, &stats);

    size_t packets_before = stats.count;

    printf("Packets before increase: %zu\n", packets_before);

    if (!replay_set_capacity(&engine, 1000)) {
        printf("ERROR: Capacity increase failed.\n");
        replay_destroy(&engine);
        return 1;
    }

    replay_get_queue_stats(&engine, &stats);

    printf("New capacity: %zu\n", stats.capacity);
    printf("Packets retained: %zu\n", stats.count);

    if (stats.capacity != 1000 || stats.count != packets_before) {
        printf("ERROR: Existing packets were not preserved.\n");
        replay_destroy(&engine);
        return 1;
    }

    printf("SUCCESS: Capacity increased and packets preserved.\n");

    printf("\nTest 10: Overflow policies\n");

    replay_destroy(&engine);

    ReplayConfig reject_config = {
        .capacity = 2,
        .overflow_policy = OVERFLOW_REJECT,
        .arrival_rate = 3.0,
        .removal_rate = 0.0
    };

    if (!replay_init(&engine, &reject_config) ||
        !replay_open_csv(&engine, "packets_5000.csv") ||
        !replay_update(&engine, 1.0)) {
        printf("ERROR: Reject test failed.\n");
        replay_destroy(&engine);
        return 1;
    }

    replay_get_counters(&engine, &counters);
    replay_get_queue_stats(&engine, &stats);

    printf("\n10A: OVERFLOW_REJECT\n");
    printf("Received: %llu\n", (unsigned long long)counters.received);
    printf("Accepted: %llu\n", (unsigned long long)counters.accepted);
    printf("Dropped: %llu\n", (unsigned long long)counters.dropped);
    printf("Queue count: %zu\n", stats.count);

    if (counters.received != 3 || counters.accepted != 2 ||
        counters.dropped != 1 || stats.count != 2) {
        printf("ERROR: Reject policy verification failed.\n");
        replay_destroy(&engine);
        return 1;
    }

    printf("SUCCESS: New packet rejected when queue was full.\n");

    replay_destroy(&engine);

    ReplayConfig overwrite_config = {
        .capacity = 2,
        .overflow_policy = OVERFLOW_OVERWRITE,
        .arrival_rate = 3.0,
        .removal_rate = 0.0
    };

    if (!replay_init(&engine, &overwrite_config) ||
        !replay_open_csv(&engine, "packets_5000.csv") ||
        !replay_update(&engine, 1.0)) {
        printf("ERROR: Overwrite test failed.\n");
        replay_destroy(&engine);
        return 1;
    }

    replay_get_counters(&engine, &counters);
    replay_get_queue_stats(&engine, &stats);

    printf("\n10B: OVERFLOW_OVERWRITE\n");
    printf("Received: %llu\n", (unsigned long long)counters.received);
    printf("Accepted: %llu\n", (unsigned long long)counters.accepted);
    printf("Dropped: %llu\n", (unsigned long long)counters.dropped);
    printf("Queue count: %zu\n", stats.count);

    if (counters.received != 3 || counters.accepted != 3 ||
        counters.dropped != 1 || stats.count != 2) {
        printf("ERROR: Overwrite policy verification failed.\n");
        replay_destroy(&engine);
        return 1;
    }

    printf("SUCCESS: Oldest packet overwritten.\n");

    replay_destroy(&engine);

    printf("\n====================================\n");
    printf("DATASET AND EOF TESTS\n");
    printf("====================================\n");

    if (!test_dataset("packets_5000.csv", 5000)) {
        return 1;
    }

    if (!test_dataset("packets_20000.csv", 20000)) {
        return 1;
    }

    if (!test_dataset("packets_100000.csv", 100000)) {
        return 1;
    }

    printf("\n====================================\n");
    printf("ALL TESTS PASSED SUCCESSFULLY\n");
    printf("====================================\n");

    return 0;
}
