// Reads the chunks of a PNG file as the png crate (0.18) does with `Decoder::new(Cursor::new(bytes))`.
// The chunk stream, the window of image data and the rows are kept here, and png-pixels.c takes the rows
// from them. `png_check` decodes every row without the pixels: the rows' filter bytes are read, and the chunk
// and window positions are those of the crate, so that the first error is the crate's error. The crate's
// error texts are the Display texts of its DecodingError.
#include "outside.h"
#include "base.h"
#include "png-parts.h"

// png-inflate.c
struct zlib *zlib_new(void);
void zlib_reset(struct zlib *z);
bool zlib_is_done(const struct zlib *z);
bool zlib_decompress(struct zlib *z, uint8_t *data, uint64_t buffer_len, const uint8_t *input, uint64_t size,
                     uint64_t *taken, uint64_t *filled, uint64_t *available, const char **error);
bool zlib_finish(struct zlib *z, uint8_t *data, uint64_t buffer_len, uint64_t *filled, uint64_t *available,
                 bool *finished, const char **error);

const uint8_t PNG_ADAM7_X_SAMPLING[7] = {8, 8, 4, 4, 2, 2, 1};
const uint8_t PNG_ADAM7_X_OFFSET[7] = {0, 4, 0, 2, 0, 1, 0};
const uint8_t PNG_ADAM7_Y_SAMPLING[7] = {8, 8, 8, 4, 4, 2, 2};
const uint8_t PNG_ADAM7_Y_OFFSET[7] = {0, 0, 4, 0, 2, 0, 1};

static perr make_error(enum png_error_kind kind, struct slice text) {
    struct png_error *e = NEW(struct png_error);
    e->kind = kind;
    e->text = text;
    return e;
}

static perr format_error(struct slice text) {
    return make_error(ERR_FORMAT, text);
}

perr png_format_error(struct slice text) {
    return format_error(text);
}

static perr eof_error(void) {
    return make_error(ERR_EOF, TEXT("unexpected end of file"));
}

static perr invalid_data_error(void) {
    return make_error(ERR_INVALID_DATA, TEXT("invalid data"));
}

static perr limits_error(void) {
    return make_error(ERR_LIMITS, TEXT("limits are exceeded"));
}

static perr corrupt_error(const char *name) {
    return format_error(format("Corrupt deflate stream. {}", name));
}

static uint32_t be32(const uint8_t *at) {
    return (uint32_t)at[0] << 24 | (uint32_t)at[1] << 16 | (uint32_t)at[2] << 8 | at[3];
}

static uint64_t min64(uint64_t a, uint64_t b) {
    return a < b ? a : b;
}

static uint64_t max64(uint64_t a, uint64_t b) {
    return a > b ? a : b;
}

static bool same_type(const uint8_t *type, const char *name) {
    return memcmp(type, name, 4) == 0;
}

static bool is_critical(const uint8_t *type) {
    return (type[0] & 32) == 0;
}

// The Debug text of a chunk type: the four bytes escaped as `char::escape_debug` does, and its flags.
static struct slice chunk_debug(const uint8_t *type) {
    struct builder b = {};
    put_text(&b, "ChunkType { type: ");
    for (unsigned i = 0; i < 4; i++) {
        uint8_t c = type[i];
        if (c == 0)
            put_text(&b, "\\0");
        else if (c == '\t')
            put_text(&b, "\\t");
        else if (c == '\r')
            put_text(&b, "\\r");
        else if (c == '\n')
            put_text(&b, "\\n");
        else if (c == '\'')
            put_text(&b, "\\'");
        else if (c == '"')
            put_text(&b, "\\\"");
        else if (c == '\\')
            put_text(&b, "\\\\");
        else if (c >= 0x20 && c < 0x7f)
            put_byte(&b, (char)c);
        else if (c < 0x20 || c == 0x7f || (c >= 0x80 && c <= 0xa0) || c == 0xad)
            put_format(&b, "\\u{{{:x}}}", (unsigned)c);
        else
            put_code_point(&b, c);
    }
    put_text(&b, is_critical(type) ? ", critical: true" : ", critical: false");
    put_text(&b, (type[1] & 32) ? ", private: true" : ", private: false");
    put_text(&b, (type[2] & 32) ? ", reserved: true" : ", reserved: false");
    put_text(&b, (type[3] & 32) ? ", safecopy: true }" : ", safecopy: false }");
    return built(&b);
}

// The bytes of a row of the image: the filter byte and the samples at the depth.
static uint64_t raw_row_length(uint8_t color_type, uint8_t bit_depth, uint64_t width) {
    uint64_t channels = color_type == 0 || color_type == 3 ? 1
                        : color_type == 4                  ? 2
                        : color_type == 2                  ? 3
                                                           : 4;
    uint64_t samples = width * channels;
    if (bit_depth == 16) return 1 + samples * 2;
    if (bit_depth == 8) return 1 + samples;
    uint64_t per_byte = 8 / bit_depth;
    return 1 + samples / per_byte + (samples % per_byte > 0);
}

