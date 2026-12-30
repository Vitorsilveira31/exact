// web/src/woff2.rs. Section numbers refer to https://www.w3.org/TR/WOFF2/.
#include "woff2.h"
#include "../base/command.h"
#include <brotli/encode.h>
#include <stdlib.h>
#include <string.h>

static uint16_t word(const uint8_t *p) {
    return (uint16_t)(p[0] << 8 | p[1]);
}

static uint32_t number(const uint8_t *p) {
    return (uint32_t)word(p) << 16 | word(p + 2);
}

static void put16(struct builder *out, uint16_t n) {
    put_byte(out, (char)(n >> 8));
    put_byte(out, (char)n);
}

static void put32(struct builder *out, uint32_t n) {
    put16(out, (uint16_t)(n >> 16));
    put16(out, (uint16_t)n);
}

static uint64_t padded(uint64_t n) {
    return (n + 3) & ~UINT64_C(3);
}

// UIntBase128 and 255UInt16, shortest forms (§3.1).
static void base128(struct builder *out, uint32_t n) {
    for (int shift = 28; shift > 0; shift -= 7) {
        if (n >> shift)
            put_byte(out, (char)((n >> shift) | 0x80));
    }
    put_byte(out, (char)(n & 127));
}

static void u255(struct builder *out, uint16_t n) {
    if (n < 253) {
        put_byte(out, (char)n);
    } else if (n < 506) {
        put_byte(out, (char)255);
        put_byte(out, (char)(n - 253));
    } else if (n < 762) {
        put_byte(out, (char)254);
        put_byte(out, (char)(n - 506));
    } else {
        put_byte(out, (char)253);
        put16(out, n);
    }
}

static void entry(struct builder *out, struct slice tag, uint32_t length) {
    // Tag index 63 precedes a literal four-byte tag (§4.1).
    static const char known[][5] = {
        "cmap", "head", "hhea", "hmtx", "maxp", "name", "OS/2", "post", "cvt ", "fpgm",
        "glyf", "loca", "prep", "CFF ", "VORG", "EBDT", "EBLC", "gasp", "hdmx", "kern",
        "LTSH", "PCLT", "VDMX", "vhea", "vmtx", "BASE", "GDEF", "GPOS", "GSUB", "EBSC",
        "JSTF", "MATH", "CBDT", "CBLC", "COLR", "CPAL", "SVG ", "sbix", "acnt", "avar",
        "bdat", "bloc", "bsln", "cvar", "fdsc", "feat", "fmtx", "fvar", "gvar", "hsty",
        "just", "lcar", "mort", "morx", "opbd", "prop", "trak", "Zapf", "Silf", "Glat",
        "Gloc", "Feat", "Sill",
    };
    uint8_t index = 0;
    while (index < 63 && memcmp(known[index], tag.at, 4))
        ++index;
    put_byte(out, (char)index);
    if (index == 63)
        put(out, tag);
    base128(out, length);
}

struct font_table {
    struct slice tag, data;
    uint32_t offset;
};

static int by_offset(const void *a, const void *b) {
    uint32_t x = ((const struct font_table *)a)->offset;
    uint32_t y = ((const struct font_table *)b)->offset;
    return (x > y) - (x < y);
}

static int by_tag(const void *a, const void *b) {
    return slice_compare(((const struct font_table *)a)->tag, ((const struct font_table *)b)->tag);
}

static bool refuse(struct slice *error, struct slice reason) {
    *error = reason;
    return false;
}

struct font {
    struct font_table *tables;
    uint16_t count, glyphs;
    struct slice glyf, loca;
    bool long_offsets;
};

static const struct slice too_large = TEXT("its tables exceed the WOFF2 size limit");

