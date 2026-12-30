// What `toml::to_string` writes for a `toml::Table` (toml 1.2.3). The document serializer of the crate decides per
// value whether it is a key and value, a table header, or an array of tables; its insertion buffer places each
// table's keys before its subtables, which follow in the order they were created. Strings and keys are quoted as
// toml_writer 1.2 chooses. Dates are read and written by the date part of the reader.
#include "base.h"
#include "library.h"
#include "outside.h"
#include "toml-parts.h"

// The object member that marks a date, as the crate's `toml_datetime` names its field.
#define DATE_FIELD TEXT("$__toml_private_datetime")

static bool fail(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

// ---- Strings and keys (toml_writer string.rs) --------------------------------------------------------------

static bool is_bare_byte(uint8_t c) {
    return is_ascii_alphanumeric(c) || c == '-' || c == '_';
}

// Escapes as the crate's basic string writer does: `"` becomes `\"` after more than `max` in a row, a control
// byte becomes `\uXXXX`, and a line feed is kept in a multi-line string.
static void put_hex_escape(struct builder *b, uint8_t byte) {
    static const char digits[] = "0123456789ABCDEF";
    put_text(b, "\\u00");
    put_byte(b, digits[byte >> 4]);
    put_byte(b, digits[byte & 15]);
}

static void put_escaped(struct builder *b, struct slice text, bool is_multiline) {
    uint32_t max_double = is_multiline ? 2 : 0;
    uint32_t start = 0;
    while (start < text.length) {
        uint32_t end = start, run = 0;
        const char *escape = nullptr;
        for (uint32_t i = start; i < text.length; i++) {
            uint8_t c = (uint8_t)text.at[i];
            if (c == '"') {
                run++;
                if (max_double < run) {
                    escape = "\\\"";
                    break;
                }
            } else {
                run = 0;
            }
            if (c == 0x08) {
                escape = "\\b";
                break;
            }
            if (c == 0x09) {
                escape = "\\t";
                break;
            }
            if (c == 0x0a && !is_multiline) {
                escape = "\\n";
                break;
            }
            if (c == 0x0c) {
                escape = "\\f";
                break;
            }
            if (c == 0x0d) {
                escape = "\\r";
                break;
            }
            if (c == '\\') {
                escape = "\\\\";
                break;
            }
            if ((c <= 0x1f && c != 0x0a) || c == 0x7f) break;
            end = i + 1;
        }
        put(b, slice_range(text, start, end));
        if (escape) {
            put_text(b, escape);
            start = end + 1;
        } else if (end < text.length) {
            put_hex_escape(b, (uint8_t)text.at[end]);
            start = end + 1;
        } else {
            start = end;
        }
    }
}

enum string_form { FORM_BASIC, FORM_LITERAL, FORM_ML_BASIC, FORM_ML_LITERAL };

struct string_metrics {
    bool escape_codes; // a control byte other than tab and line feed
    bool escape;       // a backslash
    bool newline;
    uint32_t max_single, max_double; // the longest run of each quote
};

static struct string_metrics measure_string(struct slice text) {
    struct string_metrics m = {};
    uint32_t single = 0, double_quotes = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        uint8_t c = (uint8_t)text.at[i];
        single = c == '\'' ? single + 1 : 0;
        double_quotes = c == '"' ? double_quotes + 1 : 0;
        m.max_single = single > m.max_single ? single : m.max_single;
        m.max_double = double_quotes > m.max_double ? double_quotes : m.max_double;
        if (c == '\\')
            m.escape = true;
        else if (c == '\n')
            m.newline = true;
        else if (c != '\t' && (c <= 0x1f || c == 0x7f))
            m.escape_codes = true;
    }
    return m;
}

// The first of the basic, literal, multi-line basic and multi-line literal forms that can hold the text.
static enum string_form string_form_of(const struct string_metrics *m) {
    if (!m->escape_codes && !m->escape && m->max_double == 0 && !m->newline) return FORM_BASIC;
    if (!m->escape_codes && m->max_single == 0 && !m->newline) return FORM_LITERAL;
    if (!m->escape_codes && !m->escape && m->max_double <= 2) return FORM_ML_BASIC;
    if (!m->escape_codes && m->max_single <= 2) return FORM_ML_LITERAL;
    return m->newline ? FORM_ML_BASIC : FORM_BASIC;
}

