// Tar archives in the ustar and GNU layouts: written with a ustar header and a GNU long name when a name does not
// fit, read with the GNU, pax and sparse extensions. Error texts are the ones the tar crate 0.4 gives, which add the
// header's path where it names the header.
#include "command.h"

// The field offsets of a header block (512 bytes), in the ustar and GNU layouts.
enum : uint32_t {
    OFF_NAME = 0,
    LEN_NAME = 100,
    OFF_MODE = 100,
    LEN_MODE = 8,
    OFF_UID = 108,
    OFF_GID = 116,
    LEN_ID = 8,
    OFF_SIZE = 124,
    LEN_SIZE = 12,
    OFF_MTIME = 136,
    LEN_MTIME = 12,
    OFF_CKSUM = 148,
    LEN_CKSUM = 8,
    OFF_TYPE = 156,
    OFF_MAGIC = 257,
    OFF_VERSION = 263,
    OFF_UNAME = 265,
    OFF_GNAME = 297,
    LEN_USER = 32,
    OFF_PREFIX = 345,
    LEN_PREFIX = 155,
    OFF_GNU_SPARSE = 386,
    OFF_GNU_EXTENDED = 482,
    OFF_GNU_REALSIZE = 483,
    LEN_NUMBER12 = 12,
    LEN_SPARSE = 24,
    SPARSE_HEADERS = 4,
    SPARSE_EXTENDED = 21,
    BLOCK = 512,
};

static bool fail(struct slice *error, struct slice text) {
    *error = text;
    return false;
}

static bool file_error_set(struct file_error *error, struct slice text) {
    if (error) *error = file_error_other(text);
    return false;
}

static void put_bytes_into(uint8_t *h, const char *text, uint32_t at, uint32_t length) {
    for (uint32_t i = 0; i < length; i++)
        h[at + i] = (uint8_t)text[i];
}

// ---- numbers in header fields ---------------------------------------------------------------------------

// Octal digits right-aligned, a zero byte at the end, zeros before them.
static void put_octal(uint8_t *field, uint32_t length, uint64_t value) {
    char digits[24];
    uint32_t count = 0;
    do {
        digits[count++] = (char)('0' + value % 8);
        value /= 8;
    } while (value);
    for (uint32_t i = 0; i < length; i++) {
        uint8_t byte = '0';
        if (i == 0)
            byte = 0;
        else if (i <= count)
            byte = (uint8_t)digits[i - 1];
        field[length - 1 - i] = byte;
    }
}

// The binary form of a number, flagged by the high bit of the first byte.
static void put_binary(uint8_t *field, uint32_t length, uint64_t value) {
    for (uint32_t i = 0; i < length; i++)
        field[i] = 0;
    for (uint32_t i = 0; i < 8; i++)
        field[length - 1 - i] = (uint8_t)(value >> (8 * i));
    field[0] |= 0x80;
}

// Binary from 8 GiB, and from 2 MiB in the 8-byte fields; octal otherwise.
static void put_number(uint8_t *field, uint32_t length, uint64_t value) {
    if (value >= 8589934592ull || (value >= 2097152 && length == 8))
        put_binary(field, length, value);
    else
        put_octal(field, length, value);
}

static bool tar_valid_utf8(struct slice text) {
    const uint8_t *p = (const uint8_t *)text.at;
    for (uint32_t i = 0; i < text.length;) {
        uint8_t lead = p[i];
        if (lead < 0x80) {
            i++;
            continue;
        }
        uint32_t more;
        uint8_t low = 0x80, high = 0xbf;
        if (lead >= 0xc2 && lead <= 0xdf) {
            more = 1;
        } else if (lead >= 0xe0 && lead <= 0xef) {
            more = 2;
            if (lead == 0xe0) low = 0xa0;
            if (lead == 0xed) high = 0x9f;
        } else if (lead >= 0xf0 && lead <= 0xf4) {
            more = 3;
            if (lead == 0xf0) low = 0x90;
            if (lead == 0xf4) high = 0x8f;
        } else {
            return false;
        }
        if (i + more >= text.length || p[i + 1] < low || p[i + 1] > high) return false;
        for (uint32_t k = 2; k <= more; k++)
            if (p[i + k] < 0x80 || p[i + k] > 0xbf) return false;
        i += more + 1;
    }
    return true;
}

// Trimmed text: an optional `+`, then digits of the radix, and no overflow. A `-` is no digit.
static bool parse_radix(struct slice text, uint32_t radix, uint64_t *out) {
    uint32_t i = 0;
    if (text.length == 0) return false;
    if (text.at[0] == '+') {
        if (text.length == 1) return false;
        i = 1;
    }
    uint64_t value = 0;
    for (; i < text.length; i++) {
        int digit = hex_digit((uint8_t)text.at[i]);
        if (digit < 0 || (uint32_t)digit >= radix) return false;
        if (value > (UINT64_MAX - (uint64_t)digit) / radix) return false;
        value = value * radix + (uint64_t)digit;
    }
    *out = value;
    return true;
}

static uint32_t truncated_length(const uint8_t *field, uint32_t length) {
    for (uint32_t i = 0; i < length; i++)
        if (field[i] == 0) return i;
    return length;
}

// The text up to the first zero byte, as an octal number.
static bool octal_parse(const uint8_t *field, uint32_t length, uint64_t *out, struct slice *error) {
    struct slice text = {(const char *)field, truncated_length(field, length)};
    if (!tar_valid_utf8(text)) {
        *error = format("numeric field did not have utf-8 text: {}", lossy_utf8(text.at, text.length));
        return false;
    }
    if (!parse_radix(slice_trim(text), 8, out)) {
        *error = format("numeric field was not a number: {}", text);
        return false;
    }
    return true;
}

// The binary form when the high bit of the first byte is set, else octal.
static bool number_parse(const uint8_t *field, uint32_t length, uint64_t *out, struct slice *error) {
    if (field[0] & 0x80) {
        uint32_t skip = length == 8 ? 1 : length - 8;
        uint64_t value = length == 8 ? (uint64_t)(field[0] ^ 0x80) : 0;
        for (uint32_t i = skip; i < length; i++)
            value = (value << 8) | field[i];
        *out = value;
        return true;
    }
    return octal_parse(field, length, out, error);
}

// Decimal text: an optional `+`, then digits.
static bool decimal_parse(struct slice text, uint64_t *out) {
    return parse_radix(text, 10, out);
}

// ---- header blocks ------------------------------------------------------------------------------------

static bool bytes_equal(const uint8_t *field, const char *text, uint32_t length) {
    for (uint32_t i = 0; i < length; i++)
        if (field[i] != (uint8_t)text[i]) return false;
    return true;
}

// The magic "ustar\0" and the version "00".
static bool is_ustar_block(const uint8_t *h) {
    return bytes_equal(h + OFF_MAGIC, "ustar\0", 6) && bytes_equal(h + OFF_VERSION, "00", 2);
}

// The magic "ustar " and the version " \0".
static bool is_gnu_block(const uint8_t *h) {
    return bytes_equal(h + OFF_MAGIC, "ustar ", 6) && bytes_equal(h + OFF_VERSION, " \0", 2);
}

static void put_checksum(uint8_t *h) {
    uint32_t sum = 0;
    for (uint32_t i = 0; i < BLOCK; i++)
        sum += (i >= OFF_CKSUM && i < OFF_CKSUM + LEN_CKSUM) ? ' ' : h[i];
    put_octal(h + OFF_CKSUM, LEN_CKSUM, sum);
}

static struct slice field_text(const uint8_t *field, uint32_t length) {
    return (struct slice){(const char *)field, truncated_length(field, length)};
}

// The prefix and the name, joined by a slash when there is a prefix.
static struct slice ustar_path(const uint8_t *h) {
    struct slice name = field_text(h + OFF_NAME, LEN_NAME);
    if (h[OFF_PREFIX] == 0
        && !slice_contains((struct slice){(const char *)h + OFF_NAME, LEN_NAME}, TEXT("\\")))
        return name;
    struct slice prefix = field_text(h + OFF_PREFIX, LEN_PREFIX);
    if (prefix.length == 0) return name;
    return format("{}/{}", prefix, name);
}

// The ustar path, or the name alone for other headers.
static struct slice header_path(const uint8_t *h) {
    if (is_ustar_block(h)) return ustar_path(h);
    return field_text(h + OFF_NAME, LEN_NAME);
}

static struct slice header_path_lossy(const uint8_t *h) {
    struct slice path = header_path(h);
    return lossy_utf8(path.at, path.length);
}

// ---- writing paths into header fields -----------------------------------------------------------------

enum path_part_kind : uint8_t { PART_ROOT, PART_CURRENT, PART_PARENT, PART_NORMAL };
struct path_part {
    enum path_part_kind kind;
    uint32_t start, end;
};
LIST(path_part_list, struct path_part);

// Path components on Unix: a leading `.` is kept only at the start; empty and inner `.` are dropped.
static struct path_part_list tar_path_parts(struct slice path) {
    struct path_part_list parts = {};
    uint32_t i = 0;
    if (path.length && path.at[0] == '/') {
        PUSH(&parts, ((struct path_part){PART_ROOT, 0, 1}));
        while (i < path.length && path.at[i] == '/')
            i++;
    } else if (path.length && path.at[0] == '.' && (path.length == 1 || path.at[1] == '/')) {
        PUSH(&parts, ((struct path_part){PART_CURRENT, 0, 1}));
        i = 1;
    }
    for (;;) {
        while (i < path.length && path.at[i] == '/')
            i++;
        if (i == path.length) return parts;
        uint32_t start = i;
        while (i < path.length && path.at[i] != '/')
            i++;
        uint32_t length = i - start;
        if (length == 1 && path.at[start] == '.') continue;
        bool parent = length == 2 && path.at[start] == '.' && path.at[start + 1] == '.';
        PUSH(&parts, ((struct path_part){parent ? PART_PARENT : PART_NORMAL, start, i}));
    }
}

// The bytes, then a zero byte when the field has room for it. A field that is too short keeps what was written.
static bool copy_field(uint8_t **slot, uint32_t *room, struct slice bytes, struct slice *error) {
    if (bytes.length > *room) return fail(error, TEXT("provided value is too long"));
    for (uint32_t i = 0; i < bytes.length; i++)
        if (bytes.at[i] == 0) return fail(error, TEXT("provided value contains a nul byte"));
    for (uint32_t i = 0; i < bytes.length; i++)
        (*slot)[i] = (uint8_t)bytes.at[i];
    if (bytes.length < *room) (*slot)[bytes.length] = 0;
    *slot += bytes.length;
    *room -= bytes.length;
    return true;
}

// A path as header text: relative, components without `..`. A truncated GNU name may end in `..`.
static bool copy_path(uint8_t *field, uint32_t length, struct slice path, bool truncated,
                      struct slice *error) {
    uint8_t *slot = field;
    uint32_t room = length;
    struct path_part_list parts = tar_path_parts(path);
    bool emitted = false, needs_slash = false;
    for (uint32_t i = 0; i < parts.count; i++) {
        struct path_part part = parts.at[i];
        struct slice text = slice_range(path, part.start, part.end);
        if (part.kind == PART_ROOT) return fail(error, TEXT("paths in archives must be relative"));
        if (part.kind == PART_PARENT && (!truncated || i + 1 < parts.count))
            return fail(error, TEXT("paths in archives must not have `..`"));
        if (part.kind == PART_CURRENT && parts.count != 1) continue;
        if (needs_slash && !copy_field(&slot, &room, TEXT("/"), error)) return false;
        if (!copy_field(&slot, &room, text, error)) return false;
        needs_slash = true;
        emitted = true;
    }
    if (!emitted) return fail(error, TEXT("paths in archives must have at least one component"));
    if (path.length && path.at[path.length - 1] == '/' && !copy_field(&slot, &room, TEXT("/"), error))
        return false;
    return true;
}

// The name, or a prefix and a name when the path is longer than 100 bytes.
static bool ustar_set_path(uint8_t *h, struct slice path, struct slice *error) {
    struct slice err;
    if (path.length <= LEN_NAME) {
        if (copy_path(h + OFF_NAME, LEN_NAME, path, false, &err)) return true;
        *error = format("{} when setting path for {}", err, header_path_lossy(h));
        return false;
    }
    // The prefix is the path without its last components, as `Path::parent` takes them, until it fits. The
    // parts are split once: keeping the first `kept` parts gives a prefix that ends at the part before the last.
    struct path_part_list parts = tar_path_parts(path);
    uint32_t kept = parts.count, prefix_length;
    do {
        if (kept == 0 || parts.at[kept - 1].kind == PART_ROOT) {
            *error = format("path cannot be split to be inserted into archive: {}",
                            lossy_utf8(path.at, path.length));
            return false;
        }
        prefix_length = kept == 1 ? 0 : parts.at[kept - 2].end;
        kept--;
    } while (prefix_length > LEN_PREFIX);
    struct slice prefix = {path.at, prefix_length};
    if (!copy_path(h + OFF_PREFIX, LEN_PREFIX, prefix, false, &err)) {
        *error = format("{} when setting path for {}", err, header_path_lossy(h));
        return false;
    }
    struct slice rest = slice_from(path, prefix.length + 1);
    if (!copy_path(h + OFF_NAME, LEN_NAME, rest, false, &err)) {
        *error = format("{} when setting path for {}", err, header_path_lossy(h));
        return false;
    }
    return true;
}

// ---- the writer -----------------------------------------------------------------------------------------------

static void append_block(struct builder *archive, const uint8_t *block, uint32_t length) {
    put(archive, (struct slice){(const char *)block, length});
}

// The zero bytes that make `length` a whole number of blocks.
static void append_padding(struct builder *archive, uint64_t length) {
    uint64_t remaining = BLOCK - length % BLOCK;
    if (remaining < BLOCK) put_bytes(archive, 0, (uint32_t)remaining);
}

// The header of a GNU long-name entry for a name of `length` bytes, with its name "././@LongLink".
static void gnu_long_name_header(uint8_t *h, uint64_t length) {
    for (uint32_t i = 0; i < BLOCK; i++)
        h[i] = 0;
    put_bytes_into(h, "ustar ", OFF_MAGIC, 6);
    put_bytes_into(h, " \0", OFF_VERSION, 2);
    put_number(h + OFF_MTIME, LEN_MTIME, 0);
    put_bytes_into(h, "././@LongLink", OFF_NAME, 13);
    put_octal(h + OFF_MODE, LEN_MODE, 0644);
    put_number(h + OFF_UID, LEN_ID, 0);
    put_number(h + OFF_GID, LEN_ID, 0);
    put_number(h + OFF_MTIME, LEN_MTIME, 0);
    put_number(h + OFF_SIZE, LEN_SIZE, length + 1);
    h[OFF_TYPE] = 'L';
    put_checksum(h);
}

bool tar_append(struct builder *archive, struct slice name, struct slice bytes, bool executable,
                struct file_error *error) {
    uint8_t h[BLOCK] = {};
    put_bytes_into(h, "ustar\0", OFF_MAGIC, 6);
    put_bytes_into(h, "00", OFF_VERSION, 2);
    put_number(h + OFF_MTIME, LEN_MTIME, 0);
    put_number(h + OFF_SIZE, LEN_SIZE, bytes.length);
    put_octal(h + OFF_MODE, LEN_MODE, executable ? 0755 : 0644);
    put_number(h + OFF_UID, LEN_ID, 0);
    put_number(h + OFF_GID, LEN_ID, 0);
    put_number(h + OFF_MTIME, LEN_MTIME, 0);
    put_checksum(h);

    struct slice err;
    if (!ustar_set_path(h, name, &err)) {
        // A name of 100 bytes or more that does not fit goes into a GNU long-name entry.
        if (name.length < LEN_NAME) return file_error_set(error, err);
        uint32_t cut = LEN_NAME;
        while (!slice_is_boundary(name, cut))
            cut--;
        if (!ustar_set_path(h, slice_to(name, cut), &err)) return file_error_set(error, err);
        uint8_t long_header[BLOCK];
        gnu_long_name_header(long_header, name.length);
        append_block(archive, long_header, BLOCK);
        put(archive, name);
        put_bytes(archive, 0, 1);
        append_padding(archive, name.length + 1);
    }
    put_checksum(h);
    append_block(archive, h, BLOCK);
    put(archive, bytes);
    append_padding(archive, bytes.length);
    return true;
}

void tar_finish(struct builder *archive) {
    put_bytes(archive, 0, 2 * BLOCK);
}

// ---- reading ---------------------------------------------------------------------------------------------

static void advance(struct tar_reader *r, uint64_t count) {
    r->rest = slice_from(r->rest, (uint32_t)count);
    r->position += count;
}

// What a read of `count` bytes gives: the bytes that are left, up to `count`.
static struct slice take_bytes(struct tar_reader *r, uint64_t count) {
    uint32_t n = count < r->rest.length ? (uint32_t)count : r->rest.length;
    struct slice out = slice_to(r->rest, n);
    advance(r, n);
    return out;
}

// Skips to the next header. The distance is unsigned, so a header position behind the reader is too far to reach.
static bool skip_to_next(struct tar_reader *r, struct slice *error) {
    uint64_t delta = r->next - r->position;
    if (delta > r->rest.length) {
        take_bytes(r, r->rest.length);
        return fail(error, TEXT("unexpected EOF during skip"));
    }
    advance(r, delta);
    return true;
}

// One block: nothing left gives no block; a part of one is an error.
static bool read_block(struct tar_reader *r, const uint8_t **block, bool *got, struct slice *error) {
    if (r->rest.length == 0) {
        *got = false;
        return true;
    }
    if (r->rest.length < BLOCK) {
        take_bytes(r, r->rest.length);
        return fail(error, TEXT("failed to read entire block"));
    }
    *block = (const uint8_t *)r->rest.at;
    advance(r, BLOCK);
    *got = true;
    return true;
}

// ---- pax extensions -----------------------------------------------------------------------------------------

struct pax_cursor {
    struct slice rest;
    bool done;
};

// The next line, split at newlines. An empty line ends the list.
static bool pax_line(struct pax_cursor *c, struct slice *line) {
    if (c->done) return false;
    uint32_t end = 0;
    while (end < c->rest.length && c->rest.at[end] != '\n')
        end++;
    *line = slice_to(c->rest, end);
    if (end == c->rest.length)
        c->done = true;
    else
        c->rest = slice_from(c->rest, end + 1);
    return line->length != 0;
}

// A line `LEN KEY=VALUE`, where LEN counts the whole line with its newline.
static bool pax_split(struct slice line, struct slice *key, struct slice *value) {
    uint32_t space = 0;
    while (space < line.length && line.at[space] != ' ')
        space++;
    if (space == line.length) return false;
    struct slice digits = slice_to(line, space);
    uint64_t reported;
    if (!tar_valid_utf8(digits) || !decimal_parse(digits, &reported)) return false;
    if ((uint64_t)line.length + 1 != reported) return false;
    uint32_t equals = space + 1;
    while (equals < line.length && line.at[equals] != '=')
        equals++;
    if (equals == line.length) return false;
    *key = slice_range(line, space + 1, equals);
    *value = slice_from(line, equals + 1);
    return true;
}

// The first `key` as a number. A malformed line or a bad number gives none.
static bool pax_number(struct slice pax, const char *key, uint64_t *out) {
    struct pax_cursor c = {pax, false};
    struct slice line;
    while (pax_line(&c, &line)) {
        struct slice name, value;
        if (!pax_split(line, &name, &value)) return false;
        if (!slice_is(name, key)) continue;
        return tar_valid_utf8(value) && decimal_parse(value, out);
    }
    return false;
}

// The first `path` line; the lines that do not parse are skipped.
static bool pax_path(struct slice pax, struct slice *out) {
    struct pax_cursor c = {pax, false};
    struct slice line;
    while (pax_line(&c, &line)) {
        struct slice name, value;
        if (pax_split(line, &name, &value) && slice_is(name, "path")) {
            *out = value;
            return true;
        }
    }
    return false;
}

// ---- sparse files ------------------------------------------------------------------------------------------------

struct sparse_op {
    bool pad; // zeros; otherwise the next `length` bytes of the archive
    uint64_t length;
};
LIST(sparse_op_list, struct sparse_op);

struct sparse_state {
    uint64_t cur, remaining, size;
    struct sparse_op_list ops;
};

// One descriptor: an offset and a length, 12 bytes each. An empty one is skipped.
static bool sparse_block(struct sparse_state *s, const uint8_t *desc, struct slice *error) {
    if (desc[0] == 0 || desc[12] == 0) return true;
    uint64_t offset, length;
    struct slice err;
    if (!number_parse(desc, LEN_NUMBER12, &offset, &err))
        return fail(error, format("{} when getting offset from sparse header", err));
    if (!number_parse(desc + 12, LEN_NUMBER12, &length, &err))
        return fail(error, format("{} when getting length from sparse header", err));
    if (length != 0 && (s->size - s->remaining) % BLOCK != 0)
        return fail(error, TEXT("previous block in sparse file was not aligned to 512-byte boundary"));
    if (offset < s->cur) return fail(error, TEXT("out of order or overlapping sparse blocks"));
    if (s->cur < offset) PUSH(&s->ops, ((struct sparse_op){true, offset - s->cur}));
    if (offset > UINT64_MAX - length)
        return fail(error, TEXT("more bytes listed in sparse file than u64 can hold"));
    s->cur = offset + length;
    if (length > s->remaining)
        return fail(error, TEXT("sparse file consumed more data than the header listed"));
    s->remaining -= length;
    PUSH(&s->ops, ((struct sparse_op){false, length}));
    return true;
}

// The GNU sparse layout: holes read as zeros, the blocks' data comes from the archive.
static bool sparse_entry(struct tar_reader *r, const uint8_t *h, uint64_t size, struct slice *bytes,
                         uint64_t *real_size, struct slice *error) {
    if (!is_gnu_block(h)) return fail(error, TEXT("sparse entry type listed but not GNU header"));
    struct sparse_state s = {0, size, size, {}};
    for (uint32_t i = 0; i < SPARSE_HEADERS; i++)
        if (!sparse_block(&s, h + OFF_GNU_SPARSE + i * LEN_SPARSE, error)) return false;
    if (h[OFF_GNU_EXTENDED] == 1) {
        bool extended = true;
        while (extended) {
            const uint8_t *ext;
            bool got;
            if (!read_block(r, &ext, &got, error)) return false;
            if (!got) return fail(error, TEXT("failed to read extension"));
            r->next += BLOCK;
            for (uint32_t i = 0; i < SPARSE_EXTENDED; i++)
                if (!sparse_block(&s, ext + i * LEN_SPARSE, error)) return false;
            extended = ext[504] == 1;
        }
    }
    uint64_t real;
    struct slice err;
    if (!number_parse(h + OFF_GNU_REALSIZE, LEN_NUMBER12, &real, &err)) {
        struct slice names = format(
            "{}:{}", lossy_utf8((const char *)h + OFF_GNAME, truncated_length(h + OFF_GNAME, LEN_USER)),
            lossy_utf8((const char *)h + OFF_UNAME, truncated_length(h + OFF_UNAME, LEN_USER)));
        return fail(error, format("{} when getting real_size for {}", err, names));
    }
    if (s.cur != real) return fail(error, TEXT("mismatch in sparse file chunks and size in header"));
    if (s.remaining > 0) return fail(error, TEXT("mismatch in sparse file chunks and entry size in header"));
    *real_size = s.cur;

    // The content: each hole, then each block as far as the archive goes.
    uint64_t total = 0, available = r->rest.length;
    EACH (op, s.ops) {
        if (op->pad) {
            total += op->length;
            continue;
        }
        uint64_t n = op->length < available ? op->length : available;
        total += n;
        available -= n;
    }
    if (total > UINT32_MAX) return fail(error, TEXT("sparse entry is too long"));
    uint8_t *content = allocate(total);
    uint32_t at = 0;
    EACH (op, s.ops) {
        if (op->pad) {
            at += (uint32_t)op->length;
            continue;
        }
        struct slice part = take_bytes(r, op->length);
        for (uint32_t i = 0; i < part.length; i++)
            content[at++] = (uint8_t)part.at[i];
    }
    *bytes = (struct slice){(const char *)content, at};
    return true;
}

// ---- entries ----------------------------------------------------------------------------------------------------

struct raw_entry {
    const uint8_t *header;
    uint64_t size;
    uint8_t type;
};

// The next header with its size; its data is left for the caller.
static bool next_raw(struct tar_reader *r, bool has_pax, struct slice pax, struct raw_entry *out, bool *end,
                     struct slice *error) {
    const uint8_t *h = nullptr;
    for (;;) {
        if (!skip_to_next(r, error)) return false;
        bool got;
        if (!read_block(r, &h, &got, error)) return false;
        if (!got) {
            *end = true;
            return true;
        }
        bool zero = true;
        for (uint32_t i = 0; i < BLOCK && zero; i++)
            zero = h[i] == 0;
        if (!zero) {
            r->next += BLOCK;
            break;
        }
        *end = true; // a zero block ends the archive
        return true;
    }
    uint32_t sum = 8 * 32;
    for (uint32_t i = 0; i < BLOCK; i++)
        if (i < OFF_CKSUM || i >= OFF_TYPE) sum += h[i];
    uint64_t stored;
    struct slice err;
    if (!octal_parse(h + OFF_CKSUM, LEN_CKSUM, &stored, &err))
        return fail(error, format("{} when getting cksum for {}", err, header_path_lossy(h)));
    if ((uint32_t)stored != sum) return fail(error, TEXT("archive header checksum mismatch"));

    uint8_t type = h[OFF_TYPE];
    bool extension = type == 'L' || type == 'K' || type == 'x' || type == 'g';
    uint64_t pax_size;
    bool has_size = has_pax && !extension && pax_number(pax, "size", &pax_size);
    uint64_t size;
    if (!number_parse(h + OFF_SIZE, LEN_SIZE, &size, &err))
        return fail(error, format("{} when getting size for {}", err, header_path_lossy(h)));
    if (has_size) size = pax_size;
    if (size > UINT64_MAX - (BLOCK - 1)) return fail(error, TEXT("size overflow"));
    uint64_t padded = (size + (BLOCK - 1)) & ~(uint64_t)(BLOCK - 1);
    if (r->next > UINT64_MAX - padded) return fail(error, TEXT("size overflow"));
    r->next += padded;
    *out = (struct raw_entry){h, size, type};
    *end = false;
    return true;
}

// A GNU long name without its zero byte, else the pax `path`, else the header's path.
static struct slice entry_path(bool has_long, struct slice long_name, bool has_pax, struct slice pax,
                               const uint8_t *h) {
    if (has_long) {
        bool zero_ends = long_name.length && long_name.at[long_name.length - 1] == 0;
        return zero_ends ? slice_to(long_name, long_name.length - 1) : long_name;
    }
    struct slice value;
    if (has_pax && pax_path(pax, &value)) return value;
    return header_path(h);
}

// The GNU and pax entries before a member apply to it.
static bool next_entry(struct tar_reader *r, struct tar_entry *out, bool *end, struct slice *error) {
    bool has_long = false, has_link = false, has_pax = false;
    struct slice long_name = {}, pax = {};
    for (uint32_t processed = 1;; processed++) {
        struct raw_entry raw;
        bool none;
        if (!next_raw(r, has_pax, pax, &raw, &none, error)) return false;
        if (none) {
            if (processed > 1)
                return fail(error,
                            TEXT("members found describing a future member but no future member found"));
            *end = true;
            return true;
        }
        bool recognized = is_gnu_block(raw.header) || is_ustar_block(raw.header);
        if (recognized && raw.type == 'L') {
            if (has_long) return fail(error, TEXT("two long name entries describing the same member"));
            has_long = true;
            long_name = take_bytes(r, raw.size);
            continue;
        }
        if (recognized && raw.type == 'K') {
            if (has_link) return fail(error, TEXT("two long name entries describing the same member"));
            has_link = true;
            take_bytes(r, raw.size);
            continue;
        }
        if (recognized && raw.type == 'x') {
            if (has_pax) return fail(error, TEXT("two pax extensions entries describing the same member"));
            has_pax = true;
            pax = take_bytes(r, raw.size);
            continue;
        }
        out->path = entry_path(has_long, long_name, has_pax, pax, raw.header);
        out->type = (char)raw.type;
        out->mode = (struct slice){(const char *)raw.header + OFF_MODE, LEN_MODE};
        if (raw.type == 'S') {
            if (!sparse_entry(r, raw.header, raw.size, &out->bytes, &out->size, error)) return false;
        } else {
            out->bytes = take_bytes(r, raw.size);
            out->size = raw.size;
        }
        *end = false;
        return true;
    }
}

bool tar_next(struct tar_reader *archive, struct tar_entry *out, bool *end, struct file_error *error) {
    struct slice text;
    if (next_entry(archive, out, end, &text)) return true;
    return file_error_set(error, text);
}

bool tar_mode(const struct tar_entry *entry, uint32_t *out, struct file_error *error) {
    // The mode field is at byte 100 of its header block, so the block starts 100 bytes before it.
    const uint8_t *field = (const uint8_t *)entry->mode.at;
    uint64_t value;
    struct slice err;
    if (!octal_parse(field, LEN_MODE, &value, &err))
        return file_error_set(
            error, format("{} when getting mode for {}", err, header_path_lossy(field - OFF_MODE)));
    *out = (uint32_t)value;
    return true;
}
