// engine/core-data/src/host_facts.rs
#include "core-data.h"

enum : size_t { HOST_FACTS_MAX_JSON_DEPTH = 32 };

static struct slice_option_option json_reader_str_span(bool collect, struct json_reader *self);

// A field of an object, by index in its type's fields, with the value of the host's `linked` flag.
struct linked_field {
    bool some;
    size_t index;
    bool value;
};

// The digits of a number: its first 16 significant digits as an integer, and how many were read.
struct number_digits {
    uint64_t sig;
    size_t digits;
};

static struct plan_value keep_some(void *context) {
    return plan_value_some(*(struct plan_value *)context);
}

static struct plan_value keep_str(void *context) {
    return plan_value_str(*(struct slice *)context);
}

// Whether field `i` of `fields` has the name `key`.
static bool field_named(const struct plan *plan, struct fields_range fields, size_t i, struct slice key) {
    return slice_equal(plan_str(plan, plan_field(plan, fields.start + i)->name), key);
}

// The index of the field named `key`. The search tries the field after the last one found first,
// because keys in JSON mostly come in the order of the fields. Sets `hint` past the field found.
static bool json_reader_find_field(const struct plan *plan, struct fields_range fields, struct slice key,
                                   size_t *hint, size_t *index) {
    size_t at = *hint;
    if (at >= fields.len || !field_named(plan, fields, at, key)) {
        at = 0;
        while (at < fields.len && !field_named(plan, fields, at, key))
            at++;
        if (at == fields.len)
            return false;
    }
    *hint = at + 1;
    *index = at;
    return true;
}

static bool keys_has(const struct slice *keys, size_t count, struct slice key) {
    for (size_t i = 0; i < count; i++)
        if (slice_equal(keys[i], key))
            return true;
    return false;
}

static void number_push(struct number_digits *d, uint8_t c, bool skip_zero) {
    if (skip_zero && d->digits == 0 && c == '0')
        return;
    if (d->digits < 16)
        d->sig = d->sig * 10 + (c - '0');
    d->digits++;
}

// Whether the next byte is a digit, and what it is.
static bool json_reader_peek_digit(const struct json_reader *self, uint8_t *c) {
    struct u8_option p = json_reader_peek(self);
    *c = p.value;
    return p.some && is_ascii_digit(p.value);
}

// host_facts.rs:414-449
struct plan_value_option json_reader_value(struct json_reader *self, struct u32_option ty, size_t json_depth,
                                           size_t type_depth) {
    if (json_depth > HOST_FACTS_MAX_JSON_DEPTH || type_depth > HOST_FACTS_MAX_JSON_DEPTH)
        return (struct plan_value_option){};
    json_reader_ws(self);
    const struct types_row *row = ty.some ? plan_type(self->plan, ty.value) : nullptr;
    struct u8_option peek = json_reader_peek(self);
    if (!peek.some)
        return (struct plan_value_option){};
    uint8_t c = peek.value;
    bool is_option = row && row->kind == TYPE_KIND_OPTION;
    if (is_option && c == 'n') {
        if (!json_reader_lit(self, bytes_of_text(TEXT("null"))))
            return (struct plan_value_option){};
        return (struct plan_value_option){true, PLAN_VALUE_NONE};
    }
    if (is_option) {
        if (!row->elem.some)
            return (struct plan_value_option){};
        struct plan_value_option v = json_reader_value(self, row->elem, json_depth, type_depth + 1);
        if (!v.some)
            return (struct plan_value_option){};
        return (struct plan_value_option){true, json_reader_keep(self, keep_some, &v.value)};
    }
    if ((!row || row->kind == TYPE_KIND_RECORD) && c == '{')
        return json_reader_object(self, ty, json_depth, type_depth);
    if ((!row || row->kind == TYPE_KIND_LIST) && c == '[')
        return json_reader_array(self, ty, json_depth, type_depth);
    if (row && row->kind == TYPE_KIND_STRING && c == '"' && (self->build || row->fields.len)) {
        struct slice_option_option quoted = json_reader_str_span(true, self);
        if (!quoted.some)
            return (struct plan_value_option){};
        struct slice s = quoted.value.some ? quoted.value.value : self->scratch;
        bool ok = row->fields.len == 0;
        for (uint32_t i = 0; !ok && i < row->fields.len; i++)
            ok = field_named(self->plan, row->fields, i, s);
        if (!ok)
            return (struct plan_value_option){};
        return (struct plan_value_option){true, json_reader_keep(self, keep_str, &s)};
    }
    if ((!row || row->kind == TYPE_KIND_STRING) && c == '"') {
        if (!json_reader_str_span(false, self).some)
            return (struct plan_value_option){};
        return (struct plan_value_option){true, plan_value_default()};
    }
    if ((!row || row->kind == TYPE_KIND_NUMBER) && (c == '-' || is_ascii_digit(c))) {
        struct f64_option n = json_reader_number(self);
        if (!n.some)
            return (struct plan_value_option){};
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_NUMBER, .number = n.value}};
    }
    if ((!row || row->kind == TYPE_KIND_BOOL) && c == 't') {
        if (!json_reader_lit(self, bytes_of_text(TEXT("true"))))
            return (struct plan_value_option){};
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_BOOL, .bool_ = true}};
    }
    if ((!row || row->kind == TYPE_KIND_BOOL) && c == 'f') {
        if (!json_reader_lit(self, bytes_of_text(TEXT("false"))))
            return (struct plan_value_option){};
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_BOOL, .bool_ = false}};
    }
    if ((!row || row->kind == TYPE_KIND_UNIT) && c == 'n') {
        if (!json_reader_lit(self, bytes_of_text(TEXT("null"))))
            return (struct plan_value_option){};
        return (struct plan_value_option){true, plan_value_default()};
    }
    return (struct plan_value_option){};
}

