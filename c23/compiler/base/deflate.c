// DEFLATE (RFC 1951) streams in zlib (RFC 1950) or raw form, and the IEEE CRC-32. The streams are those
// that miniz_oxide 0.9 writes with its default strategy at levels 0 to 10: the same matches, the same
// block boundaries and the same block types, byte for byte. The output is handed out in calls with the room
// of the crate's output vector, because a call that runs out of room stops the parser, and the window refill
// that follows depends on where it stopped.
#include "command.h"
#include "base.h"

extern const uint8_t deflate_len_sym[256];
extern const uint8_t deflate_len_extra[256];
extern const uint8_t deflate_small_dist_sym[512];
extern const uint8_t deflate_small_dist_extra[128];
extern const uint8_t deflate_large_dist_sym[128];
extern const uint8_t deflate_large_dist_extra[128];
extern const uint32_t deflate_bitmasks[17];
extern const uint16_t deflate_num_probes[11];
extern const uint8_t deflate_length_order[19];

enum {
    DICT_SIZE = 32768,
    DICT_MASK = DICT_SIZE - 1,
    DICT_FULL = DICT_SIZE + 258, // the window, then its first 257 bytes again for matches that wrap
    MAX_MATCH = 258,
    MIN_MATCH = 3,
    CODE_BUF_SIZE = 65536,
    HASH_MASK = 32767, // 15 bits; each step shifts the hash by 5
    FAST_LOOKAHEAD = 4096,
    FAST_HASH_MASK = 4095,
    WINDOW_BITS = 15,
    PROBES_MASK = 0xFFF,
    FLAG_ZLIB = 0x1000,
    FLAG_GREEDY = 0x4000,
    FLAG_FORCE_RAW = 0x80000,
    SYMBOLS_LIT = 288,
    SYMBOLS_DIST = 32,
    SYMBOLS_CODE_LEN = 19,
    OUT_BUF_SIZE = 85196, // 13/10 of the code buffer: a block fits in one flush
};

// The Huffman symbols of the literal and length table, of the distance table and of the code-length table.
enum { TABLE_LIT, TABLE_DIST, TABLE_CODE_LEN };

struct symbol_freq {
    uint16_t key;   // the frequency, then the code length
    uint16_t index; // the symbol
};

struct found {
    uint32_t dist, len;
};

struct saved_output {
    uint32_t pos;
    uint64_t bits;
    uint32_t bits_in;
};

struct deflater {
    // One call of the stream: its input, the output room it has, and what it has used of each.
    struct slice input;
    size_t slice_len, out_buf_ofs, src_pos;
    uint32_t flush_remaining;
    bool finished;

    uint32_t flags;
    uint32_t probes[2];
    uint32_t block_index;
    uint32_t adler;
    uint32_t saved_match_dist, saved_match_len;
    uint8_t saved_lit;
    size_t lookahead_size, lookahead_pos, dict_size, code_buf_dict_pos;

    // The bit writer: `bits_in` bits of `bit_buffer` are not yet bytes of `out`.
    uint64_t bit_buffer;
    uint32_t bits_in;
    struct u8_list *out;

    // The literal and match codes of the block, and the flag bytes that say which code is a match.
    uint32_t total_bytes;
    size_t code_position, flag_position;
    uint32_t num_flags_left;
    uint8_t codes[CODE_BUF_SIZE];

    // The window and its hash chains: `hash` heads each chain, `next` links the positions.
    uint8_t dict[DICT_FULL];
    uint16_t next[DICT_SIZE];
    uint16_t hash[DICT_SIZE];

    uint16_t count[3][SYMBOLS_LIT];
    uint16_t codes_of[3][SYMBOLS_LIT];
    uint8_t code_sizes[3][SYMBOLS_LIT];
};

// ---- CRC-32 and Adler-32 -------------------------------------------------------------------------------

uint32_t crc32(uint32_t before, struct slice bytes) {
    uint32_t crc = ~before;
    for (uint32_t i = 0; i < bytes.length; i++) {
        crc ^= (uint8_t)bytes.at[i];
        for (int bit = 0; bit < 8; bit++)
            crc = crc & 1 ? (crc >> 1) ^ 0xEDB88320u : crc >> 1;
    }
    return ~crc;
}

static uint32_t adler32_update(uint32_t adler, struct slice bytes) {
    uint32_t a = adler & 0xFFFF, b = adler >> 16;
    for (uint32_t i = 0; i < bytes.length; i++) {
        a = (a + (uint8_t)bytes.at[i]) % 65521;
        b = (b + a) % 65521;
    }
    return b << 16 | a;
}

// ---- Bits and bytes of the output --------------------------------------------------------------------

// The bits go least significant first, and a byte is written once it is full.
static void put_bits(struct deflater *d, uint32_t bits, uint32_t len) {
    d->bit_buffer |= (uint64_t)bits << d->bits_in;
    d->bits_in += len;
    while (d->bits_in >= 8) {
        PUSH(d->out, (uint8_t)d->bit_buffer);
        d->bit_buffer >>= 8;
        d->bits_in -= 8;
    }
}

static void pad_to_byte(struct deflater *d) {
    if (d->bits_in != 0) put_bits(d, 0, 8 - d->bits_in);
}

static void append_bytes(struct deflater *d, const uint8_t *bytes, size_t count) {
    EXTEND(d->out, ((struct u8_list){(uint8_t *)bytes, (uint32_t)count, 0}));
}

static struct saved_output save_output(const struct deflater *d) {
    return (struct saved_output){d->out->count, d->bit_buffer, d->bits_in};
}

// Takes back the bytes written after `saved`: a block that does not pay is written again as a stored block.
static void load_output(struct deflater *d, struct saved_output saved) {
    d->out->count = saved.pos;
    d->bit_buffer = saved.bits;
    d->bits_in = saved.bits_in;
}

