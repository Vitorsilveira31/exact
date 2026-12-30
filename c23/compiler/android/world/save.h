#ifndef EXACT_WORLD_SAVE_H
#define EXACT_WORLD_SAVE_H
#include "product.h"

struct world_save {
    int directory;
    uint64_t mount, sequence;
};

// The caller owns the allocated payload of a previous save, if present.
const char *world_save_open(const char *files, struct world_save *writer, uint8_t **previous, size_t *length);
const char *world_save_write(struct world_save *writer, const uint8_t *bytes, size_t length, bool aside);
void world_save_close(struct world_save *writer);
#endif
