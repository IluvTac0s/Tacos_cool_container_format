/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef TCCF_CRC32_H
#define TCCF_CRC32_H

#include <stddef.h>
#include <stdint.h>

/* CRC-32/IEEE (same as zlib's crc32()).
   Start with crc = 0, then feed data in as many chunks as you like:
       crc = tccf_crc32_update(0, a, alen);
       crc = tccf_crc32_update(crc, b, blen);
   gives the same result as one call over a followed by b. */
uint32_t tccf_crc32_update(uint32_t crc, const uint8_t *buf, size_t len);

#endif
