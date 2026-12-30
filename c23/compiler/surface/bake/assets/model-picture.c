// game/asset-bake/src/model_picture.rs
#include "png.h"
#include <stdlib.h>
#include <string.h>

#ifdef __clang__
#pragma STDC FP_CONTRACT OFF
#endif

static uint32_t bits(float value) {
    return (union { float f; uint32_t u; }){.f = value}.u;
}

static float number(uint32_t value) {
    return (union { float f; uint32_t u; }){.u = value}.f;
}

static float high(float value) {
    return number(bits(value) & 0xfffff000u);
}

/*
 * Derived from FreeBSD msun via libm 0.2.16.
 * Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.
 *
 * Developed at SunPro, a Sun Microsystems, Inc. business.
 * Permission to use, copy, modify, and distribute this
 * software is freely granted, provided that this notice
 * is preserved.
 */
// Only the normal, positive bases of the sRGB curve reach this branch of
// libm::powf. Preserve its binary32 rounding before choosing a mip's nearest byte.
static float power_24(float x) {
    const float y = 2.4f;
    uint32_t ix = bits(x);
    int n = (int)(ix >> 23) - 127;
    uint32_t fraction = ix & 0x7fffff;
    ix = fraction | 0x3f800000;
    bool upper = fraction > 0x1cc471 && fraction < 0x5db3d7;
    if (fraction >= 0x5db3d7) {
        n++;
        ix -= 0x00800000;
    }
    float ax = number(ix);
    float base = upper ? 1.5f : 1.0f;
    float dp_h = upper ? 5.84960938e-01f : 0;
    float dp_l = upper ? 1.56322085e-06f : 0;

    float u = ax - base;
    float v = 1.0f / (ax + base);
    float s = u * v, s_h = high(s);
    float t_h = number((((ix >> 1) & 0xfffff000) | 0x20000000) + 0x00400000 + (upper ? 0x00200000 : 0));
    float t_l = ax - (t_h - base);
    float s_l = v * ((u - s_h * t_h) - s_h * t_l);
    float s2 = s * s;
    float r = s2 * s2 * (6.0000002384e-01f + s2 * (4.2857143283e-01f + s2 * (3.3333334327e-01f +
        s2 * (2.7272811532e-01f + s2 * (2.3066075146e-01f + s2 * 2.0697501302e-01f)))));
    r += s_l * (s_h + s);
    s2 = s_h * s_h;
    t_h = high(3.0f + s2 + r);
    t_l = r - ((t_h - 3.0f) - s2);
    u = s_h * t_h;
    v = s_l * t_h + t_l * s;
    float p_h = high(u + v);
    float p_l = v - (p_h - u);
    float z_h = 9.6191406250e-01f * p_h;
    float z_l = -1.1736857402e-04f * p_h + p_l * 9.6179670095e-01f + dp_l;
    float t1 = high(((z_h + z_l) + dp_h) + (float)n);
    float t2 = z_l - (((t1 - (float)n) - dp_h) - z_h);

    float y1 = high(y);
    p_l = (y - y1) * t1 + y * t2;
    p_h = y1 * t1;
    uint32_t j = bits(p_l + p_h);
    uint32_t magnitude = j & 0x7fffffff;
    n = 0;
    if (magnitude > 0x3f000000) {
        int k = (int)(magnitude >> 23) - 127;
        uint32_t rounded = j + (0x00800000u >> (k + 1));
        k = (int)((rounded & 0x7fffffff) >> 23) - 127;
        p_h -= number(rounded & ~(0x007fffffu >> k));
        n = (int)(((rounded & 0x007fffff) | 0x00800000) >> (23 - k));
        if (j >> 31) n = -n;
    }
    float t = number(bits(p_l + p_h) & 0xffff8000);
    u = t * 6.93145752e-01f;
    v = (p_l - (t - p_h)) * 6.9314718246e-01f + t * 1.42860654e-06f;
    float z = u + v;
    float w = v - (z - u);
    t = z * z;
    t1 = z - t * (1.6666667163e-01f + t * (-2.7777778450e-03f + t * (6.6137559770e-05f +
        t * (-1.6533901999e-06f + t * 4.1381369442e-08f))));
    r = (z * t1) / (t1 - 2.0f) - (w + z * w);
    return number(bits(1.0f - (r - z)) + ((uint32_t)n << 23));
}

static uint8_t encode(const float linear[256], float value) {
    unsigned lo = 1, hi = 255;
    while (lo < hi) {
        unsigned mid = (lo + hi) / 2;
        if (linear[mid] < value) lo = mid + 1;
        else hi = mid;
    }
    return (uint8_t)(value - linear[hi - 1] < linear[hi] - value ? hi - 1 : hi);
}

struct axis {
    uint32_t index[2];
    float weight[2];
};

static struct axis axis(uint32_t i, uint32_t extent, uint32_t size) {
    float at = ((float)i + 0.5f) * (float)extent / (float)size - 0.5f;
    int base = (int)__builtin_floorf(at);
    float fraction = at - (float)base;
    uint32_t first = base < 0 ? 0 : (uint32_t)base;
    uint32_t last = (uint32_t)(base + 1);
    return (struct axis){{first, last < extent ? last : extent - 1}, {1.0f - fraction, fraction}};
}

static void resample(const uint8_t *pixels, uint32_t width, uint32_t height,
                     uint8_t *out, uint32_t size, const float linear[256]) {
    struct axis columns[1024];
    for (uint32_t x = 0; x < size; x++) columns[x] = axis(x, width, size);
    for (uint32_t y = 0; y < size; y++) {
        struct axis row = axis(y, height, size);
        for (uint32_t x = 0; x < size; x++) {
            const struct axis *col = &columns[x];
            float value[4] = {};
            for (unsigned v = 0; v < 2; v++) {
                const uint8_t *p = pixels + row.index[v] * width * 4;
                for (unsigned u = 0; u < 2; u++) {
                    const uint8_t *texel = p + col->index[u] * 4;
                    float weight = col->weight[u] * row.weight[v];
                    for (unsigned k = 0; k < 3; k++) value[k] += weight * linear[texel[k]];
                    value[3] += weight * ((float)texel[3] / 255.0f);
                }
            }
            for (unsigned k = 0; k < 3; k++) *out++ = encode(linear, value[k]);
            *out++ = (uint8_t)(value[3] * 255.0f + 0.5f);
        }
    }
}

struct writer bake_rgba_chain(struct writer png, bool srgb, uint32_t *side) {
    struct asset_png image = bake_png(png, 1024);
    uint32_t longest = image.width > image.height ? image.width : image.height;
    uint32_t size = longest <= 256 ? 256 : longest <= 512 ? 512 : 1024;
    *side = size;
    size_t length = 0;
    for (uint32_t n = size; n; n /= 2) length += n * n * 4;
    uint8_t *rgba = malloc(length);
    if (!rgba) stop("model picture does not fit in memory");
    float linear[256];
    for (unsigned i = 0; i < 256; i++) {
        float s = (float)i / 255.0f;
        linear[i] = !srgb ? s : s <= 0.04045f ? s / 12.92f : power_24((s + 0.055f) / 1.055f);
    }
    if (image.width == size && image.height == size) memcpy(rgba, image.rgba, size * size * 4);
    else resample(image.rgba, image.width, image.height, rgba, size, linear);
    free(image.rgba);
    uint8_t *level = rgba;
    while (size > 1) {
        uint8_t *next = level + size * size * 4;
        resample(level, size, size, next, size / 2, linear);
        size /= 2;
        level = next;
    }
    return (struct writer){rgba, length, length};
}
