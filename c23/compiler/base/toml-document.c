// The document of a TOML text as the toml crate (1.2.3) reads it with `toml::from_str::<toml::Table>`: the
// tables, arrays and values after the crate's document and value checks. The first problem found is the
// error, as the crate's error sink keeps the first one. Keys of a table are sorted by their bytes.
#include "toml-parts.h"
#include <stdlib.h>

// ---- The tree of the crate's document -----------------------------------------------------------------------

enum doc_kind : uint8_t {
    DOC_STRING,
    DOC_INTEGER,
    DOC_FLOAT,
    DOC_BOOLEAN,
    DOC_DATETIME,
    DOC_ARRAY,
    DOC_TABLE,
};
struct doc_table;
LIST(doc_items, struct doc_value *);
// A value with its span. Arrays and tables are built in place, and their children are heap nodes, so a
// reference to a table stays valid while other entries are added.
struct doc_value {
    enum doc_kind kind;
    uint32_t start, end;
    bool boolean;
    uint32_t radix;    // of an integer
    struct slice text; // a string's content, an integer's digits, a float's text, a date's text
    struct toml_date date;
    struct doc_items items; // of an array
    bool array_of_tables;
    struct doc_table *table; // of a table
};
struct doc_member {
    struct doc_value *value;
    uint32_t key_start, key_end;
};
MAP(doc_members, struct slice, struct doc_member, slice_order);
struct doc_table {
    struct doc_members members;
    bool implicit, dotted, inline_table;
};
struct doc_key {
    struct slice text;
    uint32_t start, end;
};
LIST(doc_path, struct doc_key);

// The crate's recursion limit on the keys of one dotted key (`LIMIT` in parser/mod.rs).
#define DOC_KEY_LIMIT 80

static struct doc_table *new_table(void) {
    return NEW(struct doc_table);
}

static struct doc_value *new_value(enum doc_kind kind, uint32_t start, uint32_t end) {
    struct doc_value *value = NEW(struct doc_value);
    value->kind = kind;
    value->start = start;
    value->end = end;
    return value;
}

static struct slice type_text(const struct doc_value *value) {
    switch (value->kind) {
    case DOC_STRING: return TEXT("string");
    case DOC_INTEGER: return TEXT("integer");
    case DOC_FLOAT: return TEXT("float");
    case DOC_BOOLEAN: return TEXT("boolean");
    case DOC_DATETIME: return TEXT("datetime");
    case DOC_ARRAY: return TEXT("array");
    case DOC_TABLE: return TEXT("table");
    }
    return TEXT("");
}

// ---- Reading the events ------------------------------------------------------------------------------------

struct reader {
    struct slice document;
    const struct toml_event *events;
    uint32_t count, pos;
    struct toml_problems *problems;
};

static const struct toml_event *next_token(struct reader *r) {
    return r->pos < r->count ? &r->events[r->pos++] : nullptr;
}

static const struct toml_event *peek(const struct reader *r, uint32_t ahead) {
    return r->pos + ahead < r->count ? &r->events[r->pos + ahead] : nullptr;
}

static bool is_kind(const struct toml_event *event, enum toml_event_kind kind) {
    return event && event->kind == kind;
}

static struct toml_raw raw_of(const struct reader *r, const struct toml_event *event) {
    return (struct toml_raw){slice_range(r->document, event->start, event->end), event->encoding,
                             event->start};
}

static void report_at(struct reader *r, struct slice description, uint32_t start, uint32_t end) {
    toml_report(r->problems, (struct toml_problem){
                                 .description = description, .has_span = true, .start = start, .end = end});
}

// A key whose span is the key's own; the crate reports it as the unexpected place.
static void report_key(struct reader *r, struct slice description, const struct doc_key *key) {
    report_at(r, description, key->start, key->end);
}

static void report_extend(struct reader *r, const struct doc_value *value, const struct doc_key *key) {
    report_key(r, format("cannot extend value of type {} with a dotted key", type_text(value)), key);
}

// ---- Keys --------------------------------------------------------------------------------------------------

// The crate's `more_key`: a dot follows, directly or after one white space.
static bool more_key(const struct reader *r) {
    const struct toml_event *first = peek(r, 0);
    if (is_kind(first, TOML_KEY_SEP)) return true;
    return is_kind(first, TOML_WHITESPACE_EVENT) && is_kind(peek(r, 1), TOML_KEY_SEP);
}

