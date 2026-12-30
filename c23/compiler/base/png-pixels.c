// The pixels of the first picture of a PNG file, as the png crate (0.18) gives them with
// `Decoder::set_transformations`, `read_info`, `next_frame` and `finish`. The chunks and the rows come from
// png.c; this file unfilters each row, expands it and places it.
#include "outside.h"
#include "base.h"
#include "png-parts.h"

static int distance(int a, int b) {
    return a > b ? a - b : b - a;
}

// The Paeth predictor of PNG (§9.4): the nearest of left, up and upper left to their sum less the upper left.
static uint8_t paeth(uint8_t left, uint8_t up, uint8_t upper_left) {
    int estimate = (int)left + up - upper_left;
    int to_left = distance(estimate, left), to_up = distance(estimate, up);
    int to_upper_left = distance(estimate, upper_left);
    if (to_left <= to_up && to_left <= to_upper_left) return left;
    return to_up <= to_upper_left ? up : upper_left;
}

// Unfilters `cur` in place (PNG §9.2 to §9.4). `prev` is the unfiltered row before it, all zeros for the
// first row of an image or of an Adam7 pass.
static void unfilter(uint8_t filter, uint32_t bpp, const uint8_t *prev, uint8_t *cur, uint64_t len) {
    for (uint64_t i = 0; i < len; i++) {
        uint8_t left = i >= bpp ? cur[i - bpp] : 0;
        uint8_t up = prev[i];
        uint8_t upper_left = i >= bpp ? prev[i - bpp] : 0;
        switch (filter) {
        case 1: cur[i] = (uint8_t)(cur[i] + left); break;
        case 2: cur[i] = (uint8_t)(cur[i] + up); break;
        case 3: cur[i] = (uint8_t)(cur[i] + ((unsigned)left + up) / 2); break;
        case 4: cur[i] = (uint8_t)(cur[i] + paeth(left, up, upper_left)); break;
        default: break;
        }
    }
}

// The sample at `index` of a row of samples below 16 bits, the first sample in the high bits.
static uint8_t sample_at(const uint8_t *row, uint8_t depth, uint32_t index) {
    if (depth == 8) return row[index];
    uint32_t per_byte = 8 / depth;
    uint8_t byte = row[index / per_byte];
    uint32_t shift = 8 - depth * (index % per_byte + 1);
    return (uint8_t)((byte >> shift) & ((1u << depth) - 1));
}

static uint32_t channels_of(uint8_t color_type) {
    return color_type == 0 || color_type == 3 ? 1 : color_type == 4 ? 2 : color_type == 2 ? 3 : 4;
}

// What a pixel becomes: the transformation's state, and the palette as `create_rgba_palette` gives it.
struct converter {
    const struct png *p;
    bool alpha;   // the output has an alpha channel: a tRNS chunk, or ALPHA
    bool strip16; // 16-bit samples keep their high byte
    uint8_t palette[256][4];
};

static bool trns_matches(const struct png *p, const uint8_t *sample, uint32_t count) {
    return p->trns_present && p->trns_len == count && memcmp(sample, p->trns, count) == 0;
}

// The palette entries that the file has, with the alpha of its tRNS chunk when that chunk has no more
// entries than the palette. Entries past the palette are black and opaque.
static void build_palette(struct converter *c) {
    const struct png *p = c->p;
    uint32_t entries = p->palette_len / 3;
    bool trns_usable = p->trns_len <= entries;
    for (unsigned i = 0; i < 256; i++) {
        uint8_t *entry = c->palette[i];
        entry[0] = entry[1] = entry[2] = 0;
        entry[3] = 0xff;
        if (i >= entries) continue;
        memcpy(entry, p->palette + 3 * i, 3);
        if (trns_usable && i < p->trns_len) entry[3] = p->trns[i];
    }
}

// One pixel of the row, `i` in the row's samples, written to `out` at the output's depth.
static void convert_pixel(const struct converter *c, const uint8_t *row, uint32_t i, uint8_t *out) {
    const struct png *p = c->p;
    uint8_t color = p->info.color_type, depth = p->info.bit_depth;
    if (color == 3) {
        const uint8_t *entry = c->palette[sample_at(row, depth, i)];
        memcpy(out, entry, c->alpha ? 4 : 3);
        return;
    }
    if ((color == 0 || color == 4) && depth < 8) {
        uint8_t raw = sample_at(row, depth, i);
        out[0] = (uint8_t)(raw * (uint8_t)(255 / ((1u << depth) - 1)));
        if (c->alpha) out[1] = p->trns_present && raw == p->trns[0] ? 0 : 0xff;
        return;
    }
    uint32_t channels = channels_of(color);
    uint32_t bytes = depth / 8;
    const uint8_t *in = row + (uint64_t)i * channels * bytes;
    bool gray_or_rgb = color == 0 || color == 2;
    if (gray_or_rgb && c->alpha) {
        if (depth == 8) {
            memcpy(out, in, channels);
            out[channels] = trns_matches(p, in, channels) ? 0 : 0xff;
        } else if (c->strip16) {
            for (uint32_t k = 0; k < channels; k++)
                out[k] = in[2 * k];
            out[channels] = trns_matches(p, in, 2 * channels) ? 0 : 0xff;
        } else {
            memcpy(out, in, 2 * channels);
            uint8_t alpha = trns_matches(p, in, 2 * channels) ? 0 : 0xff;
            out[2 * channels] = alpha;
            out[2 * channels + 1] = alpha;
        }
        return;
    }
    if (depth == 16 && c->strip16) {
        for (uint32_t k = 0; k < channels; k++)
            out[k] = in[2 * k];
        return;
    }
    memcpy(out, in, channels * bytes);
}

