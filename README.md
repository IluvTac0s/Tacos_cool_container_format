# TCCF

**Taco's Cool Container Format**: a container format that stores multiple named blobs in one file, with optional per-entry or whole-container compression, CRC-32 integrity checks, and XML metadata.

## Status

Draft. Version 1 of the specification is written, and feedback is welcome. The reference implementation is not done yet.

## Features

- Little-endian, fixed-size entry table (287 bytes per entry)
- Per-entry compression (gzip, LZ4, Zstandard, LZMA) or whole-container compression
- CRC-32/IEEE checks on the header and on every blob
- Optional "calculate paths" mode for compact, sequential layouts
- Case-sensitive, NFC-normalized UTF-8 names with path-style elements
- Optional XML 1.0 metadata (up to 4096 bytes)

## Specification

Read it here: [docs/format_specification.md](docs/format_specification.md)

## Repository layout

```
docs/   format specification
src/    reference implementation (work in progress)
```

## Feedback

Found an ambiguity, a typo, or a design problem? Please open an issue and quote the section of the spec you mean.

## License

- Specification (`docs/`): [CC BY 4.0](LICENSE-SPEC)
- Code (`src/`): [LGPL-2.1](LICENSE)
