// Ed25519 (RFC 8032) with the checks and encodings of ring 0.17.14, and the random bytes that make keys.
// The field is the integers mod 2^255 - 19 in five 51-bit limbs. A point is in extended coordinates
// (X:Y:Z:T) with T = XY/Z, and the addition and doubling formulas are complete for this curve. Signing
// branches on no secret and indexes no memory by a secret; the scalar multiplications run all 256 steps.
#include "command.h"
#include "base.h"
#include <errno.h>
#include <stdlib.h>
#if defined _WIN32
#pragma push_macro("TEXT")
#include <windows.h>
#pragma pop_macro("TEXT")
#include <bcrypt.h>
#elif defined __linux__
#include <sys/random.h>
#endif

typedef unsigned __int128 u128;

// ---- field ----------------------------------------------------------------------------------------------

struct fe {
    uint64_t v[5];
};

static const uint64_t LIMB_MASK = (UINT64_C(1) << 51) - 1;
// -121665 / 121666 and sqrt(-1), little-endian.
static const uint8_t FE_D[32] = {0xa3, 0x78, 0x59, 0x13, 0xca, 0x4d, 0xeb, 0x75, 0xab, 0xd8, 0x41,
                                 0x41, 0x4d, 0x0a, 0x70, 0x00, 0x98, 0xe8, 0x79, 0x77, 0x79, 0x40,
                                 0xc7, 0x8c, 0x73, 0xfe, 0x6f, 0x2b, 0xee, 0x6c, 0x03, 0x52};
static const uint8_t FE_SQRTM1[32] = {0xb0, 0xa0, 0x0e, 0x4a, 0x27, 0x1b, 0xee, 0xc4, 0x78, 0xe4, 0x2f,
                                      0xad, 0x06, 0x18, 0x43, 0x2f, 0xa7, 0xd7, 0xfb, 0x3d, 0x99, 0x00,
                                      0x4d, 0x2b, 0x0b, 0xdf, 0xc1, 0x4f, 0x80, 0x24, 0x83, 0x2b};

static uint64_t load_le64(const uint8_t *at) {
    uint64_t x = 0;
    for (unsigned i = 0; i < 8; i++)
        x |= (uint64_t)at[i] << (8 * i);
    return x;
}

static void store_le64(uint8_t *at, uint64_t x) {
    for (unsigned i = 0; i < 8; i++)
        at[i] = (uint8_t)(x >> (8 * i));
}

static struct fe fe_zero(void) {
    return (struct fe){{0, 0, 0, 0, 0}};
}
static struct fe fe_one(void) {
    return (struct fe){{1, 0, 0, 0, 0}};
}

// The bit 255 is not part of the value, and a value from prime up to 2^255 is kept as it is.
static struct fe fe_from_bytes(const uint8_t s[32]) {
    struct fe h;
    h.v[0] = load_le64(s) & LIMB_MASK;
    h.v[1] = (load_le64(s + 6) >> 3) & LIMB_MASK;
    h.v[2] = (load_le64(s + 12) >> 6) & LIMB_MASK;
    h.v[3] = (load_le64(s + 19) >> 1) & LIMB_MASK;
    h.v[4] = (load_le64(s + 24) >> 12) & LIMB_MASK;
    return h;
}

// Brings every limb below 2^51, except that limb 0 may keep a carry of at most 19 * 2^13.
static struct fe fe_carry(struct fe f) {
    for (unsigned i = 0; i < 4; i++) {
        f.v[i + 1] += f.v[i] >> 51;
        f.v[i] &= LIMB_MASK;
    }
    uint64_t top = f.v[4] >> 51;
    f.v[4] &= LIMB_MASK;
    f.v[0] += 19 * top;
    return f;
}

static struct fe fe_add(struct fe f, struct fe g) {
    for (unsigned i = 0; i < 5; i++)
        f.v[i] += g.v[i];
    return fe_carry(f);
}

// f - g + 2p, so that no limb goes negative: 2p has limbs 2^52 - 38 and 2^52 - 2.
static struct fe fe_sub(struct fe f, struct fe g) {
    f.v[0] = f.v[0] + 0xFFFFFFFFFFFDA - g.v[0];
    for (unsigned i = 1; i < 5; i++)
        f.v[i] = f.v[i] + 0xFFFFFFFFFFFFE - g.v[i];
    return fe_carry(f);
}

