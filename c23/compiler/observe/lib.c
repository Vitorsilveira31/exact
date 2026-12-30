// plan/observe/src/lib.rs
#include "observe.h"
#include "../base/file.h"

enum : size_t { OBSERVE_MAX_TYPE_DEPTH = 64 };

static struct slice_option observe_shape_prefix(const struct plan *plan, uint32_t ty);
static bool observe_reader_eat(struct observe_reader *self, struct slice word);
static struct size_option observe_reader_depth_limit(struct observe_reader *self);

// lib.rs:27-46
void observe_quote_json(struct slice text, struct builder *out) {
    put_byte(out, '"');
    for (uint32_t i = 0; i < text.length;) {
        uint32_t c = next_code_point(text, &i);
        switch (c) {
        case '"':
            put(out, TEXT("\\\""));
            break;
        case '\\':
            put(out, TEXT("\\\\"));
            break;
        case '\n':
            put(out, TEXT("\\n"));
            break;
        case '\r':
            put(out, TEXT("\\r"));
            break;
        case '\t':
            put(out, TEXT("\\t"));
            break;
        case '\b':
            put(out, TEXT("\\b"));
            break;
        case '\f':
            put(out, TEXT("\\f"));
            break;
        default:
            if (c < 0x20)
                put_format(out, "\\u{:04x}", c);
            else
                put_code_point(out, c);
            break;
        }
    }
    put_byte(out, '"');
}

// lib.rs:49-73
void observe_encode(const struct plan_value *v, struct builder *out) {
    switch (v->kind) {
    case PLAN_VALUE_NUMBER:
        if (isnan(v->number))
            put(out, TEXT("\"NaN\""));
        else if (isinf(v->number))
            put(out, v->number > 0.0 ? TEXT("\"Infinity\"") : TEXT("\"-Infinity\""));
        else
            shortest_push_to((struct shortest){v->number}, out);
        break;
    case PLAN_VALUE_BOOL:
        put(out, v->bool_ ? TEXT("true") : TEXT("false"));
        break;
    case PLAN_VALUE_STR:
        observe_quote_json(plan_value_text(v), out);
        break;
    case PLAN_VALUE_UNIT:
        put(out, TEXT("null"));
        break;
    case PLAN_VALUE_OPTION:
        if (v->option)
            observe_encode(v->option, out);
        else
            put(out, TEXT("null"));
        break;
    case PLAN_VALUE_LIST:
    case PLAN_VALUE_RECORD: {
        struct plan_value_list items = v->kind == PLAN_VALUE_LIST ? v->list : v->record;
        put_byte(out, '[');
        for (uint32_t i = 0; i < items.count; i++) {
            if (i)
                put_byte(out, ',');
            observe_encode(&items.at[i], out);
        }
        put_byte(out, ']');
        break;
    }
    }
}

// The text of `observe_record_shape`: a record as its fields in order, then the element type.
static void observe_write_shape(const struct plan *plan, uint32_t ty, struct builder *out) {
    const struct types_row row = *plan_type(plan, ty);
    switch (row.kind) {
    case TYPE_KIND_RECORD:
        put_byte(out, '{');
        for (uint32_t id = row.fields.start; id < row.fields.start + row.fields.len; id++) {
            const struct fields_row *field = plan_field(plan, id);
            put(out, plan_str(plan, field->name));
            put_byte(out, ':');
            observe_write_shape(plan, field->ty, out);
            put_byte(out, ',');
        }
        put_byte(out, '}');
        break;
    case TYPE_KIND_NUMBER:
        put_byte(out, 'n');
        break;
    case TYPE_KIND_BOOL:
        put_byte(out, 'b');
        break;
    case TYPE_KIND_STRING:
        put_byte(out, 's');
        break;
    case TYPE_KIND_OPTION:
        put_byte(out, '?');
        break;
    default:
        put_byte(out, '*');
        break;
    }
    if (row.elem.some)
        observe_write_shape(plan, row.elem.value, out);
}

// lib.rs:78-106
// The names and types of the fields in every record that `ty` holds, as text, or `None` when it
// holds none. A record is kept as its fields in order, so a value is read back only under the
// shape it was kept under.
struct slice_option observe_record_shape(const struct plan *plan, uint32_t ty) {
    struct builder shape = {};
    observe_write_shape(plan, ty, &shape);
    struct slice text = built(&shape);
    if (!slice_contains(text, TEXT("{")))
        return (struct slice_option){};
    return (struct slice_option){true, text};
}

