// game/data/src/codec.rs
#ifndef COMPILER_SURFACE_GAME_HASH_H
#define COMPILER_SURFACE_GAME_HASH_H
#include <stdint.h>

static inline uint64_t game_hash_rotate(uint64_t word, unsigned amount) {
    return (word << amount) | (word >> (64 - amount));
}

static inline void game_hash_round(uint64_t v[4]) {
    v[0] += v[1];
    v[1] = game_hash_rotate(v[1], 13) ^ v[0];
    v[0] = game_hash_rotate(v[0], 32);
    v[2] += v[3];
    v[3] = game_hash_rotate(v[3], 16) ^ v[2];
    v[0] += v[3];
    v[3] = game_hash_rotate(v[3], 21) ^ v[0];
    v[2] += v[1];
    v[1] = game_hash_rotate(v[1], 17) ^ v[2];
    v[2] = game_hash_rotate(v[2], 32);
}

static inline void game_hash_begin(uint64_t v[4]) {
    const uint64_t k0 = UINT64_C(0x61672e7463617865), k1 = UINT64_C(0x31687361682e656d);
    v[0] = k0 ^ UINT64_C(0x736f6d6570736575);
    v[1] = k1 ^ UINT64_C(0x646f72616e646f6d);
    v[2] = k0 ^ UINT64_C(0x6c7967656e657261);
    v[3] = k1 ^ UINT64_C(0x7465646279746573);
}

static inline void game_hash_absorb(uint64_t v[4], uint64_t word) {
    v[3] ^= word;
    game_hash_round(v);
    v[0] ^= word;
}

static inline uint64_t game_hash_finish(uint64_t v[4], uint64_t tail) {
    game_hash_absorb(v, tail);
    v[2] ^= 0xff;
    for (unsigned i = 0; i < 3; ++i)
        game_hash_round(v);
    return v[0] ^ v[1] ^ v[2] ^ v[3];
}
#endif