static struct fe fe_neg(struct fe f) {
    return fe_sub(fe_zero(), f);
}

static struct fe fe_mul(struct fe f, struct fe g) {
    const uint64_t *a = f.v, *b = g.v;
    // 2^255 is 19 mod p, so the products that wrap around are multiplied by 19 in advance.
    uint64_t b1 = 19 * b[1], b2 = 19 * b[2], b3 = 19 * b[3], b4 = 19 * b[4];
    u128 t[5];
    t[0] = (u128)a[0] * b[0] + (u128)a[1] * b4 + (u128)a[2] * b3 + (u128)a[3] * b2 + (u128)a[4] * b1;
    t[1] = (u128)a[0] * b[1] + (u128)a[1] * b[0] + (u128)a[2] * b4 + (u128)a[3] * b3 + (u128)a[4] * b2;
    t[2] = (u128)a[0] * b[2] + (u128)a[1] * b[1] + (u128)a[2] * b[0] + (u128)a[3] * b4 + (u128)a[4] * b3;
    t[3] = (u128)a[0] * b[3] + (u128)a[1] * b[2] + (u128)a[2] * b[1] + (u128)a[3] * b[0] + (u128)a[4] * b4;
    t[4] = (u128)a[0] * b[4] + (u128)a[1] * b[3] + (u128)a[2] * b[2] + (u128)a[3] * b[1] + (u128)a[4] * b[0];
    struct fe h;
    for (unsigned i = 0; i < 4; i++) {
        h.v[i] = (uint64_t)t[i] & LIMB_MASK;
        t[i + 1] += t[i] >> 51;
    }
    h.v[4] = (uint64_t)t[4] & LIMB_MASK;
    u128 w = (u128)h.v[0] + 19 * (t[4] >> 51);
    h.v[0] = (uint64_t)w & LIMB_MASK;
    h.v[1] += (uint64_t)(w >> 51);
    return h;
}

// The canonical encoding: the value below p, little-endian, bit 255 clear.
static void fe_to_bytes(uint8_t out[32], struct fe f) {
    f = fe_carry(fe_carry(f));
    // q is 1 exactly when the value is at least p.
    uint64_t q = (f.v[0] + 19) >> 51;
    for (unsigned i = 1; i < 5; i++)
        q = (f.v[i] + q) >> 51;
    f.v[0] += 19 * q;
    for (unsigned i = 0; i < 4; i++) {
        f.v[i + 1] += f.v[i] >> 51;
        f.v[i] &= LIMB_MASK;
    }
    f.v[4] &= LIMB_MASK;
    store_le64(out, f.v[0] | f.v[1] << 51);
    store_le64(out + 8, f.v[1] >> 13 | f.v[2] << 38);
    store_le64(out + 16, f.v[2] >> 26 | f.v[3] << 25);
    store_le64(out + 24, f.v[3] >> 39 | f.v[4] << 12);
}

static bool fe_equal(struct fe f, struct fe g) {
    uint8_t a[32], b[32];
    fe_to_bytes(a, f);
    fe_to_bytes(b, g);
    uint8_t diff = 0;
    for (unsigned i = 0; i < 32; i++)
        diff |= a[i] ^ b[i];
    return diff == 0;
}

static bool fe_is_negative(struct fe f) {
    uint8_t s[32];
    fe_to_bytes(s, f);
    return s[0] & 1;
}

// Chooses g when bit is 1 and f when it is 0, without a branch.
static struct fe fe_select(struct fe f, struct fe g, uint64_t bit) {
    uint64_t mask = (uint64_t)0 - bit;
    for (unsigned i = 0; i < 5; i++)
        f.v[i] ^= mask & (f.v[i] ^ g.v[i]);
    return f;
}

// z^(p - 2): the bits of p - 2 are all 1 but bits 2 and 4, and the exponent is public.
static struct fe fe_invert(struct fe z) {
    struct fe r = z;
    for (int i = 253; i >= 0; i--) {
        r = fe_mul(r, r);
        if (i != 2 && i != 4) r = fe_mul(r, z);
    }
    return r;
}

// z^((p - 5) / 8) = z^(2^252 - 3): all bits 1 but bit 1.
static struct fe fe_pow22523(struct fe z) {
    struct fe r = z;
    for (int i = 250; i >= 0; i--) {
        r = fe_mul(r, r);
        if (i != 1) r = fe_mul(r, z);
    }
    return r;
}