static bool valid_bit_depth(uint8_t n) {
    return n == 1 || n == 2 || n == 4 || n == 8 || n == 16;
}

static const char *bit_depth_name(uint8_t n) {
    return n == 1 ? "One" : n == 2 ? "Two" : n == 4 ? "Four" : n == 8 ? "Eight" : "Sixteen";
}

static const char *color_type_name(uint8_t n) {
    return n == 0 ? "Grayscale" : n == 2 ? "Rgb" : n == 3 ? "Indexed" : n == 4 ? "GrayscaleAlpha" : "Rgba";
}

static bool valid_color_type(uint8_t n) {
    return n == 0 || n == 2 || n == 3 || n == 4 || n == 6;
}

static bool invalid_combination(uint8_t color_type, uint8_t bit_depth) {
    bool small = bit_depth == 1 || bit_depth == 2 || bit_depth == 4;
    return (small && (color_type == 2 || color_type == 4 || color_type == 6))
           || (bit_depth == 16 && color_type == 3);
}

// ---- Chunk parsing -----------------------------------------------------------------------------------

// The chunk data of the current chunk, in the file.
static const uint8_t *chunk_data(const struct png *p) {
    return p->file + p->chunk_at;
}

static perr parse_ihdr(struct png *p) {
    if (p->info.present)
        return format_error(format("Chunk {} must appear at most once.", chunk_debug(p->type)));
    const uint8_t *raw = chunk_data(p);
    uint32_t width = be32(raw), height = be32(raw + 4);
    if (width == 0 || height == 0) return format_error(TEXT("Invalid image dimensions"));
    uint8_t bit_depth = raw[8];
    if (!valid_bit_depth(bit_depth))
        return format_error(format("Invalid bit depth {}.", (unsigned)bit_depth));
    uint8_t color_type = raw[9];
    if (!valid_color_type(color_type))
        return format_error(format("Invalid color type {}.", (unsigned)color_type));
    if (invalid_combination(color_type, bit_depth))
        return format_error(format("Invalid color/depth combination in header: {}/{}",
                                   color_type_name(color_type), bit_depth_name(bit_depth)));
    if (raw[10] != 0) return format_error(format("Unknown compression method {}.", (unsigned)raw[10]));
    if (raw[11] != 0) return format_error(format("Unknown filter method {}.", (unsigned)raw[11]));
    if (raw[12] > 1) return format_error(format("Unknown interlace method {}.", (unsigned)raw[12]));
    p->info = (struct png_info){true, width, height, bit_depth, color_type, raw[12] == 1, false};
    return nullptr;
}

static perr parse_plte(struct png *p) {
    if (p->info.palette)
        return format_error(format("Chunk {} must appear at most once.", chunk_debug(p->type)));
    p->info.palette = true;
    p->palette_len = p->chunk_length;
    memcpy(p->palette, chunk_data(p), p->chunk_length);
    return nullptr;
}

// fcTL: the sequence number, and the frame's bounds, which the first frame must match the image.
static perr parse_fctl(struct png *p) {
    const uint8_t *raw = chunk_data(p);
    uint32_t next = be32(raw);
    if (p->has_seq) {
        if (next != p->seq + 1)
            return format_error(format("Sequence is not in order, expected #{} got #{}.", p->seq + 1, next));
        p->seq = next;
    } else {
        if (next != 0)
            return format_error(format("Sequence is not in order, expected #{} got #{}.", 0u, next));
        p->seq = 0;
    }
    p->has_seq = true;
    zlib_reset(p->zlib);
    p->ready_fdat = p->have_idat;

    uint32_t width = be32(raw + 4), height = be32(raw + 8), x = be32(raw + 12), y = be32(raw + 16);
    uint8_t dispose = raw[24], blend = raw[25];
    if (dispose > 2) return format_error(format("Invalid dispose op {}.", (unsigned)dispose));
    if (blend > 1) return format_error(format("Invalid blend op {}.", (unsigned)blend));
    if (width == 0 || height == 0) return format_error(TEXT("Invalid image dimensions"));
    bool in_x = x <= p->info.width && width <= p->info.width - x;
    bool in_y = y <= p->info.height && height <= p->info.height - y;
    if (!in_x || !in_y) return format_error(TEXT("Sub frame is out-of-bounds."));
    if (!p->have_idat && (x != 0 || y != 0 || width != p->info.width || height != p->info.height))
        return format_error(TEXT("Sub frame is out-of-bounds."));
    return nullptr;
}