// ---- Window and hash chains ----------------------------------------------------------------------------

static uint16_t update_hash(uint16_t hash, uint8_t byte) {
    return (uint16_t)(((hash << 5) ^ byte) & HASH_MASK);
}

static uint16_t read16(const uint8_t *dict, size_t at) {
    return (uint16_t)(dict[at] | dict[at + 1] << 8);
}

static uint32_t read32(const struct deflater *d, size_t at) {
    at &= DICT_MASK;
    return (uint32_t)d->dict[at] | (uint32_t)d->dict[at + 1] << 8 | (uint32_t)d->dict[at + 2] << 16
           | (uint32_t)d->dict[at + 3] << 24;
}

// The index of the lowest byte that is not zero, for a value that is not zero: a little-endian word's
// first differing byte.
static size_t first_nonzero_byte(uint64_t value) {
    size_t index = 0;
    while ((value & 0xFF) == 0) {
        value >>= 8;
        index++;
    }
    return index;
}

static uint64_t read64(const struct deflater *d, size_t at) {
    at &= DICT_MASK;
    uint64_t value = 0;
    for (int k = 7; k >= 0; k--)
        value = value << 8 | d->dict[at + k];
    return value;
}

// Copies `count` bytes into the window at `at`, and into its mirror when the window's start is near.
static void store_window(struct deflater *d, size_t at, const uint8_t *bytes, size_t count) {
    for (size_t k = 0; k < count; k++) {
        size_t dst = (at + k) & DICT_MASK;
        d->dict[dst] = bytes[k];
        if (dst < MAX_MATCH - 1) d->dict[DICT_SIZE + dst] = bytes[k];
    }
}

// The longest match of `match_len` or more bytes at `lookahead_pos` among the earlier positions within `max_dist`.
// Probes come from the hash chain; the number of probes is set by the level.
static struct found find_match(const struct deflater *d, size_t lookahead_pos, size_t max_dist,
                               uint32_t max_len, uint32_t match_dist, uint32_t match_len) {
    if (max_len > MAX_MATCH) max_len = MAX_MATCH;
    if (match_len < 1) match_len = 1;
    if (max_len <= match_len) return (struct found){match_dist, match_len};
    size_t pos = lookahead_pos & DICT_MASK;
    size_t probe_pos = pos;
    uint32_t probes_left = match_len < 32 ? d->probes[0] : d->probes[1];
    uint16_t c01 = read16(d->dict, pos + match_len - 1);
    uint16_t s01 = read16(d->dict, pos);
    size_t dist = 0;
    for (;;) {
        bool found = false;
        while (!found) {
            if (--probes_left == 0) return (struct found){match_dist, match_len};
            for (int k = 0; k < 3 && !found; k++) {
                size_t next_probe = d->next[probe_pos];
                dist = (lookahead_pos - next_probe) & 0xFFFF;
                if (next_probe == 0 || dist > max_dist || match_len - 1 >= MAX_MATCH)
                    return (struct found){match_dist, match_len};
                probe_pos = next_probe & DICT_MASK;
                found = read16(d->dict, probe_pos + match_len - 1) == c01;
            }
        }
        if (dist == 0) return (struct found){match_dist, match_len};
        if (read16(d->dict, probe_pos) != s01) continue;
        size_t p = pos + 2, q = probe_pos + 2;
        bool mismatch = false;
        for (int k = 0; k < 32 && !mismatch; k++) {
            uint64_t diff = read64(d, p) ^ read64(d, q);
            if (diff == 0) {
                p += 8;
                q += 8;
                continue;
            }
            size_t probe_len = p - pos + first_nonzero_byte(diff);
            if (probe_len > match_len) {
                match_dist = (uint32_t)dist;
                match_len = probe_len < max_len ? (uint32_t)probe_len : max_len;
                if (match_len >= max_len) return (struct found){match_dist, match_len};
                c01 = read16(d->dict, pos + match_len - 1);
            }
            mismatch = true;
        }
        if (!mismatch) return (struct found){(uint32_t)dist, max_len < MAX_MATCH ? max_len : MAX_MATCH};
    }
}

// ---- Tokens of the block ---------------------------------------------------------------------------------

static void write_code(struct deflater *d, uint8_t value) {
    d->codes[(uint16_t)d->code_position] = value;
    d->code_position++;
}

static uint8_t *flag_byte(struct deflater *d) {
    return &d->codes[(uint16_t)d->flag_position];
}

static void consume_flag(struct deflater *d) {
    if (--d->num_flags_left != 0) return;
    d->num_flags_left = 8;
    d->flag_position = d->code_position;
    d->code_position++;
}

// Starts the flag byte of the next eight tokens; an unused flag byte of a finished block is given back.
static void init_flag(struct deflater *d) {
    if (d->num_flags_left == 8) {
        *flag_byte(d) = 0;
        d->code_position--;
    } else {
        *flag_byte(d) >>= d->num_flags_left;
    }
}

static void record_literal(struct deflater *d, uint8_t literal) {
    d->total_bytes += 1;
    write_code(d, literal);
    *flag_byte(d) >>= 1;
    consume_flag(d);
    d->count[TABLE_LIT][literal]++;
}

// `dist` is the distance, from 1 to 32768.
static void record_match(struct deflater *d, uint32_t len, uint32_t dist) {
    d->total_bytes += len;
    dist -= 1;
    uint8_t len_code = (uint8_t)(len - MIN_MATCH);
    write_code(d, len_code);
    write_code(d, (uint8_t)dist);
    write_code(d, (uint8_t)(dist >> 8));
    *flag_byte(d) >>= 1;
    *flag_byte(d) |= 0x80;
    consume_flag(d);
    uint32_t symbol = dist < 512 ? deflate_small_dist_sym[dist] : deflate_large_dist_sym[(dist >> 8) & 127];
    d->count[TABLE_DIST][symbol]++;
    d->count[TABLE_LIT][(deflate_len_sym[len_code] & 31) + 256]++;
}