static void put_string(struct builder *b, struct slice text) {
    struct string_metrics m = measure_string(text);
    enum string_form form = string_form_of(&m);
    bool is_multiline = form == FORM_ML_BASIC || form == FORM_ML_LITERAL;
    bool is_escaped = form == FORM_BASIC || form == FORM_ML_BASIC;
    static const char *delimiters[] = {"\"", "'", "\"\"\"", "'''"};
    const char *delimiter = delimiters[form];
    put_text(b, delimiter);
    // The line feed after the opening delimiter is trimmed by a reader, so a multi-line string keeps it.
    if (is_multiline && m.newline) put_byte(b, '\n');
    if (is_escaped)
        put_escaped(b, text, is_multiline);
    else
        put(b, text);
    put_text(b, delimiter);
}

// A key is bare when it is not empty and holds only bare bytes; otherwise the crate picks the first quoting that
// can hold it: basic without a backslash or double quote, literal without a single quote, then basic again.
static void put_key(struct builder *b, struct slice key) {
    bool is_bare = key.length > 0, has_codes = false, has_escape = false;
    bool has_single = false, has_double = false;
    for (uint32_t i = 0; i < key.length; i++) {
        uint8_t c = (uint8_t)key.at[i];
        if (!is_bare_byte(c)) is_bare = false;
        if (c == '\'')
            has_single = true;
        else if (c == '"')
            has_double = true;
        else if (c == '\\')
            has_escape = true;
        else if (c != '\t' && (c <= 0x1f || c == 0x7f))
            has_codes = true;
    }
    if (is_bare) {
        put(b, key);
        return;
    }
    if (!has_codes && !has_escape && !has_double) {
        put_byte(b, '"');
        put_escaped(b, key, false);
        put_byte(b, '"');
    } else if (!has_codes && !has_single) {
        put_byte(b, '\'');
        put(b, key);
        put_byte(b, '\'');
    } else {
        put_byte(b, '"');
        put_escaped(b, key, false);
        put_byte(b, '"');
    }
}

// ---- Scalars (toml_writer value.rs and toml's value serializer) -------------------------------------------

// `{self}` of a float, with `.0` after a whole number; NaN is positive, zeros keep their sign.
static void put_float(struct builder *b, double x) {
    if (isnan(x)) {
        put_text(b, "nan");
        return;
    }
    if (isinf(x)) {
        put_text(b, x < 0 ? "-inf" : "inf");
        return;
    }
    if (x == 0) {
        put_text(b, signbit(x) ? "-0.0" : "0.0");
        return;
    }
    put_f64(b, x);
    if (floor(x) == x) put_text(b, ".0");
}

static bool is_date_object(const struct json *v) {
    return v->kind == JSON_OBJECT && v->object.count == 1 && slice_equal(v->object.at[0].key, DATE_FIELD);
}

static bool put_date(struct builder *b, const struct json *v, struct slice *error) {
    const struct json *field = &v->object.at[0].value;
    if (field->kind != JSON_STRING) return fail(error, TEXT("a serialized date was invalid"));
    struct toml_date date;
    if (!toml_date_read(field->string, &date, error)) return false;
    toml_date_put(b, &date);
    return true;
}

static bool put_value(struct builder *b, const struct json *v, struct slice *error);

static bool put_inline_array(struct builder *b, const struct json *v, struct slice *error) {
    put_text(b, "[");
    for (uint32_t i = 0; i < v->array.count; i++) {
        if (i > 0) put_text(b, ", ");
        if (!put_value(b, &v->array.at[i], error)) return false;
    }
    put_text(b, "]");
    return true;
}

// `{ key = value, key = value }`, with no spaces for an empty table.
static bool put_inline_table(struct builder *b, const struct json *v, struct slice *error) {
    put_text(b, "{");
    for (uint32_t i = 0; i < v->object.count; i++) {
        const struct slice_json_map_entry *member = &v->object.at[i];
        if (i > 0) put_text(b, ",");
        put_text(b, " ");
        put_key(b, member->key);
        put_text(b, " = ");
        if (!put_value(b, &member->value, error)) return false;
    }
    if (v->object.count > 0) put_text(b, " ");
    put_text(b, "}");
    return true;
}

