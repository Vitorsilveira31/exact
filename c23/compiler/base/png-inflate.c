// The zlib stream of PNG image data, decoded as the fdeflate crate (0.3.7) decodes it for the png
// crate (0.18). The decoder writes into a window of the image's unfiltering buffer. Its calls stop
// where the crate's stop, so each call takes the same input bytes and fails at the same symbol.
// Adler-32 is not checked: the png crate ignores it by default.
#include "base.h"

#define LOOKBACK_SIZE 32768u
#define WINDOW_GROWTH 8192u
#define LITERAL_ENTRY 0x8000u
#define EXCEPTIONAL_ENTRY 0x4000u
#define SECONDARY_TABLE_ENTRY 0x2000u

static const uint16_t LEN_BASE[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                      31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
static const uint8_t LEN_EXTRA[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                      2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
static const uint16_t DIST_BASE[30] = {1,    2,    3,    4,    5,    7,    9,    13,    17,    25,
                                       33,   49,   65,   97,   129,  193,  257,  385,   513,   769,
                                       1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
static const uint8_t DIST_EXTRA[30] = {0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                                       6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
static const uint8_t CLCL_ORDER[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};

enum zlib_state {
    ZLIB_HEADER,
    BLOCK_HEADER,
    CODE_LENGTH_CODES,
    CODE_LENGTHS,
    COMPRESSED_DATA,
    UNCOMPRESSED_DATA,
    CHECKSUM,
    DONE,
};

enum table_kind { TABLE_NONE, TABLE_LITLEN, TABLE_DIST };

struct zlib {
    enum zlib_state state; // zero is ZLIB_HEADER, so a zeroed struct is a new stream
    bool started, last_block, fixed_table;
    uint64_t buffer;
    uint8_t nbits;
    uint8_t eof_bits;
    uint16_t eof_code, eof_mask;
    uint32_t hlit, hdist, hclen, lengths_read;
    uint32_t uncompressed_left;
    uint64_t queued_len, queued_dist; // the rest of a match that the window cut short; zero length when none
    bool queued_is_literal;           // the rest is `queued_literal` repeated, not a copy
    uint8_t queued_literal;
    uint32_t header_table[128];
    uint8_t code_lengths[320];
    uint32_t litlen[4096], dist[512];
    uint32_t litlen_secondary_count, dist_secondary_count;
    uint16_t litlen_secondary[32768], dist_secondary[32768];
};

struct input {
    const uint8_t *at;
    uint64_t len;
};

static uint64_t min64(uint64_t a, uint64_t b) {
    return a < b ? a : b;
}

static uint64_t load_le64(const uint8_t *at) {
    uint64_t x = 0;
    for (unsigned i = 0; i < 8; i++)
        x |= (uint64_t)at[i] << (8 * i);
    return x;
}

static void fill_buffer(struct zlib *z, struct input *in) {
    if (in->len >= 8) {
        z->buffer |= load_le64(in->at) << z->nbits;
        uint64_t skip = (63u - z->nbits) / 8;
        in->at += skip;
        in->len -= skip;
        z->nbits |= 56;
        return;
    }
    uint64_t count = min64(in->len, (63u - z->nbits) / 8);
    uint64_t word = 0;
    for (uint64_t i = 0; i < count; i++)
        word |= (uint64_t)in->at[i] << (8 * i);
    z->buffer |= word << z->nbits;
    z->nbits += (uint8_t)(count * 8);
    in->at += count;
    in->len -= count;
}

static uint64_t peak(const struct zlib *z, unsigned bits) {
    return z->buffer & ((1ull << bits) - 1);
}

static void consume(struct zlib *z, unsigned bits) {
    z->buffer >>= bits;
    z->nbits -= (uint8_t)bits;
}

static uint32_t next_leading_zeros16(uint16_t x) {
    uint32_t n = 0;
    for (int bit = 15; bit >= 0 && !((x >> bit) & 1); bit--)
        n++;
    return n;
}

// The codeword after `codeword` in a table of `table_size` entries, reversed bit order as DEFLATE stores codes.
static uint16_t next_codeword(uint16_t codeword, uint32_t table_size) {
    if (codeword == table_size - 1) return codeword;
    uint16_t x = (uint16_t)(codeword ^ (table_size - 1));
    unsigned adv = 15u - next_leading_zeros16(x);
    uint16_t bit = (uint16_t)(1u << adv);
    codeword &= (uint16_t)(bit - 1);
    codeword |= bit;
    return codeword;
}

// The table entry for a symbol, as the entries of fdeflate's tables: literals and lengths, distances or none.
static uint32_t table_entry(enum table_kind kind, uint32_t symbol) {
    if (kind == TABLE_LITLEN) {
        if (symbol < 256) return symbol << 16 | LITERAL_ENTRY | 1u << 8;
        if (symbol >= 257 && symbol < 286)
            return (uint32_t)LEN_BASE[symbol - 257] << 16 | (uint32_t)LEN_EXTRA[symbol - 257] << 8;
        return EXCEPTIONAL_ENTRY;
    }
    if (kind == TABLE_DIST) {
        if (symbol < 30)
            return (uint32_t)DIST_BASE[symbol] << 16 | (uint32_t)DIST_EXTRA[symbol] << 8 | LITERAL_ENTRY;
        return 0;
    }
    return symbol << 16;
}

static uint32_t log2_floor(uint32_t n) {
    uint32_t bits = 0;
    while (n > 1) {
        n >>= 1;
        bits++;
    }
    return bits;
}

// Builds a lookup table from code lengths, as fdeflate's build_table does. False when the lengths
// do not form a complete code (a distance code may also have zero or one symbol).
static bool build_table(const uint8_t *lengths, uint32_t count, enum table_kind kind, uint16_t *codes,
                        uint32_t *primary, uint32_t primary_size, uint16_t *secondary,
                        uint32_t *secondary_count, bool is_distance, bool double_literal) {
    uint32_t histogram[16] = {0};
    for (uint32_t s = 0; s < count; s++)
        histogram[lengths[s]]++;
    uint32_t max_length = 15;
    while (max_length > 1 && histogram[max_length] == 0)
        max_length--;
    if (secondary_count) *secondary_count = 0;

    if (is_distance && max_length == 1 && histogram[1] == 1) {
        uint32_t symbol = 0;
        while (lengths[symbol] != 1)
            symbol++;
        codes[symbol] = 0;
        uint32_t entry = table_entry(kind, symbol) | 1;
        for (uint32_t i = 0; i < primary_size; i += 2) {
            primary[i] = entry;
            primary[i + 1] = 0;
        }
        return true;
    }

    uint32_t offsets[17] = {0};
    uint32_t codespace_used = 0;
    offsets[1] = histogram[0];
    for (uint32_t i = 1; i < max_length; i++) {
        offsets[i + 1] = offsets[i] + histogram[i];
        codespace_used = (codespace_used << 1) + histogram[i];
    }
    codespace_used = (codespace_used << 1) + histogram[max_length];
    if (codespace_used != (1u << max_length)) return false;

    uint32_t next_index[17];
    for (uint32_t i = 0; i < 17; i++)
        next_index[i] = offsets[i];
    uint32_t sorted[288];
    for (uint32_t s = 0; s < count; s++)
        sorted[next_index[lengths[s]]++] = s;

    uint16_t codeword = 0;
    uint32_t next = histogram[0];
    uint32_t primary_bits = log2_floor(primary_size);
    uint32_t mask = (1u << primary_bits) - 1;
    for (uint32_t length = 1; length <= primary_bits; length++) {
        uint32_t table_end = 1u << length;
        for (uint32_t k = 0; k < histogram[length]; k++) {
            uint32_t symbol = sorted[next++];
            primary[codeword] = table_entry(kind, symbol) | length;
            codes[symbol] = codeword;
            codeword = next_codeword(codeword, (uint16_t)table_end);
        }
        if (double_literal) {
            for (uint32_t len1 = 1; len1 + 1 < length; len1++) {
                uint32_t len2 = length - len1;
                for (uint32_t i1 = offsets[len1]; i1 < next_index[len1]; i1++)
                    for (uint32_t i2 = offsets[len2]; i2 < next_index[len2]; i2++) {
                        uint32_t sym1 = sorted[i1], sym2 = sorted[i2];
                        if (sym1 < 256 && sym2 < 256) {
                            uint32_t code = codes[sym1] | (uint32_t)codes[sym2] << len1;
                            uint32_t entry = sym1 << 16 | sym2 << 24 | LITERAL_ENTRY | 2u << 8;
                            primary[code] = entry | length;
                        }
                    }
            }
        }
        if (length < primary_bits)
            for (uint32_t i = 0; i < table_end; i++)
                primary[table_end + i] = primary[i];
    }

    if (max_length > primary_bits) {
        uint32_t start = 0;
        uint32_t prefix = 0xffffffffu;
        for (uint32_t length = primary_bits + 1; length <= max_length; length++) {
            uint32_t subtable_size = 1u << (length - primary_bits);
            for (uint32_t k = 0; k < histogram[length]; k++) {
                if ((codeword & mask) != prefix) {
                    prefix = codeword & mask;
                    start = *secondary_count;
                    primary[prefix] =
                        start << 16 | EXCEPTIONAL_ENTRY | SECONDARY_TABLE_ENTRY | (subtable_size - 1);
                    for (uint32_t i = start; i < start + subtable_size; i++)
                        secondary[i] = 0;
                    *secondary_count = start + subtable_size;
                }
                uint32_t symbol = sorted[next++];
                codes[symbol] = codeword;
                secondary[start + (codeword >> primary_bits)] = (uint16_t)(symbol << 4 | length);
                codeword = next_codeword(codeword, (uint16_t)(1u << length));
            }
            if (length < max_length && (codeword & mask) == prefix) {
                uint32_t size = *secondary_count - start;
                for (uint32_t i = 0; i < size; i++)
                    secondary[*secondary_count + i] = secondary[start + i];
                *secondary_count += size;
                primary[prefix] = start << 16 | EXCEPTIONAL_ENTRY | SECONDARY_TABLE_ENTRY | (2 * size - 1);
            }
        }
    }
    return true;
}

// The tables of the literal and length codes and of the distance codes, from the code lengths.
static const char *build_tables(struct zlib *z, uint32_t hlit, const uint8_t *code_lengths) {
    if (code_lengths[256] == 0) return "BadLiteralLengthHuffmanTree";
    uint16_t codes[288] = {0};
    if (!build_table(code_lengths, hlit, TABLE_LITLEN, codes, z->litlen, 4096, z->litlen_secondary,
                     &z->litlen_secondary_count, false, true))
        return "BadCodeLengthHuffmanTree";
    z->eof_code = codes[256];
    z->eof_mask = (uint16_t)((1u << code_lengths[256]) - 1);
    z->eof_bits = code_lengths[256];

    const uint8_t *lengths = code_lengths + 288;
    bool empty = true;
    for (unsigned i = 0; i < 32; i++)
        empty = empty && lengths[i] == 0;
    if (empty) {
        for (unsigned i = 0; i < 512; i++)
            z->dist[i] = 0;
        return nullptr;
    }
    uint16_t dist_codes[32] = {0};
    if (!build_table(lengths, 32, TABLE_DIST, dist_codes, z->dist, 512, z->dist_secondary,
                     &z->dist_secondary_count, true, false))
        return "BadDistanceHuffmanTree";
    return nullptr;
}

static void build_fixed_tables(struct zlib *z) {
    uint8_t lengths[288];
    for (unsigned i = 0; i < 288; i++)
        lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
    uint16_t codes[288] = {0};
    build_table(lengths, 288, TABLE_LITLEN, codes, z->litlen, 4096, z->litlen_secondary,
                &z->litlen_secondary_count, false, true);
    uint8_t dist_lengths[32];
    for (unsigned i = 0; i < 32; i++)
        dist_lengths[i] = 5;
    uint16_t dist_codes[32] = {0};
    build_table(dist_lengths, 32, TABLE_DIST, dist_codes, z->dist, 512, z->dist_secondary,
                &z->dist_secondary_count, true, false);
    z->eof_bits = 7;
    z->eof_code = 0;
    z->eof_mask = 0x7f;
}

static const char *read_block_header(struct zlib *z, struct input *in);

static const char *read_code_length_codes(struct zlib *z, struct input *in) {
    fill_buffer(z, in);
    if (z->nbits + in->len * 8 < 3 * (uint64_t)z->hclen) return nullptr;
    uint8_t clcl[19] = {0};
    for (uint32_t i = 0; i < z->hclen; i++) {
        clcl[CLCL_ORDER[i]] = (uint8_t)peak(z, 3);
        consume(z, 3);
        if (i == 17) fill_buffer(z, in);
    }
    uint16_t codes[19] = {0};
    if (!build_table(clcl, 19, TABLE_NONE, codes, z->header_table, 128, nullptr, nullptr, false, false))
        return "BadCodeLengthHuffmanTree";
    z->state = CODE_LENGTHS;
    z->lengths_read = 0;
    return nullptr;
}

static const char *read_code_lengths(struct zlib *z, struct input *in) {
    uint32_t total = z->hlit + z->hdist;
    uint8_t *lengths = z->code_lengths;
    while (z->lengths_read < total) {
        fill_buffer(z, in);
        if (z->nbits < 7) return nullptr;
        uint32_t entry = z->header_table[peak(z, 7)];
        unsigned length = entry & 7;
        uint32_t symbol = (entry >> 16) & 0xff;
        if (symbol <= 15) {
            lengths[z->lengths_read++] = (uint8_t)symbol;
            consume(z, length);
            continue;
        }
        unsigned base_repeat = symbol == 16 ? 3 : symbol == 17 ? 3 : 11;
        unsigned extra = symbol == 16 ? 2 : symbol == 17 ? 3 : 7;
        if (z->nbits < length + extra) return nullptr;
        uint8_t value = 0;
        if (symbol == 16) {
            if (z->lengths_read == 0) return "InvalidCodeLengthRepeat";
            value = lengths[z->lengths_read - 1];
        }
        uint64_t repeat = (peak(z, length + extra) >> length) + base_repeat;
        if (z->lengths_read + repeat > total) return "InvalidCodeLengthRepeat";
        for (uint64_t i = 0; i < repeat; i++)
            lengths[z->lengths_read + i] = value;
        z->lengths_read += (uint32_t)repeat;
        consume(z, length + extra);
    }

    uint8_t moved[32];
    uint32_t hdist = z->hdist;
    for (uint32_t i = 0; i < total - z->hlit; i++)
        moved[i] = lengths[z->hlit + i];
    for (uint32_t i = 0; i < total - z->hlit; i++)
        lengths[288 + i] = moved[i];
    for (uint32_t i = z->hlit; i < 288; i++)
        lengths[i] = 0;
    for (uint32_t i = 288 + hdist; i < 320; i++)
        lengths[i] = 0;
    const char *error = build_tables(z, z->hlit, lengths);
    if (error) return error;
    z->state = COMPRESSED_DATA;
    return nullptr;
}

static const char *read_block_header(struct zlib *z, struct input *in) {
    fill_buffer(z, in);
    if (z->nbits < 10) return nullptr;

    uint64_t start = peak(z, 3);
    z->last_block = (start & 1) != 0;
    switch (start >> 1) {
    case 0: {
        unsigned align = (z->nbits - 3) % 8;
        unsigned header_bits = 3 + 32 + align;
        if (z->nbits < header_bits) return nullptr;
        uint16_t len = (uint16_t)(peak(z, align + 19) >> (align + 3));
        uint16_t nlen = (uint16_t)(peak(z, header_bits) >> (align + 19));
        if (nlen != (uint16_t)~len) return "InvalidUncompressedBlockLength";
        z->state = UNCOMPRESSED_DATA;
        z->uncompressed_left = len;
        consume(z, header_bits);
        return nullptr;
    }
    case 1:
        consume(z, 3);
        if (peak(z, 7) == 0) {
            consume(z, 7);
            if (z->last_block) {
                z->state = CHECKSUM;
                return nullptr;
            }
            while (z->nbits >= 10 && peak(z, 10) == 0x2) {
                consume(z, 10);
                fill_buffer(z, in);
            }
            return read_block_header(z, in);
        }
        if (!z->fixed_table) {
            z->fixed_table = true;
            build_fixed_tables(z);
        }
        z->state = COMPRESSED_DATA;
        return nullptr;
    case 2:
        if (z->nbits < 17) return nullptr;
        z->hlit = (uint32_t)(peak(z, 8) >> 3) + 257;
        z->hdist = (uint32_t)(peak(z, 13) >> 8) + 1;
        z->hclen = (uint32_t)(peak(z, 17) >> 13) + 4;
        if (z->hlit > 286) return "InvalidHlit";
        if (z->hdist > 30) return "InvalidHdist";
        consume(z, 17);
        z->state = CODE_LENGTH_CODES;
        z->fixed_table = false;
        return nullptr;
    default: return "InvalidBlockType";
    }
}

// Copies a match of `length` bytes from `dist` back. What the window cannot take is queued in `z`.
static uint64_t copy_match(struct zlib *z, uint8_t *out, uint64_t index, uint64_t out_len, uint64_t dist,
                           uint64_t length) {
    uint64_t copy = min64(length, out_len - index);
    for (uint64_t i = 0; i < copy; i++)
        out[index + i] = out[index + i - dist];
    if (copy < length) {
        z->queued_len = length - copy;
        z->queued_dist = dist;
        z->queued_is_literal = false;
        return out_len;
    }
    return index + copy;
}

// Decodes symbols into `out` from `index` while the window has room and the input has the bits.
static const char *read_compressed(struct zlib *z, struct input *in, uint8_t *out, uint64_t out_len,
                                   uint64_t *index_out) {
    uint64_t index = *index_out;
    fill_buffer(z, in);
    uint32_t entry = z->litlen[z->buffer & 0xfff];
    while (z->state == COMPRESSED_DATA && index + 8 <= out_len && in->len >= 8) {
        uint64_t bits;
        uint32_t code_bits = entry & 0xff;
        if (entry & LITERAL_ENTRY) {
            uint32_t entry2 = z->litlen[(z->buffer >> code_bits) & 0xfff];
            uint32_t code_bits2 = entry2 & 0xff;
            uint32_t entry3 = z->litlen[(z->buffer >> (code_bits + code_bits2)) & 0xfff];
            uint32_t code_bits3 = entry3 & 0xff;
            uint32_t entry4 = z->litlen[(z->buffer >> (code_bits + code_bits2 + code_bits3)) & 0xfff];

            out[index] = (uint8_t)(entry >> 16);
            out[index + 1] = (uint8_t)(entry >> 24);
            index += (entry & 0xf00) >> 8;

            if (entry2 & LITERAL_ENTRY) {
                out[index] = (uint8_t)(entry2 >> 16);
                out[index + 1] = (uint8_t)(entry2 >> 24);
                index += (entry2 & 0xf00) >> 8;

                if (entry3 & LITERAL_ENTRY) {
                    out[index] = (uint8_t)(entry3 >> 16);
                    out[index + 1] = (uint8_t)(entry3 >> 24);
                    index += (entry3 & 0xf00) >> 8;

                    entry = entry4;
                    consume(z, code_bits + code_bits2 + code_bits3);
                    fill_buffer(z, in);
                    continue;
                } else {
                    consume(z, code_bits + code_bits2);
                    entry = entry3;
                    code_bits = code_bits3;
                    fill_buffer(z, in);
                    bits = z->buffer;
                }
            } else {
                consume(z, code_bits);
                bits = z->buffer;
                entry = entry2;
                code_bits = code_bits2;
                if (z->nbits < 48) fill_buffer(z, in);
            }
        } else {
            bits = z->buffer;
        }

        uint32_t length_base, length_extra;
        if ((entry & EXCEPTIONAL_ENTRY) == 0) {
            length_base = entry >> 16;
            length_extra = (entry >> 8) & 0xff;
        } else if (entry & SECONDARY_TABLE_ENTRY) {
            uint32_t at = (entry >> 16) + (uint32_t)((bits >> 12) & (entry & 0xff));
            uint16_t secondary = z->litlen_secondary[at];
            uint32_t symbol = secondary >> 4;
            code_bits = secondary & 0xf;
            if (symbol <= 255) {
                consume(z, code_bits);
                entry = z->litlen[z->buffer & 0xfff];
                fill_buffer(z, in);
                out[index++] = (uint8_t)symbol;
                continue;
            }
            if (symbol == 256) {
                consume(z, code_bits);
                z->state = z->last_block ? CHECKSUM : BLOCK_HEADER;
                break;
            }
            length_base = LEN_BASE[symbol - 257];
            length_extra = LEN_EXTRA[symbol - 257];
        } else if (code_bits == 0) {
            return "InvalidLiteralLengthCode";
        } else {
            consume(z, code_bits);
            z->state = z->last_block ? CHECKSUM : BLOCK_HEADER;
            break;
        }
        bits >>= code_bits;
        uint64_t length = length_base + (bits & ((1u << length_extra) - 1));
        bits >>= length_extra;

        uint32_t dist_entry = z->dist[bits & 0x1ff];
        uint32_t dist_base, dist_extra, dist_code_bits;
        if (dist_entry & LITERAL_ENTRY) {
            dist_base = dist_entry >> 16;
            dist_extra = (dist_entry >> 8) & 0xf;
            dist_code_bits = dist_entry & 0xff;
        } else if ((dist_entry >> 8) == 0) {
            return "InvalidDistanceCode";
        } else {
            uint32_t at = (dist_entry >> 16) + (uint32_t)((bits >> 9) & (dist_entry & 0xff));
            uint16_t secondary = z->dist_secondary[at];
            uint32_t symbol = secondary >> 4;
            if (symbol >= 30) return "InvalidDistanceCode";
            dist_base = DIST_BASE[symbol];
            dist_extra = DIST_EXTRA[symbol];
            dist_code_bits = secondary & 0xf;
        }
        bits >>= dist_code_bits;
        uint64_t dist = dist_base + (bits & ((1u << dist_extra) - 1));
        if (dist > index) return "DistanceTooFarBack";

        consume(z, code_bits + length_extra + dist_code_bits + dist_extra);
        fill_buffer(z, in);
        entry = z->litlen[z->buffer & 0xfff];
        index = copy_match(z, out, index, out_len, dist, length);
        if (z->queued_len) break;
    }

    // Slow path: symbols that come too close to the end of the input or the window.
    while (z->state == COMPRESSED_DATA) {
        fill_buffer(z, in);
        if (index == out_len) break;

        uint64_t bits = z->buffer;
        uint32_t entry2 = z->litlen[bits & 0xfff];
        uint32_t code_bits = entry2 & 0xff;

        if (entry2 & LITERAL_ENTRY) {
            uint32_t advance = (entry2 & 0xf00) >> 8;
            if (z->nbits < code_bits) {
                break;
            } else if (index + 1 < out_len) {
                out[index] = (uint8_t)(entry2 >> 16);
                out[index + 1] = (uint8_t)(entry2 >> 24);
                index += advance;
                consume(z, code_bits);
                continue;
            } else if (index + advance == out_len) {
                out[index] = (uint8_t)(entry2 >> 16);
                index += 1;
                consume(z, code_bits);
                break;
            } else {
                out[index] = (uint8_t)(entry2 >> 16);
                z->queued_len = 1;
                z->queued_is_literal = true;
                z->queued_literal = (uint8_t)(entry2 >> 24);
                index += 1;
                consume(z, code_bits);
                break;
            }
        }

        uint32_t length_base, length_extra;
        if ((entry2 & EXCEPTIONAL_ENTRY) == 0) {
            length_base = entry2 >> 16;
            length_extra = (entry2 >> 8) & 0xff;
        } else if (entry2 & SECONDARY_TABLE_ENTRY) {
            uint32_t at = (entry2 >> 16) + (uint32_t)((bits >> 12) & (entry2 & 0xff));
            uint16_t secondary = z->litlen_secondary[at];
            uint32_t symbol = secondary >> 4;
            code_bits = secondary & 0xf;
            if (z->nbits < code_bits) {
                break;
            } else if (symbol < 256) {
                consume(z, code_bits);
                out[index++] = (uint8_t)symbol;
                continue;
            } else if (symbol == 256) {
                consume(z, code_bits);
                z->state = z->last_block ? CHECKSUM : BLOCK_HEADER;
                break;
            }
            length_base = LEN_BASE[symbol - 257];
            length_extra = LEN_EXTRA[symbol - 257];
        } else if (code_bits == 0) {
            return "InvalidLiteralLengthCode";
        } else {
            if (z->nbits < code_bits) break;
            consume(z, code_bits);
            z->state = z->last_block ? CHECKSUM : BLOCK_HEADER;
            break;
        }
        bits >>= code_bits;
        uint64_t length = length_base + (bits & ((1u << length_extra) - 1));
        bits >>= length_extra;

        uint32_t dist_entry = z->dist[bits & 0x1ff];
        uint32_t dist_base, dist_extra, dist_code_bits;
        if (dist_entry & LITERAL_ENTRY) {
            dist_base = dist_entry >> 16;
            dist_extra = (dist_entry >> 8) & 0xf;
            dist_code_bits = dist_entry & 0xff;
        } else if (z->nbits > code_bits + length_extra + 9) {
            if ((dist_entry >> 8) == 0) return "InvalidDistanceCode";
            uint32_t at = (dist_entry >> 16) + (uint32_t)((bits >> 9) & (dist_entry & 0xff));
            uint16_t secondary = z->dist_secondary[at];
            uint32_t symbol = secondary >> 4;
            if (symbol >= 30) return "InvalidDistanceCode";
            dist_base = DIST_BASE[symbol];
            dist_extra = DIST_EXTRA[symbol];
            dist_code_bits = secondary & 0xf;
        } else {
            break;
        }
        bits >>= dist_code_bits;
        uint64_t dist = dist_base + (bits & ((1u << dist_extra) - 1));
        uint32_t total = code_bits + length_extra + dist_code_bits + dist_extra;
        if (z->nbits < total) break;
        if (dist > index) return "DistanceTooFarBack";
        consume(z, total);
        index = copy_match(z, out, index, out_len, dist, length);
        if (z->queued_len) break;
    }

    // The end-of-block code of the block, when it is already in the bit buffer, ends the block.
    if (z->state == COMPRESSED_DATA && z->queued_len == 0 && z->nbits >= 15
        && ((uint16_t)peak(z, 15) & z->eof_mask) == z->eof_code) {
        consume(z, z->eof_bits);
        z->state = z->last_block ? CHECKSUM : BLOCK_HEADER;
    }
    *index_out = index;
    return nullptr;
}

// The decoder's read: decodes from `input` into the window `out` of `out_len` bytes, from index
// `position`. Reports the input bytes taken and the window bytes written.
static const char *decompress_read(struct zlib *z, const uint8_t *input, uint64_t size, uint8_t *out,
                                   uint64_t out_len, uint64_t position, uint64_t *in_used,
                                   uint64_t *out_used) {
    *in_used = 0;
    *out_used = 0;
    if (z->state == DONE) return nullptr;
    struct input in = {input, size};
    uint64_t index = position;
    if (z->queued_len) {
        uint64_t n = min64(z->queued_len, out_len - index);
        for (uint64_t i = 0; i < n; i++)
            out[index + i] = z->queued_is_literal ? z->queued_literal : out[index + i - z->queued_dist];
        index += n;
        if (n < z->queued_len) {
            z->queued_len -= n;
            *out_used = n;
            return nullptr;
        }
        z->queued_len = 0;
    }

    int last = -1;
    while (last != (int)z->state) {
        last = (int)z->state;
        const char *error = nullptr;
        switch (z->state) {
        case ZLIB_HEADER: {
            fill_buffer(z, &in);
            if (z->nbits < 16) goto finish;
            uint64_t input0 = peak(z, 8);
            uint64_t input1 = (peak(z, 16) >> 8) & 0xff;
            if ((input0 & 0x0f) != 0x08 || (input0 & 0xf0) > 0x70 || (input1 & 0x20) != 0
                || ((input0 << 8 | input1) % 31) != 0)
                return "BadZlibHeader";
            consume(z, 16);
            z->state = BLOCK_HEADER;
            break;
        }
        case BLOCK_HEADER: error = read_block_header(z, &in); break;
        case CODE_LENGTH_CODES: error = read_code_length_codes(z, &in); break;
        case CODE_LENGTHS: error = read_code_lengths(z, &in); break;
        case COMPRESSED_DATA: error = read_compressed(z, &in, out, out_len, &index); break;
        case UNCOMPRESSED_DATA: {
            while (z->nbits > 0 && z->uncompressed_left > 0 && index < out_len) {
                out[index++] = (uint8_t)peak(z, 8);
                consume(z, 8);
                z->uncompressed_left--;
            }
            if (z->nbits == 0) z->buffer = 0;
            uint64_t copy = min64(min64(z->uncompressed_left, in.len), out_len - index);
            for (uint64_t i = 0; i < copy; i++)
                out[index + i] = in.at[i];
            in.at += copy;
            in.len -= copy;
            index += copy;
            z->uncompressed_left -= (uint32_t)copy;
            if (z->uncompressed_left == 0) z->state = z->last_block ? CHECKSUM : BLOCK_HEADER;
            break;
        }
        case CHECKSUM: {
            fill_buffer(z, &in);
            unsigned align = z->nbits % 8;
            if (z->nbits >= 32 + align) {
                if (align) consume(z, align);
                z->state = DONE;
                consume(z, 32);
                goto finish;
            }
            break;
        }
        case DONE: goto finish;
        }
        if (error) return error;
    }
finish:
    *in_used = size - in.len;
    *out_used = index - position;
    return nullptr;
}

struct zlib *zlib_new(void) {
    return NEW(struct zlib);
}

void zlib_reset(struct zlib *z) {
    memset(z, 0, sizeof *z);
}

bool zlib_is_done(const struct zlib *z) {
    return z->state == DONE;
}

// ZlibStream::decompress with the window of an unfiltering buffer of `buffer_len` bytes at `data`.
// `filled` and `available` are its positions. Reports the input bytes taken.
bool zlib_decompress(struct zlib *z, uint8_t *data, uint64_t buffer_len, const uint8_t *input, uint64_t size,
                     uint64_t *taken, uint64_t *filled, uint64_t *available, const char **error) {
    if (z->state == DONE) {
        *taken = size;
        return true;
    }
    uint64_t limit = min64(*filled + WINDOW_GROWTH, buffer_len);
    uint64_t in_used, out_used;
    const char *failure = decompress_read(z, input, size, data + *available, limit - *available,
                                          *filled - *available, &in_used, &out_used);
    if (failure) {
        *error = failure;
        return false;
    }
    *filled += out_used;
    if (z->state == DONE) {
        *available = *filled;
    } else if (*filled >= LOOKBACK_SIZE) {
        uint64_t keep = *filled - LOOKBACK_SIZE;
        if (keep > *available) *available = keep;
    }
    z->started = true;
    *taken = in_used;
    return true;
}

// ZlibStream::finish: takes the bits already read and writes what they still hold. `finished` is false
// when the window filled before the stream ended. A stream that stops short is an error.
bool zlib_finish(struct zlib *z, uint8_t *data, uint64_t buffer_len, uint64_t *filled, uint64_t *available,
                 bool *finished, const char **error) {
    if (!z->started || z->state == DONE || *filled == buffer_len) {
        *finished = true;
        return true;
    }
    uint64_t in_used, out_used;
    const char *failure = decompress_read(z, nullptr, 0, data + *available, buffer_len - *available,
                                          *filled - *available, &in_used, &out_used);
    if (failure) {
        *error = failure;
        return false;
    }
    *filled += out_used;
    if (z->state == DONE) {
        *available = *filled;
        *finished = true;
        return true;
    }
    if (*filled == buffer_len) {
        uint64_t keep = *filled >= LOOKBACK_SIZE ? *filled - LOOKBACK_SIZE : 0;
        if (keep > *available) *available = keep;
        *finished = false;
        return true;
    }
    *error = "InsufficientInput";
    return false;
}
