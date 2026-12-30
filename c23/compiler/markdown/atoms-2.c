// markdown/src/atoms.rs
#include "markdown.h"

enum { ROW_FIELDS_MAX = 8 };

static bool markdown_atoms_reader_eat(struct markdown_atoms_reader *self, uint8_t c);
static bool markdown_atoms_reader_skip_value(struct markdown_atoms_reader *self, size_t depth);
static bool markdown_atoms_reader_skip_string(struct markdown_atoms_reader *self);
static struct u16_option markdown_atoms_reader_parse_hex4(struct markdown_atoms_reader *self);
static struct slice_option markdown_atoms_reader_string_cow(struct markdown_atoms_reader *self);

static bool markdown_atoms_reader_next_is(const struct markdown_atoms_reader *self, uint8_t c) {
    return self->at < self->b.count && self->b.at[self->at] == c;
}

static bool chars_have(struct scalar_list chars, uint32_t code) {
    for (uint32_t i = 0; i < chars.count; i++)
        if (chars.at[i] == code)
            return true;
    return false;
}

// atoms.rs:413-451
struct size_slice_pair_option markdown_atoms_token(struct slice source, size_t body, size_t line_end,
                                                   struct scalar_list chars) {
    struct slice rest = slice_range(source, body, line_end);
    if (rest.length && rest.at[0] == '"') {
        struct slice quoted = slice_from(rest, 1);
        struct builder label = {};
        uint32_t start = 0;
        for (uint32_t i = 0; i < quoted.length;) {
            uint32_t at = i, c = next_code_point(quoted, &i);
            if (c == '"') {
                size_t end = body + at + 2;
                if (start == 0)
                    return (struct size_slice_pair_option){true, {end, slice_to(quoted, at)}};
                put(&label, slice_range(quoted, start, at));
                return (struct size_slice_pair_option){true, {end, built(&label)}};
            }
            if (c == '\n' || c == '\r')
                return (struct size_slice_pair_option){};
            if (c == '\\') {
                if (i >= quoted.length)
                    return (struct size_slice_pair_option){};
                // The character after the backslash is consumed here, as `it.next()` does in Rust.
                uint32_t escaped_at = i, escaped = next_code_point(quoted, &i);
                if (escaped == '"' || escaped == '\\') {
                    put(&label, slice_range(quoted, start, at));
                    start = escaped_at;
                }
            }
        }
        return (struct size_slice_pair_option){};
    }
    uint32_t len = rest.length;
    for (uint32_t i = 0; i < rest.length;) {
        uint32_t at = i, c = next_code_point(rest, &i);
        if (is_whitespace(c) || c == '"' || chars_have(chars, c)) {
            len = at;
            break;
        }
    }
    if (!len)
        return (struct size_slice_pair_option){};
    return (struct size_slice_pair_option){true, {body + len, slice_to(rest, len)}};
}

// Keep the first occurrence of each field, even when its value is not a
// string. Unknown values still have to pass the same depth and syntax checks.
static bool markdown_atoms_reader_rows(struct slice text, const struct slice *fields, uint32_t n,
                                       void (*emit)(void *context, const struct slice_option *row),
                                       void *context) {
    struct markdown_atoms_reader reader = {bytes_of_text(text), 0};
    if (!markdown_atoms_reader_eat(&reader, '['))
        return false;
    if (!markdown_atoms_reader_eat(&reader, ']')) {
        for (;;) {
            if (markdown_atoms_reader_eat(&reader, '{')) {
                struct slice_option row[ROW_FIELDS_MAX] = {};
                bool seen[ROW_FIELDS_MAX] = {};
                if (!markdown_atoms_reader_eat(&reader, '}')) {
                    for (;;) {
                        markdown_atoms_reader_space(&reader);
                        struct slice_option key = markdown_atoms_reader_string_cow(&reader);
                        if (!key.some || !markdown_atoms_reader_eat(&reader, ':'))
                            return false;
                        markdown_atoms_reader_space(&reader);
                        uint32_t field = n;
                        for (uint32_t i = 0; i < n && field == n; i++)
                            if (slice_equal(fields[i], key.value))
                                field = i;
                        bool first_time = field < n && !seen[field];
                        if (first_time)
                            seen[field] = true;
                        if (first_time && markdown_atoms_reader_next_is(&reader, '"')) {
                            row[field] = markdown_atoms_reader_string_cow(&reader);
                            if (!row[field].some)
                                return false;
                        } else if (!markdown_atoms_reader_skip_value(&reader, 2)) {
                            return false;
                        }
                        if (markdown_atoms_reader_eat(&reader, '}'))
                            break;
                        if (!markdown_atoms_reader_eat(&reader, ','))
                            return false;
                    }
                }
                emit(context, row);
            } else if (!markdown_atoms_reader_skip_value(&reader, 1)) {
                return false;
            }
            if (markdown_atoms_reader_eat(&reader, ']'))
                break;
            if (!markdown_atoms_reader_eat(&reader, ','))
                return false;
        }
    }
    markdown_atoms_reader_space(&reader);
    return reader.at == reader.b.count;
}

