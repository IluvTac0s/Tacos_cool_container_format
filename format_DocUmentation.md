# TCCF format

---

This is a format that is designed for containers the name stands for taco’s cool container format  
All multi-byte numbers are Little-endian(unless specified otherwise)  
---

## Basic layout overview:

4 bytes:(d4 43 43 46\) magic header bytes signifies start of file(should remain this sequence when reading/writing)  
2 Bytes: version number(usnigned 16-bit whole int,currently 01 00, no minor versions will be made)  
4 BYTES:header size in bytes(num\_entries\*287+metadata\_bytes+padding+static bytes (4+4+2+4+1+1+2+2+2)) (includes magic bytes to the last end byte)  
4 bytes:crc-32 of header(CRC-32/IEEE ,zeroing this this field, calculated from the magic bytes to the last end byte, it is the eaxact size of header size)  
1 byte:container-level flags(see below)   
1 byte: compression type for whole container(when this is set per-entry compression is disabled,reject any file if this is malformed)  
2 bytes:size of metadata section(lets call it metadata\_bytes, it has a maximum size of 4096\)  
2 bytes:number of entries(lets call it num\_entries)  
num\_entries\*287:data section for entries(see below)  
Padding\_size bytes: padding(used for future expansions, can be padded with anything, just do not store anything critical in here for future versions,comes right before the metadata section, size is calculated from the header size and known values(ideally there should be no padding, but you can use it to align stuff better)))  
Metadata\_bytes bytes:metadata, formatted in xml 1.0(absolute location can be calculated from header\_size-2-metadata\_bytest,)  
Ending bytes:0x92 0xe0(should remain this sequence when reading/writing)  
After this starts teh payload section:  
For every entry, there is a 4-byte crc32 of the blob(which doesn't include the crc32, if compressed, it is teh compressed) at the location called location on disk, followed by the contents of said blob  
---

## Entry layout:

8 bytes:location on disk of crc-32 of entry relative to start(see container-level flags and compression for more info)  
261 bytes: utf-8 encoded string,null-terminated and null-padded, called pretty name(se pretty\_name conventions for use)(should remain this sequence when reading/writing)  
8 bytes:uncompressed size of section  
8 bytes:compressed size of section(see compression types below)  
1 byte:flags for future use  
1 byte:compression type(see compression types below for more info, you should read this first to see if you are using compressed size or uncompressed size for calculations)

---

## Compression type reference:

00:none(use uncompressed\_size for calculations and set compressed\_size to zero)  
01:gzip format  
02: lz4 frame  
03:zstd  
04:lzma alone  
FF:custom(do not use this for any files that are meant to move in between unrelated programs)  
When whole container is compressed, the location on disk is considered as logical location on where files would have been(DO NOT SUBTRACT HEADER SIZE, you should add header\_size when writing the blob) if the document was uncompressed, the header never gets compressed so it’s easy to access, 

---

## Container-level flags

Bit 7(10000000) is called calculate paths, when this is set every entry except entry 0 has its location set to null, their location is calculated from: previous\_location+previous\_size+4, thats where the crc-32 of the payload lives,followed by teh payload  
Previous location is calculated the same way  
Previous\_size for anything with compression type 00 of the previous entry is teh uncompressed\_size, of the previous entry  
Previous\_size for anything with compression type of the previous entry that is NOT 00 is teh compressed\_size, of the previous entry is used, entry zero’s location is kept because we need a starting point of calculation

---

## Pretty name guide

Element:a thing that's either, in between slashes or in between a slash and start/end   
Names MAY NOT:

* start with a forward slash  
* May not contain null characters before teh end  
* contain elements: . Or ..  
* Contain empty elements at the end or in the middle 

Names are:

* case-sensitive(aka file is not teh same as FILE)

Duplicate file names: fail loudly when making the file, and fail loudly when reading

## ---

 Things to consider when using

If you compress the entire disk and/or set  calculate paths, you lose random access, and you compress everything form header end and below  
When whole-container is compressed, the crc32 of each blob remains inside the compressed blob)  
Maximum size of header is about 4GiB  
whole-container compression,compresses the entire blob at once into a giant blob.  
when writing pretty\_name codepoints must never be broken, if a broken utf-8 codepoint is reached, mention it loudly, and attempt lossy decoding(note:this shouldnt happen as writers will be told to fail loudly and discard the name and stop encoding)  
Writers should Reject any xml higher than 4096 bytes, and also should set the size to the exact xml size without null-termination, xml should be utf-8 and contain no BOM  
Padding is strictly optional, and is for the ease of use for developers  