// ---- points ---------------------------------------------------------------------------------------------

struct point {
    struct fe X, Y, Z, T;
};

static struct point point_identity(void) {
    return (struct point){fe_zero(), fe_one(), fe_one(), fe_zero()};
}

static struct point point_negate(struct point p) {
    p.X = fe_neg(p.X);
    p.T = fe_neg(p.T);
    return p;
}

static struct fe curve_d(void) {
    return fe_from_bytes(FE_D);
}

// add-2008-hwcd-3 for a = -1.
static struct point point_add(struct point p, struct point q) {
    struct fe a = fe_mul(fe_sub(p.Y, p.X), fe_sub(q.Y, q.X));
    struct fe b = fe_mul(fe_add(p.Y, p.X), fe_add(q.Y, q.X));
    struct fe d2 = fe_add(curve_d(), curve_d());
    struct fe c = fe_mul(fe_mul(p.T, q.T), d2);
    struct fe d = fe_mul(p.Z, q.Z);
    d = fe_add(d, d);
    struct fe e = fe_sub(b, a), f = fe_sub(d, c), g = fe_add(d, c), h = fe_add(b, a);
    return (struct point){fe_mul(e, f), fe_mul(g, h), fe_mul(f, g), fe_mul(e, h)};
}

// dbl-2008-hwcd for a = -1.
static struct point point_double(struct point p) {
    struct fe a = fe_mul(p.X, p.X);
    struct fe b = fe_mul(p.Y, p.Y);
    struct fe zz = fe_mul(p.Z, p.Z);
    struct fe c = fe_add(zz, zz);
    struct fe neg_a = fe_neg(a);
    struct fe xy = fe_add(p.X, p.Y);
    struct fe e = fe_sub(fe_sub(fe_mul(xy, xy), a), b);
    struct fe g = fe_add(neg_a, b);
    struct fe f = fe_sub(g, c);
    struct fe h = fe_sub(neg_a, b);
    return (struct point){fe_mul(e, f), fe_mul(g, h), fe_mul(f, g), fe_mul(e, h)};
}

static struct point point_select(struct point p, struct point q, uint64_t bit) {
    p.X = fe_select(p.X, q.X, bit);
    p.Y = fe_select(p.Y, q.Y, bit);
    p.Z = fe_select(p.Z, q.Z, bit);
    p.T = fe_select(p.T, q.T, bit);
    return p;
}

// k * p for a 256-bit scalar k: the same operations for every bit.
static struct point point_mul(const uint8_t k[32], struct point p) {
    struct point r = point_identity();
    for (int i = 255; i >= 0; i--) {
        r = point_double(r);
        struct point sum = point_add(r, p);
        uint64_t bit = (k[i >> 3] >> (i & 7)) & 1;
        r = point_select(r, sum, bit);
    }
    return r;
}

static void point_encode(uint8_t out[32], struct point p) {
    struct fe z = fe_invert(p.Z);
    struct fe x = fe_mul(p.X, z), y = fe_mul(p.Y, z);
    fe_to_bytes(out, y);
    out[31] ^= (uint8_t)fe_is_negative(x) << 7;
}

// Decodes as ring's `x25519_ge_frombytes_vartime`: the y of any 255-bit value, and an x that exists.
static bool point_decode(struct point *out, const uint8_t s[32]) {
    struct fe y = fe_from_bytes(s);
    struct fe one = fe_one();
    struct fe y2 = fe_mul(y, y);
    struct fe u = fe_sub(y2, one);
    struct fe v = fe_add(fe_mul(y2, curve_d()), one);
    struct fe x = fe_mul(fe_pow22523(fe_mul(u, v)), u);
    struct fe vxx = fe_mul(fe_mul(x, x), v);
    if (!fe_equal(vxx, u)) {
        if (!fe_equal(vxx, fe_neg(u))) return false;
        x = fe_mul(x, fe_from_bytes(FE_SQRTM1));
    }
    if (fe_is_negative(x) != (s[31] >> 7)) x = fe_neg(x);
    *out = (struct point){x, y, one, fe_mul(x, y)};
    return true;
}

static struct point base_point(void) {
    // The encoding of y = 4/5 with x even.
    uint8_t enc[32];
    for (unsigned i = 0; i < 32; i++)
        enc[i] = 0x66;
    enc[0] = 0x58;
    struct point b;
    point_decode(&b, enc);
    return b;
}

