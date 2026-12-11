// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * TCCF demo: writes uncompressed TCCF v1 files and reads them back.
 *
 *   example write <out.tccf> <file> [file...]
 *   example read  <in.tccf>
 *
 * Writer limits (on purpose, to keep the demo small):
 *   - never compresses (container type 00, every entry type 00)
 *   - no metadata, no padding
 *   - entry names are the file's base name and must be ASCII
 *     (ASCII is always NFC, so no normalization code is needed)
 *
 * Reader limits:
 *   - cannot decompress. Entries with a compression type other than 00
 *     are skipped with a loud warning, as the spec says.
 *   - whole-container compression is rejected.
 */
 
#include <ctype.h>
#include <stdarg.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
 
#define HEADER_OVERHEAD 22 /* 20 fixed header bytes + 2 ending bytes */
#define FIXED_HEADER    20
#define ENTRY_SIZE      287
#define NAME_FIELD      261
#define MAX_NAME        260
#define MAX_METADATA    4096
#define MAX_ENTRIES     65535
#define FLAG_CALC_PATHS 0x80
 
static const uint8_t MAGIC[4] = {0xD4, 0x43, 0x43, 0x46};
static const uint8_t END_BYTES[2] = {0x92, 0xE0};
 
/* ---------- small helpers ---------- */
 
static _Noreturn void die(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "ERROR: ");
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    va_end(ap);
    exit(1);
}
 
static void warn(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "WARNING: ");
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    va_end(ap);
}
 
static uint32_t crc_table[256];
 
static void crc_init(void) {
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t c = i;
        for (int k = 0; k < 8; k++)
            c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        crc_table[i] = c;
    }
}
 
/* CRC-32/IEEE, same as zlib's crc32() */
static uint32_t crc32_ieee(const uint8_t *p, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++)
        c = crc_table[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}
 
static void put16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}
 
static void put32(uint8_t *p, uint32_t v) {
    for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i));
}
 
static void put64(uint8_t *p, uint64_t v) {
    for (int i = 0; i < 8; i++) p[i] = (uint8_t)(v >> (8 * i));
}
 
static uint16_t get16(const uint8_t *p) {
    return (uint16_t)(p[0] | (p[1] << 8));
}
 
static uint32_t get32(const uint8_t *p) {
    uint32_t v = 0;
    for (int i = 3; i >= 0; i--) v = (v << 8) | p[i];
    return v;
}
 
static uint64_t get64(const uint8_t *p) {
    uint64_t v = 0;
    for (int i = 7; i >= 0; i--) v = (v << 8) | p[i];
    return v;
}
 
static uint8_t *read_file(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) die("cannot open '%s'", path);
    size_t cap = 4096, n = 0;
    uint8_t *buf = malloc(cap);
    if (!buf) die("out of memory");
    for (;;) {
        if (n == cap) {
            cap *= 2;
            uint8_t *t = realloc(buf, cap);
            if (!t) die("out of memory");
            buf = t;
        }
        size_t got = fread(buf + n, 1, cap - n, f);
        n += got;
        if (got == 0) break;
    }
    if (ferror(f)) die("read error on '%s'", path);
    fclose(f);
    *len = n;
    return buf;
}
 
static void write_or_die(FILE *f, const void *p, size_t n, const char *path) {
    if (n && fwrite(p, 1, n, f) != n) die("write error on '%s'", path);
}
 
/* ---------- pretty name rules ---------- */
 
/* Returns NULL if the name is valid, otherwise a reason. */
static const char *check_name(const char *s) {
    size_t len = strlen(s);
    if (len == 0) return "name is empty";
    if (len > MAX_NAME) return "name is longer than 260 bytes";
    if (s[0] == '/') return "name starts with '/'";
    size_t start = 0;
    for (size_t i = 0; i <= len; i++) {
        if (i == len || s[i] == '/') {
            size_t el = i - start;
            if (el == 0) return "empty element (// or trailing /)";
            if ((el == 1 && s[start] == '.') ||
                (el == 2 && s[start] == '.' && s[start + 1] == '.'))
                return "element is '.' or '..'";
            start = i + 1;
        }
    }
    return NULL;
}
 
static int utf8_valid(const uint8_t *s) {
    while (*s) {
        uint8_t c = s[0];
        if (c < 0x80) {
            s += 1;
        } else if (c >= 0xC2 && c <= 0xDF && (s[1] & 0xC0) == 0x80) {
            s += 2;
        } else if (c >= 0xE0 && c <= 0xEF && (s[1] & 0xC0) == 0x80 &&
                   (s[2] & 0xC0) == 0x80 && !(c == 0xE0 && s[1] < 0xA0) &&
                   !(c == 0xED && s[1] >= 0xA0)) {
            s += 3;
        } else if (c >= 0xF0 && c <= 0xF4 && (s[1] & 0xC0) == 0x80 &&
                   (s[2] & 0xC0) == 0x80 && (s[3] & 0xC0) == 0x80 &&
                   !(c == 0xF0 && s[1] < 0x90) && !(c == 0xF4 && s[1] >= 0x90)) {
            s += 4;
        } else {
            return 0;
        }
    }
    return 1;
}
 