struct key_read {
    struct doc_path path;
    bool has_key;
    struct doc_key key;
};

struct key_state {
    const struct toml_event *current;
    bool has_result;
    struct doc_key result;
};

static void close_key(struct reader *r, struct key_state *state, struct doc_path *path) {
    const struct toml_event *event = state->current;
    if (!event) return;
    state->current = nullptr;
    struct doc_key key = {toml_decode_key(raw_of(r, event), r->problems), event->start, event->end};
    if (state->has_result) PUSH(path, state->result);
    state->result = key;
    state->has_result = true;
}

// A dotted key with its path (every key but the last) and its last key.
static struct key_read on_key(struct reader *r, const struct toml_event *key_event) {
    struct key_state state = {.current = key_event};
    struct doc_path path = {};
    if (more_key(r)) {
        for (;;) {
            const struct toml_event *event = next_token(r);
            if (!event) break;
            if (event->kind == TOML_SIMPLE_KEY) {
                state.current = event;
                if (!more_key(r)) break;
            } else if (event->kind == TOML_KEY_SEP) {
                close_key(r, &state, &path);
            }
        }
    }
    close_key(r, &state, &path);
    struct key_read read = {};
    if (DOC_KEY_LIMIT <= path.count) {
        toml_report(r->problems, (struct toml_problem){.description = TEXT("recursion limit")});
        return read;
    }
    read.path = path;
    read.has_key = state.has_result;
    read.key = state.result;
    return read;
}

// ---- Values ------------------------------------------------------------------------------------------------

static struct doc_value *on_array(struct reader *r, const struct toml_event *open);
static struct doc_value *on_inline_table(struct reader *r, const struct toml_event *open);

// The crate's `on_scalar`: a string, boolean, date, float or integer, with a date that must parse.
static struct doc_value *on_scalar(struct reader *r, const struct toml_event *event) {
    struct doc_value *value = new_value(DOC_INTEGER, event->start, event->end);
    struct toml_scalar scalar = toml_decode_scalar(raw_of(r, event), r->problems);
    switch (scalar.kind) {
    case TOML_STRING:
        value->kind = DOC_STRING;
        value->text = scalar.text;
        break;
    case TOML_BOOLEAN:
        value->kind = DOC_BOOLEAN;
        value->boolean = scalar.boolean;
        break;
    case TOML_DATETIME: {
        value->kind = DOC_DATETIME;
        struct slice error = {};
        if (!toml_date_read(scalar.text, &value->date, &error)) report_at(r, error, event->start, event->end);
        break;
    }
    case TOML_FLOAT:
        value->kind = DOC_FLOAT;
        value->text = scalar.text;
        break;
    case TOML_INTEGER:
        value->kind = DOC_INTEGER;
        value->text = scalar.text;
        value->radix = scalar.radix;
        break;
    }
    return value;
}

// The crate's `value`: the value after `=` or a key. An event that starts no value gives the integer zero.
static struct doc_value *on_value(struct reader *r) {
    const struct toml_event *event = next_token(r);
    if (event) {
        if (event->kind == TOML_INLINE_TABLE_OPEN) return on_inline_table(r, event);
        if (event->kind == TOML_ARRAY_OPEN) return on_array(r, event);
        if (event->kind == TOML_SCALAR) return on_scalar(r, event);
    }
    struct doc_value *zero = new_value(DOC_INTEGER, 0, 0);
    zero->text = TEXT("0");
    zero->radix = 10;
    return zero;
}

static bool ends_array_item(enum toml_event_kind kind) {
    switch (kind) {
    case TOML_STD_TABLE_OPEN:
    case TOML_ARRAY_TABLE_OPEN:
    case TOML_INLINE_TABLE_CLOSE:
    case TOML_SIMPLE_KEY:
    case TOML_KEY_SEP:
    case TOML_KEY_VAL_SEP:
    case TOML_STD_TABLE_CLOSE:
    case TOML_ARRAY_TABLE_CLOSE: return true;
    default: return false;
    }
}

// Moves the value that is waiting into the array. A value after another one replaces it, as the crate does.
static void finish_item(struct doc_value *array, struct doc_value **current) {
    if (!*current) return;
    PUSH(&array->items, *current);
    *current = nullptr;
}

