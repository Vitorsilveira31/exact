// DEFLATE (RFC 1951) and gzip (RFC 1952) streams read as the flate2 crate (1.1) reads them over miniz_oxide
// (0.9): `read::DeflateDecoder` and `read::MultiGzDecoder`, read through `take(limit)` until the end. The same
// streams are accepted, the same bytes come out, and a refused stream gives the same error text.
//
// Two behaviours of the crate are part of what is read. A reference before the start of a member reads zero
// bytes, because the crate's window starts zeroed. And the crate decodes whole windows of 32 KiB: a read that
// takes `limit` bytes decodes to the end of the window that holds the last of them, so a damaged symbol inside
// that window is an error even though the caller takes fewer bytes.
#include "command.h"
#include "base.h"

#define WINDOW_SIZE 32768u

// Why decoding stopped.
enum stop {
    STOP_NONE,    // a block ended and the stream goes on
    STOP_END,     // the final block ended
    STOP_CORRUPT, // a code, table, length or distance that the format refuses
    STOP_INPUT,   // the input ended first
    STOP_HORIZON, // the window that the limit needs is full
};

struct bit_reader {
    const uint8_t *at;
    uint64_t size; // bytes
    uint64_t bit;  // bits read so far, least significant bit of each byte first
};

// A prefix code as puff keeps it: the number of codes of each length, and the symbols in code order.
struct huffman {
    uint16_t count[16];
    uint16_t symbol[288];
    bool incomplete; // some bit patterns have no code
};

struct member {
    struct bit_reader in;
    struct u8_list *out; // the output of every member so far
    uint64_t start;      // where this member's output starts in `out`
    uint64_t horizon;    // member bytes at which decoding stops; UINT64_MAX for none
};

