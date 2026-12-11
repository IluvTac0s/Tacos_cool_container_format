<!-- SPDX-License-Identifier: CC-BY-4.0 -->
# TCCF Format

**TCCF** stands for **Taco's Cool Container Format**. It is a container format that stores multiple named blobs (entries) in one file, with optional per-entry or whole-container compression.

**Version:** 1 (stored as `01 00`). There are no minor versions.

---

## Conventions

- All multi-byte integers are **little-endian**, unless stated otherwise. This includes stored CRC-32 values.
- All CRC-32 values use **CRC-32/IEEE** (the same variant as zlib, gzip and PNG).
- "Fail loudly" means: stop, report a clear error, and do not silently continue. Where a rule says "warn loudly" instead, the reader reports the problem and carries on.
- A **reader** is software that parses TCCF files. A **writer** is software that produces them.

---

## File layout overview

```
+--------------------------------------------+  <- byte 0
| Fixed header fields (20 bytes)             |
+--------------------------------------------+
| Entry table (287 bytes x num_entries)      |
+--------------------------------------------+
| Padding (padding_size bytes, optional)     |
+--------------------------------------------+
| Metadata (metadata_bytes bytes, XML)       |
+--------------------------------------------+
| Ending bytes (92 E0)                       |
+--------------------------------------------+  <- byte header_size
| Payload section (blobs)                    |
+--------------------------------------------+
```

The header is everything from byte 0 up to and including the ending bytes. It is never compressed, so it is always directly readable.

---

## Header layout