static bool read_font(struct slice source, struct font *font, struct slice *error) {
    const struct slice truncated = TEXT("its table directory is truncated");
    if (source.length < 4)
        return refuse(error, truncated);
    struct slice flavor = slice_to(source, 4);
    if (slice_is(flavor, "ttcf"))
        return refuse(error, TEXT("it is a font collection, not one face"));
    if (!slice_equal(flavor, TEXT("\0\1\0\0")) && !slice_is(flavor, "true") && !slice_is(flavor, "OTTO"))
        return refuse(error, TEXT("its signature is unknown"));
    if (source.length < 6)
        return refuse(error, truncated);
    const uint8_t *p = (const uint8_t *)source.at;
    uint16_t count = word(p + 4);
    struct font_table *tables = allocate(sizeof(*tables) * count);
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t at = 12 + i * 16;
        if (at + 16 > source.length)
            return refuse(error, truncated);
        struct slice tag = slice_range(source, at, at + 4);
        uint32_t start = number(p + at + 8), len = number(p + at + 12);
        if (start > source.length || len > source.length - start)
            return refuse(error, format("its `{}` table runs past the file", lossy_utf8(tag.at, 4)));
        tables[i] = (struct font_table){tag, slice_range(source, start, start + len), start};
    }
    qsort(tables, count, sizeof(*tables), by_offset);
    uint32_t previous = 12 + count * 16;
    for (uint32_t i = 0; i < count; ++i) {
        struct font_table t = tables[i];
        if (t.data.length) {
            if (t.offset < previous)
                return refuse(error, TEXT("its tables overlap"));
            previous = t.offset + t.data.length;
        }
        // Re-encoding invalidates the digital signature (§5).
        if (!slice_is(t.tag, "DSIG"))
            tables[font->count++] = t;
    }
    font->tables = tables;
    qsort(tables, font->count, sizeof(*tables), by_tag);
    struct slice head = {};
    for (uint32_t i = 0; i < font->count; ++i) {
        struct font_table t = tables[i];
        if (i && slice_equal(t.tag, tables[i - 1].tag))
            return refuse(error, TEXT("its directory repeats a table tag"));
        if (slice_is(t.tag, "maxp") && t.data.length >= 6)
            font->glyphs = word((const uint8_t *)t.data.at + 4);
        else if (slice_is(t.tag, "head"))
            head = t.data;
        else if (slice_is(t.tag, "glyf"))
            font->glyf = t.data;
        else if (slice_is(t.tag, "loca"))
            font->loca = t.data;
    }
    if (!font->glyphs)
        return refuse(error, TEXT("its `maxp` table gives no glyph count"));
    if (head.length < 54)
        return refuse(error, TEXT("its `head` table is missing or truncated"));
    if (!!font->glyf.at != !!font->loca.at)
        return refuse(error, TEXT("it has a `glyf` table without `loca`, or `loca` without `glyf`"));
    if (font->glyf.at) {
        uint16_t mode = word((const uint8_t *)head.at + 50);
        if (mode > 1)
            return refuse(error, TEXT("its `loca` format is invalid"));
        font->long_offsets = mode == 1;
    }
    return true;
}

struct outlines {
    struct builder contours, points, flags, glyph, composite, bboxes, instructions;
    uint8_t *bbox_bitmap, *overlap;
    bool overlaps;
    uint64_t rebuilt;
    uint8_t *point_flags;
    int16_t *dx;
    uint32_t capacity;
};