static const uint16_t LENGTH_BASE[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                         31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
static const uint8_t LENGTH_EXTRA[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                         2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
static const uint16_t DIST_BASE[30] = {1,    2,    3,    4,    5,    7,    9,    13,    17,    25,
                                       33,   49,   65,   97,   129,  193,  257,  385,   513,   769,
                                       1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
static const uint8_t DIST_EXTRA[30] = {0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                                       6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
// The order in which a dynamic block gives the lengths of its code-length code.
static const uint8_t CODE_LENGTH_ORDER[19] = {16, 17, 18, 0, 8,  7, 9,  6, 10, 5,
                                              11, 4,  12, 3, 13, 2, 14, 1, 15};

static bool fail(struct file_error *error, enum file_error_kind kind, struct slice text) {
    if (error) *error = file_error_of(kind, text);
    return false;
}

static bool take_bit(struct bit_reader *in, uint32_t *bit) {
    if (in->bit >= in->size * 8) return false;
    *bit = (in->at[in->bit >> 3] >> (in->bit & 7)) & 1;
    in->bit++;
    return true;
}

// `count` bits, the first one read in the least significant place.
static enum stop read_bits(struct bit_reader *in, uint32_t count, uint32_t *value) {
    uint32_t result = 0;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t bit;
        if (!take_bit(in, &bit)) return STOP_INPUT;
        result |= bit << i;
    }
    *value = result;
    return STOP_NONE;
}

// The code lengths make a prefix code: no more codes than the tree has room for. A code-length code must be
// complete. Any other code may leave patterns out only when it has at most one code, of length one.
static bool build_table(struct huffman *table, const uint8_t *lengths, uint32_t symbols,
                        bool code_length_code) {
    for (int32_t length = 0; length < 16; length++)
        table->count[length] = 0;
    for (uint32_t i = 0; i < symbols; i++)
        table->count[lengths[i]]++;
    table->count[0] = 0;
    int32_t left = 1;
    uint32_t longest = 0;
    for (uint32_t length = 1; length <= 15; length++) {
        left = (left << 1) - table->count[length];
        if (left < 0) return false;
        if (table->count[length]) longest = length;
    }
    if (left > 0 && (code_length_code || longest > 1)) return false;
    table->incomplete = left > 0;
    uint16_t next[16];
    next[1] = 0;
    for (uint32_t length = 1; length < 15; length++)
        next[length + 1] = next[length] + table->count[length];
    for (uint32_t i = 0; i < symbols; i++) {
        if (lengths[i]) table->symbol[next[lengths[i]]++] = (uint16_t)i;
    }
    return true;
}

// One symbol, read a bit at a time, most significant code bit first, as puff reads it. A pattern that no code
// matches is corrupt. An incomplete code refuses after its first bit, as miniz does.
static enum stop read_symbol(struct bit_reader *in, const struct huffman *table, uint32_t *symbol) {
    int32_t code = 0, first = 0, index = 0;
    for (int32_t length = 1; length <= 15; length++) {
        uint32_t bit;
        if (!take_bit(in, &bit)) return STOP_INPUT;
        code |= (int32_t)bit;
        int32_t count = table->count[length];
        if (code - count < first) {
            *symbol = table->symbol[index + (code - first)];
            return STOP_NONE;
        }
        if (length == 1 && table->incomplete) return STOP_CORRUPT;
        index += count;
        first = (first + count) << 1;
        code <<= 1;
    }
    return STOP_CORRUPT;
}

static uint64_t produced(const struct member *m) {
    return m->out->count - m->start;
}

static void push_byte(struct member *m, uint8_t byte) {
    PUSH(m->out, byte);
}

// Copies a match of `length` bytes `distance` back. Bytes before the member's start are zero.
static enum stop copy_match(struct member *m, uint64_t distance, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        uint64_t done = produced(m);
        if (done == m->horizon) return STOP_HORIZON;
        uint8_t byte = distance > done ? 0 : m->out->at[m->start + done - distance];
        push_byte(m, byte);
    }
    return STOP_NONE;
}

// The symbols of a block with Huffman codes, up to its end. Once the window is full, the next symbol is still
// read and checked: a literal or a match is read and then decoding stops, as miniz reads it before it finds no
// room. A match that crosses the horizon is read whole and copied as far as the window goes.
static enum stop read_codes(struct member *m, const struct huffman *litlen, const struct huffman *dist) {
    for (;;) {
        bool full = produced(m) == m->horizon;
        uint32_t symbol;
        enum stop stop = read_symbol(&m->in, litlen, &symbol);
        if (stop) return stop;
        if (symbol < 256) {
            if (full) return STOP_HORIZON;
            push_byte(m, (uint8_t)symbol);
            continue;
        }
        if (symbol == 256) return STOP_NONE;
        if (symbol > 285) return STOP_CORRUPT;
        uint32_t index = symbol - 257, extra;
        stop = read_bits(&m->in, LENGTH_EXTRA[index], &extra);
        if (stop) return stop;
        uint32_t length = LENGTH_BASE[index] + extra;
        uint32_t distance_symbol;
        stop = read_symbol(&m->in, dist, &distance_symbol);
        if (stop) return stop;
        if (distance_symbol > 29) return STOP_CORRUPT;
        stop = read_bits(&m->in, DIST_EXTRA[distance_symbol], &extra);
        if (stop) return stop;
        if (full) return STOP_HORIZON;
        stop = copy_match(m, (uint64_t)DIST_BASE[distance_symbol] + extra, length);
        if (stop) return stop;
    }
}

static enum stop read_stored(struct member *m) {
    m->in.bit = (m->in.bit + 7) & ~(uint64_t)7;
    uint32_t length, complement;
    enum stop stop = read_bits(&m->in, 16, &length);
    if (stop) return stop;
    stop = read_bits(&m->in, 16, &complement);
    if (stop) return stop;
    if (length != (~complement & 0xffff)) return STOP_CORRUPT;
    for (uint32_t i = 0; i < length; i++) {
        if (produced(m) == m->horizon) return STOP_HORIZON;
        uint32_t byte;
        stop = read_bits(&m->in, 8, &byte);
        if (stop) return stop;
        push_byte(m, (uint8_t)byte);
    }
    return STOP_NONE;
}

// The lengths of the literal and distance codes, read with the code-length code.
static enum stop read_code_lengths(struct member *m, const struct huffman *lengths_code, uint8_t *lengths,
                                   uint32_t total) {
    uint32_t count = 0;
    while (count < total) {
        uint32_t symbol;
        enum stop stop = read_symbol(&m->in, lengths_code, &symbol);
        if (stop) return stop;
        if (symbol < 16) {
            lengths[count++] = (uint8_t)symbol;
            continue;
        }
        uint8_t value = 0;
        uint32_t repeat, extra;
        if (symbol == 16) {
            if (count == 0) return STOP_CORRUPT;
            value = lengths[count - 1];
            stop = read_bits(&m->in, 2, &extra);
            repeat = 3 + extra;
        } else if (symbol == 17) {
            stop = read_bits(&m->in, 3, &extra);
            repeat = 3 + extra;
        } else {
            stop = read_bits(&m->in, 7, &extra);
            repeat = 11 + extra;
        }
        if (stop) return stop;
        for (uint32_t i = 0; i < repeat; i++)
            lengths[count++] = value;
    }
    return count == total ? STOP_NONE : STOP_CORRUPT;
}

static enum stop read_dynamic(struct member *m, struct huffman *litlen, struct huffman *dist) {
    uint32_t literals, distances, code_lengths;
    enum stop stop = read_bits(&m->in, 5, &literals);
    if (stop) return stop;
    stop = read_bits(&m->in, 5, &distances);
    if (stop) return stop;
    stop = read_bits(&m->in, 4, &code_lengths);
    if (stop) return stop;
    literals += 257;
    distances += 1;
    code_lengths += 4;
    if (literals > 286 || distances > 30) return STOP_CORRUPT;
    uint8_t order_lengths[19] = {0};
    for (uint32_t i = 0; i < code_lengths; i++) {
        uint32_t length;
        stop = read_bits(&m->in, 3, &length);
        if (stop) return stop;
        order_lengths[CODE_LENGTH_ORDER[i]] = (uint8_t)length;
    }
    struct huffman lengths_code;
    if (!build_table(&lengths_code, order_lengths, 19, true)) return STOP_CORRUPT;
    uint8_t lengths[512];
    uint32_t total = literals + distances;
    stop = read_code_lengths(m, &lengths_code, lengths, total);
    if (stop) return stop;
    if (!build_table(litlen, lengths, literals, false)) return STOP_CORRUPT;
    if (!build_table(dist, lengths + literals, distances, false)) return STOP_CORRUPT;
    return STOP_NONE;
}

// The tables of the fixed block type, RFC 1951 §3.2.6.
static enum stop build_fixed(struct huffman *litlen, struct huffman *dist) {
    uint8_t lengths[288];
    for (uint32_t i = 0; i < 288; i++)
        lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
    if (!build_table(litlen, lengths, 288, false)) return STOP_CORRUPT;
    for (uint32_t i = 0; i < 32; i++)
        lengths[i] = 5;
    if (!build_table(dist, lengths, 32, false)) return STOP_CORRUPT;
    return STOP_NONE;
}

static enum stop read_block(struct member *m, uint32_t type) {
    if (type == 0) return read_stored(m);
    struct huffman litlen, dist;
    if (type == 1) {
        enum stop stop = build_fixed(&litlen, &dist);
        if (stop) return stop;
    } else {
        enum stop stop = read_dynamic(m, &litlen, &dist);
        if (stop) return stop;
    }
    return read_codes(m, &litlen, &dist);
}

// The blocks of one DEFLATE stream, up to its final block.
static enum stop read_stream(struct member *m) {
    for (;;) {
        uint32_t header;
        enum stop stop = read_bits(&m->in, 3, &header);
        if (stop) return stop;
        if ((header >> 1) == 3) return STOP_CORRUPT;
        stop = read_block(m, header >> 1);
        if (stop) return stop;
        if (header & 1) return STOP_END;
    }
}

// The window that a read of `remaining` bytes decodes to: the end of the window of its last byte.
static uint64_t horizon_for(uint64_t remaining) {
    if (remaining > UINT64_MAX / 2) return UINT64_MAX;
    return (remaining + WINDOW_SIZE - 1) / WINDOW_SIZE * WINDOW_SIZE;
}

static bool corrupt_deflate(struct file_error *error) {
    return fail(error, FILE_INVALID_INPUT, TEXT("corrupt deflate stream"));
}

static bool incomplete_deflate(struct file_error *error) {
    return fail(error, FILE_UNEXPECTED_END, TEXT("incomplete deflate stream"));
}

static bool unexpected_end(struct file_error *error) {
    return fail(error, FILE_UNEXPECTED_END, TEXT("unexpected end of file"));
}

// Keeps the first `limit` bytes of `out`.
static void trim(struct u8_list *out, uint64_t limit) {
    if (out->count > limit) out->count = (uint32_t)limit;
}

bool inflate_raw(struct slice bytes, uint64_t limit, struct u8_list *out, struct file_error *error) {
    *out = (struct u8_list){};
    if (limit == 0) return true;
    struct member m = {
        .in = {(const uint8_t *)bytes.at, bytes.length, 0},
        .out = out,
        .start = 0,
        .horizon = horizon_for(limit),
    };
    enum stop stop = read_stream(&m);
    if (stop == STOP_CORRUPT) return corrupt_deflate(error);
    if (stop == STOP_INPUT && produced(&m) < limit) return incomplete_deflate(error);
    trim(out, limit);
    return true;
}

// The gzip header at `*at`, which it moves past. The checks come in the order that the crate makes them.
static bool read_gzip_header(struct slice bytes, uint64_t *at, struct file_error *error) {
    const uint8_t *in = (const uint8_t *)bytes.at;
    uint64_t size = bytes.length, start = *at, pos = start;
    if (size - pos < 10) return unexpected_end(error);
    if (in[pos] != 0x1f || in[pos + 1] != 0x8b || in[pos + 2] != 8 || (in[pos + 3] & 0xe0) != 0) {
        return fail(error, FILE_INVALID_INPUT, TEXT("invalid gzip header"));
    }
    uint8_t flags = in[pos + 3];
    pos += 10;
    if (flags & 4) { // FEXTRA: a length, then that many bytes
        if (size - pos < 2) return unexpected_end(error);
        uint64_t extra = in[pos] | (uint64_t)in[pos + 1] << 8;
        pos += 2;
        if (size - pos < extra) return unexpected_end(error);
        pos += extra;
    }
    for (int field = 0; field < 2; field++) { // FNAME, then FCOMMENT: bytes up to a zero byte
        if (!(flags & (field == 0 ? 8 : 16))) continue;
        uint32_t text = 0;
        for (;;) {
            if (pos >= size) return unexpected_end(error);
            uint8_t byte = in[pos++];
            if (byte == 0) break;
            if (text == 65535) return fail(error, FILE_INVALID_INPUT, TEXT("gzip header field too long"));
            text++;
        }
    }
    if (flags & 2) { // FHCRC: the low 16 bits of the CRC of the header before it
        if (size - pos < 2) return unexpected_end(error);
        uint32_t stored = in[pos] | (uint32_t)in[pos + 1] << 8;
        uint32_t computed =
            crc32(0, (struct slice){(const char *)in + start, (uint32_t)(pos - start)}) & 0xffff;
        if (stored != computed) {
            return fail(error, FILE_INVALID_INPUT,
                        TEXT("corrupt gzip stream does not have a matching checksum"));
        }
        pos += 2;
    }
    *at = pos;
    return true;
}

static uint32_t read_le32(const uint8_t *at) {
    return at[0] | (uint32_t)at[1] << 8 | (uint32_t)at[2] << 16 | (uint32_t)at[3] << 24;
}

bool inflate_gzip(struct slice bytes, uint64_t limit, struct u8_list *out, struct file_error *error) {
    *out = (struct u8_list){};
    if (limit == 0) return true;
    const uint8_t *in = (const uint8_t *)bytes.at;
    uint64_t at = 0;
    for (;;) {
        if (!read_gzip_header(bytes, &at, error)) return false;
        struct member m = {
            .in = {in + at, bytes.length - at, 0},
            .out = out,
            .start = out->count,
            .horizon = horizon_for(limit - out->count),
        };
        uint64_t remaining = limit - out->count;
        enum stop stop = read_stream(&m);
        if (stop == STOP_CORRUPT) return corrupt_deflate(error);
        if (stop == STOP_INPUT && produced(&m) < remaining) return incomplete_deflate(error);
        if (stop != STOP_END || produced(&m) >= remaining) break;
        // The member's trailer: the CRC-32 and the length of its output, both little endian.
        at += (m.in.bit + 7) / 8;
        if (bytes.length - at < 8) return unexpected_end(error);
        struct slice member_out = {(const char *)(out->at + m.start), (uint32_t)produced(&m)};
        if (read_le32(in + at) != crc32(0, member_out) || read_le32(in + at + 4) != (uint32_t)produced(&m)) {
            return fail(error, FILE_INVALID_INPUT,
                        TEXT("corrupt gzip stream does not have a matching checksum"));
        }
        at += 8;
        if (at == bytes.length) break;
    }
    trim(out, limit);
    return true;
}
