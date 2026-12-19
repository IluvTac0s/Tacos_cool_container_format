#ifndef TCCF_H
#define TCCF_H
#include <stdint.h>
typedef struct TCCF_Payload{
  uint32_t crc;
  uint8_t *data;
  uint64_t data_size;
  uint8_t runtime_flags;//for checking if paylaod is already compressed
}TCCF_Payload;
enum Compression_Type{
      COMPRESSION_NONE = 0,
    COMPRESSION_GZIP = 1,
    COMPRESSION_LZ4 = 2,
    COMPRESSION_ZSTD = 3,
    COMPRESSION_LZMA = 4,
    COMPRESSION_CUSTOM = 255
};

typedef struct TCCF_Entry{
  uint64_t location;
  unsigned char pretty_name[51];
  uint64_t uncompressed_size;
  uint64_t compressed_size;
  uint8_t flags;
  uint8_t compression_type;
  TCCF_Payload payload;
  //todo:add compression
}TCCF_Entry;
typedef struct TCCF_File{
  //todo add a compression type
  uint16_t version;
  uint32_t header_crc;
  uint32_t header_size;
  uint8_t compression_type;
  uint8_t container_flags;
  uint16_t metadata_size;    
  uint16_t num_entries;
  TCCF_Entry *entries;
  unsigned char *metadata;
  uint8_t runtime_container_flags;//so at runtime we can know if crc32 was calculated or not yet
}TCCF_File;

// Returns a new TCCF_File, or NULL on failure.
TCCF_File *TCCF_Create(uint16_t version);

// Returns a loaded TCCF_File, or NULL on failure.
TCCF_File *TCCF_Read(const char *path);

// Returns 0 on success, non-zero on failure.
int TCCF_AddEntry(TCCF_File *file,const TCCF_Entry *entry);

// Returns 0 on success, non-zero on failure.
int TCCF_Write(TCCF_File *file, const char *path);

//free memory resources 
void TCCF_Free(TCCF_File *file);

//todo:create functions to a: add a payload to an entry, b:open payload from file and c: make write write teh paylaods, as well as a function to calculate crc's
#endif