// The chunks whose failures are not errors of the image are parsed for their effect only: their
// format errors make them ignored. Only the errors that are not format errors are reported here.
static perr parse_bkgd(struct png *p) {
    if (p->bkgd) return format_error(format("Chunk {} must appear at most once.", chunk_debug(p->type)));
    if (p->have_idat) return format_error(TEXT("Chunk bKGD is invalid after IDAT chunk."));
    uint64_t expected;
    switch (p->info.color_type) {
    case 3:
        if (!p->info.palette) return invalid_data_error();
        expected = 1;
        break;
    case 0:
    case 4: expected = 2; break;
    default: expected = 6;
    }
    if (p->chunk_length != expected)
        return format_error(format("Chunk length wrong: {}", chunk_debug(p->type)));
    p->bkgd = true;
    return nullptr;
}

static perr parse_cicp(struct png *p) {
    if (p->cicp || p->info.palette || p->have_idat) return format_error(TEXT("Chunk cICP is invalid"));
    const uint8_t *raw = chunk_data(p);
    if (raw[3] > 1 || raw[2] != 0) return invalid_data_error();
    p->cicp = true;
    return nullptr;
}

static perr parse_text(struct png *p) {
    if (p->limits < p->chunk_length) return limits_error();
    p->limits -= p->chunk_length;
    return nullptr;
}

// tRNS, as the crate keeps it: a grey or RGB transparency keeps the low byte of each sample below 16 bits.
// Its format errors make the chunk ignored.
static perr parse_trns(struct png *p) {
    if (p->trns_present) return format_error(TEXT("Chunk tRNS must appear at most once."));
    const uint8_t *raw = chunk_data(p);
    uint32_t len = p->chunk_length;
    bool narrow = p->info.bit_depth < 16;
    switch (p->info.color_type) {
    case 0:
        if (len < 2) return format_error(TEXT("Short tRNS chunk."));
        if (narrow) {
            p->trns[0] = raw[1];
            p->trns_len = 1;
        } else {
            memcpy(p->trns, raw, len);
            p->trns_len = len;
        }
        break;
    case 2:
        if (len < 6) return format_error(TEXT("Short tRNS chunk."));
        if (narrow) {
            p->trns[0] = raw[1];
            p->trns[1] = raw[3];
            p->trns[2] = raw[5];
            p->trns_len = 3;
        } else {
            memcpy(p->trns, raw, len);
            p->trns_len = len;
        }
        break;
    case 3:
        if (!p->info.palette) return format_error(TEXT("Chunk tRNS must be after PLTE."));
        if (p->have_idat) return format_error(TEXT("Chunk tRNS must be before IDAT."));
        memcpy(p->trns, raw, len);
        p->trns_len = len;
        break;
    default: return format_error(TEXT("Color type has a bad tRNS chunk."));
    }
    p->trns_present = true;
    return nullptr;
}

// sRGB: the rendering intent, which must name one of the four.
static perr parse_srgb(struct png *p) {
    if (p->have_idat) return format_error(TEXT("Chunk sRGB is invalid after IDAT chunk."));
    if (p->srgb) return format_error(format("Chunk {} must appear at most once.", chunk_debug(p->type)));
    if (chunk_data(p)[0] > 3) return format_error(TEXT("Invalid sRGB rendering intent."));
    p->srgb = true;
    return nullptr;
}

static perr parse_exif(struct png *p) {
    if (p->exif) return format_error(format("Chunk {} must appear at most once.", chunk_debug(p->type)));
    p->exif = true;
    return nullptr;
}

// `fdeflate::decompress_to_vec_bounded`: true when the zlib stream ends within `limit` bytes, with its size.
// A stream that stops short or whose output reaches the limit first is false.
static bool icc_inflate(const uint8_t *input, uint64_t size, uint64_t limit, uint64_t *out_size) {
    struct zlib *z = zlib_new();
    uint8_t *data = nullptr;
    uint64_t buf_len = 0, filled = 0, available = 0, taken_total = 0;
    while (!zlib_is_done(z)) {
        if (taken_total < size) {
            uint64_t need = min64(limit, filled + PNG_WINDOW_GROWTH);
            if (need <= filled) return false; // the output reached the limit before the stream ended
            if (need > buf_len) {
                uint64_t grown = min64(limit, max64(need, 2 * buf_len));
                data = reallocate(data, buf_len, grown);
                buf_len = grown;
            }
            uint64_t taken;
            const char *error;
            if (!zlib_decompress(z, data, buf_len, input + taken_total, size - taken_total, &taken, &filled,
                                 &available, &error))
                return false;
            taken_total += taken;
            continue;
        }
        bool finished;
        const char *error;
        if (!zlib_finish(z, data, buf_len, &filled, &available, &finished, &error)) return false;
        if (!finished) return false;
        break;
    }
    if (!zlib_is_done(z)) return false;
    *out_size = filled;
    return true;
}

