
#ifndef CSV_READER_H
#define CSV_READER_H
#include <stdio.h>
#include <stdbool.h>
#include "file_circulaire/circular_queue.h"

typedef enum {
    CSV_READ_ERROR = -1,
    CSV_READ_INVALID = -2,
    CSV_READ_EOF = 0,
    CSV_READ_OK = 1
} CSVReadStatus;

typedef struct {
    FILE *file;
    unsigned long line_number;
    bool opened;
} CSVReader;

bool csv_reader_open(CSVReader *reader, const char *filename);

CSVReadStatus csv_reader_next(CSVReader *reader, Packet *packet);

void csv_reader_close(CSVReader *reader);

#endif