// ---- scalars mod the group order L ------------------------------------------------------------------------

static const uint64_t ORDER[4] = {0x5812631a5cf5d3edU, 0x14def9dea2f79cd6U, 0, 0x1000000000000000U};

static void sc_words(uint64_t w[4], const uint8_t b[32]) {
    for (unsigned i = 0; i < 4; i++)
        w[i] = load_le64(b + 8 * i);
}

static void sc_store(uint8_t b[32], const uint64_t w[4]) {
    for (unsigned i = 0; i < 4; i++)
        store_le64(b + 8 * i, w[i]);
}

// r < 2L becomes r mod L, with no branch on r.
static void sc_reduce_once(uint64_t r[4]) {
    uint64_t d[4], borrow = 0;
    for (unsigned i = 0; i < 4; i++) {
        uint64_t diff = r[i] - ORDER[i];
        uint64_t borrow_a = r[i] < ORDER[i];
        d[i] = diff - borrow;
        borrow = borrow_a | (diff < borrow);
    }
    uint64_t keep = borrow - 1; // all ones when r >= L
    for (unsigned i = 0; i < 4; i++)
        r[i] = (d[i] & keep) | (r[i] & ~keep);
}

// The integer of `bytes` little-endian bytes, mod L, by one bit at a time from the top.
static void sc_reduce_bytes(uint64_t r[4], const uint8_t *in, size_t bytes) {
    r[0] = r[1] = r[2] = r[3] = 0;
    for (size_t bit = bytes * 8; bit-- > 0;) {
        uint64_t b = (in[bit >> 3] >> (bit & 7)) & 1;
        r[3] = r[3] << 1 | r[2] >> 63;
        r[2] = r[2] << 1 | r[1] >> 63;
        r[1] = r[1] << 1 | r[0] >> 63;
        r[0] = r[0] << 1 | b;
        sc_reduce_once(r);
    }
}

// out = k * a + c mod L, with k and c below L and a below 2^256.
static void sc_muladd(uint8_t out[32], const uint8_t k[32], const uint8_t a[32], const uint8_t c[32]) {
    uint64_t col[64] = {0};
    for (unsigned i = 0; i < 32; i++)
        for (unsigned j = 0; j < 32; j++)
            col[i + j] += (uint64_t)k[i] * a[j];
    uint8_t product[64];
    uint64_t carry = 0;
    for (unsigned i = 0; i < 64; i++) {
        uint64_t v = col[i] + carry;
        product[i] = (uint8_t)v;
        carry = v >> 8;
    }
    uint64_t r[4], cw[4], s[4];
    sc_reduce_bytes(r, product, 64);
    sc_words(cw, c);
    u128 acc = 0;
    for (unsigned i = 0; i < 4; i++) {
        acc += (u128)r[i] + cw[i];
        s[i] = (uint64_t)acc;
        acc >>= 64;
    }
    sc_reduce_once(s);
    sc_store(out, s);
}

static bool sc_below_order(const uint8_t b[32]) {
    uint64_t w[4];
    sc_words(w, b);
    for (int i = 3; i >= 0; i--)
        if (w[i] != ORDER[i]) return w[i] < ORDER[i];
    return false;
}

// SHA-512 of the parts, reduced mod L.
static void hash_reduce(uint8_t out[32], const struct slice *parts, uint32_t count) {
    uint8_t digest[64];
    sha512_parts(parts, count, digest);
    uint64_t w[4];
    sc_reduce_bytes(w, digest, 64);
    sc_store(out, w);
}

// ---- keys and signatures --------------------------------------------------------------------------------

// The scalar of a seed: the low half of SHA-512(seed), clamped as RFC 8032 says.
static void clamped_scalar(uint8_t scalar[32], uint8_t prefix[32], const uint8_t seed[32]) {
    uint8_t h[64];
    sha512((struct slice){(const char *)seed, 32}, h);
    memcpy(scalar, h, 32);
    scalar[0] &= 248;
    scalar[31] &= 127;
    scalar[31] |= 64;
    memcpy(prefix, h + 32, 32);
}

static void public_from_seed(uint8_t pub[32], const uint8_t seed[32]) {
    uint8_t scalar[32], prefix[32];
    clamped_scalar(scalar, prefix, seed);
    point_encode(pub, point_mul(scalar, base_point()));
}

