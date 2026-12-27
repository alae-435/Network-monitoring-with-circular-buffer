
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>

#include "replay.h"
#include "exports.h"

int main(void)
{
    ReplayEngine engine;
    ReplayConfig config;

    ReplayCounters counters;
    CQStats stats;

    char filename[100];
    int dataset_choice;
    int overflow_choice;

    bool running = true;

    printf("\n========================================\n");
    printf("       NETWORK MONITORING SYSTEM\n");
    printf("========================================\n");

    printf("\nSelect a dataset:\n");
    printf("1. 5,000 packets\n");
    printf("2. 20,000 packets\n");
    printf("3. 100,000 packets\n");
    printf("Choice: ");

    if (scanf("%d", &dataset_choice) != 1) {
        printf("Invalid input.\n");
        return EXIT_FAILURE;
    }

    switch (dataset_choice) {
        case 1:
            snprintf(filename, sizeof(filename), "packets_5000.csv");
            break;

        case 2:
            snprintf(filename, sizeof(filename), "packets_20000.csv");
            break;

        case 3:
            snprintf(filename, sizeof(filename), "packets_100000.csv");
            break;

        default:
            printf("Invalid dataset selection.\n");
            return EXIT_FAILURE;
    }

    printf("\nEnter queue capacity: ");

    if (scanf("%zu", &config.capacity) != 1 ||
        config.capacity == 0) {
        printf("Invalid capacity.\n");
        return EXIT_FAILURE;
    }

    printf("\nSelect overflow policy:\n");
    printf("1. Reject new packets\n");
    printf("2. Overwrite oldest packets\n");
    printf("Choice: ");

    if (scanf("%d", &overflow_choice) != 1) {
        printf("Invalid input.\n");
        return EXIT_FAILURE;
    }

    if (overflow_choice == 1) {
        config.overflow_policy = OVERFLOW_REJECT;
    }
    else if (overflow_choice == 2) {
        config.overflow_policy = OVERFLOW_OVERWRITE;
    }
    else {
        printf("Invalid overflow policy.\n");
        return EXIT_FAILURE;
    }

    printf("\nEnter packet arrival rate (packets/second): ");

    if (scanf("%lf", &config.arrival_rate) != 1 ||
        config.arrival_rate <= 0) {
        printf("Invalid arrival rate.\n");
        return EXIT_FAILURE;
    }

    printf("Enter packet removal rate (packets/second): ");

    if (scanf("%lf", &config.removal_rate) != 1 ||
        config.removal_rate < 0) {
        printf("Invalid removal rate.\n");
        return EXIT_FAILURE;
    }

    printf("\nInitializing replay engine...\n");

    if (!replay_init(&engine, &config)) {
        printf("ERROR: Replay initialization failed.\n");
        return EXIT_FAILURE;
    }

    printf("Opening dataset: %s\n", filename);

    if (!replay_open_csv(&engine, filename)) {
        printf("ERROR: Could not open dataset.\n");
        replay_destroy(&engine);
        return EXIT_FAILURE;
    }

    printf("\n========================================\n");
    printf("             REPLAY STARTED\n");
    printf("========================================\n");

    printf("Processing packets...\n");

    unsigned long long elapsed_seconds = 0;

    while (!engine.eof) {

        if (!replay_update(&engine, 1.0)) {
            printf("ERROR: Replay update failed.\n");
            running = false;
            break;
        }

        elapsed_seconds++;
    }

    if (!running) {
        replay_destroy(&engine);
        return EXIT_FAILURE;
    }

    replay_get_counters(&engine, &counters);
    replay_get_queue_stats(&engine, &stats);

    printf("\n========================================\n");
    printf("             REPLAY RESULTS\n");
    printf("========================================\n");

    printf("Dataset: %s\n", filename);
    printf("Elapsed time: %llu seconds\n", elapsed_seconds);

    printf("\n--- Replay Counters ---\n");
    printf("Received:     %llu\n",
           (unsigned long long)counters.received);

    printf("Accepted:     %llu\n",
           (unsigned long long)counters.accepted);

    printf("Removed:      %llu\n",
           (unsigned long long)counters.removed);

    printf("Dropped:      %llu\n",
           (unsigned long long)counters.dropped);

    printf("Parse errors: %llu\n",
           (unsigned long long)counters.parse_errors);

    printf("\n--- Queue Statistics ---\n");
    printf("Queue count:    %zu\n", stats.count);
    printf("Queue capacity: %zu\n", stats.capacity);
    printf("Occupancy:      %.2f%%\n", stats.occupancy * 100.0);

    printf("Bytes retained: %llu\n",
           (unsigned long long)stats.bytes_retained);

    printf("Average size:   %.2f bytes\n", stats.avg_size);

    printf("\n========================================\n");
    printf("             EXPORTING REPORTS\n");
    printf("========================================\n");

    if (!export_configuration("configuration.csv", &config)) {
        printf("ERROR: Configuration export failed.\n");
        running = false;
    }
    else {
        printf("SUCCESS: configuration.csv\n");
    }

    if (!export_statistics("statistics.csv", &counters, &stats)) {
        printf("ERROR: Statistics export failed.\n");
        running = false;
    }
    else {
        printf("SUCCESS: statistics.csv\n");
    }

    if (!export_queue_snapshot("queue_snapshot.csv", &engine.queue)) {
        printf("ERROR: Queue snapshot export failed.\n");
        running = false;
    }
    else {
        printf("SUCCESS: queue_snapshot.csv\n");
    }

    replay_destroy(&engine);

    printf("\n========================================\n");

    if (running) {
        printf("       APPLICATION COMPLETED\n");
    }
    else {
        printf("       APPLICATION COMPLETED WITH ERRORS\n");
    }

    printf("========================================\n");

    return running ? EXIT_SUCCESS : EXIT_FAILURE;
}