struct rows_4_sink {
    void (*emit)(void *context, struct slice_option_x4);
    void *context;
};

static void rows_4_emit(void *context, const struct slice_option *row) {
    struct rows_4_sink *sink = context;
    struct slice_option_x4 values = {};
    for (uint32_t i = 0; i < 4; i++)
        values.at[i] = row[i];
    sink->emit(sink->context, values);
}

// atoms.rs:461-510
bool markdown_atoms_reader_rows_4(struct slice text, struct slice_x4 fields,
                                  void (*emit)(void *context, struct slice_option_x4), void *context) {
    struct rows_4_sink sink = {emit, context};
    return markdown_atoms_reader_rows(text, fields.at, 4, rows_4_emit, &sink);
}

struct rows_8_sink {
    void (*emit)(void *context, struct slice_option_x8);
    void *context;
};

static void rows_8_emit(void *context, const struct slice_option *row) {
    struct rows_8_sink *sink = context;
    struct slice_option_x8 values = {};
    for (uint32_t i = 0; i < 8; i++)
        values.at[i] = row[i];
    sink->emit(sink->context, values);
}

// atoms.rs:461-510
bool markdown_atoms_reader_rows_8(struct slice text, struct slice_x8 fields,
                                  void (*emit)(void *context, struct slice_option_x8), void *context) {
    struct rows_8_sink sink = {emit, context};
    return markdown_atoms_reader_rows(text, fields.at, 8, rows_8_emit, &sink);
}

// atoms.rs:512-516
void markdown_atoms_reader_space(struct markdown_atoms_reader *self) {
    while (self->at < self->b.count && is_ascii_space(self->b.at[self->at]))
        self->at++;
}

// atoms.rs:518-523
static bool markdown_atoms_reader_eat(struct markdown_atoms_reader *self, uint8_t c) {
    markdown_atoms_reader_space(self);
    bool hit = markdown_atoms_reader_next_is(self, c);
    self->at += hit;
    return hit;
}

// atoms.rs:525-582
static bool markdown_atoms_reader_skip_value(struct markdown_atoms_reader *self, size_t depth) {
    if (depth > 16)
        return false;
    markdown_atoms_reader_space(self);
    if (self->at >= self->b.count)
        return false;
    uint8_t ch = self->b.at[self->at];
    if (ch == '[') {
        self->at++;
        if (markdown_atoms_reader_eat(self, ']'))
            return true;
        for (;;) {
            if (!markdown_atoms_reader_skip_value(self, depth + 1))
                return false;
            if (markdown_atoms_reader_eat(self, ']'))
                return true;
            if (!markdown_atoms_reader_eat(self, ','))
                return false;
        }
    }
    if (ch == '{') {
        self->at++;
        if (markdown_atoms_reader_eat(self, '}'))
            return true;
        for (;;) {
            markdown_atoms_reader_space(self);
            if (!markdown_atoms_reader_skip_string(self) || !markdown_atoms_reader_eat(self, ':')
                || !markdown_atoms_reader_skip_value(self, depth + 1))
                return false;
            if (markdown_atoms_reader_eat(self, '}'))
                return true;
            if (!markdown_atoms_reader_eat(self, ','))
                return false;
        }
    }
    if (ch == '"')
        return markdown_atoms_reader_skip_string(self);
    size_t start = self->at;
    while (self->at < self->b.count) {
        uint8_t c = self->b.at[self->at];
        if (!is_ascii_alphanumeric(c) && c != '+' && c != '-' && c != '.')
            break;
        self->at++;
    }
    return self->at > start;
}

// atoms.rs:584-586
static bool markdown_atoms_reader_skip_string(struct markdown_atoms_reader *self) {
    return markdown_atoms_reader_string_cow(self).some;
}

// atoms.rs:588-602
static struct u16_option markdown_atoms_reader_parse_hex4(struct markdown_atoms_reader *self) {
    if (self->at + 4 > self->b.count)
        return (struct u16_option){};
    uint16_t val = 0;
    for (size_t i = self->at; i < self->at + 4; i++) {
        int d = hex_digit(self->b.at[i]);
        if (d < 0)
            return (struct u16_option){};
        val = (uint16_t)((val << 4) | d);
    }
    self->at += 4;
    return (struct u16_option){true, val};
}