// iCCP: the name, then the compression method and the profile. The result is ignored when the profile does
// not inflate within the limit: the chunk then says nothing about the picture, and the limit is not reduced.
static void parse_iccp_raw(struct png *p) {
    const uint8_t *raw = chunk_data(p);
    uint64_t n = p->chunk_length, at = 0;
    for (uint64_t len = 0; len <= 80; len++) {
        if (at >= n) return;
        uint8_t c = raw[at++];
        if ((c == 0 && len == 0) || (c != 0 && len == 80)) return;
        if (c == 0) break;
    }
    if (at >= n || raw[at++] != 0) return;
    uint64_t size;
    if (!icc_inflate(raw + at, n - at, p->limits, &size)) return;
    if (size > p->limits) return;
    p->limits -= size;
    p->icc = true;
}

static perr parse_iccp(struct png *p) {
    if (p->have_idat) return format_error(TEXT("Chunk iCCP is invalid after IDAT chunk."));
    if (p->have_iccp) return format_error(format("Chunk {} must appear at most once.", chunk_debug(p->type)));
    p->have_iccp = true;
    parse_iccp_raw(p);
    return nullptr;
}

// The parse of a chunk, as the crate's parse_chunk, for the chunks whose results change the
// decoding. Ancillary chunks that fail with a format error are ignored by the caller.
static perr parse_chunk(struct png *p) {
    const uint8_t *type = p->type;
    if (same_type(type, "IHDR")) return parse_ihdr(p);
    if (same_type(type, "PLTE")) return parse_plte(p);
    if (same_type(type, "fcTL")) return parse_fctl(p);
    if (same_type(type, "bKGD")) return parse_bkgd(p);
    if (same_type(type, "cICP")) return parse_cicp(p);
    if (same_type(type, "tRNS")) return parse_trns(p);
    if (same_type(type, "sRGB")) return parse_srgb(p);
    if (same_type(type, "eXIf")) return parse_exif(p);
    if (same_type(type, "iCCP")) return parse_iccp(p);
    if (same_type(type, "tEXt") || same_type(type, "zTXt") || same_type(type, "iTXt")) return parse_text(p);
    return nullptr;
}

// The length of a chunk type, and the lengths it may have; false for an unknown type.
static bool chunk_lengths(const uint8_t *type, uint64_t *low, uint64_t *high) {
    static const struct {
        const char *name;
        uint32_t low, high;
    } known[] = {
        {"IHDR", 13, 13},
        {"PLTE", 3, 768},
        {"IEND", 0, 0},
        {"sBIT", 1, 4},
        {"tRNS", 1, 256},
        {"pHYs", 9, 9},
        {"gAMA", 4, 4},
        {"acTL", 8, 8},
        {"fcTL", 26, 26},
        {"cHRM", 32, 32},
        {"sRGB", 1, 1},
        {"cICP", 4, 4},
        {"mDCV", 24, 24},
        {"cLLI", 8, 8},
        {"bKGD", 1, 6},
        {"eXIf", 0, PNG_MAX_CHUNK_LENGTH},
        {"iCCP", 0, PNG_MAX_CHUNK_LENGTH},
        {"tEXt", 0, PNG_MAX_CHUNK_LENGTH},
        {"zTXt", 0, PNG_MAX_CHUNK_LENGTH},
        {"iTXt", 0, PNG_MAX_CHUNK_LENGTH},
    };
    for (unsigned i = 0; i < sizeof known / sizeof *known; i++)
        if (same_type(type, known[i].name)) {
            *low = known[i].low;
            *high = known[i].high;
            return true;
        }
    return false;
}

static perr start_chunk(struct png *p, const uint8_t *type, uint32_t length) {
    uint64_t low, high;
    if (!chunk_lengths(type, &low, &high)) {
        if (is_critical(type))
            return format_error(format("Unrecognized critical chunk: {}", chunk_debug(type)));
        p->action = ACTION_SKIP;
        p->state = STATE_CHUNK_DATA;
        return nullptr;
    }
    if (length < low || length > high) {
        if (same_type(type, "IHDR") || same_type(type, "PLTE") || same_type(type, "IEND")
            || same_type(type, "fcTL"))
            return format_error(format("Chunk length wrong: {}", chunk_debug(type)));
        p->action = ACTION_REJECT;
    } else {
        p->action = ACTION_PROCESS;
    }
    p->state = STATE_CHUNK_DATA;
    return nullptr;
}

// ---- Chunk stream ------------------------------------------------------------------------------------

static void crc_update(struct png *p, const uint8_t *bytes, uint64_t count) {
    for (uint64_t i = 0; i < count; i++) {
        p->crc ^= bytes[i];
        for (unsigned bit = 0; bit < 8; bit++)
            p->crc = p->crc & 1 ? (p->crc >> 1) ^ 0xedb88320u : p->crc >> 1;
    }
}

static void crc_restart(struct png *p) {
    p->crc = 0xffffffffu;
}

static uint32_t crc_sum(const struct png *p) {
    return ~p->crc;
}

// Grows the window's storage to hold `size` bytes.
static void ensure_data(struct png *p, uint64_t size) {
    if (p->data_cap >= size) return;
    uint64_t cap = size > 2 * p->data_cap ? size : 2 * p->data_cap;
    p->data = reallocate(p->data, p->data_cap, cap);
    p->data_cap = cap;
}