static bool put_value(struct builder *b, const struct json *v, struct slice *error) {
    switch (v->kind) {
    case JSON_NULL: return fail(error, TEXT("unsupported unit type"));
    case JSON_BOOL: put_text(b, v->boolean ? "true" : "false"); return true;
    case JSON_UNSIGNED: put_unsigned(b, v->whole); return true;
    case JSON_SIGNED: put_integer(b, v->negative); return true;
    case JSON_DOUBLE: put_float(b, v->number); return true;
    case JSON_STRING: put_string(b, v->string); return true;
    case JSON_ARRAY: return put_inline_array(b, v, error);
    case JSON_OBJECT: return is_date_object(v) ? put_date(b, v, error) : put_inline_table(b, v, error);
    }
    return fail(error, TEXT("unsupported unit type"));
}

// ---- Document tables (ser/document: buffer.rs, map.rs, array_of_tables.rs, strategy.rs) -------------------

enum member_strategy { MEMBER_VALUE, MEMBER_TABLE, MEMBER_TABLES };

// A date and a table are both objects; an array is a list of tables only when every element is a table.
static enum member_strategy strategy_of(const struct json *v) {
    if (v->kind == JSON_OBJECT) return is_date_object(v) ? MEMBER_VALUE : MEMBER_TABLE;
    if (v->kind != JSON_ARRAY || v->array.count == 0) return MEMBER_VALUE;
    for (uint32_t i = 0; i < v->array.count; i++) {
        const struct json *element = &v->array.at[i];
        if (element->kind != JSON_OBJECT || is_date_object(element)) return MEMBER_VALUE;
    }
    return MEMBER_TABLES;
}

struct doc_table {
    struct slice key; // the encoded key; empty for the root
    uint32_t pos;     // creation order
    bool has_insert;  // the first subtable was begun: later keys of this table go to `insert_at`
    uint32_t insert_at;
    bool started;    // the header has been written
    bool is_element; // an element of an array of tables
};

// Text placed at `offset` of the output, ordered by offset and then by the position of its table.
struct doc_insertion {
    uint32_t offset, pos;
    struct builder text;
};
LIST(doc_insertion_list, struct doc_insertion);

struct doc_buffer {
    struct builder output;
    struct doc_insertion_list insertions;
    uint32_t next_pos;
};

static struct doc_table doc_new_table(struct doc_buffer *d, struct slice key, bool is_element) {
    return (struct doc_table){.key = key, .pos = d->next_pos++, .is_element = is_element};
}

static uint32_t insertion_place(const struct doc_buffer *d, uint32_t offset, uint32_t pos) {
    uint32_t low = 0, high = d->insertions.count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        const struct doc_insertion *at = &d->insertions.at[mid];
        if (at->offset < offset || (at->offset == offset && at->pos < pos))
            low = mid + 1;
        else
            high = mid;
    }
    return low;
}

static struct builder *insertion_text(struct doc_buffer *d, uint32_t offset, uint32_t pos) {
    uint32_t index = insertion_place(d, offset, pos);
    bool found = index < d->insertions.count && d->insertions.at[index].offset == offset
                 && d->insertions.at[index].pos == pos;
    if (!found) INSERT(&d->insertions, index, ((struct doc_insertion){.offset = offset, .pos = pos}));
    return &d->insertions.at[index].text;
}

static void put_header(struct builder *dst, const struct doc_table *t) {
    if (t->key.length == 0) return;
    put_text(dst, t->is_element ? "[[" : "[");
    put(dst, t->key);
    put_text(dst, t->is_element ? "]]" : "]");
    put_byte(dst, '\n');
}

// The text where the table's own keys go, with its header written first.
static struct builder *doc_body(struct doc_buffer *d, struct doc_table *t) {
    uint32_t offset = t->has_insert ? t->insert_at : d->output.length;
    struct builder *dst = t->has_insert ? insertion_text(d, offset, t->pos) : &d->output;
    if (!t->started) {
        if (offset != 0) put_byte(dst, '\n');
        put_header(dst, t);
        t->started = true;
    }
    return dst;
}