static struct doc_value *on_array(struct reader *r, const struct toml_event *open) {
    struct doc_value *array = new_value(DOC_ARRAY, open->start, open->end);
    struct doc_value *current = nullptr;
    uint32_t close_end = open->end;
    for (;;) {
        const struct toml_event *event = next_token(r);
        if (!event) break;
        close_end = event->end;
        if (ends_array_item(event->kind)) break;
        if (event->kind == TOML_ERROR_EVENT) continue;
        if (event->kind == TOML_INLINE_TABLE_OPEN) {
            current = on_inline_table(r, event);
        } else if (event->kind == TOML_ARRAY_OPEN) {
            current = on_array(r, event);
        } else if (event->kind == TOML_SCALAR) {
            current = on_scalar(r, event);
        } else if (event->kind == TOML_VALUE_SEP) {
            finish_item(array, &current);
        } else if (event->kind == TOML_ARRAY_CLOSE) {
            finish_item(array, &current);
            break;
        }
    }
    array->end = close_end;
    return array;
}

// ---- Tables, dotted keys and inline tables -----------------------------------------------------------------

// The table of an inline table or a dotted key in the document (`descend_path` of document.rs): each key of
// `path` is a table, created implicitly, and it may not be an inline table or a value.
static struct doc_table *descend_document(struct reader *r, struct doc_table *table,
                                          const struct doc_path *path, bool dotted) {
    for (uint32_t i = 0; i < path->count; i++) {
        const struct doc_key *key = &path->at[i];
        bool fresh = false;
        struct doc_member *member = doc_members_entry(&table->members, key->text, &fresh);
        if (fresh) {
            struct doc_table *child = new_table();
            child->implicit = true;
            child->dotted = dotted;
            member->value = new_value(DOC_TABLE, key->start, key->end);
            member->value->table = child;
            member->key_start = key->start;
            member->key_end = key->end;
            table = child;
            continue;
        }
        struct doc_value *value = member->value;
        if (value->kind == DOC_ARRAY) {
            if (!value->array_of_tables) {
                report_key(r, TEXT("cannot extend value of type array with a dotted key"), key);
                return nullptr;
            }
            if (!value->items.count) return nullptr;
            struct doc_value *last = value->items.at[value->items.count - 1];
            if (last->kind != DOC_TABLE) {
                report_extend(r, last, key);
                return nullptr;
            }
            table = last->table;
        } else if (value->kind == DOC_TABLE) {
            struct doc_table *child = value->table;
            if (child->inline_table) {
                report_key(r, TEXT("cannot extend value of type inline table with a dotted key"), key);
                return nullptr;
            }
            if (dotted && child->implicit) child->dotted = true;
            if (dotted && !child->implicit) {
                report_key(r, TEXT("duplicate key"), key);
                return nullptr;
            }
            table = child;
        } else {
            report_extend(r, value, key);
            return nullptr;
        }
    }
    return table;
}

// The same for a key of an inline table (`descend_path` of inline_table.rs): tables made here are inline, and
// an array is not extended.
static struct doc_table *descend_inline(struct reader *r, struct doc_table *table,
                                        const struct doc_path *path, bool dotted) {
    for (uint32_t i = 0; i < path->count; i++) {
        const struct doc_key *key = &path->at[i];
        bool fresh = false;
        struct doc_member *member = doc_members_entry(&table->members, key->text, &fresh);
        if (fresh) {
            struct doc_table *child = new_table();
            child->implicit = true;
            child->dotted = dotted;
            child->inline_table = true;
            member->value = new_value(DOC_TABLE, key->start, key->end);
            member->value->table = child;
            member->key_start = key->start;
            member->key_end = key->end;
            table = child;
            continue;
        }
        struct doc_value *value = member->value;
        if (value->kind != DOC_TABLE) {
            report_extend(r, value, key);
            return nullptr;
        }
        if (dotted && !value->table->implicit) {
            report_key(r, TEXT("duplicate key"), key);
            return nullptr;
        }
        table = value->table;
    }
    return table;
}

// Adds `value` under `key` of a table, unless the key is there already.
static void insert_member(struct reader *r, struct doc_table *table, const struct doc_key *key,
                          struct doc_value *value) {
    bool fresh = false;
    struct doc_member *member = doc_members_entry(&table->members, key->text, &fresh);
    if (!fresh) {
        report_key(r, TEXT("duplicate key"), key);
        return;
    }
    member->value = value;
    member->key_start = key->start;
    member->key_end = key->end;
}

