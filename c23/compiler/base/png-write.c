// Writes a PNG file of 8-bit pixels as the png crate (0.18.1) does with `Encoder::new`, `set_color`, `set_depth`,
// `set_compression`, `set_filter`, `write_header`, `write_image_data` and `finish`. Every row is filtered with the
// chosen filter, and the rows, each with its filter byte, form one zlib stream. The compressor follows the level:
// fdeflate for `Fast` (with stored blocks when its output is larger than the stored size), stored blocks for
// `NoCompression` (which never filters), and the one-shot miniz_oxide stream at level 6 or 9 for the others.
#include "command.h"
#include "base.h"

// png-write-tables.c: the fdeflate 0.3.7 tables that the Fast compressor uses.
extern const uint8_t fdeflate_huffman_lengths[286];
extern const uint16_t fdeflate_length_to_symbol[256];
extern const uint8_t fdeflate_length_to_len_extra[256];
extern const uint32_t fdeflate_bitmasks[17];

#define PNG_MAX_IDAT_LENGTH 0x7fffffffu
#define STORED_BLOCK_MAX 65535u
#define FDEFLATE_SYMBOLS 286
#define FDEFLATE_END_OF_BLOCK 256
#define FDEFLATE_LENGTH_258 285

// ---- Row filters (png::filter, the filter_internal and adaptive_filter functions) --------------------------

static uint8_t max8(uint8_t a, uint8_t b) {
    return a > b ? a : b;
}
static uint8_t min8(uint8_t a, uint8_t b) {
    return a < b ? a : b;
}
static uint8_t abs_diff8(uint8_t a, uint8_t b) {
    return (uint8_t)(max8(a, b) - min8(a, b));
}

// The Paeth predictor in the unsigned-byte form of the FPNGE encoder: the same choice as the PNG
// specification, from unsigned bytes only.
static uint8_t paeth(uint8_t a, uint8_t b, uint8_t c) {
    uint8_t pa = abs_diff8(b, c);
    uint8_t pb = abs_diff8(a, c);
    uint8_t pc = (a < c) == (c < b) ? abs_diff8(pa, pb) : 255;
    if (pa <= pb && pa <= pc) return a;
    if (pb <= pc) return b;
    return c;
}

// The row `cur` filtered by the PNG filter `method` (0 to 4), with `bpp` bytes a pixel, into `out`.
static void filter_with(enum png_filter method, uint32_t bpp, uint64_t len, const uint8_t *prev,
                        const uint8_t *cur, uint8_t *out) {
    for (uint64_t i = 0; i < len; i++) {
        bool first = i < bpp;
        uint8_t left = first ? 0 : cur[i - bpp];
        uint8_t upper_left = first ? 0 : prev[i - bpp];
        uint8_t value = cur[i];
        switch (method) {
        case PNG_NO_FILTER: out[i] = value; break;
        case PNG_SUB: out[i] = first ? value : (uint8_t)(value - left); break;
        case PNG_UP: out[i] = (uint8_t)(value - prev[i]); break;
        case PNG_AVERAGE: {
            // The floor of the mean without an overflow. The first pixel has no left neighbour.
            uint8_t mean =
                first ? (uint8_t)(prev[i] / 2) : (uint8_t)((left & prev[i]) + ((left ^ prev[i]) >> 1));
            out[i] = (uint8_t)(value - mean);
            break;
        }
        case PNG_PAETH:
            out[i] = (uint8_t)(value - (first ? paeth(0, prev[i], 0) : paeth(left, prev[i], upper_left)));
            break;
        default: break;
        }
    }
}

// The sum of the magnitudes of the bytes read as signed values: the cost the adaptive choice minimizes.
static uint64_t row_cost(const uint8_t *row, uint64_t len) {
    uint64_t sum = 0;
    for (uint64_t i = 0; i < len; i++)
        sum += row[i] < 128 ? row[i] : 256 - row[i];
    return sum;
}