static void start_u32(struct png *p, enum png_u32_kind kind) {
    p->state = STATE_U32;
    p->u32_kind = kind;
    p->u32_count = 0;
}

// What one call of the chunk stream reads and produces: how many bytes of the file it took.
static perr parse_u32(struct png *p, enum png_u32_kind kind, const uint8_t *value, bool image, uint32_t taken,
                      uint64_t *consumed, struct png_decoded *out) {
    uint32_t val = be32(value);
    *consumed = taken;
    out->kind = D_NOTHING;

    switch (kind) {
    case U32_SIGNATURE1:
        if (!(value[0] == 137 && value[1] == 80 && value[2] == 78 && value[3] == 71))
            return format_error(TEXT("Invalid PNG signature."));
        start_u32(p, U32_SIGNATURE2);
        return nullptr;
    case U32_SIGNATURE2:
        if (!(value[0] == 13 && value[1] == 10 && value[2] == 26 && value[3] == 10))
            return format_error(TEXT("Invalid PNG signature."));
        start_u32(p, U32_LENGTH);
        return nullptr;
    case U32_LENGTH:
        p->pending_length = val;
        p->u32_kind = U32_TYPE;
        p->state = STATE_U32;
        p->u32_count = 0;
        return nullptr;
    case U32_TYPE: {
        const uint8_t *type = value;
        if (!p->info.present && !same_type(type, "IHDR"))
            return format_error(format("{} chunk appeared before IHDR chunk", chunk_debug(type)));
        if (memcmp(type, p->type, 4) != 0 && (same_type(p->type, "IDAT") || same_type(p->type, "fdAT"))) {
            bool finished = true;
            if (image) {
                const char *error;
                if (!zlib_finish(p->zlib, p->data, p->buf_len, &p->filled, &p->available, &finished, &error))
                    return corrupt_error(error);
            }
            // The type is read again by the next call, as the crate's rewind does.
            memcpy(p->u32_bytes, value, 4);
            p->u32_kind = U32_TYPE;
            p->state = STATE_U32;
            p->u32_count = 4 - taken;
            *consumed = 0;
            if (!finished) {
                out->kind = D_IMAGE_DATA;
                return nullptr;
            }
            memcpy(p->type, type, 4);
            p->ready_idat = false;
            p->ready_fdat = false;
            out->kind = D_IMAGE_DATA_FLUSHED;
            return nullptr;
        }
        memcpy(p->type, type, 4);
        crc_restart(p);
        crc_update(p, type, 4);
        p->remaining = p->pending_length;
        p->chunk_length = p->pending_length;
        p->chunk_at = (uint32_t)(p->pos + 4);
        p->raw_len = 0;
        if (same_type(type, "fdAT")) {
            if (!p->ready_fdat)
                return format_error(format("Unexpected restart of {} chunk sequence", chunk_debug(type)));
            if (p->pending_length < 4) return format_error(TEXT("fdAT chunk shorter than 4 bytes"));
            p->action = ACTION_PROCESS;
            start_u32(p, U32_SEQUENCE);
        } else if (same_type(type, "IDAT")) {
            if (!p->ready_idat)
                return format_error(format("Unexpected restart of {} chunk sequence", chunk_debug(type)));
            p->have_idat = true;
            p->action = ACTION_PROCESS;
            p->state = STATE_IMAGE_DATA;
        } else {
            perr e = start_chunk(p, type, p->pending_length);
            if (e) return e;
        }
        out->kind = D_CHUNK_BEGIN;
        out->length = p->pending_length;
        memcpy(out->type, type, 4);
        return nullptr;
    }
    case U32_CRC: {
        uint32_t sum = crc_sum(p);
        const uint8_t *type = p->type;
        if (val != sum) {
            if (!is_critical(type)) {
                start_u32(p, U32_LENGTH);
                out->kind = D_BAD_ANCILLARY;
                memcpy(out->type, type, 4);
                return nullptr;
            }
            return format_error(format("CRC error: expected 0x{:x} have 0x{:x} while decoding {} chunk.", val,
                                       sum, chunk_debug(type)));
        }
        if (p->action == ACTION_SKIP) {
            start_u32(p, U32_LENGTH);
            out->kind = D_SKIPPED;
            memcpy(out->type, type, 4);
            return nullptr;
        }
        if (p->action == ACTION_REJECT) {
            start_u32(p, U32_LENGTH);
            out->kind = D_BAD_ANCILLARY;
            memcpy(out->type, type, 4);
            return nullptr;
        }
        perr e = parse_chunk(p);
        if (e && e->kind == ERR_FORMAT && !same_type(type, "fcTL") && !is_critical(type))
            e = nullptr, out->kind = D_BAD_ANCILLARY;
        else if (e)
            return e;
        else
            out->kind = D_CHUNK_COMPLETE;
        if (!same_type(type, "IEND")) start_u32(p, U32_LENGTH);
        memcpy(out->type, type, 4);
        return nullptr;
    }
    case U32_SEQUENCE: {
        p->remaining -= 4;
        if (p->has_seq) {
            if (val != p->seq + 1)
                return format_error(
                    format("Sequence is not in order, expected #{} got #{}.", p->seq + 1, val));
            p->seq = val;
        } else {
            return format_error(TEXT("fcTL chunk missing before fdAT chunk."));
        }
        uint8_t bytes[4] = {(uint8_t)(val >> 24), (uint8_t)(val >> 16), (uint8_t)(val >> 8), (uint8_t)val};
        crc_update(p, bytes, 4);
        p->state = STATE_IMAGE_DATA;
        return nullptr;
    }
    }
    return nullptr;
}

