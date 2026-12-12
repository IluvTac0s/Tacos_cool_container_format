#include "crc32.h"

uint32_t tccf_crc32_update(uint32_t crc, const uint8_t *buf, size_t len) {
    crc = ~crc;                          /* undo the previous final inversion */
    for (size_t i = 0; i < len; i++) {
        crc ^= buf[i];
        for (int k = 0; k < 8; k++) {
            /* If the low bit is 1, xor in the polynomial after shifting.
               (0u - (crc & 1)) is all ones when the bit is 1, else 0. */
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;                         /* final inversion */
}
