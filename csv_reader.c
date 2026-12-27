#include "csv_reader.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#define CSV_LINE_SIZE 256
static bool valid_ip(const char *s)
{
    unsigned a, b, c, d;
    int end = 0;
    return sscanf(s, "%3u.%3u.%3u.%3u%n", &a, &b, &c, &d, &end) == 4 &&
           s[end] == '\0' && a < 256 && b < 256 && c < 256 && d < 256;
}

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

    /* ligne trop longue : on la consomme en entier */
    if (!strchr(line, '\n') && !feof(reader->file)) {
        int ch;
        while ((ch = fgetc(reader->file)) != '\n' && ch != EOF) {}
        return CSV_READ_INVALID;
    }
    line[strcspn(line, "\r\n")] = '\0';

    double timestamp;
    char src[CQ_IP_LEN], dst[CQ_IP_LEN], protocol[10], digits[8];
    int end = 0;

    int fields = sscanf(line, "%lf,%15[0-9.],%15[0-9.],%9[^,],%7[0-9]%n",
                        &timestamp, src, dst, protocol, digits, &end);

    if (fields != 5 || line[end] != '\0' || !isfinite(timestamp) ||
        timestamp < 0 || !valid_ip(src) || !valid_ip(dst))
        return CSV_READ_INVALID;

    unsigned long size = strtoul(digits, NULL, 10);
    if (size == 0 || size > 65535)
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
    packet->size = (uint32_t)size;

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