struct inline_state {
    bool has_key;
    struct doc_path path;
    struct doc_key key;
    struct doc_value *value;
};

// The crate's `finish_value` of an inline table: the key and its value go into the table, if both were read.
static void finish_inline_value(struct reader *r, struct doc_table *table, struct inline_state *state) {
    bool has_key = state->has_key;
    struct doc_path path = state->path;
    struct doc_key key = state->key;
    struct doc_value *value = state->value;
    state->has_key = false;
    state->value = nullptr;
    if (!has_key || !value) return;
    struct doc_table *parent = descend_inline(r, table, &path, true);
    if (!parent) return;
    bool mixed = parent->dotted == (path.count == 0);
    if (mixed) {
        report_key(r, TEXT("duplicate key"), &key);
        return;
    }
    insert_member(r, parent, &key, value);
}

static struct doc_value *on_inline_table(struct reader *r, const struct toml_event *open) {
    struct doc_table *table = new_table();
    table->inline_table = true;
    struct doc_value *result = new_value(DOC_TABLE, open->start, open->end);
    result->table = table;
    struct inline_state state = {};
    uint32_t close_end = open->end;
    for (;;) {
        const struct toml_event *event = next_token(r);
        if (!event) break;
        close_end = event->end;
        if (event->kind == TOML_STD_TABLE_OPEN || event->kind == TOML_ARRAY_TABLE_OPEN
            || event->kind == TOML_STD_TABLE_CLOSE || event->kind == TOML_ARRAY_CLOSE
            || event->kind == TOML_ARRAY_TABLE_CLOSE || event->kind == TOML_KEY_SEP)
            break;
        if (event->kind == TOML_ERROR_EVENT) continue;
        if (event->kind == TOML_SIMPLE_KEY) {
            struct key_read key = on_key(r, event);
            if (key.has_key) {
                state.has_key = true;
                state.path = key.path;
                state.key = key.key;
            }
        } else if (event->kind == TOML_INLINE_TABLE_OPEN) {
            state.value = on_inline_table(r, event);
        } else if (event->kind == TOML_ARRAY_OPEN) {
            state.value = on_array(r, event);
        } else if (event->kind == TOML_SCALAR) {
            state.value = on_scalar(r, event);
        } else if (event->kind == TOML_VALUE_SEP) {
            finish_inline_value(r, table, &state);
        } else if (event->kind == TOML_INLINE_TABLE_CLOSE) {
            finish_inline_value(r, table, &state);
            break;
        }
    }
    result->end = close_end;
    return result;
}

// ---- Tables of the document --------------------------------------------------------------------------------

struct doc_header {
    struct doc_path path;
    bool has_key;
    struct doc_key key;
    uint32_t start, end;
    bool is_array;
};

struct doc_state {
    struct doc_table *root;
    struct doc_table *current;
    bool has_header;
    struct doc_header header;
};

// The header of `[a.b]` or `[[a.b]]`: the path, the last key and the span.
static struct doc_header on_table(struct reader *r, const struct toml_event *open) {
    struct doc_header header = {
        .is_array = open->kind == TOML_ARRAY_TABLE_OPEN, .start = open->start, .end = open->end};
    struct key_read last = {};
    for (;;) {
        const struct toml_event *event = next_token(r);
        if (!event) break;
        if (event->kind == TOML_ARRAY_TABLE_CLOSE || event->kind == TOML_STD_TABLE_CLOSE) {
            header.end = event->end;
            break;
        }
        if (event->kind == TOML_SIMPLE_KEY) last = on_key(r, event);
    }
    header.path = last.path;
    header.has_key = last.has_key;
    header.key = last.key;
    return header;
}