// The adaptive choice: the cheapest of Up, Sub, Average and Paeth, the last one of equal cost, and the first
// one of cost zero. The output is left in `out` for the chosen filter.
static enum png_filter filter_adaptive(uint32_t bpp, uint64_t len, const uint8_t *prev, const uint8_t *cur,
                                       uint8_t *out) {
    static const enum png_filter candidates[4] = {PNG_UP, PNG_SUB, PNG_AVERAGE, PNG_PAETH};
    uint64_t min_cost = UINT64_MAX;
    enum png_filter choice = PNG_NO_FILTER;
    for (uint32_t k = 0; k < 4; k++) {
        filter_with(candidates[k], bpp, len, prev, cur, out);
        uint64_t cost = row_cost(out, len);
        if (cost <= min_cost) {
            min_cost = cost;
            choice = candidates[k];
            if (cost == 0) return choice;
        }
    }
    if (choice != PNG_PAETH) filter_with(choice, bpp, len, prev, cur, out);
    return choice;
}

// The filter type byte of a row, and the filtered row in `out`.
static enum png_filter filter_row(enum png_filter method, uint32_t bpp, uint64_t len, const uint8_t *prev,
                                  const uint8_t *cur, uint8_t *out) {
    if (method == PNG_ADAPTIVE) return filter_adaptive(bpp, len, prev, cur, out);
    filter_with(method, bpp, len, prev, cur, out);
    return method;
}

// The rows of the picture, each as its filter byte and its filtered bytes: `rows` rows of `row_len` bytes.
static uint8_t *filtered_rows(const uint8_t *pixels, uint64_t row_len, uint64_t rows, uint32_t bpp,
                              enum png_filter method) {
    uint64_t len = row_len - 1;
    uint8_t *stream = allocate(row_len * rows);
    uint8_t *zeros = allocate(len);
    const uint8_t *prev = zeros;
    for (uint64_t y = 0; y < rows; y++) {
        const uint8_t *cur = pixels + y * len;
        uint8_t *line = stream + y * row_len;
        line[0] = filter_row(method, bpp, len, prev, cur, line + 1);
        prev = cur;
    }
    return stream;
}

// ---- Adler-32 and CRC-32 -----------------------------------------------------------------------------------

struct adler {
    uint32_t a, b;
};

static void adler_add(struct adler *sum, const uint8_t *bytes, uint64_t count) {
    for (uint64_t i = 0; i < count; i++) {
        sum->a = (sum->a + bytes[i]) % 65521;
        sum->b = (sum->b + sum->a) % 65521;
    }
}

static uint32_t adler_value(const struct adler *sum) {
    return sum->b << 16 | sum->a;
}

static uint32_t crc_feed(uint32_t crc, const uint8_t *bytes, uint64_t count) {
    for (uint64_t i = 0; i < count; i++) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; bit++)
            crc = crc & 1 ? (crc >> 1) ^ 0xedb88320u : crc >> 1;
    }
    return crc;
}

// ---- Output bytes -------------------------------------------------------------------------------------------

static void push_be32(struct u8_list *out, uint32_t value) {
    for (int shift = 24; shift >= 0; shift -= 8)
        PUSH(out, (uint8_t)(value >> shift));
}

static void push_bytes(struct u8_list *out, const uint8_t *bytes, uint64_t count) {
    for (uint64_t i = 0; i < count; i++)
        PUSH(out, bytes[i]);
}

static void push_chunk(struct u8_list *out, const char *name, const uint8_t *data, uint64_t count) {
    push_be32(out, (uint32_t)count);
    push_bytes(out, (const uint8_t *)name, 4);
    push_bytes(out, data, count);
    uint32_t crc = crc_feed(0xffffffffu, (const uint8_t *)name, 4);
    push_be32(out, crc_feed(crc, data, count) ^ 0xffffffffu);
}

// ---- Stored blocks (fdeflate's StoredOnlyCompressor, and the fallback of the Fast compressor) -----------------

// `raw_size` as `StoredOnlyCompressor::compressed_size` counts it.
static uint64_t stored_size(uint64_t raw_size) {
    uint64_t sized = raw_size == 0 ? 0 : raw_size - 1;
    return (sized / STORED_BLOCK_MAX) * (STORED_BLOCK_MAX + 5u) + (raw_size % STORED_BLOCK_MAX + 5u) + 6u;
}

