/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef TCCF_H
#define TCCF_H

#include <stddef.h>
#include <stdint.h>

#define TCCF_VERSION          1
#define TCCF_FIXED_HEADER     20
#define TCCF_ENTRY_SIZE       287
#define TCCF_MAX_METADATA     4096

typedef enum {
    TCCF_OK = 0,
    TCCF_ERR_TRUNCATED,
    TCCF_ERR_BAD_MAGIC,
    TCCF_ERR_BAD_VERSION,
    TCCF_ERR_BAD_HEADER_SIZE,
    TCCF_ERR_BAD_ENDING,
    TCCF_ERR_METADATA_TOO_LARGE,
    TCCF_ERR_BAD_HEADER_CRC,
} tccf_status;

typedef struct {
    uint16_t version;
    uint32_t header_size;
    uint32_t header_crc;
    uint8_t  flags;
    uint8_t  container_compression;
    uint16_t metadata_bytes;
    uint16_t num_entries;
} tccf_header;

tccf_status tccf_parse_header(const uint8_t *buf, size_t len, tccf_header *out);

const char *tccf_strerror(tccf_status s);
#endif