// Each point uses one flag and one to four coordinate bytes (§5.2).
static void triplet(struct outlines *s, bool on_curve, int32_t dx, int32_t dy) {
    uint32_t x = abs(dx), y = abs(dy);
    uint32_t signs = (dx >= 0) + 2 * (dy >= 0);
    uint32_t flag;
    if (!x && y < 1280) {
        put_byte(&s->glyph, (char)y);
        flag = ((y & 0xf00) >> 7) + (dy >= 0);
    } else if (!y && x < 1280) {
        put_byte(&s->glyph, (char)x);
        flag = 10 + ((x & 0xf00) >> 7) + (dx >= 0);
    } else if (x < 65 && y < 65) {
        put_byte(&s->glyph, (char)(((x - 1) << 4) | ((y - 1) & 15)));
        flag = 20 + ((x - 1) & 0x30) + (((y - 1) & 0x30) >> 2) + signs;
    } else if (x < 769 && y < 769) {
        put_byte(&s->glyph, (char)(x - 1));
        put_byte(&s->glyph, (char)(y - 1));
        flag = 84 + 12 * ((x - 1) >> 8) + 4 * ((y - 1) >> 8) + signs;
    } else if (x < 4096 && y < 4096) {
        put_byte(&s->glyph, (char)(x >> 4));
        put_byte(&s->glyph, (char)((x << 4) | (y >> 8)));
        put_byte(&s->glyph, (char)y);
        flag = 120 + signs;
    } else {
        put16(&s->glyph, (uint16_t)x);
        put16(&s->glyph, (uint16_t)y);
        flag = 124 + signs;
    }
    put_byte(&s->flags, (char)(flag + (on_curve ? 0 : 128)));
}

struct cursor {
    const uint8_t *bytes;
    uint32_t length, at;
};

static bool read16(struct cursor *c, uint16_t *out) {
    if (c->length - c->at < 2)
        return false;
    *out = word(c->bytes + c->at);
    c->at += 2;
    return true;
}

static bool hints(struct cursor *c, struct slice *out) {
    uint16_t length;
    if (!read16(c, &length) || c->length - c->at < length)
        return false;
    *out = (struct slice){(const char *)c->bytes + c->at, length};
    c->at += length;
    return true;
}

static bool composite(struct cursor *c, struct outlines *s) {
    bool hinted = false;
    uint16_t component;
    do {
        uint32_t start = c->at;
        TRY(read16(c, &component));
        uint32_t args = component & 1 ? 4 : 2;
        uint32_t scale = component & 8 ? 2 : component & 0x40 ? 4 : component & 0x80 ? 8 : 0;
        uint32_t size = 4 + args + scale;
        if (c->length - start < size)
            return false;
        put(&s->composite, (struct slice){(const char *)c->bytes + start, size});
        c->at = start + size;
        hinted |= (component & 0x100) != 0;
    } while (component & 0x20);
    if (hinted) {
        struct slice instructions;
        TRY(hints(c, &instructions));
        u255(&s->glyph, (uint16_t)instructions.length);
        put(&s->instructions, instructions);
    }
    s->rebuilt += padded(c->at);
    return true;
}

static bool delta(struct cursor *c, uint8_t flag, uint8_t small, uint8_t same, int16_t *out) {
    if (flag & small) {
        if (c->at == c->length)
            return false;
        int16_t d = c->bytes[c->at++];
        *out = flag & same ? d : -d;
    } else if (flag & same) {
        *out = 0;
    } else {
        uint16_t d;
        TRY(read16(c, &d));
        *out = (int16_t)d;
    }
    return true;
}

// A decoder elides unchanged coordinates and stores small deltas in a single byte.
static uint8_t rebuilt_axis(int16_t d, uint8_t small, uint8_t same, uint32_t *size) {
    if (!d)
        return same;
    if (d >= -255 && d <= 255) {
        *size += 1;
        return small | (d > 0 ? same : 0);
    }
    *size += 2;
    return 0;
}

