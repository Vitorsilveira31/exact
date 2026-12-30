// SHA-1 (FIPS 180-4), SHA-384 and SHA-512 (FIPS 180-4, §6.4 and §6.5) and base64 (RFC 4648), as the sha1,
// sha2 and base64 crates give them.
#include "base.h"
#include "command.h"

static const uint64_t ROUND_CONSTANTS[80] = {
    0x428a2f98d728ae22, 0x7137449123ef65cd, 0xb5c0fbcfec4d3b2f, 0xe9b5dba58189dbbc, 0x3956c25bf348b538,
    0x59f111f1b605d019, 0x923f82a4af194f9b, 0xab1c5ed5da6d8118, 0xd807aa98a3030242, 0x12835b0145706fbe,
    0x243185be4ee4b28c, 0x550c7dc3d5ffb4e2, 0x72be5d74f27b896f, 0x80deb1fe3b1696b1, 0x9bdc06a725c71235,
    0xc19bf174cf692694, 0xe49b69c19ef14ad2, 0xefbe4786384f25e3, 0x0fc19dc68b8cd5b5, 0x240ca1cc77ac9c65,
    0x2de92c6f592b0275, 0x4a7484aa6ea6e483, 0x5cb0a9dcbd41fbd4, 0x76f988da831153b5, 0x983e5152ee66dfab,
    0xa831c66d2db43210, 0xb00327c898fb213f, 0xbf597fc7beef0ee4, 0xc6e00bf33da88fc2, 0xd5a79147930aa725,
    0x06ca6351e003826f, 0x142929670a0e6e70, 0x27b70a8546d22ffc, 0x2e1b21385c26c926, 0x4d2c6dfc5ac42aed,
    0x53380d139d95b3df, 0x650a73548baf63de, 0x766a0abb3c77b2a8, 0x81c2c92e47edaee6, 0x92722c851482353b,
    0xa2bfe8a14cf10364, 0xa81a664bbc423001, 0xc24b8b70d0f89791, 0xc76c51a30654be30, 0xd192e819d6ef5218,
    0xd69906245565a910, 0xf40e35855771202a, 0x106aa07032bbd1b8, 0x19a4c116b8d2d0c8, 0x1e376c085141ab53,
    0x2748774cdf8eeb99, 0x34b0bcb5e19b48a8, 0x391c0cb3c5c95a63, 0x4ed8aa4ae3418acb, 0x5b9cca4f7763e373,
    0x682e6ff3d6b2b8a3, 0x748f82ee5defb2fc, 0x78a5636f43172f60, 0x84c87814a1f0ab72, 0x8cc702081a6439ec,
    0x90befffa23631e28, 0xa4506cebde82bde9, 0xbef9a3f7b2c67915, 0xc67178f2e372532b, 0xca273eceea26619c,
    0xd186b8c721c0c207, 0xeada7dd6cde0eb1e, 0xf57d4f7fee6ed178, 0x06f067aa72176fba, 0x0a637dc5a2c898a6,
    0x113f9804bef90dae, 0x1b710b35131c471b, 0x28db77f523047d84, 0x32caab7b40c72493, 0x3c9ebe0a15c9bebc,
    0x431d67c49c100d4c, 0x4cc5d4becb3e42b6, 0x597f299cfc657e2a, 0x5fcb6fab3ad6faec, 0x6c44198c4a475817,
};

static uint64_t rotate_right64(uint64_t x, unsigned n) {
    return (x >> n) | (x << (64 - n));
}

static uint32_t rotate_left32(uint32_t x, unsigned n) {
    return (x << n) | (x >> (32 - n));
}

static uint64_t load_big64(const uint8_t *at) {
    uint64_t x = 0;
    for (unsigned i = 0; i < 8; i++)
        x = x << 8 | at[i];
    return x;
}

static void store_big64(uint8_t *at, uint64_t x) {
    for (unsigned i = 0; i < 8; i++)
        at[i] = (uint8_t)(x >> (56 - 8 * i));
}

