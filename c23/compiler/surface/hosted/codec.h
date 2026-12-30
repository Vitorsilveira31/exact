// game/data/src/codec.rs
#ifndef COMPILER_SURFACE_HOSTED_CODEC_H
#define COMPILER_SURFACE_HOSTED_CODEC_H
#include "envelope.h"
#if __has_include(<string.h>)
#include <string.h>
#endif

// Input and output share the layout, including field tags and section lengths.
struct codec {
    const uint8_t *read;
    uint8_t *write;
    size_t at, size;
    bool failed;
};

static inline uint64_t bits(struct codec *c, uint64_t value, size_t width) {
    if (c->failed || width > c->size - c->at) {
        c->failed = true;
        return 0;
    }
    if (c->read) {
        value = 0;
        for (size_t i = 0; i < width; ++i)
            value |= (uint64_t)c->read[c->at + i] << (8 * i);
    } else if (c->write) {
        for (size_t i = 0; i < width; ++i)
            c->write[c->at + i] = (uint8_t)(value >> (8 * i));
    }
    c->at += width;
    return value;
}

static inline void fixed(struct codec *c, uint64_t value, size_t width) {
    if (bits(c, value, width) != value)
        c->failed = true;
}

static inline void literal(struct codec *c, const char *text) {
    while (*text)
        fixed(c, (uint8_t)*text++, 1);
}

static inline bool flag(struct codec *c, bool value) {
    uint64_t encoded = bits(c, value, 1);
    if (encoded > 1)
        c->failed = true;
    return encoded == 1;
}

static inline void section(struct codec *c, struct hosted_section *part) {
    size_t length = bits(c, part->size, 4);
    if (c->failed || length > c->size - c->at) {
        c->failed = true;
        return;
    }
    if (c->read) {
        part->bytes = c->read + c->at;
        part->size = length;
    } else if (length && c->write) {
        if (!part->bytes) {
            c->failed = true;
            return;
        }
        __builtin_memcpy(c->write + c->at, part->bytes, length);
    }
    c->at += length;
}

static inline uint64_t name_id(const char *name) {
    uint64_t id = UINT64_C(0xcbf29ce484222325);
    while (*name)
        id = (id ^ (uint8_t)*name++) * UINT64_C(0x100000001b3);
    return id;
}

static inline void number(struct codec *c, float *value) {
    uint32_t word;
    __builtin_memcpy(&word, value, sizeof word);
    if ((word & UINT32_C(0x7fffffff)) > UINT32_C(0x7f800000))
        word = UINT32_C(0x7fc00000);
    word = (uint32_t)bits(c, word, 4);
    __builtin_memcpy(value, &word, sizeof word);
}

#endif
