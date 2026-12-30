#ifndef EXACT_SHADER_READER_H
#define EXACT_SHADER_READER_H
#include "../../engine/base.h"
#include <stdlib.h>

struct bundle_reader {
    struct slice rest;
    bool failed;
};

static inline struct slice take_bytes(struct bundle_reader *r, uint64_t n) {
    if (r->failed || n > r->rest.length) {
        r->failed = true;
        return (struct slice){};
    }
    struct slice result = {r->rest.at, (uint32_t)n};
    r->rest.at += n;
    r->rest.length -= (uint32_t)n;
    return result;
}

static inline uint64_t take_number(struct bundle_reader *r, unsigned width) {
    struct slice raw = take_bytes(r, width);
    uint64_t value = 0;
    for (unsigned i = 0; i < raw.length; i++)
        value |= (uint64_t)(uint8_t)raw.at[i] << (8 * i);
    return value;
}

static inline struct slice take_text(struct bundle_reader *r, unsigned width) {
    struct slice text = take_bytes(r, take_number(r, width));
    if (!r->failed && !valid_utf8(text.at, text.length))
        r->failed = true;
    return text;
}

// List lengths are u64 except in the leading selection table. Check the minimum
// wire size before allocating, even when the destination element is much larger.
static inline void *array_for(struct bundle_reader *r, unsigned width, size_t minimum, size_t size,
                              uint32_t *count) {
    uint64_t n = take_number(r, width);
    if (!n)
        return nullptr;
    if (n <= r->rest.length / minimum) {
        void *items = calloc((size_t)n, size);
        if (items) {
            *count = (uint32_t)n;
            return items;
        }
    }
    r->failed = true;
    return nullptr;
}

static inline uint32_t *take_words(struct bundle_reader *r, unsigned width, uint32_t *count) {
    uint32_t *words = array_for(r, width, 4, sizeof *words, count);
    for (uint32_t i = 0; i < *count; i++)
        words[i] = (uint32_t)take_number(r, 4);
    return words;
}

#endif
