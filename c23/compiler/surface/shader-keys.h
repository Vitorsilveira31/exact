#ifndef EXACT_SHADER_KEYS_H
#define EXACT_SHADER_KEYS_H
#include "../../engine/base.h"

struct shader_selection {
    struct slice name, key;
    uint32_t *words, word_count;
    uint64_t text_digest;
};

// Names and keys borrow the source bytes. On success the cursor points to the platform manifest.
bool shader_keys(const uint8_t **bytes, size_t *length, struct shader_selection **out, uint32_t *count);
void shader_keys_close(struct shader_selection *rows, uint32_t count);
const struct shader_selection *shader_select(const struct shader_selection *rows, uint32_t row_count,
                                             struct slice name, const uint32_t *words, uint32_t count);
#endif