/* ---------- writer ---------- */
 
struct wfile {
    const char *name;
    uint8_t *data;
    size_t len;
};
 
static void cmd_write(const char *out_path, int n, char **paths) {
    if (n < 1 || n > MAX_ENTRIES) die("need between 1 and %d input files", MAX_ENTRIES);
 
    struct wfile *files = calloc((size_t)n, sizeof *files);
    if (!files) die("out of memory");
 
    for (int i = 0; i < n; i++) {
        const char *slash = strrchr(paths[i], '/');
        files[i].name = slash ? slash + 1 : paths[i];
 
        const char *why = check_name(files[i].name);
        if (why) die("entry %d ('%s'): invalid name: %s", i, files[i].name, why);
 
        for (const char *c = files[i].name; *c; c++)
            if ((uint8_t)*c >= 0x80)
                die("entry %d ('%s'): this demo only supports ASCII names "
                    "(NFC normalization is not implemented)", i, files[i].name);
 
        for (int j = 0; j < i; j++)
            if (strcmp(files[j].name, files[i].name) == 0)
                die("duplicate name '%s' (entries %d and %d)", files[i].name, j, i);
 
        files[i].data = read_file(paths[i], &files[i].len);
    }
 
    size_t header_size = HEADER_OVERHEAD + (size_t)ENTRY_SIZE * (size_t)n;
    uint8_t *hdr = calloc(header_size, 1);
    if (!hdr) die("out of memory");
 
    memcpy(hdr, MAGIC, 4);
    put16(hdr + 4, 1);                      /* version 01 00 */
    put32(hdr + 6, (uint32_t)header_size);  /* header size */
    /* hdr + 10: header CRC, left as zero until the end */
    hdr[14] = 0;                            /* container flags */
    hdr[15] = 0;                            /* container compression: none */
    put16(hdr + 16, 0);                     /* metadata_bytes */
    put16(hdr + 18, (uint16_t)n);           /* num_entries */
 
    uint64_t loc = header_size;
    for (int i = 0; i < n; i++) {
        uint8_t *e = hdr + FIXED_HEADER + (size_t)ENTRY_SIZE * (size_t)i;
        put64(e, loc);                                  /* location */
        memcpy(e + 8, files[i].name, strlen(files[i].name)); /* rest is zero */
        put64(e + 269, files[i].len);                   /* uncompressed size */
        put64(e + 277, 0);                              /* compressed size */
        e[285] = 0;                                     /* flags */
        e[286] = 0;                                     /* compression: none */
        loc += 4 + (uint64_t)files[i].len;
    }
 
    memcpy(hdr + header_size - 2, END_BYTES, 2);
    put32(hdr + 10, crc32_ieee(hdr, header_size)); /* CRC field was zero */
 
    FILE *out = fopen(out_path, "wb");
    if (!out) die("cannot create '%s'", out_path);
    write_or_die(out, hdr, header_size, out_path);
    for (int i = 0; i < n; i++) {
        uint8_t crc[4];
        put32(crc, crc32_ieee(files[i].data, files[i].len));
        write_or_die(out, crc, 4, out_path);
        write_or_die(out, files[i].data, files[i].len, out_path);
    }
    if (fclose(out) != 0) die("error closing '%s'", out_path);
 
    printf("wrote %d entr%s to %s (header %zu bytes, no compression)\n",
           n, n == 1 ? "y" : "ies", out_path, header_size);
 
    for (int i = 0; i < n; i++) free(files[i].data);
    free(files);
    free(hdr);
}
 
/* ---------- reader ---------- */
 
struct entry {
    char name[NAME_FIELD];
    uint64_t loc;
    uint64_t usize;
    uint64_t csize;
    uint64_t disk;   /* blob size on disk, excluding its 4-byte CRC */
    uint8_t ctype;
};
 