static bool simple(struct cursor *c, uint32_t contours, struct outlines *s, bool *explicit_box) {
    uint32_t total = 0;
    for (uint32_t i = 0; i < contours; ++i) {
        uint16_t end;
        if (!read16(c, &end) || end < total || end == UINT16_MAX)
            return false;
        u255(&s->points, (uint16_t)(end + 1 - total));
        total = end + 1;
    }
    struct slice instructions;
    TRY(hints(c, &instructions));
    // TrueType stores all x coordinates together, then all y coordinates.
    if (s->capacity < total) {
        s->capacity = max_u32(total, 2 * s->capacity);
        s->dx = allocate(s->capacity * sizeof(*s->dx));
        s->point_flags = allocate(s->capacity);
    }
    for (uint32_t i = 0; i < total;) {
        if (c->at == c->length)
            return false;
        uint8_t flag = c->bytes[c->at++];
        uint32_t run = 1;
        if (flag & 8) {
            if (c->at == c->length)
                return false;
            run += c->bytes[c->at++];
        }
        if (run > total - i)
            return false;
        memset(s->point_flags + i, flag, run);
        i += run;
    }
    for (uint32_t i = 0; i < total; ++i)
        TRY(delta(c, s->point_flags[i], 0x02, 0x10, &s->dx[i]));

    int32_t x = 0, y = 0, bounds[] = {INT32_MAX, INT32_MAX, INT32_MIN, INT32_MIN};
    uint32_t size = 12 + 2 * contours + instructions.length;
    uint32_t last = 256, repeats = 0;
    for (uint32_t i = 0; i < total; ++i) {
        uint8_t flag = s->point_flags[i];
        int16_t dx = s->dx[i], dy;
        TRY(delta(c, flag, 0x04, 0x20, &dy));
        uint8_t kept = flag & (i ? 1 : 0x41);
        kept |= rebuilt_axis(dx, 0x02, 0x10, &size);
        kept |= rebuilt_axis(dy, 0x04, 0x20, &size);
        if (last == kept && repeats < 255) {
            ++repeats;
        } else {
            size += 1 + (repeats > 0);
            last = kept;
            repeats = 0;
        }
        triplet(s, flag & 1, dx, dy);
        x += dx;
        y += dy;
        if (x < bounds[0])
            bounds[0] = x;
        if (y < bounds[1])
            bounds[1] = y;
        if (x > bounds[2])
            bounds[2] = x;
        if (y > bounds[3])
            bounds[3] = y;
    }
    s->rebuilt += padded(size + (repeats > 0));
    u255(&s->glyph, (uint16_t)instructions.length);
    put(&s->instructions, instructions);
    for (uint32_t i = 0; i < 4; ++i)
        if ((uint16_t)bounds[i] != word(c->bytes + 2 + 2 * i))
            *explicit_box = true;
    return true;
}

static bool glyph(const struct font *font, uint32_t index, struct outlines *s) {
    uint32_t width = font->long_offsets ? 4 : 2;
    if (font->loca.length < (index + 2) * width)
        return false;
    const uint8_t *entry = (const uint8_t *)font->loca.at + index * width;
    uint32_t start = font->long_offsets ? number(entry) : 2 * word(entry);
    uint32_t end = font->long_offsets ? number(entry + 4) : 2 * word(entry + 2);
    if (start > end || end > font->glyf.length)
        return false;
    if (start == end) {
        put16(&s->contours, 0);
        return true;
    }
    if (end - start < 10)
        return false;
    struct cursor c = {(const uint8_t *)font->glyf.at + start, end - start, 10};
    int16_t contours = (int16_t)word(c.bytes);
    put16(&s->contours, contours < 0 ? UINT16_MAX : (uint16_t)contours);
    if (!contours)
        return !number(c.bytes + 2) && !number(c.bytes + 6);

    uint8_t bit = 0x80 >> (index % 8);
    bool explicit_box = contours < 0;
    if (explicit_box) {
        TRY(composite(&c, s));
    } else {
        TRY(simple(&c, (uint32_t)contours, s, &explicit_box));
        if (s->point_flags[0] & 0x40) {
            s->overlaps = true;
            s->overlap[index / 8] |= bit;
        }
    }
    if (explicit_box) {
        s->bbox_bitmap[index / 8] |= bit;
        put(&s->bboxes, (struct slice){(const char *)c.bytes + 2, 8});
    }
    return true;
}