bool ed25519_key_from_seed(const uint8_t seed[32], struct ed25519_key *out) {
    uint8_t seed_copy[32];
    memcpy(seed_copy, seed, 32);
    public_from_seed(out->public_key, seed_copy);
    memcpy(out->seed, seed_copy, 32);
    return true;
}

void ed25519_sign(const struct ed25519_key *key, struct slice message, uint8_t out[64]) {
    uint8_t scalar[32], prefix[32];
    clamped_scalar(scalar, prefix, key->seed);
    struct slice nonce_parts[2] = {{(const char *)prefix, 32}, message};
    uint8_t r[32];
    hash_reduce(r, nonce_parts, 2);
    uint8_t big_r[32];
    point_encode(big_r, point_mul(r, base_point()));
    struct slice challenge_parts[3] = {
        {(const char *)big_r, 32}, {(const char *)key->public_key, 32}, message};
    uint8_t k[32], s[32];
    hash_reduce(k, challenge_parts, 3);
    sc_muladd(s, k, scalar, r);
    memcpy(out, big_r, 32);
    memcpy(out + 32, s, 32);
}

// RFC 8032 as ring checks it: S below L, A decodes, and the encoding of S*B - h*A is R's bytes.
bool ed25519_verify(const uint8_t public_key[32], struct slice message, const uint8_t signature[64]) {
    const uint8_t *big_r = signature, *s = signature + 32;
    if (!sc_below_order(s)) return false;
    struct point a;
    if (!point_decode(&a, public_key)) return false;
    struct slice parts[3] = {{(const char *)big_r, 32}, {(const char *)public_key, 32}, message};
    uint8_t h[32];
    hash_reduce(h, parts, 3);
    struct point sb = point_mul(s, base_point());
    struct point ha = point_mul(h, point_negate(a));
    uint8_t encoded[32];
    point_encode(encoded, point_add(sb, ha));
    return memcmp(encoded, big_r, 32) == 0;
}

// ---- PKCS #8 documents, read as ring's `unwrap_key` reads them --------------------------------------------

struct der_reader {
    const uint8_t *at, *end;
};

// One TLV with a short length, or a long length of one or two bytes that ring accepts when canonical.
static bool der_read(struct der_reader *r, uint8_t *tag, struct der_reader *value) {
    if (r->end - r->at < 2) return false;
    uint8_t t = r->at[0];
    if ((t & 0x1f) == 0x1f) return false;
    const uint8_t *p = r->at + 1;
    size_t length;
    uint8_t first = *p++;
    if (first < 0x80) {
        length = first;
    } else if (first == 0x81) {
        if (p >= r->end || *p < 0x80) return false;
        length = *p++;
    } else if (first == 0x82) {
        if (r->end - p < 2) return false;
        length = (size_t)p[0] << 8 | p[1];
        p += 2;
        if (length < 256) return false;
    } else {
        return false;
    }
    if ((size_t)(r->end - p) < length) return false;
    *tag = t;
    value->at = p;
    value->end = p + length;
    r->at = p + length;
    return true;
}

static bool der_expect(struct der_reader *r, uint8_t tag, struct der_reader *value) {
    uint8_t actual;
    return der_read(r, &actual, value) && actual == tag;
}

static bool der_peek(const struct der_reader *r, uint8_t tag) {
    return r->at < r->end && *r->at == tag;
}

static bool der_at_end(const struct der_reader *r) {
    return r->at == r->end;
}

static size_t der_length(const struct der_reader *r) {
    return (size_t)(r->end - r->at);
}

static bool der_equals(const struct der_reader *r, const uint8_t *bytes, size_t count) {
    return der_length(r) == count && memcmp(r->at, bytes, count) == 0;
}

// The bit string of ring's `bit_string_tagged_with_no_unused_bits`: no unused bits, then the key.
static bool der_key_bits(struct der_reader *bits, struct der_reader *key) {
    if (der_length(bits) < 1 || bits->at[0] != 0) return false;
    key->at = bits->at + 1;
    key->end = bits->end;
    return true;
}

static const uint8_t ED25519_ALGORITHM[5] = {0x06, 0x03, 0x2b, 0x65, 0x70};