// atoms.rs:604-675
static struct slice_option markdown_atoms_reader_string_cow(struct markdown_atoms_reader *self) {
    if (!markdown_atoms_reader_next_is(self, '"'))
        return (struct slice_option){};
    self->at++;
    struct slice bytes = text_of_bytes(self->b);
    size_t start = self->at;
    while (self->at < self->b.count) {
        uint8_t c = self->b.at[self->at];
        if (c == '"') {
            struct slice s = slice_range(bytes, start, self->at);
            self->at++;
            return (struct slice_option){true, s};
        }
        if (c == '\\')
            break;
        self->at++;
    }
    if (self->at >= self->b.count)
        return (struct slice_option){};
    struct builder out = {};
    put(&out, slice_range(bytes, start, self->at));
    for (;;) {
        if (self->at >= self->b.count)
            return (struct slice_option){};
        uint8_t c = self->b.at[self->at++];
        if (c == '"')
            return (struct slice_option){true, built(&out)};
        if (c != '\\') {
            size_t segment = self->at - 1;
            while (self->at < self->b.count && self->b.at[self->at] != '"' && self->b.at[self->at] != '\\')
                self->at++;
            put(&out, slice_range(bytes, segment, self->at));
            continue;
        }
        if (self->at >= self->b.count)
            return (struct slice_option){};
        uint8_t e = self->b.at[self->at++];
        switch (e) {
        case '"':
        case '\\':
        case '/':
            put_code_point(&out, e);
            break;
        case 'b':
            put_code_point(&out, 0x08);
            break;
        case 'f':
            put_code_point(&out, 0x0C);
            break;
        case 'n':
            put_code_point(&out, '\n');
            break;
        case 'r':
            put_code_point(&out, '\r');
            break;
        case 't':
            put_code_point(&out, '\t');
            break;
        case 'u': {
            struct u16_option unit = markdown_atoms_reader_parse_hex4(self);
            if (!unit.some)
                return (struct slice_option){};
            if (unit.value >= 0xD800 && unit.value <= 0xDBFF) {
                if (self->at + 2 > self->b.count || self->b.at[self->at] != '\\'
                    || self->b.at[self->at + 1] != 'u')
                    return (struct slice_option){};
                self->at += 2;
                struct u16_option low = markdown_atoms_reader_parse_hex4(self);
                if (!low.some || low.value < 0xDC00 || low.value > 0xDFFF)
                    return (struct slice_option){};
                uint32_t cp =
                    0x10000 + ((((uint32_t)unit.value - 0xD800) << 10) | ((uint32_t)low.value - 0xDC00));
                put_code_point(&out, cp);
            } else if (unit.value >= 0xDC00 && unit.value <= 0xDFFF) {
                return (struct slice_option){};
            } else {
                // The surrogate units were handled above, so this unit is a character.
                put_code_point(&out, unit.value);
            }
            break;
        }
        default:
            return (struct slice_option){};
        }
    }
}

// atoms.rs:680-693
struct atoms_atom atoms_named(const struct atoms *self, struct slice source, const struct offsets *offsets,
                              struct atoms_found a) {
    struct slice text = slice_range(source, a.range.start, a.range.end);
    const struct atom_face *face = atoms_face(self, text);
    return (struct atoms_atom){
        .range = offsets_range16(offsets, a.range),
        .kind = a.kind,
        .source = text,
        .href = a.href,
        .label = face && face->label.length ? face->label : a.default_,
    };
}

// atoms.rs:696-703
struct atoms_atom_list atoms_in_plain_text(const struct atoms *self, struct slice source) {
    struct size_range all = {0, source.length};
    struct offsets offsets = offsets_new(source);
    struct atoms_found_list found =
        atoms_recognize(source, LIST_OF(struct size_range_list, all), &(struct out){}, self);
    struct atoms_atom_list out = {};
    EACH (a, found)
        PUSH(&out, atoms_named(self, source, &offsets, *a));
    return out;
}

// atoms.rs:706-712
struct atom_piece atoms_own_token(const struct atoms *self, struct slice source) {
    struct atoms_atom_list found = atoms_in_plain_text(self, format("{} ", source));
    const struct atoms_atom *first = FIRST(found);
    if (first && slice_equal(first->source, source))
        return atoms_piece(self, first->kind, source, TEXT(""));
    return (struct atom_piece){};
}

// atoms.rs:715-730
struct atom_piece atoms_piece(const struct atoms *self, size_t kind, struct slice source, struct slice href) {
    const struct atoms_atom_kind *decl = &self->kinds.at[kind];
    const struct atom_face *found = atoms_face(self, source);
    struct atom_face face = found ? *found : (struct atom_face){};
    return (struct atom_piece){
        .kind = decl->name,
        .role = decl->role,
        .icon = face.icon,
        .title = face.title,
        .href = href,
        .source = source,
        .color = face.color,
        .background_color = face.background_color,
        .direction = face.direction,
        .aria_label = face.aria_label,
    };
}