// The header's table, once the previous one is stored: a standard table is stored in its parent, an array of
// tables gets one more element. The table of the parent path is found first, so its errors come first.
static void finish_table(struct reader *r, struct doc_state *state) {
    struct doc_table *previous = state->current;
    state->current = new_table();
    if (!state->has_header) {
        state->root = previous;
        return;
    }
    state->has_header = false;
    struct doc_header header = state->header;
    if (!header.has_key) return;
    struct doc_value *stored = new_value(DOC_TABLE, header.start, header.end);
    stored->table = previous;
    struct doc_table *parent = descend_document(r, state->root, &header.path, false);
    if (!parent) return;
    if (!header.is_array) {
        struct doc_member *member = doc_members_entry(&parent->members, header.key.text, nullptr);
        member->value = stored;
        member->key_start = header.key.start;
        member->key_end = header.key.end;
        return;
    }
    bool fresh = false;
    struct doc_member *member = doc_members_entry(&parent->members, header.key.text, &fresh);
    if (fresh) {
        member->key_start = header.key.start;
        member->key_end = header.key.end;
        member->value = new_value(DOC_ARRAY, header.start, header.end);
        member->value->array_of_tables = true;
    }
    struct doc_value *array = member->value;
    if (array->kind != DOC_ARRAY || !array->array_of_tables) {
        report_key(r, TEXT("duplicate key"), &header.key);
        return;
    }
    PUSH(&array->items, stored);
}

// The table of a header is taken out of its parent, so that its keys go on in it; a table defined twice is a
// duplicate key, and the table is still taken so that the rest of the document is read in it.
static void start_table(struct reader *r, struct doc_state *state, struct doc_header header) {
    if (!header.is_array) {
        struct doc_table *parent = descend_document(r, state->root, &header.path, false);
        struct doc_member old = {};
        if (parent && header.has_key && doc_members_remove(&parent->members, header.key.text, &old)) {
            struct doc_value *value = old.value;
            if (value->kind == DOC_TABLE && value->table->implicit && !value->table->dotted) {
                state->current = value->table;
            } else {
                report_key(r, TEXT("duplicate key"), &header.key);
                if (value->kind == DOC_TABLE) state->current = value->table;
            }
        }
    }
    state->current->implicit = false;
    state->current->dotted = false;
    state->has_header = true;
    state->header = header;
}

static void capture_key_value(struct reader *r, struct doc_state *state, const struct key_read *key,
                              struct doc_value *value) {
    bool dotted = key->path.count > 0;
    struct doc_table *parent = descend_document(r, state->current, &key->path, dotted);
    if (!parent) return;
    if (dotted && !parent->implicit) {
        report_key(r, TEXT("duplicate key"), &key->key);
        return;
    }
    insert_member(r, parent, &key->key, value);
}

static bool ignored_at_top(enum toml_event_kind kind) {
    switch (kind) {
    case TOML_INLINE_TABLE_OPEN:
    case TOML_INLINE_TABLE_CLOSE:
    case TOML_ARRAY_OPEN:
    case TOML_ARRAY_CLOSE:
    case TOML_SCALAR:
    case TOML_VALUE_SEP:
    case TOML_ERROR_EVENT:
    case TOML_KEY_SEP:
    case TOML_KEY_VAL_SEP:
    case TOML_STD_TABLE_CLOSE:
    case TOML_ARRAY_TABLE_CLOSE: return true;
    default: return false;
    }
}

// The crate's `document`: the top-level keys and the headers in order. A key without a value stops the reading.
static struct doc_table *read_document(struct reader *r) {
    struct doc_state state = {.root = new_table(), .current = new_table()};
    for (;;) {
        const struct toml_event *event = next_token(r);
        if (!event) break;
        if (ignored_at_top(event->kind)) continue;
        if (event->kind == TOML_STD_TABLE_OPEN || event->kind == TOML_ARRAY_TABLE_OPEN) {
            finish_table(r, &state);
            start_table(r, &state, on_table(r, event));
            continue;
        }
        if (event->kind != TOML_SIMPLE_KEY) continue;
        struct key_read key = on_key(r, event);
        if (!key.has_key) break;
        const struct toml_event *separator = next_token(r);
        if (!separator) break;
        if (separator->kind == TOML_WHITESPACE_EVENT) separator = next_token(r);
        if (!separator || separator->kind != TOML_KEY_VAL_SEP) break;
        if (is_kind(peek(r, 0), TOML_WHITESPACE_EVENT)) next_token(r);
        capture_key_value(r, &state, &key, on_value(r));
    }
    finish_table(r, &state);
    return state.root;
}

// ---- The checks of the crate's deserializer ----------------------------------------------------------------