static void cmd_read(const char *path) {
    size_t flen;
    uint8_t *f = read_file(path, &flen);
 
    if (flen < HEADER_OVERHEAD) die("file is too small to be a TCCF file");
    if (memcmp(f, MAGIC, 4) != 0) die("bad magic bytes");
 
    uint16_t version = get16(f + 4);
    if (version != 1) die("unsupported version %u (this reader supports version 1 only)", version);
 
    uint32_t hsize = get32(f + 6);
    if (hsize < HEADER_OVERHEAD || hsize > flen)
        die("invalid header size %u (file is %zu bytes)", hsize, flen);
    if (memcmp(f + hsize - 2, END_BYTES, 2) != 0) die("bad ending bytes");
 
    /* header CRC: zero the CRC field, then compute over the whole header */
    uint8_t *tmp = malloc(hsize);
    if (!tmp) die("out of memory");
    memcpy(tmp, f, hsize);
    memset(tmp + 10, 0, 4);
    uint32_t calc = crc32_ieee(tmp, hsize);
    free(tmp);
    if (calc != get32(f + 10)) die("header CRC-32 mismatch, rejecting file");
 
    uint8_t flags = f[14];
    uint8_t container_ctype = f[15];
    uint16_t mdb = get16(f + 16);
    uint16_t n = get16(f + 18);
 
    if (container_ctype != 0)
        die("whole-container compression (type %02X) is not supported by this demo",
            container_ctype);
    if (mdb > MAX_METADATA) die("metadata size %u exceeds 4096", mdb);
 
    int64_t padding = (int64_t)hsize - HEADER_OVERHEAD - (int64_t)ENTRY_SIZE * n - mdb;
    if (padding < 0)
        die("header size %u is too small for %u entries and %u metadata bytes",
            hsize, n, mdb);
 
    struct entry *ent = calloc(n ? n : 1, sizeof *ent);
    if (!ent) die("out of memory");
 
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t *e = f + FIXED_HEADER + (size_t)ENTRY_SIZE * i;
        struct entry *x = &ent[i];
 
        if (!memchr(e + 8, 0, NAME_FIELD)) die("entry %u: name is not null-terminated", i);
        memcpy(x->name, e + 8, NAME_FIELD);
 
        const char *why = check_name(x->name);
        if (why) die("entry %u ('%s'): invalid name: %s", i, x->name, why);
        if (!utf8_valid((const uint8_t *)x->name))
            warn("entry %u: name is not valid UTF-8, decoding lossily", i);
        for (uint32_t j = 0; j < i; j++)
            if (strcmp(ent[j].name, x->name) == 0)
                die("duplicate name '%s' (entries %u and %u)", x->name, j, i);
 
        x->usize = get64(e + 269);
        x->csize = get64(e + 277);
        x->ctype = e[286];
        x->disk = (x->ctype == 0) ? x->usize : x->csize;
 
        if ((flags & FLAG_CALC_PATHS) && i > 0)
            x->loc = ent[i - 1].loc + ent[i - 1].disk + 4;
        else
            x->loc = get64(e);
 
        /* bounds: blob (CRC + data) must lie inside the file, after the header */
        if (x->loc < hsize || x->loc > flen || flen - x->loc < 4 ||
            x->disk > flen - x->loc - 4)
            die("entry %u ('%s'): blob is out of bounds", i, x->name);
 
        uint32_t stored = get32(f + x->loc);
        if (crc32_ieee(f + x->loc + 4, (size_t)x->disk) != stored)
            die("entry %u ('%s'): blob CRC-32 mismatch, rejecting file", i, x->name);
    }
 
    /* overlap check: identical shared blobs are fine, any other overlap is not */
    for (uint32_t i = 0; i < n; i++) {
        for (uint32_t j = i + 1; j < n; j++) {
            if (ent[i].loc == ent[j].loc && ent[i].disk == ent[j].disk &&
                ent[i].ctype == ent[j].ctype)
                continue;
            uint64_t ai = ent[i].loc, ae = ent[i].loc + 4 + ent[i].disk;
            uint64_t bi = ent[j].loc, be = ent[j].loc + 4 + ent[j].disk;
            if (ai < be && bi < ae)
                die("entries %u ('%s') and %u ('%s') have overlapping blobs",
                    i, ent[i].name, j, ent[j].name);
        }
    }
 
    /* everything checked, now show the contents */
    printf("TCCF version %u, %u entr%s, header %u bytes, %" PRId64 " padding bytes\n",
           version, n, n == 1 ? "y" : "ies", hsize, padding);
    if (mdb > 0) {
        printf("metadata (%u bytes): ", mdb);
        fwrite(f + hsize - 2 - mdb, 1, mdb, stdout);
        printf("\n");
    }
 
    for (uint32_t i = 0; i < n; i++) {
        struct entry *x = &ent[i];
        if (x->ctype != 0) {
            warn("entry %u ('%s'): unsupported compression type %02X, skipping",
                 i, x->name, x->ctype);
            continue;
        }
        printf("--- entry %u: %s (%llu bytes) ---\n", i, x->name,
               (unsigned long long)x->usize);
        const uint8_t *d = f + x->loc + 4;
        size_t show = x->usize < 256 ? (size_t)x->usize : 256;
        for (size_t k = 0; k < show; k++)
            putchar((isprint(d[k]) || d[k] == '\n') ? d[k] : '.');
        if (x->usize > show)
            printf("\n... (%llu more bytes)", (unsigned long long)(x->usize - show));
        printf("\n");
    }
 
    free(ent);
    free(f);
}
 
/* ---------- main ---------- */
 
int main(int argc, char **argv) {
    crc_init();
    if (argc >= 4 && strcmp(argv[1], "write") == 0) {
        cmd_write(argv[2], argc - 3, argv + 3);
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "read") == 0) {
        cmd_read(argv[2]);
        return 0;
    }
    fprintf(stderr,
            "usage:\n"
            "  %s write <out.tccf> <file> [file...]\n"
            "  %s read  <in.tccf>\n",
            argv[0], argv[0]);
    return 2;
}

