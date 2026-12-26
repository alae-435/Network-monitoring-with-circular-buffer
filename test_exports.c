
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "exports.h"

static int check_file(const char *filename, const char *expected)
{
    FILE *file;
    char line[256];
    int found = 0;

    file = fopen(filename, "r");

    if (file == NULL) {
        printf("FAILED: Cannot open %s\n", filename);
        return 0;
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        if (strstr(line, expected) != NULL) {
            found = 1;
            break;
        }
    }

    fclose(file);

    if (!found) {
        printf("FAILED: Expected content not found in %s\n", filename);
        return 0;
    }

    return 1;
}

int main(void)
{
    ReplayEngine engine;

    ReplayConfig config = {
        .capacity = 1000,
        .overflow_policy = OVERFLOW_OVERWRITE,
        .arrival_rate = 5000.0,
        .removal_rate = 1000.0
    };

    ReplayCounters counters;
    CQStats stats;

    printf("====================================\n");
    printf("       EXPORT MODULE TESTS\n");
    printf("====================================\n\n");

    printf("Test 1: Initialize replay engine\n");

    if (!replay_init(&engine, &config)) {
        printf("FAILED: Replay initialization\n");
        return EXIT_FAILURE;
    }

    printf("SUCCESS: Replay engine initialized.\n\n");

    printf("Test 2: Export configuration\n");

    if (!export_configuration("configuration.csv", &config)) {
        printf("FAILED: Configuration export\n");
        replay_destroy(&engine);
        return EXIT_FAILURE;
    }

    if (!check_file("configuration.csv", "capacity,1000") ||
        !check_file("configuration.csv", "overflow_policy,OVERWRITE") ||
        !check_file("configuration.csv", "arrival_rate,5000.00")) {
        replay_destroy(&engine);
        return EXIT_FAILURE;
    }

    printf("SUCCESS: Configuration exported and verified.\n\n");

    printf("Test 3: Export statistics\n");

    replay_get_counters(&engine, &counters);
    replay_get_queue_stats(&engine, &stats);

    if (!export_statistics("statistics.csv", &counters, &stats)) {
        printf("FAILED: Statistics export\n");
        replay_destroy(&engine);
        return EXIT_FAILURE;
    }

    if (!check_file("statistics.csv", "Received") ||
        !check_file("statistics.csv", "Capacity")) {
        replay_destroy(&engine);
        return EXIT_FAILURE;
    }

    printf("SUCCESS: Statistics exported and verified.\n\n");

    printf("Test 4: Export queue snapshot\n");

    if (!export_queue_snapshot("queue_snapshot.csv", &engine.queue)) {
        printf("FAILED: Queue snapshot export\n");
        replay_destroy(&engine);
        return EXIT_FAILURE;
    }

    if (!check_file("queue_snapshot.csv",
                    "timestamp,src,dst,protocol,size")) {
        replay_destroy(&engine);
        return EXIT_FAILURE;
    }

    printf("SUCCESS: Queue snapshot exported and verified.\n\n");


    printf("Test 5: Invalid arguments\n");

    if (export_configuration(NULL, &config) ||
        export_configuration("invalid.csv", NULL) ||
        export_statistics(NULL, &counters, &stats) ||
        export_queue_snapshot(NULL, &engine.queue)) {

        printf("FAILED: Invalid arguments were accepted.\n");
        replay_destroy(&engine);
        return EXIT_FAILURE;
    }

    printf("SUCCESS: Invalid arguments rejected.\n\n");

    replay_destroy(&engine);

    printf("====================================\n");
    printf(" ALL EXPORT TESTS COMPLETED\n");
    printf("====================================\n");

    printf("\nGenerated files:\n");
    printf("- configuration.csv\n");
    printf("- statistics.csv\n");
    printf("- queue_snapshot.csv\n");

    return EXIT_SUCCESS;
}