// The value of a digit or a letter of a radix up to 36; anything else is past every radix.
static uint32_t digit_value(uint8_t c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'z') return c - 'a' + 10;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    return 36;
}

// An integer's digits as a number of at most 128 bits, with the sign apart.
struct wide_int {
    bool negative;
    bool valid;
    bool overflow;
    unsigned __int128 magnitude;
};

static struct wide_int read_wide(struct slice text, uint32_t radix) {
    struct wide_int wide = {.valid = true};
    uint32_t i = 0;
    if (!text.length) wide.valid = false;
    if (text.length && (text.at[0] == '+' || text.at[0] == '-')) {
        wide.negative = text.at[0] == '-';
        i = 1;
        if (text.length == 1) wide.valid = false;
    }
    for (; i < text.length; i++) {
        uint32_t digit = digit_value((uint8_t)text.at[i]);
        if (digit >= radix) {
            wide.valid = false;
            break;
        }
        unsigned __int128 limit = ((unsigned __int128)-1 - digit) / radix;
        if (wide.magnitude > limit)
            wide.overflow = true;
        else
            wide.magnitude = wide.magnitude * radix + digit;
    }
    return wide;
}

static bool fits_i64(struct wide_int wide) {
    if (!wide.valid || wide.overflow) return false;
    unsigned __int128 bound =
        wide.negative ? ((unsigned __int128)1 << 63) : (((unsigned __int128)1 << 63) - 1);
    return wide.magnitude <= bound;
}

static bool fits_u64(struct wide_int wide) {
    return wide.valid && !wide.overflow && !wide.negative && wide.magnitude <= (unsigned __int128)UINT64_MAX;
}

static bool fits_i128(struct wide_int wide) {
    if (!wide.valid || wide.overflow) return false;
    unsigned __int128 bound =
        wide.negative ? ((unsigned __int128)1 << 127) : (((unsigned __int128)1 << 127) - 1);
    return wide.magnitude <= bound;
}

static bool fits_u128(struct wide_int wide) {
    return wide.valid && !wide.overflow && !wide.negative;
}

// The decimal text of a number as `{}` writes an integer.
static struct slice wide_text(struct wide_int wide) {
    struct builder b = {};
    char digits[40];
    uint32_t count = 0;
    unsigned __int128 rest = wide.magnitude;
    do {
        digits[sizeof digits - 1 - count++] = (char)('0' + (int)(rest % 10));
        rest /= 10;
    } while (rest);
    if (wide.negative) put_text(&b, "-");
    put(&b, (struct slice){digits + sizeof digits - count, count});
    return built(&b);
}

// The crate's integer conversion: an i64, else a u64 (which the visitor of `Value` refuses), else an i128 or a
// u128 (which it refuses too), else an overflow.
static void check_integer(struct toml_problems *problems, const struct doc_value *value) {
    struct wide_int wide = read_wide(value->text, value->radix);
    struct toml_problem problem = {.has_span = true, .start = value->start, .end = value->end};
    if (fits_i64(wide)) return;
    if (fits_u64(wide)) {
        problem.description = TEXT("u64 value was too large");
    } else if (fits_i128(wide)) {
        problem.description =
            format("invalid type: integer `{}` as i128, expected any valid TOML value", wide_text(wide));
    } else if (fits_u128(wide)) {
        problem.description =
            format("invalid type: integer `{}` as u128, expected any valid TOML value", wide_text(wide));
    } else {
        problem.description = TEXT("integer number overflowed");
    }
    toml_report(problems, problem);
}

// A float's value, or the crate's failure to read it: an infinity that is not spelled as one.
static double float_value(struct slice text, bool *ok) {
    char *terminated = slice_c(text);
    char *end = nullptr;
    double value = strtod(terminated, &end);
    *ok = end != terminated && *end == '\0';
    return value;
}

static void check_float(struct toml_problems *problems, const struct doc_value *value) {
    bool ok = false;
    double number = float_value(value->text, &ok);
    if (ok && !(isinf(number) && !slice_contains(value->text, TEXT("inf")))) return;
    toml_report(problems, (struct toml_problem){.description = TEXT("floating-point number overflowed"),
                                                .has_span = true,
                                                .start = value->start,
                                                .end = value->end});
}

static void check_value(struct toml_problems *problems, const struct doc_value *value);

