// SHA-256 as FIPS 180-4 defines it, and the lower-case hexadecimal text of bytes.
#include "outside.h"
#include "base.h"

static const uint32_t ROUND_CONSTANTS[64] = {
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

static uint32_t load_big(const uint8_t *at) {
    return (uint32_t)at[0] << 24 | (uint32_t)at[1] << 16 | (uint32_t)at[2] << 8 | at[3];
}

static void store_big(uint8_t *at, uint32_t x) {
    at[0] = (uint8_t)(x >> 24);
    at[1] = (uint8_t)(x >> 16);
    at[2] = (uint8_t)(x >> 8);
    at[3] = (uint8_t)x;
}

// Mixes one block of 64 bytes into the state.
static void compress(struct sha256 *h, const uint8_t *block) {
    uint32_t w[64];
    for (unsigned t = 0; t < 16; t++)
        w[t] = load_big(block + 4 * t);
    for (unsigned t = 16; t < 64; t++) {
        uint32_t s0 = rotate_right(w[t - 15], 7) ^ rotate_right(w[t - 15], 18) ^ (w[t - 15] >> 3);
        uint32_t s1 = rotate_right(w[t - 2], 17) ^ rotate_right(w[t - 2], 19) ^ (w[t - 2] >> 10);
        w[t] = s1 + w[t - 7] + s0 + w[t - 16];
    }
    uint32_t a = h->state[0], b = h->state[1], c = h->state[2], d = h->state[3];
    uint32_t e = h->state[4], f = h->state[5], g = h->state[6], k = h->state[7];
    for (unsigned t = 0; t < 64; t++) {
        uint32_t big1 = rotate_right(e, 6) ^ rotate_right(e, 11) ^ rotate_right(e, 25);
        uint32_t choose = (e & f) ^ (~e & g);
        uint32_t temp1 = k + big1 + choose + ROUND_CONSTANTS[t] + w[t];
        uint32_t big0 = rotate_right(a, 2) ^ rotate_right(a, 13) ^ rotate_right(a, 22);
        uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
        uint32_t temp2 = big0 + majority;
        k = g;
        g = f;
        f = e;
        e = d + temp1;
        d = c;
        c = b;
        b = a;
        a = temp1 + temp2;
    }
    h->state[0] += a;
    h->state[1] += b;
    h->state[2] += c;
    h->state[3] += d;
    h->state[4] += e;
    h->state[5] += f;
    h->state[6] += g;
    h->state[7] += k;
}

static void copy_bytes(void *to, const void *from, uint32_t count) {
    if (count) memcpy(to, from, count);
}

struct sha256 sha256_start(void) {
    static const uint32_t initial[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                        0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    struct sha256 h = {};
    copy_bytes(h.state, initial, sizeof initial);
    return h;
}

void sha256_add(struct sha256 *h, struct slice bytes) {
    uint32_t used = (uint32_t)(h->size % 64);
    uint32_t offset = 0;
    h->size += bytes.length;
    if (used) {
        uint32_t take = bytes.length < 64 - used ? bytes.length : 64 - used;
        copy_bytes(h->block + used, bytes.at, take);
        used += take;
        offset = take;
        if (used < 64) return;
        compress(h, h->block);
    }
    for (; bytes.length - offset >= 64; offset += 64)
        compress(h, (const uint8_t *)bytes.at + offset);
    copy_bytes(h->block, bytes.at + offset, bytes.length - offset);
}

struct u8_x32 sha256_finish(struct sha256 *h) {
    struct sha256 rest = *h;
    uint64_t bits = rest.size * 8;
    uint32_t used = (uint32_t)(rest.size % 64);
    // Padding: one bit set, zeros, then the length in bits, ending on a block boundary.
    uint8_t tail[128] = {0x80};
    uint32_t zeros_end = used < 56 ? 56 : 120;
    uint32_t count = zeros_end - used;
    for (unsigned i = 0; i < 8; i++)
        tail[count + i] = (uint8_t)(bits >> (56 - 8 * i));
    sha256_add(&rest, (struct slice){(const char *)tail, count + 8});
    struct u8_x32 digest = {};
    for (unsigned i = 0; i < 8; i++)
        store_big(digest.at + 4 * i, rest.state[i]);
    return digest;
}

struct u8_x32 sha256(struct slice bytes) {
    struct sha256 h = sha256_start();
    sha256_add(&h, bytes);
    return sha256_finish(&h);
}

struct slice hex_text(const uint8_t *bytes, size_t count) {
    static const char digits[] = "0123456789abcdef";
    if (!count) return TEXT("");
    char *text = allocate(2 * count);
    for (size_t i = 0; i < count; i++) {
        text[2 * i] = digits[bytes[i] >> 4];
        text[2 * i + 1] = digits[bytes[i] & 15];
    }
    return (struct slice){text, (uint32_t)(2 * count)};
}
