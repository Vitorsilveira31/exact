// Binary64 kernels adapted from rust-lang/libm 0.2.16, src/math/{sin,
// cos,k_sin,k_cos,rem_pio2,rem_pio2_large}.rs. Exact 3 pins this math
// library. A one-bit difference in a host sin or cos can change a branch.
// Origin: FreeBSD /usr/src/lib/msun/src/{s_sin,s_cos,k_sin,k_cos,
// e_rem_pio2,k_rem_pio2}.c. Argument reduction optimized by Bruce D. Evans.
/*
rust-lang/libm as a whole is available for use under the MIT license:

------------------------------------------------------------------------------
Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
------------------------------------------------------------------------------

Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.

Developed at SunPro, a Sun Microsystems, Inc. business.
Permission to use, copy, modify, and distribute this
software is freely granted, provided that this notice
is preserved.

Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.

Developed at SunSoft, a Sun Microsystems, Inc. business.
Permission to use, copy, modify, and distribute this
software is freely granted, provided that this notice
is preserved.
*/

// Preserve each rounding step on native targets with fused multiply-add.
#if defined(__clang__)
#define TRIG_FP _Pragma("clang fp contract(off)")
#elif defined(__GNUC__)
#pragma GCC push_options
#pragma GCC optimize ("fp-contract=off")
#define TRIG_FP
#else
#define TRIG_FP _Pragma("STDC FP_CONTRACT OFF")
#endif

static double trig_sine(double x, double tail, bool reduced) {
    TRIG_FP
    const double s1 = -0x1.5555555555549p-3, s2 = 0x1.111111110f8a6p-7, s3 = -0x1.a01a019c161d5p-13;
    const double s4 = 0x1.71de357b1fe7dp-19, s5 = -0x1.ae5e68a2b9cebp-26, s6 = 0x1.5d93a5acfd57cp-33;
    double z = x * x, w = z * z, v = z * x;
    double r = s2 + z * (s3 + z * s4) + z * w * (s5 + z * s6);
    if (!reduced) return x + v * (s1 + z * r);
    return x - ((z * (0.5 * tail - v * r) - tail) - v * s1);
}

static double trig_cosine(double x, double tail) {
    TRIG_FP
    const double c1 = 0x1.555555555554cp-5, c2 = -0x1.6c16c16c15177p-10, c3 = 0x1.a01a019cb1590p-16;
    const double c4 = -0x1.27e4f809c52adp-22, c5 = 0x1.1ee9ebdb4b1c4p-29, c6 = -0x1.8fae9be8838d4p-37;
    double z = x * x, w = z * z;
    double r = z * (c1 + z * (c2 + z * c3)) + w * w * (c4 + z * (c5 + z * c6));
    double half = 0.5 * z, main = 1 - half;
    return main + (((1 - main) - half) + (z * r - x * tail));
}

// All scale exponents here fit in the normal binary64 range.
static double trig_scale(int power) {
    return (Binary64){.bits = (uint64_t)(power + 1023) << 52}.value;
}