// A version 0 document, or a version 1 one with the public key, as ring's `from_pkcs8_maybe_unchecked`.
// A version 0 document has no public key in it; a version 1 one has one that must match the seed.
bool ed25519_key_from_pkcs8(struct slice document, struct ed25519_key *out) {
    struct der_reader top = {(const uint8_t *)document.at, (const uint8_t *)document.at + document.length};
    struct der_reader body, version, algorithm, seed_octets;
    if (!der_expect(&top, 0x30, &body) || !der_at_end(&top)) return false;
    if (!der_expect(&body, 0x02, &version)) return false;
    static const uint8_t VERSION_0[1] = {0x00}, VERSION_1[1] = {0x01};
    bool version_0 = der_equals(&version, VERSION_0, 1);
    if (!version_0 && !der_equals(&version, VERSION_1, 1)) return false;
    if (!der_expect(&body, 0x30, &algorithm) || !der_equals(&algorithm, ED25519_ALGORITHM, 5)) return false;
    // The private key is an OCTET STRING whose content is one more OCTET STRING: the seed.
    struct der_reader seed;
    if (!der_expect(&body, 0x04, &seed_octets) || !der_expect(&seed_octets, 0x04, &seed)) return false;
    if (!der_at_end(&seed_octets) || der_length(&seed) != 32) return false;
    if (der_peek(&body, 0xa0)) {
        struct der_reader attributes;
        if (!der_expect(&body, 0xa0, &attributes)) return false;
    }
    struct ed25519_key key;
    if (!ed25519_key_from_seed(seed.at, &key)) return false;
    if (version_0) {
        if (!der_at_end(&body)) return false;
        *out = key;
        return true;
    }
    if (der_at_end(&body)) return false;
    struct der_reader bits, public_key;
    if (der_peek(&body, 0xa1)) {
        // The form some encoders write: the bit string inside a context tag 1 constructed.
        struct der_reader wrapped;
        if (!der_expect(&body, 0xa1, &wrapped) || !der_expect(&wrapped, 0x03, &bits)) return false;
        if (!der_at_end(&wrapped)) return false;
    } else if (!der_expect(&body, 0x81, &bits)) {
        return false;
    }
    if (!der_key_bits(&bits, &public_key) || !der_at_end(&body)) return false;
    if (der_length(&public_key) != 32 || memcmp(public_key.at, key.public_key, 32) != 0) return false;
    *out = key;
    return true;
}

// The version 2 document of ring's `generate_pkcs8`: the template, the seed, then the public key.
static const uint8_t PKCS8_V2_HEAD[16] = {0x30, 0x51, 0x02, 0x01, 0x01, 0x30, 0x05, 0x06,
                                          0x03, 0x2b, 0x65, 0x70, 0x04, 0x22, 0x04, 0x20};
static const uint8_t PKCS8_V2_PUBLIC[3] = {0x81, 0x21, 0x00};

bool ed25519_generate_pkcs8(struct u8_list *out, struct file_error *error) {
    uint8_t seed[32];
    if (!random_fill(seed, sizeof seed, error)) return false;
    struct ed25519_key key;
    ed25519_key_from_seed(seed, &key);
    uint8_t document[sizeof PKCS8_V2_HEAD + 32 + sizeof PKCS8_V2_PUBLIC + 32];
    uint8_t *at = document;
    memcpy(at, PKCS8_V2_HEAD, sizeof PKCS8_V2_HEAD);
    at += sizeof PKCS8_V2_HEAD;
    memcpy(at, seed, 32);
    at += 32;
    memcpy(at, PKCS8_V2_PUBLIC, sizeof PKCS8_V2_PUBLIC);
    at += sizeof PKCS8_V2_PUBLIC;
    memcpy(at, key.public_key, 32);
    *out = (struct u8_list){copied(document, sizeof document), sizeof document, sizeof document};
    return true;
}

// ---- random bytes ---------------------------------------------------------------------------------------

bool random_fill(void *at, size_t count, struct file_error *error) {
#if defined __APPLE__
    (void)error;
    arc4random_buf(at, count);
    return true;
#elif defined _WIN32
    if (!BCRYPT_SUCCESS(BCryptGenRandom(NULL, at, (ULONG)count, BCRYPT_USE_SYSTEM_PREFERRED_RNG))) {
        *error = file_error_other(TEXT("BCryptGenRandom failed"));
        return false;
    }
    return true;
#else
    uint8_t *bytes = at;
    while (count) {
        ssize_t got = getrandom(bytes, count, 0);
        if (got < 0) {
            if (errno == EINTR) continue;
            *error = file_error_last();
            return false;
        }
        bytes += got;
        count -= (size_t)got;
    }
    return true;
#endif
}