// lib.rs:109-114
// What comes before a kept value that holds a record. A `]` ends it.
static struct slice_option observe_shape_prefix(const struct plan *plan, uint32_t ty) {
    struct slice_option shape = observe_record_shape(plan, ty);
    if (!shape.some)
        return (struct slice_option){};
    struct builder prefix = {};
    put_byte(&prefix, '[');
    observe_quote_json(shape.value, &prefix);
    put_byte(&prefix, ',');
    return (struct slice_option){true, built(&prefix)};
}

// lib.rs:117-125
struct slice_option observe_save(const struct plan *plan, uint32_t ty, const struct plan_value *value) {
    struct slice_option prefix = observe_shape_prefix(plan, ty);
    struct builder text = {};
    if (prefix.some)
        put(&text, prefix.value);
    observe_encode(value, &text);
    if (prefix.some)
        put_byte(&text, ']');
    struct slice saved = built(&text);
    if (saved.length > PERSIST_LIMIT)
        return (struct slice_option){};
    return (struct slice_option){true, saved};
}

// lib.rs:128-131
struct slice observe_not_saved(struct slice name) {
    return format(
        "Exact did not save {}. The next start reads the last saved value. Keep its JSON within {} KiB.",
        name, PERSIST_LIMIT / 1024);
}

// lib.rs:134-143
struct plan_value_option observe_restore(const struct plan *plan, uint32_t ty, struct u8_list text) {
    if (text.count > PERSIST_LIMIT)
        return (struct plan_value_option){};
    struct slice body = text_of_bytes(text);
    struct slice_option prefix = observe_shape_prefix(plan, ty);
    if (prefix.some) {
        struct slice rest = {};
        if (!slice_strip_prefix(body, prefix.value, &rest))
            return (struct plan_value_option){};
        if (!slice_strip_suffix(rest, TEXT("]"), &body))
            return (struct plan_value_option){};
    }
    struct plan_value_option value = observe_decode(plan, ty, bytes_of_text(body));
    if (value.some && !plan_value_conforms(&value.value, plan, ty))
        return (struct plan_value_option){};
    return value;
}

// lib.rs:147-160
struct plan_value_option observe_restore_state(const struct plan *plan, uint32_t id, struct u8_list text,
                                               void (*log)(void *context, struct slice), void *context) {
    const struct slots_row *slot = plan_slot(plan, id);
    struct plan_value_option value = observe_restore(plan, slot->ty, text);
    if (!value.some) {
        struct slice name = plan_str(plan, slot->name);
        (log)(context,
              format(
                  "Exact did not read {}, so the state starts from its declared value. What was saved is too "
                  "long or does not fit the state's type.",
                  name));
    }
    return value;
}

// lib.rs:163-172
struct plan_value_option observe_decode(const struct plan *plan, uint32_t ty, struct u8_list text) {
    struct observe_reader r = {text, 0, {}};
    struct plan_value_option v = observe_reader_value(&r, plan, ty, 0);
    if (!v.some)
        return (struct plan_value_option){};
    observe_reader_space(&r);
    if (r.at != r.b.count)
        return (struct plan_value_option){};
    return v;
}

// The bytes from the reader's position on, as text.
static struct slice observe_reader_rest(const struct observe_reader *self) {
    return (struct slice){(const char *)self->b.at + self->at, (uint32_t)(self->b.count - self->at)};
}

// lib.rs:269-273
void observe_reader_space(struct observe_reader *self) {
    while (self->at < self->b.count && is_ascii_space(self->b.at[self->at]))
        self->at++;
}

// lib.rs:275-282
static bool observe_reader_eat(struct observe_reader *self, struct slice word) {
    observe_reader_space(self);
    bool hit = slice_starts(observe_reader_rest(self), word);
    if (hit)
        self->at += word.length;
    return hit;
}

// lib.rs:284-290
static struct size_option observe_reader_depth_limit(struct observe_reader *self) {
    if (!self->observed.some)
        return (struct size_option){true, OBSERVE_MAX_TYPE_DEPTH};
    if (!self->observed.value.remaining)
        return (struct size_option){};
    self->observed.value.remaining--;
    return (struct size_option){true, 32};
}

// lib.rs:292-294
bool observe_reader_observes(const struct observe_reader *self) {
    return self->observed.some;
}