// ---- Huffman codes ------------------------------------------------------------------------------------------

// Sorts by key with two passes of a stable counting sort, and gives back the buffer that holds the result.
static struct symbol_freq *radix_sort(struct symbol_freq *first, struct symbol_freq *second, size_t count) {
    uint32_t hist[2][256] = {};
    for (size_t i = 0; i < count; i++) {
        hist[0][first[i].key & 0xFF]++;
        hist[1][(first[i].key >> 8) & 0xFF]++;
    }
    int passes = count == hist[1][0] ? 1 : 2;
    struct symbol_freq *current = first, *next = second;
    for (int pass = 0; pass < passes; pass++) {
        uint32_t offsets[256];
        uint32_t offset = 0;
        for (int i = 0; i < 256; i++) {
            offsets[i] = offset;
            offset += hist[pass][i];
        }
        for (size_t i = 0; i < count; i++) {
            uint32_t j = (current[i].key >> (pass * 8)) & 0xFF;
            next[offsets[j]++] = current[i];
        }
        struct symbol_freq *swap = current;
        current = next;
        next = swap;
    }
    return current;
}

// Moffat and Katajainen's in-place computation of the code lengths (the depths) of sorted frequencies.
static void calculate_minimum_redundancy(struct symbol_freq *s, size_t n) {
    if (n == 0) return;
    if (n == 1) {
        s[0].key = 1;
        return;
    }
    s[0].key += s[1].key;
    size_t root = 0, leaf = 2;
    for (size_t next = 1; next < n - 1; next++) {
        if (leaf >= n || s[root].key < s[leaf].key) {
            s[next].key = s[root].key;
            s[root].key = (uint16_t)next;
            root++;
        } else {
            s[next].key = s[leaf].key;
            leaf++;
        }
        if (leaf >= n || (root < next && s[root].key < s[leaf].key)) {
            s[next].key += s[root].key;
            s[root].key = (uint16_t)next;
            root++;
        } else {
            s[next].key += s[leaf].key;
            leaf++;
        }
    }
    s[n - 2].key = 0;
    for (size_t next = n - 2; next-- > 0;)
        s[next].key = s[s[next].key].key + 1;
    int64_t available = 1, used = 0;
    uint16_t depth = 0;
    int64_t top = (int64_t)n - 2, next = (int64_t)n - 1;
    while (available > 0) {
        while (top >= 0 && s[top].key == depth) {
            used++;
            top--;
        }
        while (available > used) {
            s[next].key = depth;
            next--;
            available--;
        }
        available = 2 * used;
        depth++;
        used = 0;
    }
}

// Lengthens the codes that are longer than `max_len` until the Kraft sum holds again.
static void enforce_max_code_size(int32_t *num_codes, size_t code_count, uint32_t max_len) {
    if (code_count <= 1) return;
    for (uint32_t k = max_len + 1; k <= 32; k++)
        num_codes[max_len] += num_codes[k];
    uint32_t total = 0;
    for (uint32_t k = 1; k <= max_len; k++)
        total += (uint32_t)num_codes[k] << (max_len - k);
    for (uint32_t t = 1u << max_len; t < total; t++) {
        num_codes[max_len]--;
        for (uint32_t i = max_len - 1; i >= 1; i--) {
            if (num_codes[i] == 0) continue;
            num_codes[i]--;
            num_codes[i + 1] += 2;
            break;
        }
    }
}

static uint16_t reverse16(uint16_t x) {
    uint16_t out = 0;
    for (int i = 0; i < 16; i++)
        out = (uint16_t)(out << 1 | ((x >> i) & 1));
    return out;
}

// Gives the table's symbols their code lengths and canonical codes, and stores each code bit-reversed.
static void optimize_table(struct deflater *d, int table, size_t table_len, uint32_t len_limit,
                           bool is_static) {
    int32_t num_codes[33] = {};
    uint32_t next_code[16] = {};
    if (is_static) {
        for (size_t i = 0; i < table_len; i++)
            num_codes[d->code_sizes[table][i]]++;
    } else {
        struct symbol_freq first[SYMBOLS_LIT], second[SYMBOLS_LIT];
        size_t used = 0;
        for (size_t i = 0; i < table_len; i++) {
            if (d->count[table][i] == 0) continue;
            first[used].key = d->count[table][i];
            first[used].index = (uint16_t)i;
            used++;
        }
        struct symbol_freq *symbols = radix_sort(first, second, used);
        calculate_minimum_redundancy(symbols, used);
        for (size_t i = 0; i < used; i++)
            num_codes[symbols[i].key]++;
        enforce_max_code_size(num_codes, used, len_limit);
        for (size_t i = 0; i < SYMBOLS_LIT; i++) {
            d->code_sizes[table][i] = 0;
            d->codes_of[table][i] = 0;
        }
        size_t last = used;
        for (uint32_t len = 1; len <= len_limit; len++) {
            size_t start = last - (size_t)num_codes[len];
            for (size_t i = start; i < last; i++)
                d->code_sizes[table][symbols[i].index] = (uint8_t)len;
            last = start;
        }
    }
    int32_t j = 0;
    next_code[1] = 0;
    for (uint32_t len = 2; len <= len_limit; len++) {
        j = (j + num_codes[len - 1]) << 1;
        next_code[len] = (uint32_t)j;
    }
    for (size_t i = 0; i < table_len; i++) {
        uint8_t size = d->code_sizes[table][i];
        if (size == 0) continue;
        uint32_t code = next_code[size]++;
        d->codes_of[table][i] = (uint16_t)(reverse16((uint16_t)code) >> (16 - size));
    }
}

