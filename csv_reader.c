#include "csv_reader.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#define CSV_LINE_SIZE 256
bool csv_reader_open(CSVReader *reader, const char *filename)
{
    if (reader == NULL || filename == NULL)
        return false;

    reader->file = fopen(filename, "r");

    if (reader->file == NULL)
        return false;

    reader->line_number = 0;
    reader->opened = true;

    char header[CSV_LINE_SIZE];

    if (fgets(header, sizeof(header), reader->file) == NULL) {
        csv_reader_close(reader);
        return false;
    }

    reader->line_number++;

    header[strcspn(header, "\r\n")] = '\0';

    if (strcmp(header, "timestamp,src,dst,protocol,size") != 0) {
        csv_reader_close(reader);
        return false;
    }

    return true;
}
CSVReadStatus csv_reader_next(CSVReader *reader, Packet *packet)
{
    if (reader == NULL || packet == NULL || !reader->opened)
        return CSV_READ_ERROR;

    char line[CSV_LINE_SIZE];

    if (fgets(line, sizeof(line), reader->file) == NULL) {
        return feof(reader->file) ? CSV_READ_EOF : CSV_READ_ERROR;
    }

    reader->line_number++;

    double timestamp;
    char src[CQ_IP_LEN];
    char dst[CQ_IP_LEN];
    char protocol[10];
    unsigned int size;

    int fields = sscanf(line, "%lf,%15[^,],%15[^,],%9[^,],%u",
                        &timestamp, src, dst, protocol, &size);

    if (fields != 5 || timestamp < 0)
        return CSV_READ_INVALID;

    Protocol proto;

    if (strcmp(protocol, "TCP") == 0)
        proto = PROTO_TCP;
    else if (strcmp(protocol, "UDP") == 0)
        proto = PROTO_UDP;
    else if (strcmp(protocol, "ICMP") == 0)
        proto = PROTO_ICMP;
    else if (strcmp(protocol, "OTHER") == 0)
        proto = PROTO_OTHER;
    else
        return CSV_READ_INVALID;

    packet->timestamp = timestamp;
    strcpy(packet->src, src);
    strcpy(packet->dst, dst);
    packet->protocol = proto;
    packet->size = size;

    return CSV_READ_OK;
}

void csv_reader_close(CSVReader *reader)
{
    if (reader == NULL)
        return;

    if (reader->file != NULL)
        fclose(reader->file);

    reader->file = NULL;
    reader->opened = false;
}
