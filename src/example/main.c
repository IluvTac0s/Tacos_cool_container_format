// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * TCCF example: loads a file and prints its header using the library.
 *
 *   example <file.tccf>
 *
 * Only what the library currently checks is checked here:
 * magic, version, header size, metadata size, ending bytes.
 * (Header CRC-32, entry table and blobs are not verified yet.)
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

#include "tccf.h"

/* Reads a whole file into a malloc'd buffer. Returns NULL on failure. */
static uint8_t *read_file(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;

    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long size = ftell(f);
    if (size < 0 || fseek(f, 0, SEEK_SET) != 0) { fclose(f); return NULL; }

    uint8_t *buf = malloc(size ? (size_t)size : 1);
    if (!buf) { fclose(f); return NULL; }

    if (fread(buf, 1, (size_t)size, f) != (size_t)size) {
        free(buf);
        fclose(f);
        return NULL;
    }
    fclose(f);
    *len = (size_t)size;
    return buf;
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s <file.tccf>\n", argv[0]);
        return 2;
    }

    size_t len = 0;
    uint8_t *buf = read_file(argv[1], &len);
    if (!buf) {
        fprintf(stderr, "error: cannot read '%s'\n", argv[1]);
        return 1;
    }

    tccf_header h;
    tccf_status st = tccf_parse_header(buf, len, &h);
    if (st != TCCF_OK) {
        fprintf(stderr, "error: %s\n", tccf_strerror(st));
        free(buf);
        return 1;
    }

    printf("TCCF header OK\n");
    printf("  version:               %u\n", (unsigned)h.version);
    printf("  header_size:           %u\n", (unsigned)h.header_size);
    printf("  header_crc (unchecked): 0x%08X\n", (unsigned)h.header_crc);
    printf("  flags:                 0x%02X\n", (unsigned)h.flags);
    printf("  container_compression: 0x%02X\n", (unsigned)h.container_compression);
    printf("  metadata_bytes:        %u\n", (unsigned)h.metadata_bytes);
    printf("  num_entries:           %u\n", (unsigned)h.num_entries);

    free(buf);
    return 0;
}