// The crate's `Value` visitor reads a nested table whose first key is the datetime field as a date: the value of
// that key must be a string that parses, and the other keys are not read.
#define DATETIME_FIELD "$__toml_private_datetime"

static bool is_datetime_table(const struct doc_table *table) {
    return table->members.count && slice_is(table->members.at[0].key, DATETIME_FIELD);
}

static void report_datetime_field(struct toml_problems *problems, struct slice description,
                                  const struct doc_value *value) {
    toml_report(problems,
                (struct toml_problem){
                    .description = description, .has_span = true, .start = value->start, .end = value->end});
}

static void check_datetime_field(struct toml_problems *problems, const struct doc_value *value) {
    struct builder b = {};
    switch (value->kind) {
    case DOC_STRING: {
        struct toml_date date = {};
        struct slice error = {};
        if (!toml_date_read(value->text, &date, &error)) report_datetime_field(problems, error, value);
        return;
    }
    case DOC_INTEGER: {
        struct wide_int wide = read_wide(value->text, value->radix);
        if (fits_i64(wide) || fits_u64(wide)) {
            report_datetime_field(
                problems,
                format("invalid type: integer `{}`, expected string containing a datetime", wide_text(wide)),
                value);
        } else if (fits_i128(wide)) {
            report_datetime_field(
                problems,
                format("invalid type: integer `{}` as i128, expected string containing a datetime",
                       wide_text(wide)),
                value);
        } else if (fits_u128(wide)) {
            report_datetime_field(
                problems,
                format("invalid type: integer `{}` as u128, expected string containing a datetime",
                       wide_text(wide)),
                value);
        } else {
            report_datetime_field(problems, TEXT("integer number overflowed"), value);
        }
        return;
    }
    case DOC_FLOAT: {
        bool ok = false;
        double number = float_value(value->text, &ok);
        if (!ok || (isinf(number) && !slice_contains(value->text, TEXT("inf")))) {
            report_datetime_field(problems, TEXT("floating-point number overflowed"), value);
            return;
        }
        put_text(&b, "invalid type: floating point `");
        put_f64(&b, number);
        put_text(&b, "`, expected string containing a datetime");
        report_datetime_field(problems, built(&b), value);
        return;
    }
    case DOC_BOOLEAN:
        report_datetime_field(
            problems,
            format("invalid type: boolean `{}`, expected string containing a datetime", value->boolean),
            value);
        return;
    case DOC_DATETIME:
    case DOC_TABLE:
        report_datetime_field(problems, TEXT("invalid type: map, expected string containing a datetime"),
                              value);
        return;
    case DOC_ARRAY:
        report_datetime_field(problems, TEXT("invalid type: sequence, expected string containing a datetime"),
                              value);
        return;
    }
}

static void check_table(struct toml_problems *problems, const struct doc_table *table) {
    for (uint32_t i = 0; i < table->members.count; i++)
        check_value(problems, table->members.at[i].value.value);
}

static void check_value(struct toml_problems *problems, const struct doc_value *value) {
    switch (value->kind) {
    case DOC_INTEGER: check_integer(problems, value); return;
    case DOC_FLOAT: check_float(problems, value); return;
    case DOC_ARRAY:
        for (uint32_t i = 0; i < value->items.count; i++)
            check_value(problems, value->items.at[i]);
        return;
    case DOC_TABLE:
        if (is_datetime_table(value->table)) {
            check_datetime_field(problems, value->table->members.at[0].value.value);
            return;
        }
        check_table(problems, value->table);
        return;
    case DOC_STRING:
    case DOC_BOOLEAN:
    case DOC_DATETIME: return;
    }
}

// ---- The results ----------------------------------------------------------------------------------------------

// Reads the document: the problems of the events, of the document and of the values, the first one stopping the
// result with its place and message. On success the root table is in `root`.
static bool read_tree(struct slice document, struct doc_table **root, struct slice *error) {
    struct toml_problems problems = {};
    struct reader r = {.document = document, .problems = &problems};
    struct toml_event_list events = toml_document_events(document, &problems);
    r.events = events.at;
    r.count = events.count;
    struct doc_table *table = read_document(&r);
    if (!problems.any) check_table(&problems, table);
    if (problems.any) {
        *error = toml_error_text(document, problems.first.has_span, problems.first.start, problems.first.end,
                                 toml_problem_message(&problems.first));
        return false;
    }
    *root = table;
    return true;
}