// One step of the chunk stream over the file from the current position.
static perr next_state(struct png *p, bool image, uint64_t *consumed, struct png_decoded *out) {
    uint64_t avail = p->size - p->pos;
    const uint8_t *buf = p->file + p->pos;
    out->kind = D_NOTHING;
    *consumed = 0;
    switch (p->state) {
    case STATE_U32: {
        if (p->u32_count == 0 && avail >= 4) return parse_u32(p, p->u32_kind, buf, image, 4, consumed, out);
        uint32_t take = (uint32_t)min64(4 - p->u32_count, avail);
        memcpy(p->u32_bytes + p->u32_count, buf, take);
        p->u32_count += take;
        *consumed = take;
        if (p->u32_count < 4) return nullptr;
        return parse_u32(p, p->u32_kind, p->u32_bytes, image, take, consumed, out);
    }
    case STATE_CHUNK_DATA: {
        if (p->remaining == 0) {
            start_u32(p, U32_CRC);
            return nullptr;
        }
        uint64_t buf_avail = p->raw_cap - p->raw_len;
        uint64_t n = min64(p->remaining, min64(avail, buf_avail));
        crc_update(p, buf, n);
        if (p->action == ACTION_PROCESS) {
            if (p->raw_len == p->raw_cap) {
                if (p->limits == 0) return limits_error();
                uint64_t reserve = min64(p->raw_cap, p->limits);
                p->limits -= reserve;
                p->raw_cap += reserve;
            }
            p->raw_len += n;
        }
        p->remaining -= (uint32_t)n;
        *consumed = n;
        if (p->remaining == 0) start_u32(p, U32_CRC);
        return nullptr;
    }
    case STATE_IMAGE_DATA: {
        uint64_t len = min64(avail, p->remaining);
        uint64_t taken = len;
        if (image) {
            const char *error;
            if (!zlib_decompress(p->zlib, p->data, p->buf_len, buf, len, &taken, &p->filled, &p->available,
                                 &error))
                return corrupt_error(error);
        }
        crc_update(p, buf, taken);
        p->remaining -= (uint32_t)taken;
        *consumed = taken;
        if (p->remaining == 0) start_u32(p, U32_CRC);
        out->kind = D_IMAGE_DATA;
        return nullptr;
    }
    }
    return nullptr;
}

// One event of the chunk stream: the bytes it takes are read from the file, and the event returned.
static perr decode_next(struct png *p, bool image, struct png_decoded *out) {
    out->kind = D_NOTHING;
    if (p->pos >= p->size) return eof_error();
    while (p->pos < p->size) {
        uint64_t consumed;
        struct png_decoded event;
        perr e = next_state(p, image, &consumed, &event);
        if (e) return e;
        p->pos += consumed;
        if (event.kind != D_NOTHING) {
            *out = event;
            return nullptr;
        }
    }
    return nullptr;
}

// ---- Image data window -----------------------------------------------------------------------------

static uint64_t mutable_len(const struct png *p) {
    return p->available > p->current_start ? p->available - p->current_start : 0;
}

static void shift_window(struct png *p, uint64_t discard) {
    memmove(p->data, p->data + discard, p->filled - discard);
    p->current_start -= discard;
    p->available -= discard;
    p->filled -= discard;
    if (p->prev == PREV_IN_PLACE) p->prev_start -= discard;
}

// Decodes image data into the window: true when the image data is complete.
static perr decode_image_data(struct png *p, bool image, bool *done) {
    struct png_decoded event;
    *done = false;
    perr e = decode_next(p, image, &event);
    if (e) return e;
    *done = event.kind == D_IMAGE_DATA_FLUSHED;
    return nullptr;
}

