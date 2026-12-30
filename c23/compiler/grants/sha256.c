// grants/src/sha256.rs
#include "grants.h"

static const uint32_t H0_1[] = {
    1779033703, 3144134277u, 1013904242, 2773480762u, 1359893119, 2600822924u, 528734635, 1541459225,
};
static const struct u32_list H0 = {(void *)H0_1, 8, 0};
static const uint32_t K_1[] = {
    1116352408,  1899447441,  3049323471u, 3921009573u, 961987163,   1508970993,  2453635748u, 2870763221u,
    3624381080u, 310598401,   607225278,   1426881987,  1925078388,  2162078206u, 2614888103u, 3248222580u,
    3835390401u, 4022224774u, 264347078,   604807628,   770255983,   1249150122,  1555081692,  1996064986,
    2554220882u, 2821834349u, 2952996808u, 3210313671u, 3336571891u, 3584528711u, 113926993,   338241895,
    666307205,   773529912,   1294757372,  1396182291,  1695183700,  1986661051,  2177026350u, 2456956037u,
    2730485921u, 2820302411u, 3259730800u, 3345764771u, 3516065817u, 3600352804u, 4094571909u, 275423344,
    430227734,   506948616,   659060556,   883997877,   958139571,   1322822218,  1537002063,  1747873779,
    1955562222,  2024104815,  2227730452u, 2361852424u, 2428436474u, 2756734187u, 3204031479u, 3329325298u,
};
const struct u32_list K = {(void *)K_1, 64, 0};

static void grants_sha256_update_len_bytes(struct grants_sha256 *self, struct u8_list data);

static uint32_t rotate_right32(uint32_t x, unsigned n) {
    return (x >> n) | (x << (32 - n));
}

// sha256.rs:38-45
struct grants_sha256 grants_sha256_new(void) {
    struct grants_sha256 self = {};
    for (uint32_t i = 0; i < 8; i++)
        self.state.at[i] = H0.at[i];
    return self;
}

// sha256.rs:47-71
void grants_sha256_update(struct grants_sha256 *self, struct u8_list data) {
    const uint8_t *bytes = data.at;
    size_t left = data.count;
    self->total_bytes += left;
    if (self->buf_len > 0) {
        size_t take = 64 - self->buf_len;
        if (left < take)
            take = left;
        for (size_t i = 0; i < take; i++)
            self->buf.at[self->buf_len + i] = bytes[i];
        self->buf_len += take;
        bytes += take;
        left -= take;
        if (self->buf_len == 64) {
            struct u8_x64 block = self->buf;
            sha256_compress(&self->state, &block);
            self->buf_len = 0;
        }
    }
    while (left >= 64) {
        struct u8_x64 block = {};
        for (size_t i = 0; i < 64; i++)
            block.at[i] = bytes[i];
        sha256_compress(&self->state, &block);
        bytes += 64;
        left -= 64;
    }
    if (left > 0) {
        for (size_t i = 0; i < left; i++)
            self->buf.at[i] = bytes[i];
        self->buf_len = left;
    }
}

// sha256.rs:74-77
// Domain-separated length-prefixed update preventing concatenation ambiguity.
static void grants_sha256_update_len_bytes(struct grants_sha256 *self, struct u8_list data) {
    grants_sha256_update_u64(self, data.count);
    grants_sha256_update(self, data);
}

// sha256.rs:79-81
void grants_sha256_update_str(struct grants_sha256 *self, struct slice s) {
    grants_sha256_update_len_bytes(self, (struct u8_list){(uint8_t *)s.at, s.length, s.length});
}

// sha256.rs:83-85
void grants_sha256_update_u64(struct grants_sha256 *self, uint64_t v) {
    uint8_t bytes[8];
    for (uint32_t i = 0; i < 8; i++)
        bytes[i] = (uint8_t)(v >> (8 * i));
    grants_sha256_update(self, (struct u8_list){bytes, 8, 8});
}

// sha256.rs:87-106
struct u8_x32 grants_sha256_finalize(struct grants_sha256 self) {
    uint64_t total_bits = self.total_bytes * 8;
    self.buf.at[self.buf_len] = 0x80;
    self.buf_len++;
    if (self.buf_len > 56) {
        for (size_t i = self.buf_len; i < 64; i++)
            self.buf.at[i] = 0;
        sha256_compress(&self.state, &self.buf);
        self.buf_len = 0;
    }
    for (size_t i = self.buf_len; i < 56; i++)
        self.buf.at[i] = 0;
    for (uint32_t i = 0; i < 8; i++)
        self.buf.at[56 + i] = (uint8_t)(total_bits >> (56 - 8 * i));
    sha256_compress(&self.state, &self.buf);
    struct u8_x32 out = {};
    for (uint32_t i = 0; i < 8; i++) {
        for (uint32_t j = 0; j < 4; j++)
            out.at[i * 4 + j] = (uint8_t)(self.state.at[i] >> (24 - 8 * j));
    }
    return out;
}

// sha256.rs:109-157
void sha256_compress(struct u32_x8 *state, const struct u8_x64 *block) {
    uint32_t w[64] = {};
    for (uint32_t i = 0; i < 16; i++) {
        w[i] = (uint32_t)block->at[i * 4] << 24 | (uint32_t)block->at[i * 4 + 1] << 16
               | (uint32_t)block->at[i * 4 + 2] << 8 | (uint32_t)block->at[i * 4 + 3];
    }
    for (uint32_t i = 16; i < 64; i++) {
        uint32_t s0 = rotate_right32(w[i - 15], 7) ^ rotate_right32(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = rotate_right32(w[i - 2], 17) ^ rotate_right32(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = state->at[0];
    uint32_t b = state->at[1];
    uint32_t c = state->at[2];
    uint32_t d = state->at[3];
    uint32_t e = state->at[4];
    uint32_t f = state->at[5];
    uint32_t g = state->at[6];
    uint32_t h = state->at[7];
    for (uint32_t i = 0; i < 64; i++) {
        uint32_t s1 = rotate_right32(e, 6) ^ rotate_right32(e, 11) ^ rotate_right32(e, 25);
        uint32_t ch = (e & f) ^ (~e & g);
        uint32_t temp1 = h + s1 + ch + K.at[i] + w[i];
        uint32_t s0 = rotate_right32(a, 2) ^ rotate_right32(a, 13) ^ rotate_right32(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t temp2 = s0 + maj;

        h = g;
        g = f;
        f = e;
        e = d + temp1;
        d = c;
        c = b;
        b = a;
        a = temp1 + temp2;
    }
    state->at[0] += a;
    state->at[1] += b;
    state->at[2] += c;
    state->at[3] += d;
    state->at[4] += e;
    state->at[5] += f;
    state->at[6] += g;
    state->at[7] += h;
}

// sha256.rs:160-164
struct u8_x32 grants_sha256_sha256(struct u8_list data) {
    struct grants_sha256 h = grants_sha256_new();
    grants_sha256_update(&h, data);
    return grants_sha256_finalize(h);
}