static void start_static_block(struct deflater *d) {
    for (int i = 0; i < 144; i++)
        d->code_sizes[TABLE_LIT][i] = 8;
    for (int i = 144; i < 256; i++)
        d->code_sizes[TABLE_LIT][i] = 9;
    for (int i = 256; i < 280; i++)
        d->code_sizes[TABLE_LIT][i] = 7;
    for (int i = 280; i < 288; i++)
        d->code_sizes[TABLE_LIT][i] = 8;
    for (int i = 0; i < 32; i++)
        d->code_sizes[TABLE_DIST][i] = 5;
    optimize_table(d, TABLE_LIT, SYMBOLS_LIT, 15, true);
    optimize_table(d, TABLE_DIST, SYMBOLS_DIST, 15, true);
    put_bits(d, 1, 2);
}

// The run-length state of the code lengths: a run of one value, or of zeros.
struct length_runs {
    uint32_t zeros;
    uint16_t repeats;
    uint8_t previous;
};

static void write_previous_runs(struct deflater *d, struct length_runs *runs, uint8_t *packed, size_t *pos) {
    if (runs->repeats == 0) return;
    if (runs->repeats < 3) {
        d->count[TABLE_CODE_LEN][runs->previous] += runs->repeats;
        for (uint16_t k = 0; k < runs->repeats; k++)
            packed[(*pos)++] = runs->previous;
    } else {
        d->count[TABLE_CODE_LEN][16]++;
        packed[(*pos)++] = 16;
        packed[(*pos)++] = (uint8_t)(runs->repeats - 3);
    }
    runs->repeats = 0;
}

static void write_zero_runs(struct deflater *d, struct length_runs *runs, uint8_t *packed, size_t *pos) {
    if (runs->zeros == 0) return;
    if (runs->zeros < 3) {
        d->count[TABLE_CODE_LEN][0] += (uint16_t)runs->zeros;
        for (uint32_t k = 0; k < runs->zeros; k++)
            packed[(*pos)++] = 0;
    } else if (runs->zeros <= 10) {
        d->count[TABLE_CODE_LEN][17]++;
        packed[(*pos)++] = 17;
        packed[(*pos)++] = (uint8_t)(runs->zeros - 3);
    } else {
        d->count[TABLE_CODE_LEN][18]++;
        packed[(*pos)++] = 18;
        packed[(*pos)++] = (uint8_t)(runs->zeros - 11);
    }
    runs->zeros = 0;
}

// Trailing zeros of `sizes` among its first `count` entries, counted from the last one.
static size_t zeros_at_end(const uint8_t *sizes, size_t count) {
    size_t zeros = 0;
    while (zeros < count && sizes[count - 1 - zeros] == 0)
        zeros++;
    return zeros;
}

static const uint32_t extra_bits[3] = {2, 3, 7};

// Code-length codes that are zero at the end of the length order, which the header leaves out.
static size_t zeros_at_end_ordered(const struct deflater *d) {
    size_t zeros = 0;
    while (zeros < SYMBOLS_CODE_LEN
           && d->code_sizes[TABLE_CODE_LEN][deflate_length_order[SYMBOLS_CODE_LEN - 1 - zeros]] == 0)
        zeros++;
    return zeros;
}

static void start_dynamic_block(struct deflater *d) {
    d->count[TABLE_LIT][256] = 1;
    optimize_table(d, TABLE_LIT, SYMBOLS_LIT, 15, false);
    optimize_table(d, TABLE_DIST, SYMBOLS_DIST, 15, false);
    size_t num_lit = 286 - zeros_at_end(&d->code_sizes[TABLE_LIT][257], 29);
    size_t num_dist = 30 - zeros_at_end(&d->code_sizes[TABLE_DIST][1], 29);
    uint8_t to_pack[SYMBOLS_LIT + SYMBOLS_DIST], packed[SYMBOLS_LIT + SYMBOLS_DIST];
    size_t total = num_lit + num_dist;
    for (size_t i = 0; i < num_lit; i++)
        to_pack[i] = d->code_sizes[TABLE_LIT][i];
    for (size_t i = 0; i < num_dist; i++)
        to_pack[num_lit + i] = d->code_sizes[TABLE_DIST][i];
    struct length_runs runs = {0, 0, 0xFF};
    for (size_t i = 0; i < SYMBOLS_CODE_LEN; i++)
        d->count[TABLE_CODE_LEN][i] = 0;
    size_t packed_pos = 0;
    for (size_t i = 0; i < total; i++) {
        uint8_t size = to_pack[i];
        if (size == 0) {
            write_previous_runs(d, &runs, packed, &packed_pos);
            runs.zeros++;
            if (runs.zeros == 138) write_zero_runs(d, &runs, packed, &packed_pos);
        } else {
            write_zero_runs(d, &runs, packed, &packed_pos);
            if (size != runs.previous) {
                write_previous_runs(d, &runs, packed, &packed_pos);
                d->count[TABLE_CODE_LEN][size]++;
                packed[packed_pos++] = size;
            } else {
                runs.repeats++;
                if (runs.repeats == 6) write_previous_runs(d, &runs, packed, &packed_pos);
            }
        }
        runs.previous = size;
    }
    if (runs.repeats != 0)
        write_previous_runs(d, &runs, packed, &packed_pos);
    else
        write_zero_runs(d, &runs, packed, &packed_pos);
    optimize_table(d, TABLE_CODE_LEN, SYMBOLS_CODE_LEN, 7, false);
    put_bits(d, 2, 2);
    put_bits(d, (uint32_t)(num_lit - 257), 5);
    put_bits(d, (uint32_t)(num_dist - 1), 5);
    size_t num_bit_lengths = 18 - zeros_at_end_ordered(d);
    num_bit_lengths = num_bit_lengths + 1 > 4 ? num_bit_lengths + 1 : 4;
    put_bits(d, (uint32_t)(num_bit_lengths - 4), 4);
    for (size_t i = 0; i < num_bit_lengths; i++)
        put_bits(d, d->code_sizes[TABLE_CODE_LEN][deflate_length_order[i]], 3);
    for (size_t i = 0; i < packed_pos; i++) {
        uint8_t code = packed[i];
        put_bits(d, d->codes_of[TABLE_CODE_LEN][code], d->code_sizes[TABLE_CODE_LEN][code]);
        if (code < 16) continue;
        put_bits(d, packed[++i], extra_bits[code - 16]);
    }
}