// A zlib stream of stored blocks: every block holds up to 65535 bytes, and the last one is flagged.
static struct u8_list stored_zlib(const uint8_t *raw, uint64_t count) {
    struct u8_list out = {nullptr, 0, 0};
    PUSH(&out, 0x78);
    PUSH(&out, 0x01);
    uint64_t left = count, at = 0;
    do {
        uint16_t take = (uint16_t)(left > STORED_BLOCK_MAX ? STORED_BLOCK_MAX : left);
        bool last = left <= STORED_BLOCK_MAX;
        PUSH(&out, last ? 1 : 0);
        uint16_t complement = (uint16_t)~take;
        PUSH(&out, (uint8_t)(take & 0xff));
        PUSH(&out, (uint8_t)(take >> 8));
        PUSH(&out, (uint8_t)(complement & 0xff));
        PUSH(&out, (uint8_t)(complement >> 8));
        push_bytes(&out, raw + at, take);
        at += take;
        left -= take;
    } while (left > 0);
    struct adler sum = {1, 0};
    adler_add(&sum, raw, count);
    push_be32(&out, adler_value(&sum));
    return out;
}

// ---- The Fast compressor: fdeflate 0.3.7 (compress.rs), one block of fixed codes per picture ------------------

// The first 53 bytes of the header, then the five bits of the last byte: a dynamic block header that the crate
// writes before the data.
static const uint8_t fdeflate_header[54] = {
    120, 1,   237, 192, 3,   160, 36,  89,  150, 198, 241, 255, 119, 238, 141, 200, 204, 167,
    114, 75,  99,  174, 109, 219, 182, 109, 219, 182, 109, 219, 182, 109, 105, 140, 158, 150,
    74,  175, 158, 50,  51,  34,  238, 249, 118, 183, 106, 122, 166, 135, 59,  107, 213, 15,
};

struct fdeflate {
    struct u8_list out;
    uint64_t buffer; // bits not yet written, the first one lowest
    uint8_t nbits;
    uint16_t codes[FDEFLATE_SYMBOLS];
    struct adler sum;
};

// The code of each symbol from its length: the canonical codes, each bit-reversed (`compute_codes`).
static uint16_t reverse16(uint16_t value) {
    uint16_t reversed = 0;
    for (int bit = 0; bit < 16; bit++) {
        reversed = (uint16_t)(reversed << 1 | (value & 1));
        value >>= 1;
    }
    return reversed;
}

static void compute_codes(uint16_t codes[FDEFLATE_SYMBOLS]) {
    uint32_t code = 0;
    for (uint32_t len = 1; len <= 16; len++) {
        for (uint32_t symbol = 0; symbol < FDEFLATE_SYMBOLS; symbol++) {
            if (fdeflate_huffman_lengths[symbol] != len) continue;
            codes[symbol] = (uint16_t)(reverse16((uint16_t)code) >> (16 - len));
            code++;
        }
        code <<= 1;
    }
}

// `write_bits`: the low `count` bits of `bits`, lowest first, through a 64-bit buffer.
static void fdeflate_bits(struct fdeflate *c, uint64_t bits, uint8_t count) {
    c->buffer |= bits << c->nbits;
    c->nbits += count;
    if (c->nbits < 64) return;
    for (int shift = 0; shift < 64; shift += 8)
        PUSH(&c->out, (uint8_t)(c->buffer >> shift));
    c->nbits -= 64;
    uint8_t moved = (uint8_t)(count - c->nbits);
    c->buffer = moved < 64 ? bits >> moved : 0;
}

static void fdeflate_literal(struct fdeflate *c, uint8_t byte) {
    fdeflate_bits(c, c->codes[byte], fdeflate_huffman_lengths[byte]);
}

