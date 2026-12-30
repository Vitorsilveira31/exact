// game/asset-bake/src/png.rs
#include "png.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <zlib.h>

struct header {
    uint32_t width, height;
    uint8_t depth, colour, channels;
};

struct palette {
    const uint8_t *rgb, *alpha, *key;
    size_t colours, alphas;
};

static uint32_t be(const uint8_t *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static _Noreturn void chunk_error(const uint8_t *kind, const char *suffix) {
    char message[160];
    snprintf(message, sizeof message, "has a chunk (%.4s) %s", (const char *)kind, suffix);
    stop(message);
}

static struct header header(const uint8_t *data, uint32_t max_side) {
    struct header h = {.width = be(data), .height = be(data + 4), .depth = data[8], .colour = data[9]};
    char message[128];
    switch (h.colour) {
    case 0: case 3: h.channels = 1; break;
    case 2: h.channels = 3; break;
    case 4: h.channels = 2; break;
    case 6: h.channels = 4; break;
    default:
        snprintf(message, sizeof message, "has colour type %u, which PNG does not define", h.colour);
        stop(message);
    }
    if (!(h.depth == 8 || (h.depth == 16 && h.colour != 3) ||
          (h.channels == 1 && (h.depth == 1 || h.depth == 2 || h.depth == 4)))) {
        snprintf(message, sizeof message, "has bit depth %u, which colour type %u does not allow", h.depth, h.colour);
        stop(message);
    }
    if (data[10] || data[11])
        stop("names a compression or filter method PNG does not define");
    if (data[12])
        stop("is interlaced; export it with interlacing off (the setting named \"interlaced\", \"Adam7\" or \"progressive\")");
    if (!h.width || !h.height) stop("has a zero width or height");
    if ((uint64_t)h.width * h.height > UINT64_C(16384) * 16384) {
        snprintf(message, sizeof message,
                 "is %u by %u pixels, more than the 16,384-pixel square a picture may hold", h.width, h.height);
        stop(message);
    }
    if (h.width > max_side || h.height > max_side) stop("picture exceeds the largest size class");
    return h;
}

static uint8_t paeth(uint8_t a, uint8_t b, uint8_t c) {
    int p = a + b - c;
    int pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
    if (pa <= pb && pa <= pc) return a;
    return pb <= pc ? b : c;
}

static void unfilter(uint8_t filter, uint8_t *row, const uint8_t *above, size_t stride, unsigned bpp) {
    if (filter == 0) return;
    if (filter > 4) {
        char message[112];
        snprintf(message, sizeof message, "has a row of filter type %u, which PNG does not define", filter);
        stop(message);
    }
    for (size_t i = 0; i < stride; i++) {
        uint8_t a = i >= bpp ? row[i - bpp] : 0;
        uint8_t b = above ? above[i] : 0;
        uint8_t c = above && i >= bpp ? above[i - bpp] : 0;
        switch (filter) {
        case 1: row[i] += a; break;
        case 2: row[i] += b; break;
        case 3: row[i] += (a + b) / 2; break;
        case 4: row[i] += paeth(a, b, c); break;
        }
    }
}

static void convert(struct header h, const uint8_t *row, uint8_t *rgba, struct palette palette) {
    if (h.colour == 6 && h.depth == 8) {
        memcpy(rgba, row, (size_t)h.width * 4);
        return;
    }
    uint32_t mask = (1u << h.depth) - 1;
    for (size_t x = 0; x < h.width; x++, rgba += 4) {
        bool keyed = palette.key != nullptr;
        uint8_t colour[4] = {};
        for (unsigned c = 0; c < h.channels; c++) {
            size_t i = x * h.channels + c;
            uint32_t v;
            if (h.depth == 16) v = (uint32_t)row[2 * i] << 8 | row[2 * i + 1];
            else if (h.depth == 8) v = row[i];
            else {
                size_t bit = i * h.depth;
                v = (row[bit / 8] >> (8 - h.depth - bit % 8)) & mask;
            }
            if (keyed) {
                const uint8_t *key = palette.key + 2 * c;
                keyed = v == ((uint32_t)key[0] << 8 | key[1]);
            }
            colour[c] = h.colour == 3 ? (uint8_t)v : (uint8_t)((v * 255 + mask / 2) / mask);
        }
        if (h.colour == 3) {
            uint8_t i = colour[0];
            if (i >= palette.colours) stop("names a colour past its palette");
            memcpy(rgba, palette.rgb + 3 * i, 3);
            rgba[3] = i < palette.alphas ? palette.alpha[i] : 255;
        } else {
            if (h.colour == 0 || h.colour == 4) rgba[0] = rgba[1] = rgba[2] = colour[0];
            else memcpy(rgba, colour, 3);
            rgba[3] = h.colour == 4 ? colour[1] : h.colour == 6 ? colour[3] : keyed ? 0 : 255;
        }
    }
}

static struct asset_png decode(struct header h, struct palette palette, struct writer idat) {
    if (h.colour == 3 && (!palette.colours || palette.alphas > palette.colours))
        stop("has a palette colour type and no palette, or more alphas than colours");
    if (idat.size < 2 || (idat.data[0] & 15) != 8 || idat.data[0] >> 4 > 7 ||
        ((unsigned)idat.data[0] * 256 + idat.data[1]) % 31 != 0)
        stop("cannot be read: its compressed data is not a zlib stream");
    if (idat.data[1] & 0x20) stop("cannot be read: its compressed data names a preset dictionary");
    unsigned bits = h.channels * h.depth;
    size_t stride = ((size_t)h.width * bits + 7) / 8;
    size_t expected = (stride + 1) * h.height;
    uint8_t *rows = malloc(expected);
    if (!rows) stop("does not fit in memory");
    uLongf actual = expected;
    int result = uncompress(rows, &actual, idat.data, idat.size);
    free(idat.data);
    if (result == Z_BUF_ERROR) stop("cannot be read: its compressed data holds more than its pixels");
    if (result != Z_OK) stop("cannot be read: invalid compressed data or checksum");
    if (actual != expected) stop("cannot be read: its compressed data ends before its pixels do");
    uint8_t *rgba = malloc((size_t)h.width * h.height * 4);
    if (!rgba) stop("does not fit in memory");
    const uint8_t *above = nullptr;
    for (size_t y = 0; y < h.height; y++) {
        uint8_t *row = rows + y * (stride + 1);
        unfilter(row[0], row + 1, above, stride, (bits + 7) / 8);
        convert(h, row + 1, rgba + y * h.width * 4, palette);
        above = row + 1;
    }
    free(rows);
    return (struct asset_png){h.width, h.height, rgba};
}

struct asset_png bake_png(struct writer file, uint32_t max_side) {
    static const uint8_t signature[] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    if (file.size < 8 || memcmp(file.data, signature, 8))
        stop("is not a PNG file: its first eight bytes are not PNG's signature");
    const uint8_t *chunk = file.data + 8;
    size_t left = file.size - 8;
    if (left < 25 || be(chunk) != 13 || memcmp(chunk + 4, "IHDR", 4))
        stop("does not begin with its header (IHDR)");
    struct header h = {};
    struct writer idat = {};
    struct palette palette = {};
    while (left >= 12) {
        uint32_t n = be(chunk);
        const uint8_t *kind = chunk + 4, *data = chunk + 8;
        if (n > INT32_MAX || n > left - 12) chunk_error(kind, "whose length runs past the end of the file");
        if (crc32(0, kind, n + 4) != be(data + n)) chunk_error(kind, "whose checksum is not its data's");
        if (!memcmp(kind, "IHDR", 4)) {
            if (h.width) stop("has two headers (IHDR)");
            h = header(data, max_side);
        } else if (!memcmp(kind, "PLTE", 4)) {
            if (!n || n % 3 || n > 768) stop("has a palette (PLTE) that is not whole entries of three bytes");
            palette.rgb = data;
            palette.colours = n / 3;
        } else if (!memcmp(kind, "tRNS", 4)) {
            if (h.colour == 3) {
                palette.alpha = data;
                palette.alphas = n;
            } else if ((h.colour == 0 || h.colour == 2) && n == 2u * h.channels) {
                palette.key = data;
            } else stop("has transparency (tRNS) its colour type does not allow");
        } else if (!memcmp(kind, "IDAT", 4)) {
            if (n) raw(&idat, data, n);
        } else if (!memcmp(kind, "IEND", 4)) {
            return decode(h, palette, idat);
        } else if (*kind >= 'A' && *kind <= 'Z') {
            char message[128];
            snprintf(message, sizeof message, "has a critical chunk (%.4s) this decoder does not read", (const char *)kind);
            stop(message);
        }
        left -= 12 + n;
        chunk += 12 + n;
    }
    stop("ends before its last chunk (IEND)");
}
