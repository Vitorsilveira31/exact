// game/asset-bake/src/astc.rs and model_picture.rs (LLP 1226.001 D2)
#include "assets.h"
#include <string.h>

struct endpoints {
    uint8_t lo[4], hi[4];
};

static unsigned rgb_sum(const uint8_t p[4]) {
    return p[0] + p[1] + p[2];
}

static struct endpoints extremes(const uint8_t pixels[16][4]) {
    uint8_t min[4] = {255, 255, 255, 255}, max[4] = {};
    int sum[4] = {};
    for (unsigned i = 0; i < 16; ++i) {
        for (unsigned c = 0; c < 4; ++c) {
            uint8_t v = pixels[i][c];
            if (v < min[c])
                min[c] = v;
            if (v > max[c])
                max[c] = v;
            sum[c] += v;
        }
    }

    // Orient each channel along the widest axis. Ties keep the first channel.
    unsigned axis = 0;
    for (unsigned c = 1; c < 4; ++c)
        if (max[c] - min[c] > max[axis] - min[axis])
            axis = c;
    struct endpoints pair;
    for (unsigned c = 0; c < 4; ++c) {
        int64_t covariance = 0;
        for (unsigned i = 0; i < 16; ++i)
            covariance += (16 * pixels[i][axis] - sum[axis]) * (16 * pixels[i][c] - sum[c]);
        pair.lo[c] = covariance < 0 ? max[c] : min[c];
        pair.hi[c] = covariance < 0 ? min[c] : max[c];
    }
    return pair;
}

static void encode_block(const uint8_t pixels[16][4], struct writer *out) {
    if (!memcmp(pixels, pixels + 1, 15 * 4)) {
        // LDR void extent with each channel expanded from eight to sixteen bits.
        uint8_t solid[16] = {0xfc, 0xfd, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
        for (unsigned c = 0; c < 4; ++c) {
            solid[8 + 2 * c] = pixels[0][c];
            solid[9 + 2 * c] = pixels[0][c];
        }
        raw(out, solid, sizeof solid);
        return;
    }

    struct endpoints pair = extremes(pixels);
    // ASTC applies blue contraction if the second RGB sum is smaller.
    bool swap = rgb_sum(pair.hi) < rgb_sum(pair.lo);
    const uint8_t *first = swap ? pair.hi : pair.lo;
    const uint8_t *last = swap ? pair.lo : pair.hi;
    bool opaque = first[3] == 255 && last[3] == 255;
    unsigned channels = opaque ? 3 : 4;
    unsigned bits = opaque ? 3 : 2;
    static const uint8_t rgb_weights[] = {0, 9, 18, 27, 37, 46, 55, 64};
    static const uint8_t rgba_weights[] = {0, 21, 43, 64};
    const uint8_t *weights = opaque ? rgb_weights : rgba_weights;

    // One partition, CEM 8 or 12 at bit 13, then interleaved endpoints at bit 17.
    uint8_t block[16] = {opaque ? 0x53 : 0x42, opaque ? 0 : 0x80, 1};
    for (unsigned c = 0; c < channels; ++c) {
        block[2 + 2 * c] |= first[c] << 1;
        block[3 + 2 * c] = (first[c] >> 7) | (last[c] << 1);
        block[4 + 2 * c] = last[c] >> 7;
    }
    int palette[8][4];
    for (unsigned q = 0; q < (1u << bits); ++q) {
        int w = weights[q];
        for (unsigned c = 0; c < channels; ++c)
            palette[q][c] = ((64 - w) * first[c] + w * last[c] + 32) >> 6;
    }
    for (unsigned i = 0; i < 16; ++i) {
        unsigned best = 0, least = UINT32_MAX;
        for (unsigned q = 0; q < (1u << bits); ++q) {
            unsigned error = 0;
            for (unsigned c = 0; c < channels; ++c) {
                int d = palette[q][c] - pixels[i][c];
                error += d * d;
            }
            if (error < least) {
                best = q;
                least = error;
            }
        }
        // The weight stream starts at the high end and runs backwards bit by bit.
        for (unsigned b = 0; b < bits; ++b) {
            unsigned pos = 127 - (i * bits + b);
            block[pos / 8] |= ((best >> b) & 1) << (pos % 8);
        }
    }
    raw(out, block, sizeof block);
}

struct writer bake_astc_chain(struct writer rgba, uint32_t side, bool srgb) {
    // The resampler has already applied the colour space of the EXAR record.
    (void)srgb;
    if (side != 256 && side != 512 && side != 1024)
        stop("Invalid model picture size class");
    size_t expected = 0;
    for (uint32_t n = side; n; n >>= 1)
        expected += n * n * 4;
    if (!rgba.data || rgba.size != expected)
        stop("Invalid RGBA mip chain length");
    struct writer out = {};
    const uint8_t *level = rgba.data;
    for (; side; side >>= 1) {
        for (uint32_t y = 0; y < side; y += 4) {
            for (uint32_t x = 0; x < side; x += 4) {
                uint8_t pixels[16][4];
                for (unsigned i = 0; i < 16; ++i) {
                    uint32_t px = x + i % 4, py = y + i / 4;
                    if (px >= side)
                        px = side - 1;
                    if (py >= side)
                        py = side - 1;
                    memcpy(pixels[i], level + (py * side + px) * 4, 4);
                }
                encode_block(pixels, &out);
            }
        }
        level += side * side * 4;
    }
    return out;
}