static void doc_begin_children(struct doc_buffer *d, struct doc_table *t) {
    if (t->has_insert) return;
    if (t->is_element && !t->started) doc_body(d, t);
    t->has_insert = true;
    t->insert_at = d->output.length;
}

// The encoded key of a member of `parent`, with the parent's key in front.
static struct slice doc_child_key(struct doc_buffer *d, struct doc_table *parent, struct slice key) {
    struct builder encoded = {};
    if (parent->key.length > 0) {
        put(&encoded, parent->key);
        put_byte(&encoded, '.');
    }
    put_key(&encoded, key);
    doc_begin_children(d, parent);
    return built(&encoded);
}

// A table with no keys of its own still gets its header when it is closed.
static void doc_close(struct doc_buffer *d, struct doc_table *t) {
    if (!t->started && !t->has_insert && t->key.length > 0) doc_body(d, t);
}

static bool doc_write_table(struct doc_buffer *d, struct doc_table *t, const struct json *table,
                            struct slice *error);

static bool doc_write_member(struct doc_buffer *d, struct doc_table *t,
                             const struct slice_json_map_entry *member, struct slice *error) {
    switch (strategy_of(&member->value)) {
    case MEMBER_VALUE: {
        struct builder *dst = doc_body(d, t);
        put_key(dst, member->key);
        put_text(dst, " = ");
        if (!put_value(dst, &member->value, error)) return false;
        put_byte(dst, '\n');
        return true;
    }
    case MEMBER_TABLE: {
        struct slice key = doc_child_key(d, t, member->key);
        struct doc_table child = doc_new_table(d, key, false);
        return doc_write_table(d, &child, &member->value, error);
    }
    case MEMBER_TABLES: {
        struct slice key = doc_child_key(d, t, member->key);
        for (uint32_t i = 0; i < member->value.array.count; i++) {
            struct doc_table element = doc_new_table(d, key, true);
            if (!doc_write_table(d, &element, &member->value.array.at[i], error)) return false;
        }
        return true;
    }
    }
    return fail(error, TEXT("unsupported unit type"));
}

static bool doc_write_table(struct doc_buffer *d, struct doc_table *t, const struct json *table,
                            struct slice *error) {
    for (uint32_t i = 0; i < table->object.count; i++) {
        if (!doc_write_member(d, t, &table->object.at[i], error)) return false;
    }
    doc_close(d, t);
    return true;
}

// The output with every insertion placed at its offset. An insertion at offset 0 starts a blank line when text
// comes before it, which the crate tests against the text already placed.
static struct slice doc_into_string(struct doc_buffer *d) {
    uint32_t length = d->output.length;
    for (uint32_t i = d->insertions.count; i-- > 0;) {
        struct doc_insertion *in = &d->insertions.at[i];
        if (in->offset == 0 && length > 0) put_byte(&in->text, '\n');
        length += in->text.length;
    }
    struct builder out = {};
    struct slice output = built(&d->output);
    uint32_t start = 0;
    for (uint32_t i = 0; i < d->insertions.count; i++) {
        const struct doc_insertion *in = &d->insertions.at[i];
        put(&out, slice_range(output, start, in->offset));
        put(&out, built(&in->text));
        start = in->offset;
    }
    put(&out, slice_from(output, start));
    return built(&out);
}

static struct slice root_kind_error(const struct json *v) {
    switch (v->kind) {
    case JSON_BOOL: return TEXT("unsupported bool type");
    case JSON_UNSIGNED: return TEXT("unsupported u64 type");
    case JSON_SIGNED: return TEXT("unsupported i64 type");
    case JSON_DOUBLE: return TEXT("unsupported f64 type");
    case JSON_STRING: return TEXT("unsupported str type");
    case JSON_ARRAY: return TEXT("unsupported array type");
    case JSON_NULL:
    case JSON_OBJECT: return TEXT("unsupported unit type");
    }
    return TEXT("unsupported unit type");
}

bool toml_print(const struct json *table, struct slice *out, struct slice *error) {
    if (table->kind != JSON_OBJECT) return fail(error, root_kind_error(table));
    struct doc_buffer d = {};
    struct doc_table root = doc_new_table(&d, TEXT(""), false);
    if (!doc_write_table(&d, &root, table, error)) return false;
    *out = doc_into_string(&d);
    return true;
}
