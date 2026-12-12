#include "tccf.h"
#include "crc32.h"
#include <string.h>

static uint16_t read_le16(const uint8_t *p) {
    return (uint16_t)(p[0] | (p[1] << 8));
}
static uint32_t read_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static const uint8_t MAGIC[4]  = {0xD4, 0x43, 0x43, 0x46};
static const uint8_t ENDING[2] = {0x92, 0xE0};

tccf_status tccf_parse_header(const uint8_t *buf, size_t len, tccf_header *out) {
    if (len < TCCF_FIXED_HEADER)
        return TCCF_ERR_TRUNCATED;
    if (memcmp(buf, MAGIC, 4) != 0)
        return TCCF_ERR_BAD_MAGIC;
        /* Header CRC: same bytes as the file, but with the 4 CRC bytes (10..13) as zero. */
    
    tccf_header h;
    h.version = read_le16(buf + 4);
    if (h.version != TCCF_VERSION)
        return TCCF_ERR_BAD_VERSION;

    h.header_size            = read_le32(buf + 6);
    h.header_crc             = read_le32(buf + 10);
    h.flags                  = buf[14];
    h.container_compression  = buf[15];
    h.metadata_bytes         = read_le16(buf + 16);
    h.num_entries            = read_le16(buf + 18);

    if (h.metadata_bytes > TCCF_MAX_METADATA)
        return TCCF_ERR_METADATA_TOO_LARGE;

    /* Smallest legal header: fixed part + entry table + metadata + 2 ending bytes.
       Anything extra is padding. Use 64-bit math so nothing can overflow. */
    uint64_t min_size = (uint64_t)TCCF_FIXED_HEADER
                      + (uint64_t)TCCF_ENTRY_SIZE * h.num_entries
                      + h.metadata_bytes + 2;
    if (h.header_size < min_size)
        return TCCF_ERR_BAD_HEADER_SIZE;
    if (len < h.header_size)
        return TCCF_ERR_TRUNCATED;

    if (memcmp(buf + h.header_size - 2, ENDING, 2) != 0)
        return TCCF_ERR_BAD_ENDING;
    /* Header CRC: same bytes as the file, but with the 4 CRC bytes (10..13) as zero. */
    static const uint8_t zeros[4] = {0, 0, 0, 0};
    uint32_t crc = tccf_crc32_update(0, buf, 10);
    crc = tccf_crc32_update(crc, zeros, 4);
    crc = tccf_crc32_update(crc, buf + 14, h.header_size - 14);
    if (crc != h.header_crc)
        return TCCF_ERR_BAD_HEADER_CRC;
    *out = h;
    return TCCF_OK;
}

const char *tccf_strerror(tccf_status s) {
    switch (s) {
    case TCCF_OK:                     return "ok";
    case TCCF_ERR_TRUNCATED:          return "file truncated";
    case TCCF_ERR_BAD_MAGIC:          return "bad magic bytes";
    case TCCF_ERR_BAD_VERSION:        return "unsupported version";
    case TCCF_ERR_BAD_HEADER_SIZE:    return "invalid header size";
    case TCCF_ERR_BAD_ENDING:         return "bad ending bytes";
    case TCCF_ERR_METADATA_TOO_LARGE: return "metadata too large";
    case TCCF_ERR_BAD_HEADER_CRC:     return "header CRC-32 mismatch";
    }
    return "unknown error";
}