// `write_run`: `run` zero bytes, as a literal zero and then length symbols at distance 1.
static void fdeflate_run(struct fdeflate *c, uint32_t run) {
    fdeflate_bits(c, c->codes[0], fdeflate_huffman_lengths[0]);
    run -= 1;
    while (run >= 258) {
        // The one-bit distance code that follows the length is 0, the extra bits are the lowest bits.
        fdeflate_bits(c, c->codes[FDEFLATE_LENGTH_258], fdeflate_huffman_lengths[FDEFLATE_LENGTH_258] + 1u);
        run -= 258;
    }
    if (run > 4) {
        uint16_t symbol = fdeflate_length_to_symbol[run - 3];
        fdeflate_bits(c, c->codes[symbol], fdeflate_huffman_lengths[symbol]);
        uint8_t extra_bits = fdeflate_length_to_len_extra[run - 3];
        uint64_t extra = (run - 3) & fdeflate_bitmasks[extra_bits];
        fdeflate_bits(c, extra, extra_bits + 1u);
    } else {
        fdeflate_bits(c, 0, (uint8_t)(run * fdeflate_huffman_lengths[0]));
    }
}

// How many of the lowest-addressed bytes of a little-endian word are zero (the trailing zero bits, in bytes).
static uint32_t low_zero_bytes(uint64_t word) {
    uint32_t count = 0;
    while (count < 8 && ((word >> (8 * count)) & 0xff) == 0)
        count++;
    return count;
}

static uint32_t high_zero_bytes(uint64_t word) {
    uint32_t count = 0;
    while (count < 8 && ((word >> (8 * (7 - count))) & 0xff) == 0)
        count++;
    return count;
}

static uint64_t load_le64(const uint8_t *bytes) {
    uint64_t word = 0;
    for (int i = 7; i >= 0; i--)
        word = word << 8 | bytes[i];
    return word;
}

// `write_data`: one call takes the bytes of one row; zero runs are counted within the call only.
static void fdeflate_data(struct fdeflate *c, const uint8_t *data, uint64_t count) {
    adler_add(&c->sum, data, count);
    uint32_t run = 0;
    uint64_t whole = count / 8;
    for (uint64_t k = 0; k < whole; k++) {
        const uint8_t *chunk = data + 8 * k;
        uint64_t word = load_le64(chunk);
        if (word == 0) {
            run += 8;
            continue;
        }
        if (run > 0) {
            uint32_t run_extra = low_zero_bytes(word);
            fdeflate_run(c, run + run_extra);
            run = 0;
            if (run_extra > 0) {
                run = high_zero_bytes(word);
                for (uint32_t i = run_extra; i < 8 - run; i++)
                    fdeflate_literal(c, chunk[i]);
                continue;
            }
        }
        uint32_t run_start = high_zero_bytes(word);
        if (run_start > 0) {
            for (uint32_t i = 0; i < 8 - run_start; i++)
                fdeflate_literal(c, chunk[i]);
            run = run_start;
            continue;
        }
        uint8_t n[8];
        uint64_t bits[2] = {0, 0};
        for (int i = 0; i < 8; i++)
            n[i] = fdeflate_huffman_lengths[chunk[i]];
        for (int half = 0; half < 2; half++) {
            uint8_t offset = 0;
            for (int i = 0; i < 4; i++) {
                int at = 4 * half + i;
                bits[half] |= (uint64_t)c->codes[chunk[at]] << offset;
                offset += n[at];
            }
            fdeflate_bits(c, bits[half], offset);
        }
    }
    if (run > 0) fdeflate_run(c, run);
    for (uint64_t i = whole * 8; i < count; i++)
        fdeflate_literal(c, data[i]);
}

static void fdeflate_new(struct fdeflate *c) {
    c->sum = (struct adler){1, 0};
    compute_codes(c->codes);
    push_bytes(&c->out, fdeflate_header, 53);
    fdeflate_bits(c, fdeflate_header[53], 5);
}

static void fdeflate_finish(struct fdeflate *c) {
    fdeflate_bits(c, c->codes[FDEFLATE_END_OF_BLOCK], fdeflate_huffman_lengths[FDEFLATE_END_OF_BLOCK]);
    if (c->nbits % 8 != 0) fdeflate_bits(c, 0, (uint8_t)(8 - c->nbits % 8));
    for (uint32_t i = 0; i < c->nbits / 8; i++)
        PUSH(&c->out, (uint8_t)(c->buffer >> (8 * i)));
    c->buffer = 0;
    c->nbits = 0;
    push_be32(&c->out, adler_value(&c->sum));
}