static struct json json_of_value(const struct doc_value *value);

// A date as the crate's `Value::Datetime`: an object whose one member holds the date's text.
static struct json json_of_date(const struct toml_date *date) {
    struct builder b = {};
    toml_date_put(&b, date);
    return OBJECT({TEXT("$__toml_private_datetime"), json_text(built(&b))});
}

// The value of a table whose first key is the datetime field: the date that its string gives (checked before).
static struct json json_of_datetime_field(const struct doc_value *value) {
    struct toml_date date = {};
    struct slice error = {};
    toml_date_read(value->text, &date, &error);
    return json_of_date(&date);
}

static struct json json_of_table(const struct doc_table *table) {
    struct json object = json_object();
    for (uint32_t i = 0; i < table->members.count; i++) {
        const struct doc_members_entry *entry = &table->members.at[i];
        json_set(&object, entry->key, json_of_value(entry->value.value));
    }
    return object;
}

static struct json json_of_value(const struct doc_value *value) {
    switch (value->kind) {
    case DOC_STRING: return json_text(value->text);
    case DOC_BOOLEAN: return json_bool(value->boolean);
    case DOC_INTEGER: {
        struct wide_int wide = read_wide(value->text, value->radix);
        __int128 signed_value = wide.negative ? -(__int128)wide.magnitude : (__int128)wide.magnitude;
        return json_i64((int64_t)signed_value);
    }
    case DOC_FLOAT: {
        bool ok = false;
        return (struct json){.kind = JSON_DOUBLE, .number = float_value(value->text, &ok)};
    }
    case DOC_DATETIME: return json_of_date(&value->date);
    case DOC_ARRAY: {
        struct json *items = allocate(sizeof *items * (value->items.count + 1));
        for (uint32_t i = 0; i < value->items.count; i++)
            items[i] = json_of_value(value->items.at[i]);
        return (struct json){.kind = JSON_ARRAY, .array = {items, value->items.count, value->items.count}};
    }
    case DOC_TABLE:
        if (is_datetime_table(value->table))
            return json_of_datetime_field(value->table->members.at[0].value.value);
        return json_of_table(value->table);
    }
    return json_null();
}

static int member_order(const void *a, const void *b) {
    const struct toml_member *x = a;
    const struct toml_member *y = b;
    return (x->key_start > y->key_start) - (x->key_start < y->key_start);
}

static struct toml_node node_of(const struct doc_value *value);

// The document's table as a node whose members are in the order of their keys in the document.
static struct toml_node node_of_table(const struct doc_table *table, uint32_t start, uint32_t end) {
    struct toml_node node = {.start = start, .end = end, .is_table = true};
    node.members = allocate(sizeof *node.members * (table->members.count + 1));
    node.count = table->members.count;
    node.room = node.count;
    for (uint32_t i = 0; i < node.count; i++) {
        const struct doc_members_entry *entry = &table->members.at[i];
        struct toml_member *member = &node.members[i];
        member->key = entry->key;
        member->key_start = entry->value.key_start;
        member->key_end = entry->value.key_end;
        member->value = node_of(entry->value.value);
    }
    sort(node.members, node.count, sizeof *node.members, member_order);
    return node;
}

static struct toml_node node_of(const struct doc_value *value) {
    struct toml_node node = {.start = value->start, .end = value->end};
    if (value->kind == DOC_TABLE && !is_datetime_table(value->table))
        return node_of_table(value->table, value->start, value->end);
    if (value->kind == DOC_ARRAY) {
        node.is_array = true;
        node.items = allocate(sizeof *node.items * (value->items.count + 1));
        node.count = value->items.count;
        node.room = node.count;
        for (uint32_t i = 0; i < node.count; i++)
            node.items[i] = node_of(value->items.at[i]);
        return node;
    }
    node.value = json_of_value(value);
    return node;
}

bool toml_read(struct slice document, struct toml_node *out, struct slice *error) {
    struct doc_table *root = nullptr;
    if (!read_tree(document, &root, error)) return false;
    *out = node_of_table(root, 0, document.length);
    return true;
}

bool toml_parse(struct slice text, struct json *out, struct slice *error) {
    struct doc_table *root = nullptr;
    if (!read_tree(text, &root, error)) return false;
    *out = json_of_table(root);
    return true;
}