// The literal and length codes, then the distance codes, then the end of the block.
static void compress_lz_codes(struct deflater *d) {
    uint32_t flags = 1;
    size_t i = 0;
    size_t used = d->code_position;
    while (i < used) {
        if (flags == 1) {
            flags = d->codes[i] | 0x100;
            i++;
        }
        if (flags & 1) {
            flags >>= 1;
            uint8_t len_code = d->codes[i & 0xFFFF];
            uint32_t dist_code = d->codes[(i + 1) & 0xFFFF] | (uint32_t)d->codes[(i + 2) & 0xFFFF] << 8;
            i += 3;
            uint32_t len_sym = (deflate_len_sym[len_code] & 31) + 256;
            put_bits(d, d->codes_of[TABLE_LIT][len_sym], d->code_sizes[TABLE_LIT][len_sym]);
            uint32_t len_extra = deflate_len_extra[len_code];
            put_bits(d, len_code & deflate_bitmasks[deflate_len_extra[len_code] & 7], len_extra);
            uint32_t dist_sym, dist_extra;
            if (dist_code < 512) {
                dist_sym = deflate_small_dist_sym[dist_code];
                dist_extra = deflate_small_dist_extra[dist_code >> 2];
            } else {
                dist_sym = deflate_large_dist_sym[dist_code >> 8];
                dist_extra = deflate_large_dist_extra[dist_code >> 8];
            }
            put_bits(d, d->codes_of[TABLE_DIST][dist_sym], d->code_sizes[TABLE_DIST][dist_sym]);
            put_bits(d, dist_code & deflate_bitmasks[dist_extra & 15], dist_extra);
        } else {
            for (int k = 0; k < 3; k++) {
                flags >>= 1;
                uint8_t literal = d->codes[i & 0xFFFF];
                i++;
                put_bits(d, d->codes_of[TABLE_LIT][literal], d->code_sizes[TABLE_LIT][literal]);
                if ((flags & 1) == 1 || i >= used) break;
            }
        }
    }
    put_bits(d, d->codes_of[TABLE_LIT][256], d->code_sizes[TABLE_LIT][256]);
}

static void compress_block(struct deflater *d, bool use_static) {
    if (use_static)
        start_static_block(d);
    else
        start_dynamic_block(d);
    compress_lz_codes(d);
}

// ---- Blocks -----------------------------------------------------------------------------------------------

static uint8_t add_fcheck(uint8_t cmf, uint8_t flg) {
    uint32_t rem = ((uint32_t)cmf * 256 + flg) % 31;
    return (uint8_t)((flg & 0xE0) + (31 - rem));
}

// The two bytes of the zlib header for the level that the flags stand for.
static void zlib_header(uint32_t flags, uint8_t header[2]) {
    uint32_t probes = flags & PROBES_MASK;
    uint8_t level;
    if (flags & FLAG_GREEDY)
        level = probes <= 1 ? 0 : 1;
    else
        level = probes >= deflate_num_probes[9] ? 3 : 2;
    uint8_t cmf = 8 | ((WINDOW_BITS - 8) << 4);
    header[0] = cmf;
    header[1] = add_fcheck(cmf, (uint8_t)(level << 6));
}