// The Fast stream of the rows; the rows are written one call each, as the crate does.
static struct u8_list fdeflate_zlib(const uint8_t *rows, uint64_t row_len, uint64_t count) {
    struct fdeflate *c = allocate(sizeof *c);
    fdeflate_new(c);
    for (uint64_t y = 0; y < count; y++)
        fdeflate_data(c, rows + y * row_len, row_len);
    fdeflate_finish(c);
    return c->out;
}

// ---- The compressors of the picture ----------------------------------------------------------------------------

// The zlib stream of the filtered rows for one compression.
static struct slice zlib_of_rows(enum png_compression compression, const uint8_t *rows, uint64_t row_len,
                                 uint64_t count) {
    uint64_t total = row_len * count;
    if (compression == PNG_STORED) {
        struct u8_list stored = stored_zlib(rows, total);
        return (struct slice){(const char *)stored.at, stored.count};
    }
    if (compression == PNG_FAST) {
        struct u8_list fast = fdeflate_zlib(rows, row_len, count);
        if (fast.count <= stored_size(total)) return (struct slice){(const char *)fast.at, fast.count};
        return (struct slice){nullptr, 0}; // replaced by the caller with the stored stream
    }
    uint8_t level = compression == PNG_HIGH ? 9 : 6;
    struct u8_list deflated = deflate_zlib((struct slice){(const char *)rows, (uint32_t)total}, level);
    return (struct slice){(const char *)deflated.at, deflated.count};
}

static uint32_t picture_channels(enum png_colors colors) {
    switch (colors) {
    case PNG_GRAY: return 1;
    case PNG_GRAY_ALPHA: return 2;
    case PNG_RGB: return 3;
    case PNG_RGBA: return 4;
    default: return 0; // a palette needs its table, which the picture does not have
    }
}

static struct u8_list png_none(void) {
    return (struct u8_list){nullptr, 0, 0};
}

struct u8_list png_write(const struct png_picture *picture, enum png_compression compression,
                         enum png_filter filter) {
    uint32_t channels = picture_channels(picture->colors);
    if (!channels || !picture->width || !picture->height) return png_none();
    uint64_t len = (uint64_t)picture->width * channels;
    if (len * picture->height != picture->pixels.count) return png_none();
    uint64_t row_len = len + 1;
    uint64_t rows = picture->height;

    // NoCompression writes the filter byte 0 for every row whatever the filter is.
    enum png_filter method = compression == PNG_STORED ? PNG_NO_FILTER : filter;
    uint8_t *stream = filtered_rows(picture->pixels.at, row_len, rows, channels, method);
    struct slice zlib = zlib_of_rows(compression, stream, row_len, rows);
    if (!zlib.at) {
        uint8_t *raw = filtered_rows(picture->pixels.at, row_len, rows, channels, PNG_NO_FILTER);
        struct u8_list stored = stored_zlib(raw, row_len * rows);
        zlib = (struct slice){(const char *)stored.at, stored.count};
    }

    struct u8_list out = {nullptr, 0, 0};
    static const uint8_t signature[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    push_bytes(&out, signature, 8);
    uint8_t header[13];
    for (int shift = 0; shift < 4; shift++) {
        header[shift] = (uint8_t)(picture->width >> (24 - 8 * shift));
        header[4 + shift] = (uint8_t)(picture->height >> (24 - 8 * shift));
    }
    header[8] = 8;
    header[9] = (uint8_t)picture->colors;
    header[10] = header[11] = header[12] = 0;
    push_chunk(&out, "IHDR", header, 13);
    const uint8_t *zdata = (const uint8_t *)zlib.at;
    for (uint64_t at = 0; at < zlib.length; at += PNG_MAX_IDAT_LENGTH) {
        uint64_t take = zlib.length - at < PNG_MAX_IDAT_LENGTH ? zlib.length - at : PNG_MAX_IDAT_LENGTH;
        push_chunk(&out, "IDAT", zdata + at, take);
    }
    push_chunk(&out, "IEND", nullptr, 0);
    return out;
}