// host_facts.rs:450-489
struct plan_value_option json_reader_array(struct json_reader *self, struct u32_option ty, size_t json_depth,
                                           size_t type_depth) {
    uint32_t base = self->items.count;
    struct u32_option elem = {};
    if (ty.some) {
        elem = plan_type(self->plan, ty.value)->elem;
        if (!elem.some)
            return (struct plan_value_option){};
    }
    self->at++;
    json_reader_ws(self);
    size_t count = 0;
    struct u8_option peek = json_reader_peek(self);
    if (peek.some && peek.value == ']') {
        self->at++;
    } else {
        for (;;) {
            struct plan_value_option v = json_reader_value(self, elem, json_depth + 1, type_depth + 1);
            if (!v.some)
                return (struct plan_value_option){};
            count++;
            if (self->build && ty.some)
                PUSH(&self->items, v.value);
            struct bool_option more = json_reader_more(self, ']');
            if (!more.some)
                return (struct plan_value_option){};
            if (!more.value)
                break;
        }
    }
    if (!ty.some)
        return (struct plan_value_option){true, plan_value_default()};
    if (plan_list_length_violation(self->plan, ty.value, count).some)
        return (struct plan_value_option){};
    if (!self->build)
        return (struct plan_value_option){true, plan_value_default()};
    struct plan_value_list items = COPY(SUBLIST(self->items, base, self->items.count));
    self->items.count = base;
    return (struct plan_value_option){true, plan_value_list(items)};
}