// UnfilteringBuffer::with_unfilled_buffer, with the decoding of the image data in it.
static perr fill_window(struct png *p, bool *done) {
    uint64_t discard = min64(p->available, p->prev == PREV_IN_PLACE ? p->prev_start : p->current_start);
    if (discard >= p->shift_back_limit && p->filled >= p->buf_len / 2) shift_window(p, discard);
    if (p->filled + PNG_WINDOW_GROWTH > p->buf_len) p->buf_len = p->filled + PNG_WINDOW_GROWTH;
    if (p->remaining_bytes < UINT64_MAX && p->filled + p->remaining_bytes < p->buf_len)
        p->buf_len = p->filled + p->remaining_bytes;
    ensure_data(p, p->buf_len);

    uint64_t old = p->filled;
    perr e = decode_image_data(p, true, done);
    p->remaining_bytes -= p->filled - old;
    if (p->remaining_bytes == 0) p->available = p->filled;
    return e;
}

static void mark_consumed(struct png *p) {
    p->consumed = true;
}

// The filter byte of a row must name one of the five filters, which is what the crate checks.
static perr check_filter(const struct png *p) {
    uint8_t filter = p->data[p->current_start];
    if (filter > 4) return format_error(format("Unknown filter method {}.", (unsigned)filter));
    return nullptr;
}

static void reset_prev(struct png *p) {
    p->prev = PREV_NONE;
}

static perr unfilter_in_place(struct png *p, uint64_t rowlen) {
    perr e = check_filter(p);
    if (e) return e;
    reset_prev(p);
    p->prev = PREV_IN_PLACE;
    p->prev_start = p->current_start + 1;
    p->current_start += rowlen;
    return nullptr;
}

static perr unfilter_scratch(struct png *p, uint64_t rowlen) {
    perr e = check_filter(p);
    if (e) return e;
    reset_prev(p);
    p->current_start += rowlen;
    return nullptr;
}

static perr next_raw_row(struct png *p, uint64_t rowlen) {
    while (mutable_len(p) < rowlen) {
        if (p->consumed) return format_error(TEXT("IDAT or fDAT chunk does not have enough data for image."));
        bool done;
        perr e = fill_window(p, &done);
        if (e) {
            if (e->kind == ERR_EOF && p->filled - p->current_start >= rowlen)
                return unfilter_scratch(p, rowlen);
            return e;
        }
        if (done) mark_consumed(p);
    }
    return unfilter_in_place(p, rowlen);
}

static perr finish_decoding(struct png *p) {
    if (p->consumed) return nullptr;
    for (;;) {
        bool done;
        perr e = decode_image_data(p, false, &done);
        if (e) return e;
        if (done) break;
    }
    mark_consumed(p);
    return nullptr;
}

// ---- Rows ---------------------------------------------------------------------------------------------

static uint32_t pass_count(uint32_t size, uint8_t offset, uint8_t sampling) {
    uint32_t rest = size > offset ? size - offset : 0;
    return (rest + sampling - 1) / sampling;
}

static void pass_start(struct png_row_iter *it) {
    it->line_width = pass_count(it->width, PNG_ADAM7_X_OFFSET[it->pass], PNG_ADAM7_X_SAMPLING[it->pass]);
    it->lines = pass_count(it->height, PNG_ADAM7_Y_OFFSET[it->pass], PNG_ADAM7_Y_SAMPLING[it->pass]);
    it->line = 0;
}

static struct png_row row_iter_next(struct png_row_iter *it) {
    if (!it->adam7) {
        struct png_row r = {};
        if (it->next_line < it->height) {
            r.present = true;
            r.line = it->next_line++;
        }
        return r;
    }
    for (;;) {
        if (it->line < it->lines && it->line_width > 0) {
            struct png_row r = {true, true, it->line, it->line_width, it->pass};
            it->line++;
            return r;
        }
        if (it->pass >= 6) return (struct png_row){};
        it->pass++;
        pass_start(it);
    }
}

perr png_next_row(struct png *p, struct png_raw_row *out) {
    out->meta = (struct png_row){};
    if (!p->cur.present) return finish_decoding(p);
    struct png_row r = p->cur;
    if (r.line == 0) reset_prev(p);
    uint64_t rowlen = r.adam7 ? raw_row_length(p->info.color_type, p->info.bit_depth, r.samples) : p->rowlen;
    perr e = next_raw_row(p, rowlen);
    if (e) return e;
    out->meta = r;
    out->bytes = p->data + (p->current_start - rowlen);
    out->length = rowlen;
    p->cur = row_iter_next(&p->it);
    return nullptr;
}

// ---- Setup ------------------------------------------------------------------------------------------

struct png_format png_output_format(const struct png *p) {
    struct png_format f = {(enum png_colors)p->info.color_type, p->info.bit_depth};
    if (p->transform == PNG_NO_TRANSFORM) return f;
    if (f.bit_depth == 16 && p->transform == PNG_TRANSFORM_COLOR8)
        f.bit_depth = 8;
    else if (f.bit_depth < 8)
        f.bit_depth = 8;
    bool has_trns = p->trns_present || p->transform == PNG_TRANSFORM_ALPHA;
    if (f.colors == PNG_GRAY && has_trns)
        f.colors = PNG_GRAY_ALPHA;
    else if (f.colors == PNG_RGB && has_trns)
        f.colors = PNG_RGBA;
    else if (f.colors == PNG_PALETTE)
        f.colors = has_trns ? PNG_RGBA : PNG_RGB;
    return f;
}

