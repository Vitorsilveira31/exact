// engine/core/src/sha256.rs
#include "core.h"

static const uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

static uint32_t rotate_right(uint32_t x, unsigned n) {
    return (x >> n) | (x << (32 - n));
}

// Mixes one 64-byte block into the hash state `h`.
static void sha256_block(uint32_t h[8], const uint8_t *chunk) {
    uint32_t w[64] = {};
    for (int i = 0; i < 16; i++)
        w[i] = ((uint32_t)chunk[4 * i] << 24) | ((uint32_t)chunk[4 * i + 1] << 16)
               | ((uint32_t)chunk[4 * i + 2] << 8) | chunk[4 * i + 3];
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = rotate_right(w[i - 15], 7) ^ rotate_right(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = rotate_right(w[i - 2], 17) ^ rotate_right(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; i++) {
        uint32_t s1 = rotate_right(e, 6) ^ rotate_right(e, 11) ^ rotate_right(e, 25);
        uint32_t ch = (e & f) ^ (~e & g);
        uint32_t temp1 = hh + s1 + ch + K[i] + w[i];
        uint32_t s0 = rotate_right(a, 2) ^ rotate_right(a, 13) ^ rotate_right(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t temp2 = s0 + maj;
        hh = g;
        g = f;
        f = e;
        e = d + temp1;
        d = c;
        c = b;
        b = a;
        a = temp1 + temp2;
    }
    const uint32_t state[8] = {a, b, c, d, e, f, g, hh};
    for (int i = 0; i < 8; i++)
        h[i] += state[i];
}

// sha256.rs:2-69
struct u8_x32 core_sha256_sha256(struct u8_list data) {
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                     0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    uint32_t full = data.count / 64;
    uint32_t tail = data.count % 64;
    uint8_t padding[128] = {};
    for (uint32_t i = 0; i < tail; i++)
        padding[i] = data.at[full * 64 + i];
    padding[tail] = 0x80;
    size_t end = tail < 56 ? 64 : 128;
    uint64_t bits = (uint64_t)data.count * 8;
    for (int i = 0; i < 8; i++)
        padding[end - 8 + i] = (uint8_t)(bits >> (56 - 8 * i));
    for (uint32_t i = 0; i < full; i++)
        sha256_block(h, data.at + i * 64);
    for (size_t i = 0; i < end; i += 64)
        sha256_block(h, padding + i);
    struct u8_x32 out = {};
    for (int i = 0; i < 8; i++)
        for (int j = 0; j < 4; j++)
            out.at[i * 4 + j] = (uint8_t)(h[i] >> (24 - 8 * j));
    return out;
}