static uint32_t load_big32(const uint8_t *at) {
    return (uint32_t)at[0] << 24 | (uint32_t)at[1] << 16 | (uint32_t)at[2] << 8 | at[3];
}

static void store_big32(uint8_t *at, uint32_t x) {
    for (unsigned i = 0; i < 4; i++)
        at[i] = (uint8_t)(x >> (24 - 8 * i));
}

static void copy_bytes(void *to, const void *from, uint32_t count) {
    if (count) memcpy(to, from, count);
}

// ---- SHA-1 ----------------------------------------------------------------------------------------------

struct sha1_state {
    uint32_t state[5];
    uint64_t size;
    uint8_t block[64];
};

// Mixes one block of 64 bytes into the state.
static void sha1_compress(struct sha1_state *h, const uint8_t *block) {
    uint32_t w[80];
    for (unsigned t = 0; t < 16; t++)
        w[t] = load_big32(block + 4 * t);
    for (unsigned t = 16; t < 80; t++)
        w[t] = rotate_left32(w[t - 3] ^ w[t - 8] ^ w[t - 14] ^ w[t - 16], 1);
    uint32_t a = h->state[0], b = h->state[1], c = h->state[2], d = h->state[3], e = h->state[4];
    for (unsigned t = 0; t < 80; t++) {
        uint32_t f, k;
        if (t < 20) {
            f = (b & c) | (~b & d);
            k = 0x5a827999;
        } else if (t < 40) {
            f = b ^ c ^ d;
            k = 0x6ed9eba1;
        } else if (t < 60) {
            f = (b & c) | (b & d) | (c & d);
            k = 0x8f1bbcdc;
        } else {
            f = b ^ c ^ d;
            k = 0xca62c1d6;
        }
        uint32_t temp = rotate_left32(a, 5) + f + e + k + w[t];
        e = d;
        d = c;
        c = rotate_left32(b, 30);
        b = a;
        a = temp;
    }
    h->state[0] += a;
    h->state[1] += b;
    h->state[2] += c;
    h->state[3] += d;
    h->state[4] += e;
}

static struct sha1_state sha1_start(void) {
    static const uint32_t initial[5] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0};
    struct sha1_state h = {};
    copy_bytes(h.state, initial, sizeof initial);
    return h;
}

static void sha1_add(struct sha1_state *h, struct slice bytes) {
    uint32_t used = (uint32_t)(h->size % 64);
    uint32_t offset = 0;
    h->size += bytes.length;
    if (used) {
        uint32_t take = bytes.length < 64 - used ? bytes.length : 64 - used;
        copy_bytes(h->block + used, bytes.at, take);
        used += take;
        offset = take;
        if (used < 64) return;
        sha1_compress(h, h->block);
    }
    for (; bytes.length - offset >= 64; offset += 64)
        sha1_compress(h, (const uint8_t *)bytes.at + offset);
    copy_bytes(h->block, bytes.at + offset, bytes.length - offset);
}

static void sha1_finish(const struct sha1_state *h, uint8_t out[20]) {
    struct sha1_state rest = *h;
    uint64_t bits = rest.size * 8;
    uint32_t used = (uint32_t)(rest.size % 64);
    // Padding: one bit set, zeros, then the length in bits, ending on a block boundary.
    uint8_t tail[128] = {0x80};
    uint32_t zeros_end = used < 56 ? 56 : 120;
    uint32_t count = zeros_end - used;
    store_big64(tail + count, bits);
    sha1_add(&rest, (struct slice){(const char *)tail, count + 8});
    for (unsigned i = 0; i < 5; i++)
        store_big32(out + 4 * i, rest.state[i]);
}

void sha1(struct slice bytes, uint8_t out[20]) {
    struct sha1_state h = sha1_start();
    sha1_add(&h, bytes);
    sha1_finish(&h, out);
}

// ---- SHA-384 and SHA-512 ----------------------------------------------------------------------------------

struct sha512_state {
    uint64_t state[8];
    uint64_t size;
    uint8_t block[128];
};