// Writes the pending block: a stored block when the codes do not pay, else the static or dynamic block. The
// bytes it adds are handed out in the room of the current call; the rest stay pending, and the caller stops the
// parser until they are out. `finish` ends the stream with its padding and, for zlib, the Adler-32.
// Returns the number of pending bytes.
static uint32_t flush_block(struct deflater *d, bool finish) {
    size_t start_count = d->out->count;
    bool local = d->slice_len - d->out_buf_ofs < OUT_BUF_SIZE;
    if ((d->flags & FLAG_ZLIB) && d->block_index == 0) {
        uint8_t header[2];
        zlib_header(d->flags, header);
        put_bits(d, header[0], 8);
        put_bits(d, header[1], 8);
    }
    if (d->total_bytes > 0 || finish) {
        bool raw = (d->flags & FLAG_FORCE_RAW) && d->lookahead_pos - d->code_buf_dict_pos <= d->dict_size;
        init_flag(d);
        put_bits(d, finish, 1);
        struct saved_output saved = save_output(d);
        if (!raw) compress_block(d, d->total_bytes < 48);
        bool expanded = d->total_bytes > 32 && d->out->count - saved.pos + 1 >= d->total_bytes
                        && d->lookahead_pos - d->code_buf_dict_pos <= d->dict_size;
        if (raw || expanded) {
            load_output(d, saved);
            put_bits(d, 0, 2);
            pad_to_byte(d);
            put_bits(d, d->total_bytes & 0xFFFF, 16);
            put_bits(d, ~d->total_bytes & 0xFFFF, 16);
            size_t start = d->code_buf_dict_pos & DICT_MASK;
            size_t end = (d->code_buf_dict_pos + d->total_bytes) & DICT_MASK;
            if (start < end) {
                append_bytes(d, d->dict + start, end - start);
            } else if (d->total_bytes > 0) {
                append_bytes(d, d->dict + start, DICT_SIZE - start);
                append_bytes(d, d->dict, end);
            }
        }
    }
    if (finish) {
        pad_to_byte(d);
        if (d->flags & FLAG_ZLIB) {
            for (int shift = 24; shift >= 0; shift -= 8)
                put_bits(d, (d->adler >> shift) & 0xFF, 8);
        }
    }
    for (int i = 0; i < 288; i++)
        d->count[TABLE_LIT][i] = 0;
    for (int i = 0; i < 32; i++)
        d->count[TABLE_DIST][i] = 0;
    d->code_position = 1;
    d->flag_position = 0;
    d->num_flags_left = 8;
    d->code_buf_dict_pos += d->total_bytes;
    d->total_bytes = 0;
    d->block_index++;
    size_t pos = d->out->count - start_count;
    if (pos == 0) return d->flush_remaining;
    if (!local) {
        d->out_buf_ofs += pos;
        return d->flush_remaining;
    }
    size_t room = d->slice_len - d->out_buf_ofs;
    size_t n = pos < room ? pos : room;
    d->out_buf_ofs += n;
    if (pos != n) d->flush_remaining = (uint32_t)(pos - n);
    return d->flush_remaining;
}

// ---- Parsers ---------------------------------------------------------------------------------------------

// Level 0: the input as stored blocks. Each byte goes through the window like the other parsers, which keeps
// the block boundaries of the crate.
static void compress_stored(struct deflater *d, struct slice in) {
    d->saved_match_len = 0;
    uint32_t bytes_written = d->total_bytes;
    size_t src_pos = 0;
    while (src_pos < in.length || d->lookahead_size != 0) {
        size_t n = in.length - src_pos;
        if (n > MAX_MATCH - d->lookahead_size) n = MAX_MATCH - d->lookahead_size;
        const uint8_t *bytes = (const uint8_t *)in.at + src_pos;
        if (d->lookahead_size + d->dict_size >= MIN_MATCH - 1 && n > 0) {
            store_window(d, d->lookahead_pos + d->lookahead_size, bytes, n);
            d->lookahead_size += n;
        } else {
            for (size_t k = 0; k < n; k++) {
                store_window(d, d->lookahead_pos + d->lookahead_size, bytes + k, 1);
                d->lookahead_size++;
            }
        }
        src_pos += n;
        if (d->dict_size > DICT_SIZE - d->lookahead_size) d->dict_size = DICT_SIZE - d->lookahead_size;
        bytes_written += 1;
        d->lookahead_pos += 1;
        d->lookahead_size -= 1;
        d->dict_size = d->dict_size + 1 < DICT_SIZE ? d->dict_size + 1 : DICT_SIZE;
        if (bytes_written > 31 * 1024) {
            d->total_bytes = bytes_written;
            d->src_pos = src_pos;
            if (flush_block(d, false) != 0) return;
            bytes_written = d->total_bytes;
        }
    }
    d->total_bytes = bytes_written;
    d->src_pos = src_pos;
}

