// game/math/src/lib.rs. Keep the same reduction intervals and evaluation
// order as libm's binary32 routines, including their binary64 intermediates.
/*
 * Derived from FreeBSD msun via libm 0.2.16.
 * Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.
 *
 * Developed at SunPro, a Sun Microsystems, Inc. business.
 * Permission to use, copy, modify, and distribute this
 * software is freely granted, provided that this notice
 * is preserved.
 */
#include "game-math.h"
#include <stdint.h>

#ifdef __clang__
#pragma STDC FP_CONTRACT OFF
#endif

static uint32_t bits(float value) {
    return (union { float f; uint32_t u; }){.f = value}.u;
}

static float from_bits(uint32_t word) {
    return (union { float f; uint32_t u; }){.u = word}.f;
}

float game_sqrt(float x) {
    return __builtin_sqrtf(x);
}

float game_round(float x) {
    uint32_t word = bits(x);
    uint32_t exponent = (word >> 23) & 255;
    if (exponent >= 150)
        return x;
    if (exponent < 127)
        return from_bits((word & 0x80000000u) | (exponent == 126 ? 0x3f800000u : 0));
    uint32_t unit = 1u << (150 - exponent);
    return from_bits((word + (unit >> 1)) & ~(unit - 1));
}

static const double HALF_PI = 0x1.921fb54442d18p0;

static uint32_t window(const uint32_t *words, unsigned bit) {
    unsigned i = bit / 32;
    uint64_t pair = words[i] | ((uint64_t)words[i + 1] << 32);
    return (uint32_t)(pair >> (bit % 32));
}

// The largest binary32 argument has 128 integer bits. Multiply its
// 24-bit significand by 256 bits of 2/pi to retain the quadrant and the
// fraction of a turn even near a multiple of pi/2.
static uint32_t large_angle(uint32_t magnitude, double *remainder) {
    static const uint32_t two_over_pi[] = {
        0xdebbc561, 0xfe5163ab, 0x3c439041, 0xdb629599,
        0xf534ddc0, 0xfc2757d1, 0x4e441529, 0xa2f9836e,
    };
    uint32_t product[9];
    uint32_t significand = (magnitude & 0x7fffff) | 0x800000;
    uint64_t carry = 0;
    for (unsigned i = 0; i < 8; i++) {
        uint64_t value = (uint64_t)significand * two_over_pi[i] + carry;
        product[i] = (uint32_t)value;
        carry = value >> 32;
    }
    product[8] = (uint32_t)carry;
    unsigned point = 256 + 127 + 23 - (magnitude >> 23);
    uint32_t high = window(product, point - 32);
    uint32_t low = window(product, point - 64);
    uint32_t tail = window(product, point - 96);
    double fraction = ((double)high - (high >> 31) * 0x1p32) * 0x1p-32;
    *remainder = (fraction + (low * 0x1p-64 + tail * 0x1p-96)) * HALF_PI;
    return (window(product, point) + (high >> 31)) & 3;
}

static uint32_t reduce_angle(uint32_t magnitude, double *remainder) {
    double x = from_bits(magnitude);
    if (magnitude <= 0x40e231d5) {
        unsigned n = (magnitude > 0x3f490fda) + (magnitude > 0x4016cbe3)
                   + (magnitude > 0x407b53d1) + (magnitude > 0x40afeddf);
        *remainder = x - n * HALF_PI;
        return n & 3;
    }
    if (magnitude < 0x4dc90fdb) {
        double n = (x * 0x1.45f306dc9c883p-1 + 0x1.8p52) - 0x1.8p52;
        *remainder = (x - n * 0x1.921fb5p0) - n * 0x1.110b4611a6263p-26;
        return (uint32_t)n & 3;
    }
    return large_angle(magnitude, remainder);
}

void game_sin_cos(float angle, float *s, float *c) {
    uint32_t magnitude = bits(angle) & 0x7fffffff;
    if (magnitude < 0x39800000) {
        *s = angle;
        *c = 1.0f;
        return;
    }
    if (magnitude >= 0x7f800000) {
        *s = *c = angle - angle;
        return;
    }
    double x;
    uint32_t quadrant = reduce_angle(magnitude, &x);
    double z = x * x, w = z * z, cube = z * x;
    double sr = -0.000198393348360966317347 + z * 0.0000027183114939898219064;
    double cr = -0.00138867637746099294692 + z * 0.0000243904487962774090654;
    double first = -0.166666666416265235595 + z * 0.0083333293858894631756;
    float sine = (float)((x + cube * first) + cube * w * sr);
    float cosine = (float)(((1.0 - z * 0.499999997251031003120) + w * 0.0416666233237390631894)
                           + w * z * cr);
    float a = (quadrant & 1) ? cosine : sine;
    float b = (quadrant & 1) ? sine : cosine;
    *s = ((quadrant >> 1) ^ (bits(angle) >> 31)) ? -a : a;
    *c = (quadrant == 1 || quadrant == 2) ? -b : b;
}

float game_sin(float x) {
    float s, c;
    game_sin_cos(x, &s, &c);
    return s;
}

float game_cos(float x) {
    float s, c;
    game_sin_cos(x, &s, &c);
    return c;
}