// The bytes of a row of pixels after the transformation, without the filter byte.
static uint64_t output_line_length(struct png_format f, uint32_t width) {
    return raw_row_length((uint8_t)f.colors, f.bit_depth, width) - 1;
}

// The rows of the first frame, and the window of its image data; the reserve of one row (LimitsExceeded).
static perr start_image(struct png *p) {
    uint64_t sized = p->info.width;
    p->it =
        (struct png_row_iter){.adam7 = p->info.interlaced, .width = p->info.width, .height = p->info.height};
    if (p->info.interlaced) pass_start(&p->it);
    p->rowlen = raw_row_length(p->info.color_type, p->info.bit_depth, sized);
    p->cur = row_iter_next(&p->it);

    uint64_t frame_bytes = 0;
    if (p->info.interlaced) {
        for (unsigned pass = 0; pass < 7; pass++) {
            uint32_t samples =
                pass_count(p->info.width, PNG_ADAM7_X_OFFSET[pass], PNG_ADAM7_X_SAMPLING[pass]);
            uint32_t lines = pass_count(p->info.height, PNG_ADAM7_Y_OFFSET[pass], PNG_ADAM7_Y_SAMPLING[pass]);
            frame_bytes += raw_row_length(p->info.color_type, p->info.bit_depth, samples) * lines;
        }
    } else {
        frame_bytes = p->rowlen * p->info.height;
    }
    p->buf_len = 0;
    p->filled = 0;
    p->available = 0;
    p->current_start = 0;
    p->remaining_bytes = frame_bytes;
    p->prev = PREV_NONE;
    p->consumed = false;
    // The window moves its data back only after this many bytes are free: a policy for memory, not for the answer.
    uint64_t shift_back = (p->rowlen * 4 + 63) / 64 * 64;
    p->shift_back_limit = shift_back > 128 * 1024 ? shift_back : 128 * 1024;

    uint64_t buflen = output_line_length(png_output_format(p), p->info.width);
    if (p->limits < buflen) return limits_error();
    p->limits -= buflen;
    return nullptr;
}

static perr read_until_image_data(struct png *p) {
    for (;;) {
        struct png_decoded event;
        perr e = decode_next(p, false, &event);
        if (e) return e;
        if (event.kind == D_CHUNK_BEGIN && (same_type(event.type, "IDAT") || same_type(event.type, "fdAT")))
            return nullptr;
        if (event.kind == D_CHUNK_COMPLETE && same_type(event.type, "IEND"))
            return format_error(TEXT("IDAT or fdAT chunk is missing."));
    }
}

static perr read_info(struct png *p) {
    while (!p->info.present) {
        struct png_decoded event;
        perr e = decode_next(p, false, &event);
        if (e) return e;
    }
    p->rowlen = raw_row_length(p->info.color_type, p->info.bit_depth, p->info.width);
    // Only the size of the output pixels is checked, here and before the chunks after IHDR are read: the file's
    // own rows may be larger, as 16-bit samples are when they are reduced to 8 bits.
    uint64_t outlen = output_line_length(png_output_format(p), p->info.width);
    if (outlen != 0 && p->info.height > UINT64_MAX / outlen) return limits_error();
    if (outlen * p->info.height > INT64_MAX) return limits_error();
    perr e = read_until_image_data(p);
    if (e) return e;
    return start_image(p);
}

struct png *png_new(const uint8_t *file, uint64_t size, uint64_t limit, enum png_transform transform) {
    struct png *p = NEW(struct png);
    p->file = file;
    p->size = size;
    p->limits = limit;
    p->transform = transform;
    p->raw_cap = PNG_CHUNK_BUFFER_SIZE;
    p->zlib = zlib_new();
    p->ready_idat = true;
    p->action = ACTION_PROCESS;
    p->u32_kind = U32_SIGNATURE1;
    return p;
}

perr png_start(struct png *p) {
    return p->size ? read_info(p) : eof_error();
}

perr png_read_to_end(struct png *p) {
    for (;;) {
        struct png_decoded event;
        perr e = decode_next(p, false, &event);
        if (e) return e;
        if (event.kind == D_CHUNK_COMPLETE && same_type(event.type, "IEND")) return nullptr;
    }
}

bool png_check(struct u8_list bytes, struct slice *error) {
    struct png *p = png_new(bytes.at, bytes.count, PNG_LIMIT_BYTES, PNG_NO_TRANSFORM);
    perr e = png_start(p);
    bool has_row = true;
    while (!e && has_row) {
        struct png_raw_row row;
        e = png_next_row(p, &row);
        has_row = row.meta.present;
    }
    if (e) {
        *error = e->text;
        return false;
    }
    return true;
}