// The output's bytes per pixel.
static uint32_t output_pixel_bytes(struct png_format f) {
    return channels_of((uint8_t)f.colors) * (f.bit_depth / 8);
}

// The image data's bytes per pixel, for the filters (`bpp_in_prediction`).
static uint32_t prediction_bytes(const struct png *p) {
    return channels_of(p->info.color_type) * ((p->info.bit_depth + 7) >> 3);
}

// The first row meets the palette: a file whose palette is needed has one (`PaletteRequired`), and the crate
// panics on a palette whose length is not a whole number of entries, as it does when it builds the table.
static perr check_palette(const struct png *p) {
    if (p->info.color_type != 3) return nullptr;
    if (!p->info.palette) return png_format_error(TEXT("Missing palette of indexed image."));
    if (p->palette_len % 3 != 0) panic(TEXT("palette length is not a multiple of 3"));
    return nullptr;
}

// Places the pixels of one row: a row of the image, or a row of an Adam7 pass.
static void place_row(const struct converter *c, const struct png_raw_row *row, const uint8_t *samples,
                      uint8_t *pixels, uint32_t width, uint32_t out_bytes) {
    uint32_t count = row->meta.adam7 ? row->meta.samples : width;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t x = i, y = row->meta.line;
        if (row->meta.adam7) {
            uint32_t pass = row->meta.pass;
            x = PNG_ADAM7_X_OFFSET[pass] + i * PNG_ADAM7_X_SAMPLING[pass];
            y = PNG_ADAM7_Y_OFFSET[pass] + row->meta.line * PNG_ADAM7_Y_SAMPLING[pass];
        }
        convert_pixel(c, samples, i, pixels + ((uint64_t)y * width + x) * out_bytes);
    }
}

bool png_read(struct slice bytes, enum png_change change, uint64_t limit, struct png_picture *out,
              struct slice *error) {
    enum png_transform transform = change == PNG_WITH_ALPHA ? PNG_TRANSFORM_ALPHA : PNG_TRANSFORM_COLOR8;
    struct png *p =
        png_new((const uint8_t *)bytes.at, bytes.length, limit ? limit : PNG_LIMIT_BYTES, transform);
    perr e = png_start(p);
    if (e) {
        *error = e->text;
        return false;
    }

    struct png_format format = png_output_format(p);
    uint32_t out_bytes = output_pixel_bytes(format);
    uint64_t width = p->info.width, height = p->info.height;
    uint64_t total = width * height * out_bytes;
    if (total > UINT32_MAX) {
        *error = TEXT("limits are exceeded");
        return false;
    }
    uint8_t *pixels = allocate(total);

    struct converter c = {.p = p,
                          .alpha = p->trns_present || transform == PNG_TRANSFORM_ALPHA,
                          .strip16 = transform == PNG_TRANSFORM_COLOR8};
    uint32_t prediction = prediction_bytes(p);
    uint8_t *prev = allocate(p->rowlen), *cur = allocate(p->rowlen);
    bool first = true;
    for (;;) {
        struct png_raw_row row;
        e = png_next_row(p, &row);
        if (e) {
            *error = e->text;
            return false;
        }
        if (!row.meta.present) break;
        if (first) {
            first = false;
            e = check_palette(p);
            if (e) {
                *error = e->text;
                return false;
            }
            build_palette(&c);
        }
        if (row.meta.line == 0) memset(prev, 0, p->rowlen);
        uint64_t len = row.length - 1;
        memcpy(cur, row.bytes + 1, len);
        unfilter(row.bytes[0], prediction, prev, cur, len);
        place_row(&c, &row, cur, pixels, (uint32_t)width, out_bytes);
        memcpy(prev, cur, len);
    }
    e = png_read_to_end(p);
    if (e) {
        *error = e->text;
        return false;
    }

    out->width = (uint32_t)width;
    out->height = (uint32_t)height;
    out->colors = format.colors;
    out->bit_depth = format.bit_depth;
    out->pixels = (struct u8_list){pixels, (uint32_t)total, (uint32_t)total};
    out->srgb = p->srgb;
    // The crate's `Info::source_gamma` and `source_chromaticities` are only set by the encoder, so a decoded
    // file never sets them; the gAMA and cHRM chunks are read and not reported.
    out->gamma = false;
    out->chromaticities = false;
    out->profile = p->icc;
    out->exif = p->exif;
    return true;
}
