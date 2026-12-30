#ifndef EXACT_SURFACE_HOSTED_DIGEST_H
#define EXACT_SURFACE_HOSTED_DIGEST_H
#include "../game-hash.h"
#include "codec.h"

// game/core/src/save.rs. Hash rows before compression. Column roots depend on
// entity indices, but the layout of pages and the heap order of events do not.
struct digest {
    uint64_t state[4], tail, length;
};

static inline struct digest begin_digest(void) {
    struct digest d = {};
    game_hash_begin(d.state);
    return d;
}

static inline void add_word(struct digest *d, uint64_t value) {
    unsigned shift = (unsigned)(d->length & 7) * 8;
    game_hash_absorb(d->state, d->tail | (value << shift));
    d->tail = shift ? value >> (64 - shift) : 0;
    d->length += 8;
}

static inline void add_bytes(struct digest *d, const uint8_t *bytes, size_t length) {
    for (size_t i = 0; i < length; ++i) {
        unsigned shift = (unsigned)(d->length & 7) * 8;
        d->tail |= (uint64_t)bytes[i] << shift;
        ++d->length;
        if (shift == 56) {
            game_hash_absorb(d->state, d->tail);
            d->tail = 0;
        }
    }
}

static inline uint64_t finish_digest(struct digest *d) {
    return game_hash_finish(d->state, d->tail | (d->length << 56));
}

static inline uint64_t row_hash(uint64_t prefix, const uint8_t *bytes, size_t length) {
    struct digest h = begin_digest();
    add_word(&h, prefix);
    add_bytes(&h, bytes, length);
    return finish_digest(&h);
}

static inline uint64_t column_root(const char *name, uint64_t sum) {
    if (!sum)
        return 0;
    struct digest h = begin_digest();
    add_word(&h, name_id(name));
    add_word(&h, sum);
    return finish_digest(&h);
}

#endif