// lib.rs:296-301
struct slice_option observe_reader_tail(const struct observe_reader *self) {
    size_t from = self->at + 1;
    if (self->observed.some) {
        struct slice text = self->observed.value.text;
        if (from > text.length || (from < text.length && ((unsigned char)text.at[from] & 0xC0) == 0x80))
            return (struct slice_option){};
        return (struct slice_option){true, {text.at + from, (uint32_t)(text.length - from)}};
    }
    if (from > self->b.count)
        return (struct slice_option){};
    struct slice rest = {(const char *)self->b.at + from, (uint32_t)(self->b.count - from)};
    if (!text_is_utf8(rest))
        return (struct slice_option){};
    return (struct slice_option){true, rest};
}

// lib.rs:303-356
struct plan_value_option observe_reader_value(struct observe_reader *self, const struct plan *plan,
                                              uint32_t ty, size_t depth) {
    struct size_option limit = observe_reader_depth_limit(self);
    if (!limit.some || depth > limit.value)
        return (struct plan_value_option){};
    const struct types_row t = *plan_type(plan, ty);
    switch (t.kind) {
    case TYPE_KIND_NUMBER: {
        struct slice_option s = observe_reader_string(self);
        if (s.some) {
            if (slice_is(s.value, "NaN"))
                return (struct plan_value_option){true, {PLAN_VALUE_NUMBER, .number = NAN}};
            if (slice_is(s.value, "Infinity"))
                return (struct plan_value_option){true, {PLAN_VALUE_NUMBER, .number = INFINITY}};
            if (slice_is(s.value, "-Infinity"))
                return (struct plan_value_option){true, {PLAN_VALUE_NUMBER, .number = -INFINITY}};
            return (struct plan_value_option){};
        }
        struct f64_option n = observe_reader_number(self);
        if (!n.some)
            return (struct plan_value_option){};
        return (struct plan_value_option){true, {PLAN_VALUE_NUMBER, .number = n.value}};
    }
    case TYPE_KIND_RECORD:
        return observe_reader_special(self, plan, ty, depth);
    case TYPE_KIND_STRING: {
        if (observe_reader_observes(self))
            return observe_reader_special(self, plan, ty, depth);
        struct slice_option s = observe_reader_string(self);
        if (!s.some)
            return (struct plan_value_option){};
        return (struct plan_value_option){true, plan_value_str(s.value)};
    }
    case TYPE_KIND_BOOL:
        if (observe_reader_eat(self, TEXT("true")))
            return (struct plan_value_option){true, {PLAN_VALUE_BOOL, .bool_ = true}};
        if (observe_reader_eat(self, TEXT("false")))
            return (struct plan_value_option){true, {PLAN_VALUE_BOOL, .bool_ = false}};
        return (struct plan_value_option){};
    case TYPE_KIND_OPTION: {
        if (observe_reader_eat(self, TEXT("null")))
            return (struct plan_value_option){true, {PLAN_VALUE_OPTION, .option = nullptr}};
        if (!t.elem.some)
            return (struct plan_value_option){};
        struct plan_value_option inner = observe_reader_value(self, plan, t.elem.value, depth + 1);
        if (!inner.some)
            return (struct plan_value_option){};
        return (struct plan_value_option){true, {PLAN_VALUE_OPTION, .option = BOX(inner.value)}};
    }
    case TYPE_KIND_LIST: {
        if (!t.elem.some)
            return (struct plan_value_option){};
        uint32_t elem = t.elem.value;
        if (!observe_reader_eat(self, TEXT("[")))
            return (struct plan_value_option){};
        struct plan_value_list items = {};
        if (!observe_reader_eat(self, TEXT("]"))) {
            for (;;) {
                struct plan_value_option item = observe_reader_value(self, plan, elem, depth + 1);
                if (!item.some)
                    return (struct plan_value_option){};
                PUSH(&items, item.value);
                if (observe_reader_eat(self, TEXT("]")))
                    break;
                if (!observe_reader_eat(self, TEXT(",")))
                    return (struct plan_value_option){};
            }
        }
        if (observe_reader_observes(self)) {
            struct u32_option maximum = plan_list_maximum(plan, ty);
            if (maximum.some && items.count > maximum.value)
                return (struct plan_value_option){};
        }
        return (struct plan_value_option){true, plan_value_list(items)};
    }
    default:
        return (struct plan_value_option){};
    }
}