// Levels 2 to 10: the matches of `find_match`, lazy from level 4 on. A match of three bytes that is 8 KiB or
// more back, or one at the current position itself, is not taken.
static void compress_normal(struct deflater *d, struct slice in) {
    size_t src_pos = 0;
    while (src_pos < in.length || d->lookahead_size != 0) {
        size_t n = in.length - src_pos;
        if (n > MAX_MATCH - d->lookahead_size) n = MAX_MATCH - d->lookahead_size;
        const uint8_t *bytes = (const uint8_t *)in.at + src_pos;
        if (d->lookahead_size + d->dict_size >= MIN_MATCH - 1 && n > 0) {
            size_t dst = (d->lookahead_pos + d->lookahead_size) & DICT_MASK;
            size_t ins = d->lookahead_pos + d->lookahead_size - 2;
            uint16_t hash = update_hash(d->dict[ins & DICT_MASK], d->dict[(ins + 1) & DICT_MASK]);
            d->lookahead_size += n;
            for (size_t k = 0; k < n; k++) {
                uint8_t c = bytes[k];
                d->dict[dst] = c;
                if (dst < MAX_MATCH - 1) d->dict[DICT_SIZE + dst] = c;
                hash = update_hash(hash, c);
                d->next[ins & DICT_MASK] = d->hash[hash];
                d->hash[hash] = (uint16_t)ins;
                dst = (dst + 1) & DICT_MASK;
                ins++;
            }
        } else {
            for (size_t k = 0; k < n; k++) {
                uint8_t c = bytes[k];
                size_t dst = (d->lookahead_pos + d->lookahead_size) & DICT_MASK;
                d->dict[dst] = c;
                if (dst < MAX_MATCH - 1) d->dict[DICT_SIZE + dst] = c;
                d->lookahead_size++;
                if (d->lookahead_size + d->dict_size >= MIN_MATCH) {
                    size_t ins = d->lookahead_pos + d->lookahead_size - 3;
                    uint32_t hash = ((uint32_t)d->dict[ins & DICT_MASK] << 10)
                                    ^ (((uint32_t)d->dict[(ins + 1) & DICT_MASK] << 5) ^ c);
                    hash &= HASH_MASK;
                    d->next[ins & DICT_MASK] = d->hash[hash];
                    d->hash[hash] = (uint16_t)ins;
                }
            }
        }
        src_pos += n;
        if (d->dict_size > DICT_SIZE - d->lookahead_size) d->dict_size = DICT_SIZE - d->lookahead_size;
        size_t len_to_move = 1;
        uint32_t cur_match_dist = 0;
        uint32_t cur_match_len = d->saved_match_len != 0 ? d->saved_match_len : MIN_MATCH - 1;
        size_t cur_pos = d->lookahead_pos & DICT_MASK;
        struct found match = find_match(d, d->lookahead_pos, d->dict_size, (uint32_t)d->lookahead_size,
                                        cur_match_dist, cur_match_len);
        cur_match_dist = match.dist;
        cur_match_len = match.len;
        bool far_and_small = cur_match_len == MIN_MATCH && cur_match_dist >= 8 * 1024;
        if (far_and_small || cur_pos == cur_match_dist) {
            cur_match_dist = 0;
            cur_match_len = 0;
        }
        if (d->saved_match_len != 0) {
            if (cur_match_len > d->saved_match_len) {
                record_literal(d, d->saved_lit);
                if (cur_match_len >= 128) {
                    record_match(d, cur_match_len, cur_match_dist);
                    d->saved_match_len = 0;
                    len_to_move = cur_match_len;
                } else {
                    d->saved_lit = d->dict[cur_pos];
                    d->saved_match_dist = cur_match_dist;
                    d->saved_match_len = cur_match_len;
                }
            } else {
                record_match(d, d->saved_match_len, d->saved_match_dist);
                len_to_move = d->saved_match_len - 1;
                d->saved_match_len = 0;
            }
        } else if (cur_match_dist == 0) {
            record_literal(d, d->dict[cur_pos]);
        } else if (cur_match_len >= 128 || (d->flags & FLAG_GREEDY)) {
            record_match(d, cur_match_len, cur_match_dist);
            len_to_move = cur_match_len;
        } else {
            d->saved_lit = d->dict[cur_pos];
            d->saved_match_dist = cur_match_dist;
            d->saved_match_len = cur_match_len;
        }
        d->lookahead_pos += len_to_move;
        d->lookahead_size -= len_to_move;
        d->dict_size = d->dict_size + len_to_move < DICT_SIZE ? d->dict_size + len_to_move : DICT_SIZE;
        bool tight = d->code_position > CODE_BUF_SIZE - 8;
        bool fat = ((d->code_position * 115) >> 7) >= d->total_bytes;
        bool buffer_fat = d->total_bytes > 31 * 1024 && fat;
        if (tight || buffer_fat) {
            d->src_pos = src_pos;
            if (flush_block(d, false) != 0) return;
        }
    }
    d->src_pos = src_pos;
}

// Level 1: one probe of the hash of three bytes, and greedy matches.
static uint32_t fast_match_length(const struct deflater *d, size_t cur_pos, size_t probe_pos, uint16_t dist) {
    size_t p = cur_pos + 3, q = probe_pos + 3;
    for (int k = 0; k < 32; k++) {
        uint64_t diff = read64(d, p) ^ read64(d, q);
        if (diff != 0) return (uint32_t)(p - cur_pos) + (uint32_t)first_nonzero_byte(diff);
        p += 8;
        q += 8;
    }
    return dist == 0 ? 0 : MAX_MATCH;
}

// One token at `cur_pos`. Returns the bytes it covers, or 0 when the probe is too far back and nothing is taken.
static uint32_t fast_token(struct deflater *d, size_t cur_pos) {
    uint32_t first = read32(d, cur_pos) & 0xFFFFFF;
    uint32_t hash = (first ^ (first >> 17)) & FAST_HASH_MASK;
    size_t probe_pos = d->hash[hash];
    d->hash[hash] = (uint16_t)d->lookahead_pos;
    uint16_t dist = (uint16_t)(d->lookahead_pos - probe_pos);
    if (dist > d->dict_size) return 0;
    probe_pos &= DICT_MASK;
    uint32_t len = 1;
    if ((read32(d, probe_pos) & 0xFFFFFF) == first) {
        len = fast_match_length(d, cur_pos, probe_pos, dist);
        if (len < MIN_MATCH || (len == MIN_MATCH && dist >= 8 * 1024)) {
            len = 1;
            write_code(d, (uint8_t)first);
            *flag_byte(d) >>= 1;
            d->count[TABLE_LIT][(uint8_t)first]++;
        } else {
            if (len > d->lookahead_size) len = (uint32_t)d->lookahead_size;
            uint32_t dist_code = (uint16_t)(dist - 1);
            write_code(d, (uint8_t)(len - MIN_MATCH));
            write_code(d, (uint8_t)dist_code);
            write_code(d, (uint8_t)(dist_code >> 8));
            *flag_byte(d) >>= 1;
            *flag_byte(d) |= 0x80;
            if (dist_code < 512)
                d->count[TABLE_DIST][deflate_small_dist_sym[dist_code]]++;
            else
                d->count[TABLE_DIST][deflate_large_dist_sym[dist_code >> 8]]++;
            d->count[TABLE_LIT][(deflate_len_sym[(len - MIN_MATCH) & 255] & 31) + 256]++;
        }
    } else {
        write_code(d, (uint8_t)first);
        *flag_byte(d) >>= 1;
        d->count[TABLE_LIT][(uint8_t)first]++;
    }
    consume_flag(d);
    d->total_bytes += len;
    d->lookahead_pos += len;
    d->dict_size = d->dict_size + len < DICT_SIZE ? d->dict_size + len : DICT_SIZE;
    d->lookahead_size -= len;
    return len;
}