// Payne-Hanek reduction for |x| >= 2^20 * pi/2. Keep only the bits of
// x * (2/pi) that affect the quadrant and the two-part remainder.
static int trig_large(uint64_t bits, double *hi, double *lo) {
    TRIG_FP
    static const uint32_t inv[] = {
        0xA2F983, 0x6E4E44, 0x1529FC, 0x2757D1, 0xF534DD, 0xC0DB62, 0x95993C, 0x439041, 0xFE5163,
        0xABDEBB, 0xC561B7, 0x246E3A, 0x424DD2, 0xE00649, 0x2EEA09, 0xD1921C, 0xFE1DEB, 0x1CB129,
        0xA73EE8, 0x8235F5, 0x2EBB44, 0x84E99C, 0x7026B4, 0x5F7E41, 0x3991D6, 0x398353, 0x39F49C,
        0x845F8B, 0xBDF928, 0x3B1FF8, 0x97FFDE, 0x05980F, 0xEF2F11, 0x8B5A0A, 0x6D1F6D, 0x367ECF,
        0x27CB09, 0xB74F46, 0x3F669E, 0x5FEA2D, 0x7527BA, 0xC7EBE5, 0xF17B3D, 0x0739F7, 0x8A5292,
        0xEA6BFB, 0x5FB11F, 0x8D5D08, 0x560330, 0x46FC7B, 0x6BABF0, 0xCFBC20, 0x9AF436, 0x1DA9E3,
        0x91615E, 0xE61B08, 0x659985, 0x5F14A0, 0x68408D, 0xFFD880, 0x4D7327, 0x310606, 0x1556CA,
        0x73A8C9, 0x60E27B, 0xC08C6B,
    };
    static const double half_pi[] = {
        0x1.921fb40000000p+0, 0x1.4442d00000000p-24, 0x1.8469880000000p-48,
        0x1.8cc5160000000p-72, 0x1.01b8380000000p-96
    };
    enum { mask = 0xffffff };
    uint64_t m = (bits & ((1ull << 52) - 1)) | (1ull << 52);
    uint64_t part[3] = {m >> 29, (m >> 5) & mask, (m << 19) & mask};
    int e = (int)(bits >> 52) - 1023 - 23;
    int first = e < 3 ? 0 : (e - 3) / 24;
    int shift = e - 24 * (first + 1);
    uint32_t digit[20];
    double z;
    int quadrant, last = 4;
    bool complement;
    for (;;) {
        // Products of two 24-bit digits and their carries fit in uint64_t.
        uint64_t carry = 0;
        for (int i = last; i >= 0; --i) {
            int k = first + i;
            for (int j = 0; j < 3 && j <= k; ++j) carry += part[j] * inv[k - j];
            if (i) {
                digit[last - i] = carry & mask;
                carry >>= 24;
            }
        }
        z = (double)carry * trig_scale(shift);
        z -= 8 * (double)(uint64_t)(z * 0.125);
        quadrant = (int)z;
        z -= quadrant;
        if (shift >= 0) {
            int width = 24 - shift;
            quadrant += digit[last - 1] >> width;
            digit[last - 1] &= (1u << width) - 1;
            complement = digit[last - 1] >= (1u << (width - 1));
        } else complement = z >= 0.5;
        if (complement) {
            // Round to the nearer multiple of pi/2 and take 1 - fraction.
            ++quadrant;
            uint32_t borrow = 0;
            for (int i = 0; i < last; ++i) {
                uint32_t sub = digit[i] + borrow;
                digit[i] = (0u - sub) & mask;
                borrow = sub != 0;
            }
            if (shift >= 0) digit[last - 1] &= mask >> shift;
            else z = 1 - z - borrow * trig_scale(shift);
        }
        if (z != 0) break;
        // Cancellation near a multiple of pi/2 needs more input digits.
        bool enough = false;
        for (int i = 4; i < last; ++i) enough |= digit[i] != 0;
        if (enough || last == 18) break;
        int extra = 1;
        while (extra <= 4 && !digit[4 - extra]) ++extra;
        last = last + extra <= 18 ? last + extra : 18;
    }
    if (z == 0) {
        do {
            --last;
            shift -= 24;
        } while (last > 0 && !digit[last]);
    } else {
        uint32_t lead = (uint32_t)(z * trig_scale(-shift));
        digit[last] = lead & mask;
        if (lead >> 24) {
            digit[++last] = lead >> 24;
            shift += 24;
        }
    }
    double fraction[20], product[20] = {0};
    double scale = trig_scale(shift);
    for (int i = last; i >= 0; --i) {
        fraction[i] = scale * digit[i];
        scale *= 0x1p-24;
    }
    // Multiply the fractional part back by pi/2, summing small terms first.
    double head = 0;
    for (int i = 0; i <= last; ++i) {
        double term = 0;
        for (int j = 0; j <= 4 && j + i <= last; ++j)
            term += half_pi[j] * fraction[i + j];
        product[i] = term;
        head += term;
    }
    double tail = product[last] - head;
    for (int i = last - 1; i >= 0; --i) tail += product[i];
    *hi = complement ? -head : head;
    *lo = complement ? -tail : tail;
    return quadrant;
}

// Subtract pi/2 in 33-bit pieces, adding precision after cancellation.
static int trig_reduce(double x, uint32_t top, double *hi, double *lo) {
    TRIG_FP
    if (top >= 0x413921fb) return trig_large((Binary64){.value=x}.bits, hi, lo);
    const double inv = 0x1.45f306dc9c883p-1, nearest = 0x1.8p52;
    const double p1 = 0x1.921fb54400000p+0, t1 = 0x1.0b4611a626331p-34;
    const double p2 = 0x1.0b4611a600000p-34, t2 = 0x1.3198a2e037073p-69;
    const double p3 = 0x1.3198a2e000000p-69, t3 = 0x1.b839a252049c1p-104;
    // Use the same high-word cutoffs as libm for the first four quadrants.
    // Near their centers cancellation requires the general reduction.
    bool refine = top <= 0x400f6a7a ? (top & 0xfffff) == 0x921fb
                 : top == 0x4012d97c || top == 0x401921fb || top > 0x401c463b;
    double n;
    if (refine) n = (x * inv + nearest) - nearest;
    else if (top <= 0x400f6a7a) n = top <= 0x4002d97c ? 1 : 2;
    else n = top <= 0x4015fdbc ? 3 : 4;
    double r = x - n * p1, w = n * t1;
    double head = r - w;
    int exponent = (int)(top >> 20);
    if (refine && exponent - (int)(((Binary64){.value=head}.bits >> 52) & 2047) > 16) {
        double prev = r;
        w = n * p2;
        r = prev - w;
        w = n * t2 - ((prev - r) - w);
        head = r - w;
        if (exponent - (int)(((Binary64){.value=head}.bits >> 52) & 2047) > 49) {
            prev = r;
            w = n * p3;
            r = prev - w;
            w = n * t3 - ((prev - r) - w);
            head = r - w;
        }
    }
    *hi = head;
    *lo = (r - head) - w;
    return (int)n;
}

[[maybe_unused]] static double trig(double x, bool cosine) {
    uint32_t top = ((Binary64){.value=x}.bits >> 32) & 0x7fffffff;
    if (top >= 0x7ff00000) return x - x;
    if (top <= 0x3fe921fb) {
        if (cosine) return top < 0x3e46a09e ? 1.0 : trig_cosine(x, 0);
        return top < 0x3e500000 ? x : trig_sine(x, 0, false);
    }
    double head, tail;
    int q = trig_reduce(x < 0 ? -x : x, top, &head, &tail) + cosine;
    double result = q & 1 ? trig_cosine(head, tail) : trig_sine(head, tail, true);
    return ((q & 2) != 0) != (x < 0 && !cosine) ? -result : result;
}
#ifdef EX_REAL_MATH
#include "real-math.h"
#endif
#undef TRIG_FP
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif
