// contract/syntax/src/lex_raw.rs
#include "syntax.h"

static void lex_raw_scan_ident_tail(struct u8_list bytes, size_t *pos);

// The byte at `at`, or 0 past the end. Every test of the scanner that reads past the end is false
// for 0, as it is for Rust's `bytes.get(at)` returning `None`.
static uint8_t byte_at(struct slice text, size_t at) {
    return at < text.length ? (uint8_t)text.at[at] : 0;
}

// The text as the byte list that the byte scanner reads; the list is never written.
static struct u8_list bytes_of(struct slice text) {
    return (struct u8_list){(uint8_t *)text.at, text.length, 0};
}

// The UTF-8 width of the character at `at`, which is a character boundary of `text`.
static size_t char_width(struct slice text, size_t at) {
    uint32_t width = 0;
    next_code_point(slice_from(text, at), &width);
    return width;
}

static const struct slice VENDOR_PREFIXES[] = {TEXT("-webkit-"), TEXT("-apple-"), TEXT("-exact-")};

// lex_raw.rs:58-63
bool raw_token_is_trivia(struct raw_token self) {
    return self.kind == RAW_KIND_WHITESPACE || self.kind == RAW_KIND_NEWLINE || self.kind == RAW_KIND_COMMENT;
}

// lex_raw.rs:66-68
struct slice raw_token_text(struct raw_token self, struct slice src) {
    return slice_range(src, self.start, self.end);
}

// lex_raw.rs:72-263
struct raw_token_list lex_raw_scan_raw(struct slice src) {
    struct raw_token_list out = {};
    size_t pos = 0;
    uint32_t line = 1;
    uint32_t col = 1;
    bool last_sig_dot = false;

    if (slice_starts(src, TEXT("\uFEFF"))) {
        uint32_t len = character_length(0xFEFF);
        PUSH(&out, {RAW_KIND_BOM, 0, len, 1, 1});
        pos = len;
        col += len;
    }

    while (pos < src.length) {
        size_t start = pos;
        uint32_t s_line = line;
        uint32_t s_col = col;
        uint8_t b = byte_at(src, pos);

        // Only a `-` can start a vendor attribute, and no branch before the attribute branch takes one.
        struct size_option attr = {};
        if (b == '-'
            && (byte_at(src, pos + 1) == '-' || byte_at(src, pos + 1) == 'w' || byte_at(src, pos + 1) == 'a'
                || byte_at(src, pos + 1) == 'e'))
            attr = lex_raw_vendor_attr_len(src, pos);

        enum raw_kind kind;
        if (b == '\n') {
            pos += 1;
            line += 1;
            col = 1;
            kind = RAW_KIND_NEWLINE;
        } else if (b == '\r' && byte_at(src, pos + 1) == '\n') {
            pos += 2;
            line += 1;
            col = 1;
            kind = RAW_KIND_NEWLINE;
        } else if (b == ' ' || b == '\t') {
            while (pos < src.length && (byte_at(src, pos) == ' ' || byte_at(src, pos) == '\t'))
                pos++;
            col += (uint32_t)(pos - start);
            kind = RAW_KIND_WHITESPACE;
        } else if (b == '/' && byte_at(src, pos + 1) == '/') {
            while (pos < src.length && byte_at(src, pos) != '\n'
                   && !(byte_at(src, pos) == '\r' && byte_at(src, pos + 1) == '\n'))
                pos++;
            col += (uint32_t)(pos - start);
            kind = RAW_KIND_COMMENT;
        } else if (b == '/' && byte_at(src, pos + 1) == '-') {
            pos += 2;
            col += 2;
            kind = RAW_KIND_SLASHDASH;
        } else if (attr.some) {
            pos += attr.value;
            col += (uint32_t)(pos - start);
            kind = RAW_KIND_IDENT;
        } else if (is_ascii_letter(b) || b == '_') {
            pos += 1;
            lex_raw_scan_ident_tail(bytes_of(src), &pos);
            col += (uint32_t)(pos - start);
            kind = RAW_KIND_IDENT;
        } else if (is_ascii_digit(b)) {
            // A number right after `.` is a list index, digits only, so
            // `rows.1.0` is two indexes, not `rows` and the number `1.0`.
            bool index = last_sig_dot;
            while (pos < src.length && is_ascii_digit(byte_at(src, pos)))
                pos++;
            if (!index && byte_at(src, pos) == '.' && is_ascii_digit(byte_at(src, pos + 1))) {
                pos += 1;
                while (pos < src.length && is_ascii_digit(byte_at(src, pos)))
                    pos++;
            }
            if (!index && (byte_at(src, pos) == 'e' || byte_at(src, pos) == 'E')) {
                size_t sign = (byte_at(src, pos + 1) == '+' || byte_at(src, pos + 1) == '-') ? 1 : 0;
                if (is_ascii_digit(byte_at(src, pos + 1 + sign))) {
                    pos += 1 + sign;
                    while (pos < src.length && is_ascii_digit(byte_at(src, pos)))
                        pos++;
                }
            }
            // Touching known physical unit suffix followed by a non-identifier boundary.
            // Leaves `1200x800`, `10pt`, and MIDI hex (`3c`) as separate tokens.
            kind = RAW_KIND_NUMBER;
            if (is_ascii_letter(byte_at(src, pos))) {
                size_t unit_start = pos;
                size_t uend = pos;
                while (uend < src.length && is_ascii_letter(byte_at(src, uend)))
                    uend++;
                uint8_t next = byte_at(src, uend);
                bool boundary_ok = !(is_ascii_alphanumeric(next) || next == '_' || next == '-');
                if (boundary_ok && grammar_table_known_unit_static(slice_range(src, unit_start, uend)).some) {
                    pos = uend;
                    kind = RAW_KIND_UNIT_NUMBER;
                }
            }
            col += (uint32_t)(pos - start);
        } else if (b == '"') {
            pos += 1;
            while (pos < src.length) {
                uint8_t cur = byte_at(src, pos);
                if (cur == '\\' && pos + 1 < src.length) {
                    uint8_t next = byte_at(src, pos + 1);
                    if (next == '\n' || (next == '\r' && byte_at(src, pos + 2) == '\n')) {
                        pos += 1;
                        break;
                    }
                    if (next < 0x80)
                        pos += 2;
                    else
                        pos += 1 + char_width(src, pos + 1);
                } else if (cur == '"') {
                    pos += 1;
                    break;
                } else if (cur == '\n' || (cur == '\r' && byte_at(src, pos + 1) == '\n')) {
                    break;
                } else if (cur < 0x80) {
                    pos += 1;
                } else {
                    pos += char_width(src, pos);
                }
            }
            col += (uint32_t)(pos - start);
            kind = RAW_KIND_STR;
        } else if (b == '`') {
            size_t line_end = start;
            while (line_end < src.length && byte_at(src, line_end) != '\n'
                   && !(byte_at(src, line_end) == '\r' && byte_at(src, line_end + 1) == '\n'))
                line_end++;
            struct size_option close = lexer_template_literal_end(slice_to(src, line_end), start);
            pos = close.some ? close.value + 1 : line_end;
            col += (uint32_t)(pos - start);
            kind = RAW_KIND_TEMPLATE;
        } else if (b == '#') {
            pos += 1;
            while (pos < src.length
                   && (is_ascii_alphanumeric(byte_at(src, pos)) || byte_at(src, pos) == '_'
                       || byte_at(src, pos) == '-'))
                pos++;
            col += (uint32_t)(pos - start);
            kind = RAW_KIND_HEX_COLOR;
        } else {
            struct slice_option op = grammar_table_match_operator(slice_from(src, pos));
            if (op.some) {
                pos += op.value.length;
                col += op.value.length;
                kind = RAW_KIND_PUNCT;
            } else {
                size_t width = char_width(src, pos);
                pos += width;
                col += (uint32_t)width;
                kind = RAW_KIND_ERROR;
            }
        }

        if (kind != RAW_KIND_WHITESPACE && kind != RAW_KIND_BOM)
            last_sig_dot = kind == RAW_KIND_PUNCT && pos - start == 1 && byte_at(src, start) == '.';
        PUSH(&out, {kind, (uint32_t)start, (uint32_t)pos, s_line, s_col});
    }

    return out;
}

// lex_raw.rs:266-270
struct slice_slice_pair_option lex_raw_split_unit_number(struct slice slice) {
    size_t split = slice.length;
    while (split > 0 && is_ascii_letter(byte_at(slice, split - 1)))
        split--;
    if (split == 0)
        return (struct slice_slice_pair_option){};
    struct slice_option unit = grammar_table_known_unit_static(slice_from(slice, split));
    if (!unit.some)
        return (struct slice_slice_pair_option){};
    return (struct slice_slice_pair_option){true, {slice_to(slice, split), unit.value}};
}

// lex_raw.rs:272-292
struct size_option lex_raw_vendor_attr_len(struct slice src, size_t pos) {
    struct slice rest = slice_from(src, pos);
    size_t len = 0;
    if (slice_starts(rest, TEXT("--"))) {
        struct slice name = slice_from(rest, 2);
        size_t count = 0;
        while (count < name.length
               && (is_ascii_alphanumeric(byte_at(name, count)) || byte_at(name, count) == '-'
                   || byte_at(name, count) == '_'))
            count++;
        len = 2 + count;
    } else {
        const struct slice *prefix = nullptr;
        for (size_t i = 0; !prefix && i < sizeof VENDOR_PREFIXES / sizeof *VENDOR_PREFIXES; i++)
            if (slice_starts(rest, VENDOR_PREFIXES[i]))
                prefix = &VENDOR_PREFIXES[i];
        if (!prefix || !is_ascii_letter(byte_at(rest, prefix->length)))
            return (struct size_option){};
        size_t end = 1;
        lex_raw_scan_ident_tail(bytes_of(rest), &end);
        len = end;
    }
    size_t after = len;
    while (after < rest.length && (byte_at(rest, after) == ' ' || byte_at(rest, after) == '\t'))
        after++;
    bool assigns = byte_at(rest, after) == '=' && byte_at(rest, after + 1) != '=';
    return assigns ? (struct size_option){true, len} : (struct size_option){};
}

// lex_raw.rs:294-302
static void lex_raw_scan_ident_tail(struct u8_list bytes, size_t *pos) {
    while (*pos < bytes.count) {
        uint8_t c = bytes.at[*pos];
        bool letter_next = *pos + 1 < bytes.count && is_ascii_letter(bytes.at[*pos + 1]);
        if (!(is_ascii_alphanumeric(c) || c == '_' || (c == '-' && letter_next)))
            return;
        (*pos)++;
    }
}