// host_facts.rs:490-598
struct plan_value_option json_reader_object(struct json_reader *self, struct u32_option ty, size_t json_depth,
                                            size_t type_depth) {
    uint32_t base = self->items.count;
    struct fields_range fields = {};
    if (ty.some)
        fields = plan_type(self->plan, ty.value)->fields;
    if (self->build)
        for (uint32_t i = 0; i < fields.len; i++)
            PUSH(&self->items, plan_value_default());
    struct linked_field linked = {};
    if (self->linked.some && json_depth == 0) {
        size_t linked_hint = 0, index;
        if (json_reader_find_field(self->plan, fields, TEXT("linked"), &linked_hint, &index))
            linked = (struct linked_field){true, index, self->linked.value};
    }
    if (linked.some) {
        if (plan_type(self->plan, plan_field(self->plan, fields.start + linked.index)->ty)->kind
            != TYPE_KIND_BOOL)
            return (struct plan_value_option){};
        if (self->build)
            self->items.at[base + linked.index] =
                (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = linked.value};
    }
    // Keep up to eight borrowed keys outside the field mask before spilling.
    uint64_t mask = 0;
    struct slice small[8] = {};
    size_t small_len = 0;
    struct slice_set extras = {};
    size_t seen = linked.some;
    size_t hint = 0;
    self->at++;
    json_reader_ws(self);
    struct u8_option peek = json_reader_peek(self);
    if (peek.some && peek.value == '}') {
        self->at++;
    } else {
        for (;;) {
            json_reader_ws(self);
            struct slice_option_option quoted = json_reader_str_span(true, self);
            if (!quoted.some)
                return (struct plan_value_option){};
            struct slice_option span = quoted.value;
            json_reader_ws(self);
            if (!json_reader_lit(self, bytes_of_text(TEXT(":"))))
                return (struct plan_value_option){};
            struct slice key = span.some ? span.value : self->scratch;
            size_t index = 0;
            bool matched = json_reader_find_field(self->plan, fields, key, &hint, &index);
            if (matched && index < 64) {
                if (mask & (1ull << index))
                    return (struct plan_value_option){};
                mask |= 1ull << index;
            } else if (span.some && extras.count == 0 && small_len < 8) {
                if (keys_has(small, small_len, span.value))
                    return (struct plan_value_option){};
                small[small_len++] = span.value;
            } else {
                for (size_t i = 0; i < small_len; i++)
                    slice_set_add(&extras, small[i]);
                small_len = 0;
                if (!slice_set_add(&extras, key))
                    return (struct plan_value_option){};
            }
            if (matched && (!linked.some || linked.index != index)) {
                seen++;
                struct plan_value_option value = json_reader_value(
                    self, (struct u32_option){true, plan_field(self->plan, fields.start + index)->ty},
                    json_depth + 1, type_depth + 1);
                if (!value.some)
                    return (struct plan_value_option){};
                if (self->build)
                    self->items.at[base + index] = value.value;
            } else if (!json_reader_value(self, (struct u32_option){}, json_depth + 1, 0).some) {
                return (struct plan_value_option){};
            }
            struct bool_option more = json_reader_more(self, '}');
            if (!more.some)
                return (struct plan_value_option){};
            if (!more.value)
                break;
        }
    }
    if (seen < fields.len && (self->linked.some || type_depth == HOST_FACTS_MAX_JSON_DEPTH))
        return (struct plan_value_option){};
    if (!self->build || !ty.some)
        return (struct plan_value_option){true, plan_value_default()};
    if (seen < fields.len) {
        for (uint32_t i = 0; i < fields.len; i++) {
            const struct fields_row *field = plan_field(self->plan, fields.start + i);
            bool set;
            if (i < 64) {
                set = mask & (1ull << i);
            } else {
                struct slice name = plan_str(self->plan, field->name);
                set = keys_has(small, small_len, name) || slice_set_has(extras, name);
            }
            if (!set) {
                struct plan_value_option zero = core_data_zero(self->plan, field->ty);
                if (!zero.some)
                    return (struct plan_value_option){};
                self->items.at[base + i] = zero.value;
            }
        }
    }
    struct plan_value_list items = COPY(SUBLIST(self->items, base, self->items.count));
    self->items.count = base;
    return (struct plan_value_option){true, plan_value_record(items)};
}

// host_facts.rs:599-601
static struct slice_option_option json_reader_str_span(bool collect, struct json_reader *self) {
    struct builder scratch = {};
    struct slice_option_option span = native_props_json_string(collect, self->text, &self->at, &scratch);
    if (collect && span.some && !span.value.some)
        self->scratch = built(&scratch);
    return span;
}

// host_facts.rs:602-608
bool json_reader_digits(struct json_reader *self) {
    size_t start = self->at;
    uint8_t c;
    while (json_reader_peek_digit(self, &c))
        self->at++;
    return self->at > start;
}

// host_facts.rs:609-661
struct f64_option json_reader_number(struct json_reader *self) {
    static const double POW10[23] = {
        1e0,  1e1,  1e2,  1e3,  1e4,  1e5,  1e6,  1e7,  1e8,  1e9,  1e10, 1e11,
        1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22,
    };
    size_t start = self->at;
    struct u8_option peek = json_reader_peek(self);
    bool neg = peek.some && peek.value == '-';
    self->at += neg;
    struct number_digits d = {};
    struct u8_option first = json_reader_peek(self);
    if (!first.some)
        return (struct f64_option){};
    uint8_t c;
    if (first.value == '0') {
        self->at++;
    } else if (first.value >= '1' && first.value <= '9') {
        while (json_reader_peek_digit(self, &c)) {
            number_push(&d, c, false);
            self->at++;
        }
    } else {
        return (struct f64_option){};
    }
    size_t frac = 0;
    struct u8_option dot = json_reader_peek(self);
    if (dot.some && dot.value == '.') {
        self->at++;
        while (json_reader_peek_digit(self, &c)) {
            number_push(&d, c, true);
            frac++;
            self->at++;
        }
        if (frac == 0)
            return (struct f64_option){};
    }
    struct u8_option e = json_reader_peek(self);
    bool has_exp = e.some && (e.value == 'e' || e.value == 'E');
    if (has_exp) {
        self->at++;
        struct u8_option sign = json_reader_peek(self);
        self->at += sign.some && (sign.value == '+' || sign.value == '-');
        if (!json_reader_digits(self))
            return (struct f64_option){};
    }
    if (!has_exp && d.digits <= 15 && frac < 23) {
        double v = (double)d.sig / POW10[frac];
        return (struct f64_option){true, neg ? -v : v};
    }
    double n;
    if (!slice_f64(slice_range(self->text, (uint32_t)start, (uint32_t)self->at), &n) || !isfinite(n))
        return (struct f64_option){};
    return (struct f64_option){true, n};
}