// lib.rs:358-375
struct plan_value_option observe_reader_special(struct observe_reader *self, const struct plan *plan,
                                                uint32_t ty, size_t depth) {
    const struct types_row shape = *plan_type(plan, ty);
    if (shape.kind == TYPE_KIND_STRING) {
        struct slice_option s = observe_reader_string(self);
        if (!s.some)
            return (struct plan_value_option){};
        struct plan_value value = plan_value_str(s.value);
        if (!plan_value_conforms(&value, plan, ty))
            return (struct plan_value_option){};
        return (struct plan_value_option){true, value};
    }
    if (!observe_reader_eat(self, TEXT("[")))
        return (struct plan_value_option){};
    struct plan_value_list values = {};
    for (uint32_t i = 0; i < shape.fields.len; i++) {
        if (values.count && !observe_reader_eat(self, TEXT(",")))
            return (struct plan_value_option){};
        struct plan_value_option field =
            observe_reader_value(self, plan, plan_field(plan, shape.fields.start + i)->ty, depth + 1);
        if (!field.some)
            return (struct plan_value_option){};
        PUSH(&values, field.value);
    }
    if (!observe_reader_eat(self, TEXT("]")))
        return (struct plan_value_option){};
    return (struct plan_value_option){true, plan_value_record(values)};
}

// lib.rs:377-394
struct f64_option observe_reader_number(struct observe_reader *self) {
    observe_reader_space(self);
    size_t start = self->at;
    while (self->at < self->b.count) {
        uint8_t c = self->b.at[self->at];
        if (!(is_ascii_digit(c) || c == '-' || c == '+' || c == '.' || c == 'e' || c == 'E'))
            break;
        self->at++;
    }
    struct slice text = {(const char *)self->b.at + start, (uint32_t)(self->at - start)};
    struct parse_float_error error = {};
    double n = 0;
    if (!num_parse_f64(text, &n, &error))
        return (struct f64_option){};
    uint32_t sign = 0;
    while (sign < text.length && text.at[sign] == '-')
        sign++;
    bool starts_digit = sign < text.length && is_ascii_digit((unsigned char)text.at[sign]);
    if (!isfinite(n) || !starts_digit)
        return (struct f64_option){};
    return (struct f64_option){true, n};
}

// lib.rs:396-427
struct slice_option observe_reader_string(struct observe_reader *self) {
    observe_reader_space(self);
    if (self->at >= self->b.count || self->b.at[self->at] != '"')
        return (struct slice_option){};
    struct slice_option tail = observe_reader_tail(self);
    if (!tail.some)
        return (struct slice_option){};
    struct slice rest = tail.value;
    struct builder out = {};
    uint32_t i = 0;
    while (i < rest.length) {
        uint32_t start = i;
        uint32_t c = next_code_point(rest, &i);
        if (c == '"') {
            self->at += 1 + start + 1;
            return (struct slice_option){true, built(&out)};
        }
        if (c == '\\') {
            if (i >= rest.length)
                return (struct slice_option){};
            uint32_t escape = next_code_point(rest, &i);
            switch (escape) {
            case 'n':
                put_code_point(&out, '\n');
                break;
            case 't':
                put_code_point(&out, '\t');
                break;
            case 'r':
                put_code_point(&out, '\r');
                break;
            case 'b':
                put_code_point(&out, '\b');
                break;
            case 'f':
                put_code_point(&out, '\f');
                break;
            case 'u': {
                // The escape reads at most ten characters, and they are ASCII when it succeeds.
                uint32_t codes[10] = {};
                uint32_t codes_count = 0;
                uint32_t at = i;
                while (codes_count < 10 && at < rest.length)
                    codes[codes_count++] = next_code_point(rest, &at);
                struct scalar_option decoded =
                    value_json_unicode_escape((struct scalar_list){codes, codes_count, 10});
                if (!decoded.some)
                    return (struct slice_option){};
                i += decoded.value >= 0x10000 ? 10 : 4;
                put_code_point(&out, decoded.value);
                break;
            }
            case '"':
            case '\\':
            case '/':
                put_code_point(&out, escape);
                break;
            default:
                return (struct slice_option){};
            }
            continue;
        }
        if (c < 0x20)
            return (struct slice_option){};
        put_code_point(&out, c);
    }
    return (struct slice_option){};
}
