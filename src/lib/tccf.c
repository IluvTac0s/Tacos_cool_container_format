#include <stdlib.h>
#include <string.h>
#include "tccf.h"

TCCF_File *TCCF_Create(uint16_t version)
{
    TCCF_File *file = calloc(1, sizeof(TCCF_File));

    if (file == NULL) {
        return NULL;
    }

    file->version = version;
    if (version != 1) {
    return NULL;
}
    return file;
}

void TCCF_Free(TCCF_File *file)
{
    if (file == NULL) {
        return;
    }

    for (uint16_t i = 0; i < file->num_entries; i++) {
        free(file->entries[i].payload.data);
    }

    free(file->entries);
    free(file->metadata);
    free(file);
}