// Mixes one block of 128 bytes into the state.
static void sha512_compress(struct sha512_state *h, const uint8_t *block) {
    uint64_t w[80];
    for (unsigned t = 0; t < 16; t++)
        w[t] = load_big64(block + 8 * t);
    for (unsigned t = 16; t < 80; t++) {
        uint64_t s0 = rotate_right64(w[t - 15], 1) ^ rotate_right64(w[t - 15], 8) ^ (w[t - 15] >> 7);
        uint64_t s1 = rotate_right64(w[t - 2], 19) ^ rotate_right64(w[t - 2], 61) ^ (w[t - 2] >> 6);
        w[t] = s1 + w[t - 7] + s0 + w[t - 16];
    }
    uint64_t a = h->state[0], b = h->state[1], c = h->state[2], d = h->state[3];
    uint64_t e = h->state[4], f = h->state[5], g = h->state[6], k = h->state[7];
    for (unsigned t = 0; t < 80; t++) {
        uint64_t big1 = rotate_right64(e, 14) ^ rotate_right64(e, 18) ^ rotate_right64(e, 41);
        uint64_t choose = (e & f) ^ (~e & g);
        uint64_t temp1 = k + big1 + choose + ROUND_CONSTANTS[t] + w[t];
        uint64_t big0 = rotate_right64(a, 28) ^ rotate_right64(a, 34) ^ rotate_right64(a, 39);
        uint64_t majority = (a & b) ^ (a & c) ^ (b & c);
        uint64_t temp2 = big0 + majority;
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

// FIPS 180-4 §5.3.4 and §5.3.5: the first 64 bits of the fractional parts of the square roots of the first
// eight primes (SHA-512), and of the ninth to sixteenth primes (SHA-384).
static struct sha512_state sha512_start(bool is_384) {
    static const uint64_t initial_512[8] = {0x6a09e667f3bcc908, 0xbb67ae8584caa73b, 0x3c6ef372fe94f82b,
                                            0xa54ff53a5f1d36f1, 0x510e527fade682d1, 0x9b05688c2b3e6c1f,
                                            0x1f83d9abfb41bd6b, 0x5be0cd19137e2179};
    static const uint64_t initial_384[8] = {0xcbbb9d5dc1059ed8, 0x629a292a367cd507, 0x9159015a3070dd17,
                                            0x152fecd8f70e5939, 0x67332667ffc00b31, 0x8eb44a8768581511,
                                            0xdb0c2e0d64f98fa7, 0x47b5481dbefa4fa4};
    struct sha512_state h = {};
    copy_bytes(h.state, is_384 ? initial_384 : initial_512, sizeof h.state);
    return h;
}

static void sha512_add(struct sha512_state *h, struct slice bytes) {
    uint32_t used = (uint32_t)(h->size % 128);
    uint32_t offset = 0;
    h->size += bytes.length;
    if (used) {
        uint32_t take = bytes.length < 128 - used ? bytes.length : 128 - used;
        copy_bytes(h->block + used, bytes.at, take);
        used += take;
        offset = take;
        if (used < 128) return;
        sha512_compress(h, h->block);
    }
    for (; bytes.length - offset >= 128; offset += 128)
        sha512_compress(h, (const uint8_t *)bytes.at + offset);
    copy_bytes(h->block, bytes.at + offset, bytes.length - offset);
}

// Writes the first `count` bytes of the digest, 48 for SHA-384 and 64 for SHA-512.
static void sha512_finish(const struct sha512_state *h, uint8_t *out, uint32_t count) {
    struct sha512_state rest = *h;
    uint64_t bits = rest.size * 8;
    uint64_t bits_high = rest.size >> 61;
    uint32_t used = (uint32_t)(rest.size % 128);
    // Padding: one bit set, zeros, then the 128-bit length, ending on a block boundary.
    uint8_t tail[256] = {0x80};
    uint32_t zeros_end = used < 112 ? 112 : 240;
    uint32_t zeros = zeros_end - used;
    store_big64(tail + zeros, bits_high);
    store_big64(tail + zeros + 8, bits);
    sha512_add(&rest, (struct slice){(const char *)tail, zeros + 16});
    uint8_t digest[64];
    for (unsigned i = 0; i < 8; i++)
        store_big64(digest + 8 * i, rest.state[i]);
    copy_bytes(out, digest, count);
}

void sha384(struct slice bytes, uint8_t out[48]) {
    struct sha512_state h = sha512_start(true);
    sha512_add(&h, bytes);
    sha512_finish(&h, out, 48);
}

void sha512(struct slice bytes, uint8_t out[64]) {
    struct sha512_state h = sha512_start(false);
    sha512_add(&h, bytes);
    sha512_finish(&h, out, 64);
}

void sha512_parts(const struct slice *parts, uint32_t count, uint8_t out[64]) {
    struct sha512_state h = sha512_start(false);
    for (uint32_t i = 0; i < count; i++)
        sha512_add(&h, parts[i]);
    sha512_finish(&h, out, 64);
}

// ---- base64 -------------------------------------------------------------------------------------------------

static bool is_web(enum base64_form form) {
    return form == BASE64_WEB || form == BASE64_WEB_BARE;
}

static bool is_padded(enum base64_form form) {
    return form == BASE64_STANDARD || form == BASE64_WEB;
}

// The symbol of a six-bit value: `+` and `/`, or `-` and `_` for the web alphabet.
static uint8_t symbol_of(enum base64_form form, uint32_t value) {
    if (value < 26) return (uint8_t)('A' + value);
    if (value < 52) return (uint8_t)('a' + value - 26);
    if (value < 62) return (uint8_t)('0' + value - 52);
    if (value == 62) return is_web(form) ? '-' : '+';
    return is_web(form) ? '_' : '/';
}

// The value of a symbol, or -1 for a byte that the alphabet does not have.
static int value_of(enum base64_form form, uint8_t symbol) {
    if (symbol >= 'A' && symbol <= 'Z') return symbol - 'A';
    if (symbol >= 'a' && symbol <= 'z') return symbol - 'a' + 26;
    if (symbol >= '0' && symbol <= '9') return symbol - '0' + 52;
    if (symbol == (is_web(form) ? '-' : '+')) return 62;
    if (symbol == (is_web(form) ? '_' : '/')) return 63;
    return -1;
}

struct slice base64_text(struct slice bytes, enum base64_form form) {
    uint32_t rest = bytes.length % 3;
    uint32_t length = bytes.length / 3 * 4 + (rest ? (is_padded(form) ? 4 : rest + 1) : 0);
    if (!length) return TEXT("");
    uint8_t *text = allocate(length);
    const uint8_t *in = (const uint8_t *)bytes.at;
    uint32_t o = 0;
    uint32_t i = 0;
    for (; i + 3 <= bytes.length; i += 3) {
        uint32_t v = (uint32_t)in[i] << 16 | (uint32_t)in[i + 1] << 8 | in[i + 2];
        text[o++] = symbol_of(form, v >> 18);
        text[o++] = symbol_of(form, v >> 12 & 63);
        text[o++] = symbol_of(form, v >> 6 & 63);
        text[o++] = symbol_of(form, v & 63);
    }
    if (rest) {
        uint32_t v = (uint32_t)in[i] << 16;
        if (rest == 2) v |= (uint32_t)in[i + 1] << 8;
        text[o++] = symbol_of(form, v >> 18);
        text[o++] = symbol_of(form, v >> 12 & 63);
        if (rest == 2) text[o++] = symbol_of(form, v >> 6 & 63);
        while (o < length)
            text[o++] = '=';
    }
    return (struct slice){(const char *)text, length};
}

static bool invalid_symbol(uint32_t offset, uint8_t symbol, struct slice *error) {
    *error = format("Invalid symbol {}, offset {}.", symbol, offset);
    return false;
}

// `DecodeError::InvalidLastSymbol`'s text: the symbol in hexadecimal and as a character, and its six bits.
static struct slice last_symbol_text(uint32_t offset, uint8_t symbol, uint32_t value) {
    struct builder b = {};
    put(&b, TEXT("Invalid last symbol 0x"));
    put(&b, hex_text(&symbol, 1));
    put(&b, TEXT(" ('"));
    put_byte(&b, (char)symbol);
    put(&b, TEXT("') at offset "));
    put_unsigned(&b, offset);
    put(&b, TEXT(", decoded as 0b"));
    for (int bit = 7; bit >= 0; bit--)
        put_byte(&b, (char)('0' + (value >> bit & 1)));
    put_byte(&b, '.');
    return built(&b);
}

// The whole quads of the text, from the start: `complete_quads_len` and `decode_complete_quads`.
static bool decode_quads(struct slice text, enum base64_form form, uint32_t count, struct u8_list *out,
                         struct slice *error) {
    for (uint32_t i = 0; i < count; i += 4) {
        uint32_t v = 0;
        for (uint32_t k = 0; k < 4; k++) {
            int value = value_of(form, (uint8_t)text.at[i + k]);
            if (value < 0) return invalid_symbol(i + k, (uint8_t)text.at[i + k], error);
            v = v << 6 | (uint32_t)value;
        }
        PUSH(out, (uint8_t)(v >> 16));
        PUSH(out, (uint8_t)(v >> 8));
        PUSH(out, (uint8_t)v);
    }
    return true;
}

// The last one to four bytes, with their padding: `decode_suffix`, which the crate runs last.
static bool decode_suffix(struct slice text, enum base64_form form, uint32_t start, struct u8_list *out,
                          struct slice *error) {
    uint32_t morsel_count = 0, padding_count = 0, first_padding = 0;
    uint8_t morsels[4] = {};
    uint8_t last_symbol = 0;
    uint32_t last_value = 0;
    for (uint32_t k = 0; start + k < text.length; k++) {
        uint8_t b = (uint8_t)text.at[start + k];
        if (b == '=') {
            if (k < 2) return invalid_symbol(start + k, b, error);
            if (!padding_count) first_padding = k;
            padding_count++;
            continue;
        }
        if (padding_count) return invalid_symbol(start + first_padding, '=', error);
        int value = value_of(form, b);
        if (value < 0) return invalid_symbol(start + k, b, error);
        last_symbol = b;
        last_value = (uint32_t)value;
        morsels[morsel_count++] = (uint8_t)value;
    }
    if (text.length && morsel_count < 2) {
        *error = format("Invalid input length: {}", start + morsel_count);
        return false;
    }
    if (is_padded(form) ? (padding_count + morsel_count) % 4 != 0 : padding_count > 0) {
        *error = TEXT("Invalid padding");
        return false;
    }
    // The bits of the last symbol that no byte uses must be zero.
    uint32_t bytes = morsel_count * 6 / 8;
    uint32_t bits = (uint32_t)morsels[0] << 26 | (uint32_t)morsels[1] << 20 | (uint32_t)morsels[2] << 14
                    | (uint32_t)morsels[3] << 8;
    if (bits & (0xffffffffu >> (bytes * 8))) {
        *error = last_symbol_text(start + morsel_count - 1, last_symbol, last_value);
        return false;
    }
    for (uint32_t i = 0; i < bytes; i++) {
        PUSH(out, (uint8_t)(bits >> 24));
        bits <<= 8;
    }
    return true;
}

bool base64_bytes(struct slice text, enum base64_form form, struct u8_list *out, struct slice *error) {
    *out = (struct u8_list){};
    uint32_t rest = text.length % 4;
    // A lone symbol at the end, which is not padding, is an invalid byte before any other check.
    if (rest == 1) {
        uint8_t last = (uint8_t)text.at[text.length - 1];
        if (last != '=' && value_of(form, last) < 0) return invalid_symbol(text.length - 1, last, error);
    }
    // The last quad is left to the suffix, because it may hold the padding.
    uint32_t quads = text.length - rest;
    if (!rest) quads = quads >= 4 ? quads - 4 : 0;
    return decode_quads(text, form, quads, out, error) && decode_suffix(text, form, quads, out, error);
}