static bool transform(struct font *font, struct slice *out, struct slice *error) {
    uint32_t box_size = 4 * ((font->glyphs + 31) / 32);
    uint32_t overlap_size = (font->glyphs + 7) / 8;
    struct outlines s = {.bbox_bitmap = allocate(box_size), .overlap = allocate(overlap_size)};
    for (uint32_t i = 0; i < font->glyphs; ++i) {
        // A simple glyph adds at most four coordinate bytes per point and three for its hint length.
        if (s.glyph.length >= UINT32_MAX - 4 * UINT16_MAX - 3)
            return refuse(error, too_large);
        if (!glyph(font, i, &s))
            return refuse(error, format("its glyph {} is malformed", i));
    }

    // The decoder pads each glyph to four bytes. Short offsets wrap at 128 KiB (§5.1).
    font->long_offsets |= s.rebuilt >= (1 << 17);
    struct builder encoded = {};
    put32(&encoded, s.overlaps);
    put16(&encoded, font->glyphs);
    put16(&encoded, font->long_offsets);
    struct builder *streams[] = {&s.contours, &s.points, &s.flags, &s.glyph, &s.composite,
                                 &s.bboxes, &s.instructions};
    uint64_t length = 36 + box_size + (s.overlaps ? overlap_size : 0);
    for (size_t i = 0; i < 7; ++i) {
        length += streams[i]->length;
        if (length >= UINT32_MAX)
            return refuse(error, too_large);
        put32(&encoded, streams[i]->length + (streams[i] == &s.bboxes ? box_size : 0));
    }
    for (size_t i = 0; i < 7; ++i) {
        if (streams[i] == &s.bboxes)
            put(&encoded, (struct slice){(const char *)s.bbox_bitmap, box_size});
        put(&encoded, built(streams[i]));
    }
    if (s.overlaps)
        put(&encoded, (struct slice){(const char *)s.overlap, overlap_size});
    *out = built(&encoded);
    return true;
}

bool web_woff2(struct slice source, struct slice *out, struct slice *error) {
    struct font font = {};
    TRY(read_font(source, &font, error));
    struct slice outlines = {};
    if (font.glyf.at)
        TRY(transform(&font, &outlines, error));
    struct builder directory = {}, stream = {};
    uint64_t sfnt_size = 12 + 16 * font.count;
    for (uint32_t i = 0; i < font.count; ++i) {
        struct font_table t = font.tables[i];
        sfnt_size += padded(t.data.length);
        if (slice_is(t.tag, "loca"))
            continue;
        entry(&directory, t.tag, t.data.length);
        bool glyf = slice_is(t.tag, "glyf");
        if ((glyf ? outlines.length : t.data.length) >= UINT32_MAX - stream.length)
            return refuse(error, too_large);
        if (glyf) {
            // The decoder rebuilds loca from glyf. Their entries must be adjacent (§4.1).
            base128(&directory, outlines.length);
            entry(&directory, TEXT("loca"), (font.glyphs + 1) * (font.long_offsets ? 4 : 2));
            base128(&directory, 0);
            put(&stream, outlines);
        } else {
            uint32_t start = stream.length;
            put(&stream, t.data);
            if (slice_is(t.tag, "head")) {
                // Bit 11 records a lossless modifying transform (§5).
                stream.at[start + 16] |= 8;
                if (font.glyf.at)
                    stream.at[start + 51] = font.long_offsets;
            }
        }
    }
    struct u8_list compressed;
    if (!brotli_write(built(&stream), BROTLI_MAX_QUALITY, 0, true, stream.length, &compressed))
        return refuse(error, TEXT("Brotli failed to encode its tables"));
    uint64_t length = padded(48ULL + directory.length + compressed.count);
    if (length >= UINT32_MAX || sfnt_size > UINT32_MAX)
        return refuse(error, too_large);
    struct builder file = {};
    put(&file, TEXT("wOF2"));
    put(&file, slice_to(source, 4));
    put32(&file, (uint32_t)length);
    put16(&file, font.count);
    put16(&file, 0);
    put32(&file, (uint32_t)sfnt_size);
    put32(&file, compressed.count);
    put16(&file, 1);
    put_bytes(&file, 0, 22);
    put(&file, built(&directory));
    put(&file, text_of_bytes(compressed));
    put_bytes(&file, 0, (uint32_t)length - file.length);
    *out = built(&file);
    return true;
}