| Offset | Size | Field | Description |
|---|---|---|---|
| 0 | 4 | Magic | `D4 43 43 46`. The first byte is deliberately non-ASCII. Readers must reject the file if these bytes differ. |
| 4 | 2 | Version | Unsigned 16-bit integer. Currently `01 00`. Readers must fail loudly on any other value. |
| 6 | 4 | `header_size` | Total header size in bytes, from the first magic byte to the last ending byte (see below). |
| 10 | 4 | Header CRC-32 | CRC-32/IEEE of the entire header, computed with this 4-byte field set to zero (see below). |
| 14 | 1 | Container-level flags | See [Container-level flags](#container-level-flags). |
| 15 | 1 | Container compression type | `00` means the container is not compressed as a whole. Any other value selects a whole-container compression type (see [Compression types](#compression-types)). |
| 16 | 2 | `metadata_bytes` | Size of the metadata section in bytes. Maximum 4096. `0` means there is no metadata. |
| 18 | 2 | `num_entries` | Number of entries. |
| 20 | 287 x `num_entries` | Entry table | See [Entry layout](#entry-layout). |
| 20 + 287 x `num_entries` | `padding_size` | Padding | Optional. See [Padding](#padding). |
| `header_size` - 2 - `metadata_bytes` | `metadata_bytes` | Metadata | XML 1.0. See [Metadata](#metadata). |
| `header_size` - 2 | 2 | Ending bytes | `92 E0`. Readers must reject the file if these bytes differ. |

### Header size

The header has 22 bytes of fixed overhead: the 20 fixed header fields (4 + 2 + 4 + 4 + 1 + 1 + 2 + 2) plus the 2 ending bytes.

```
header_size = 22 + (287 x num_entries) + padding_size + metadata_bytes
```

Readers derive the padding size from the other values:

```
padding_size = header_size - 22 - (287 x num_entries) - metadata_bytes
```

If `padding_size` comes out negative, the file is malformed and the reader must fail loudly.

The largest possible header is about 4 GiB, since `header_size` is a 32-bit field.

### Header CRC

To compute the header CRC:

1. Take the first `header_size` bytes of the file (magic bytes through ending bytes).
2. Set bytes 10 to 13 (the CRC field itself) to zero.
3. Compute CRC-32/IEEE over the result.

Readers must verify the CRC and **reject the whole file** on a mismatch.

---

## Entry layout

Each entry in the entry table is exactly **287 bytes**:

| Offset | Size | Field | Description |
|---|---|---|---|
| 0 | 8 | Location | Offset of the entry's blob, measured from byte 0 of the file (see [Payload section](#payload-section)). |
| 8 | 261 | Pretty name | UTF-8, null-terminated and null-padded. See [Pretty names](#pretty-names). |
| 269 | 8 | Uncompressed size | Size of the entry's data before compression, in bytes. |
| 277 | 8 | Compressed size | Size of the entry's data after compression, in bytes. See [Compression types](#compression-types). |
| 285 | 1 | Flags | Reserved. Writers set this to `0`; readers ignore it. |
| 286 | 1 | Compression type | See [Compression types](#compression-types). Readers should read this first to know which size field applies. |

Entry sizes: 8 + 261 + 8 + 8 + 1 + 1 = 287.

---

## Payload section

The payload section begins at byte `header_size`, immediately after the ending bytes.

Each blob is stored as:

```
[ 4 bytes: CRC-32 of the blob data ][ blob data ]
```

- The **location** field of an entry points to the first byte of the blob's CRC-32.
- The CRC-32 covers only the blob data, not the CRC field itself. If the entry is compressed, the CRC covers the **compressed** bytes.
- The blob data size is `uncompressed_size` if the entry's compression type is `00`, and `compressed_size` otherwise.
- Readers must verify each blob's CRC and **reject the whole file** on a mismatch.

### Layout rules

- **Gaps:** Padding between blobs is allowed.
- **Order:** Blobs may appear in any order.
- **Shared blobs:** Multiple entries may point to the same blob, but only if their location, size and compression type are all identical.
- **Overlaps:** Any other overlap between blobs (including their 4-byte CRC fields) is an error. Readers and writers must fail loudly.
- **Bounds:** A blob that starts before `header_size` or extends past the end of the file is an error. Readers must fail loudly.

---

## Compression types

| Value | Type | Notes |
|---|---|---|
| `00` | None | Use `uncompressed_size` for all size calculations. Writers set `compressed_size` to `0`. |
| `01` | gzip | gzip format. |
| `02` | LZ4 | LZ4 frame format. |
| `03` | Zstandard | |
| `04` | LZMA | LZMA "alone" format (`.lzma`). |
| `FF` | Custom | Do not use for files meant to be exchanged between unrelated programs. |

### Unsupported or unknown types (per-entry)

If a reader meets a compression type it does not recognize or does not support (including `FF` when it does not know the custom scheme), it must **warn loudly, naming the entry number, skip that entry, and continue with the next entry**.

### Whole-container compression

If the container compression type (header byte 15) is not `00`:

- The entire payload section (everything from byte `header_size` to the end of the file) is compressed as **one stream** with the chosen type.
- Per-entry compression is disabled. **Every entry's compression type must be `00`.** Readers must reject the file if any entry has a different value.
- The header is never compressed.
- Each blob's CRC-32 stays *inside* the compressed stream. Readers verify it after decompression.
- Entry locations are **logical locations**: the offsets the blobs would have if the file were not compressed. Stored locations **never** have `header_size` subtracted. The first possible blob location is `header_size`. To find a blob in the decompressed payload, a reader reads from offset `location - header_size`.
- If the container compression type is not recognized or not supported, the reader must fail loudly, since there is nothing it can skip to.

---

## Container-level flags

| Bit | Mask | Name | Description |
|---|---|---|---|
| 7 | `10000000` | Calculate paths | See below. |
| 0-6 | | Reserved | Writers set these to `0`; readers ignore them. |

### Calculate paths (bit 7)

When this bit is set, only **entry 0** stores a real location. Every later entry's location is calculated by the reader, and the stored value is ignored. Writers must store `0` in those fields.

For entry `n` (where `n >= 1`):

```
location(n) = location(n-1) + size(n-1) + 4
```

- `location(0)` is the stored value, because the calculation needs a starting point.
- `location(n-1)` is itself calculated the same way.
- `size(n-1)` is the previous entry's `uncompressed_size` if its compression type is `00`, and its `compressed_size` otherwise.
- The `+ 4` accounts for the blob's CRC-32. The sum is the location of the next blob's CRC-32.

In this mode, blobs are laid out back to back in entry order, so entries cannot share blobs and there are no gaps.

---

## Pretty names

A pretty name is the path of an entry inside the container.

An **element** is the part of a name between two slashes, or between a slash and the start or end of the name. For example, `docs/readme.txt` has two elements: `docs` and `readme.txt`.

### Encoding

- Names are UTF-8.
- Names are at most **260 bytes**. The 261st byte is the mandatory null terminator, and any unused bytes after it are null padding.
- Writers must normalize names to **Unicode NFC**.
- Names must not contain null characters before the terminator.

### Names must not

- Start with a forward slash.
- Contain an element equal to `.` or `..`.
- Contain empty elements in the middle or at the end (so no `//` and no trailing `/`).

### Comparison and duplicates

- Names are **case-sensitive**: `file` and `FILE` are different names.
- Names are compared as **raw bytes**, with no further normalization by the reader.
- Duplicate names are an error. Writers must fail loudly when creating the file, and readers must fail loudly when reading it.

### Invalid UTF-8

- Writers must never break a UTF-8 codepoint. If a writer meets an invalid or broken sequence, it must fail loudly, discard the name and stop encoding.
- Writers must not truncate a name to fit. A name longer than 260 bytes is an error.
- If a reader finds invalid UTF-8 anyway (which should not happen from a conforming writer), it must warn loudly and attempt a lossy decode.

---

## Metadata

- The metadata section is an XML 1.0 document, encoded in UTF-8 with **no BOM**.
- Its maximum size is **4096 bytes**. Writers must reject XML larger than this.
- `metadata_bytes` is the exact size of the XML in bytes, **not** counting any null terminator.
- `metadata_bytes` may be `0`, meaning there is no metadata section.
- The metadata's absolute position is `header_size - 2 - metadata_bytes`. It ends right before the two ending bytes.

---

## Padding

- Padding sits between the entry table and the metadata section.
- It is strictly optional. Ideally there is none, but writers may use it to align data.
- It may contain any bytes. Readers must ignore its contents.
- Nothing critical may be stored in padding, because future versions may use that space.
- The size is not stored directly. It is derived from `header_size` (see [Header size](#header-size)).

---

## Reader behavior summary

| Condition | Action |
|---|---|
| Magic bytes or ending bytes are wrong | Fail loudly, reject file |
| Version is not `01 00` | Fail loudly, reject file |
| Header CRC-32 mismatch | Reject whole file |
| Blob CRC-32 mismatch | Reject whole file |
| Derived `padding_size` is negative | Fail loudly, reject file |
| `metadata_bytes` is greater than 4096 | Fail loudly, reject file |
| Whole-container compression is set and any entry type is not `00` | Reject file |
| Container compression type unknown or unsupported | Fail loudly |
| Entry compression type unknown or unsupported | Warn loudly with entry number, skip entry, continue |
| Duplicate pretty names | Fail loudly |
| Blobs overlap (other than identical shared blobs) or lie out of bounds | Fail loudly |
| Invalid UTF-8 in a pretty name | Warn loudly, decode lossily |
| Container flag bits 0-6 or entry flags are non-zero | Ignore |
| Padding has non-zero content | Ignore |

---

## Things to consider when using TCCF

- If you compress the whole container and/or set calculate paths, you lose random access. Whole-container compression compresses everything after the header into one giant blob.
- The header is never compressed, so it stays easy to read.
- The maximum header size is about 4 GiB.

---

## License

Copyright (c) 2026 Tac0Lover(sknatsko@gmail.com)

This specification is licensed under the
[Creative Commons Attribution 4.0 International License](https://creativecommons.org/licenses/by/4.0/)
(CC BY 4.0).