static float positive_atan(float x) {
    static const float hi[] = {4.6364760399e-01f, 7.8539812565e-01f, 9.8279368877e-01f, 1.5707962513e+00f};
    static const float lo[] = {5.0121582440e-09f, 3.7748947079e-08f, 3.4473217170e-08f, 7.5497894159e-08f};
    if (x >= 0x1p26f)
        return hi[3];
    int id = -1;
    if (x < 0x1p-12f)
        return x;
    if (x >= 2.4375f) {
        id = 3;
        x = -1.0f / x;
    } else if (x >= 1.1875f) {
        id = 2;
        x = (x - 1.5f) / (1.0f + 1.5f * x);
    } else if (x >= 0.6875f) {
        id = 1;
        x = (x - 1.0f) / (x + 1.0f);
    } else if (x >= 0.4375f) {
        id = 0;
        x = (2.0f * x - 1.0f) / (2.0f + x);
    }
    float z = x * x, w = z * z;
    float odd = z * (3.3333328366e-01f + w * (1.4253635705e-01f + w * 6.1687607318e-02f));
    float even = w * (-1.9999158382e-01f - w * 1.0648017377e-01f);
    float tail = x * (odd + even);
    return id < 0 ? x - tail : hi[id] - ((tail - lo[id]) - x);
}

float game_atan2(float y, float x) {
    const float pi = 0x1.921fb6p1f, pi_lo = -8.7422776573e-08f;
    uint32_t ix = bits(x) & 0x7fffffff, iy = bits(y) & 0x7fffffff;
    if (ix > 0x7f800000 || iy > 0x7f800000)
        return x + y;
    bool negative = bits(x) >> 31;
    float result;
    if (x == 1.0f)
        result = positive_atan(from_bits(iy));
    else if (!iy)
        result = negative ? pi : 0.0f;
    else if (ix == 0x7f800000 && iy == 0x7f800000)
        result = (negative ? 3.0f : 1.0f) * pi / 4.0f;
    else if (ix == 0x7f800000)
        result = negative ? pi : 0.0f;
    else if (!ix || ix + (26u << 23) < iy || iy == 0x7f800000)
        result = pi / 2.0f;
    else {
        float angle = negative && iy + (26u << 23) < ix
                          ? 0.0f : positive_atan(from_bits(iy) / from_bits(ix));
        result = negative ? pi - (angle - pi_lo) : angle;
    }
    return bits(y) >> 31 ? -result : result;
}

static float high_part(float v) {
    return from_bits(bits(v) & UINT32_C(0xfffff000));
}

// libm powf, restricted to positive depth ratios and fractional powers.
// Keep the high and low parts separate until the final power of two.
float game_pow_ratio(float ratio, float t) {
    if (t == 0) return 1;
    if (t == 1) return ratio;
    if (t == .5f) return game_sqrt(ratio);
    uint32_t raw = bits(ratio);
    int exponent = (int)(raw >> 23) - 127;
    uint32_t fraction = raw & 0x007fffff;
    uint32_t interval = fraction > 0x1cc471 && fraction < 0x5db3d7;
    uint32_t normalized = fraction | 0x3f800000;
    if (fraction >= 0x5db3d7) {
        ++exponent;
        normalized -= 0x00800000;
    }
    float x = from_bits(normalized);
    float base = interval ? 1.5f : 1.f;
    float dp_hi = interval ? 5.84960938e-1f : 0;
    float dp_lo = interval ? 1.56322085e-6f : 0;
    float u = x - base, v = 1 / (x + base);
    float s = u * v, sh = high_part(s);
    uint32_t h = ((normalized >> 1) & 0xfffff000) | 0x20000000;
    float th = from_bits(h + 0x00400000 + (interval << 21));
    float tl = x - (th - base);
    float sl = v * ((u - sh * th) - sh * tl);
    float a = s * s;
    float r = a * a * (6.0000002384e-1f + a * (4.2857143283e-1f + a * (3.3333334327e-1f
              + a * (2.7272811532e-1f + a * (2.3066075146e-1f + a * 2.0697501302e-1f)))));
    r += sl * (sh + s);
    a = sh * sh;
    th = high_part(3 + a + r);
    tl = r - ((th - 3) - a);
    u = sh * th;
    v = sl * th + tl * s;
    float ph = high_part(u + v);
    float pl = v - (ph - u);
    float zh = 9.6191406250e-1f * ph;
    float zl = -1.1736857402e-4f * ph + pl * 9.6179670095e-1f + dp_lo;
    float log_hi = high_part(((zh + zl) + dp_hi) + (float)exponent);
    float log_lo = zl - (((log_hi - (float)exponent) - dp_hi) - zh);
    float hi = high_part(t);
    pl = (t - hi) * log_hi + t * log_lo;
    ph = hi * log_hi;
    float z = pl + ph;
    float n = z > .5f ? game_round(z) : 0;
    ph -= n;
    float f = from_bits(bits(pl + ph) & 0xffff8000);
    u = f * 6.93145752e-1f;
    v = (pl - (f - ph)) * 6.9314718246e-1f + f * 1.42860654e-6f;
    z = u + v;
    float w = v - (z - u);
    a = z * z;
    float q = z - a * (1.6666667163e-1f + a * (-2.7777778450e-3f + a * (6.6137559770e-5f
              + a * (-1.6533901999e-6f + a * 4.1381369442e-8f))));
    r = z * q / (q - 2) - (w + z * w);
    return from_bits(bits(1 - (r - z)) + ((uint32_t)n << 23));
}