static void compress_fast(struct deflater *d, struct slice in) {
    size_t src_pos = 0;
    size_t cur_pos = d->lookahead_pos & DICT_MASK;
    while (src_pos < in.length || d->lookahead_size > 0) {
        size_t dst = (d->lookahead_pos + d->lookahead_size) & DICT_MASK;
        size_t n = in.length - src_pos;
        if (n > FAST_LOOKAHEAD - d->lookahead_size) n = FAST_LOOKAHEAD - d->lookahead_size;
        d->lookahead_size += n;
        while (n != 0) {
            size_t chunk = DICT_SIZE - dst;
            if (chunk > n) chunk = n;
            store_window(d, dst, (const uint8_t *)in.at + src_pos, chunk);
            src_pos += chunk;
            dst = (dst + chunk) & DICT_MASK;
            n -= chunk;
        }
        if (d->dict_size > DICT_SIZE - d->lookahead_size) d->dict_size = DICT_SIZE - d->lookahead_size;
        while (d->lookahead_size >= 4) {
            uint32_t len = fast_token(d, cur_pos);
            if (len == 0) continue;
            cur_pos = (cur_pos + len) & DICT_MASK;
            if (d->code_position > CODE_BUF_SIZE - 8) {
                d->src_pos = src_pos;
                if (flush_block(d, false) != 0) return;
            }
        }
        while (d->lookahead_size != 0) {
            uint8_t literal = d->dict[cur_pos];
            d->total_bytes++;
            write_code(d, literal);
            *flag_byte(d) >>= 1;
            consume_flag(d);
            d->count[TABLE_LIT][literal]++;
            d->lookahead_pos++;
            d->dict_size = d->dict_size + 1 < DICT_SIZE ? d->dict_size + 1 : DICT_SIZE;
            cur_pos = (cur_pos + 1) & DICT_MASK;
            d->lookahead_size--;
            if (d->code_position > CODE_BUF_SIZE - 8) {
                d->src_pos = src_pos;
                if (flush_block(d, false) != 0) return;
            }
        }
    }
    d->src_pos = src_pos;
}

// ---- Streams ---------------------------------------------------------------------------------------------

// The flags of `create_comp_flags_from_zip_params` for the default strategy.
static uint32_t comp_flags(uint8_t level, bool zlib) {
    uint32_t flags = deflate_num_probes[level > 10 ? 10 : level];
    if (level <= 3) flags |= FLAG_GREEDY;
    if (zlib) flags |= FLAG_ZLIB;
    if (level == 0) flags |= FLAG_FORCE_RAW;
    return flags;
}

// Copies the pending bytes into the room of the call. A stream is done when all of it has gone out.
static bool flush_output_buffer(struct deflater *d) {
    size_t room = d->slice_len - d->out_buf_ofs;
    uint32_t n = d->flush_remaining < room ? d->flush_remaining : (uint32_t)room;
    d->out_buf_ofs += n;
    d->flush_remaining -= n;
    return d->finished && d->flush_remaining == 0;
}

// One call of the compressor, as `compress` gives it an input and the room left in the output. Returns true
// when the stream is complete; `bytes_in` and `bytes_out` count what the call used of each.
static bool compress_call(struct deflater *d, struct slice input, size_t slice_len, size_t *bytes_in,
                          size_t *bytes_out) {
    d->input = input;
    d->slice_len = slice_len;
    d->out_buf_ofs = 0;
    d->src_pos = 0;
    bool done;
    if (d->flush_remaining != 0 || d->finished) {
        done = flush_output_buffer(d);
    } else {
        if (d->flags & FLAG_FORCE_RAW)
            compress_stored(d, input);
        else if ((d->flags & PROBES_MASK) == 1 && (d->flags & FLAG_GREEDY))
            compress_fast(d, input);
        else
            compress_normal(d, input);
        if (d->flags & FLAG_ZLIB)
            d->adler = adler32_update(d->adler, (struct slice){input.at, (uint32_t)d->src_pos});
        bool remaining = input.length - d->src_pos != 0 || d->flush_remaining != 0;
        if (d->lookahead_size == 0 && !remaining) {
            flush_block(d, true);
            d->finished = true;
        }
        done = flush_output_buffer(d);
    }
    *bytes_in = d->src_pos;
    *bytes_out = d->out_buf_ofs;
    return done;
}

// `compress_to_vec_inner`: the output is a vector that starts at half the input (at least 2 bytes) and doubles
// when fewer than 30 bytes of it are free. Each call gets the rest of it, so the calls, and the points where
// the output is full, follow that growth.
static struct u8_list compress(struct slice bytes, uint8_t level, bool zlib) {
    struct deflater *d = NEW(struct deflater);
    d->flags = comp_flags(level, zlib);
    d->probes[0] = 1 + ((d->flags & PROBES_MASK) + 2) / 3;
    d->probes[1] = 1 + (((d->flags & PROBES_MASK) >> 2) + 2) / 3;
    d->adler = 1;
    d->code_position = 1;
    d->num_flags_left = 8;
    struct u8_list out = {};
    d->out = &out;
    size_t vec_len = bytes.length / 2 > 2 ? bytes.length / 2 : 2;
    size_t out_pos = 0, in_pos = 0;
    for (;;) {
        size_t bytes_in, bytes_out;
        struct slice rest = {bytes.at + in_pos, (uint32_t)(bytes.length - in_pos)};
        bool done = compress_call(d, rest, vec_len - out_pos, &bytes_in, &bytes_out);
        out_pos += bytes_out;
        if (done) return out;
        in_pos += bytes_in;
        if (out_pos + 30 > vec_len) vec_len *= 2;
    }
}

struct u8_list deflate_raw(struct slice bytes, uint8_t level) {
    return compress(bytes, level, false);
}

struct u8_list deflate_zlib(struct slice bytes, uint8_t level) {
    return compress(bytes, level, true);
}
