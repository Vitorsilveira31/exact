// engine/core-fetch/src/select.rs
#include "core-fetch.h"

enum : size_t { DEPTH = 127 };

static bool select_deep_identical(const struct plan_value *a, const struct plan_value *b);

// The fault of a read that does not fit the plan: `Bad` in the Rust is `MalformedRecord`.
static bool select_bad(struct core_fault *error) {
    *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_RECORD};
    return false;
}

// A string piece that nothing reads.
static bool select_emit_nothing(void *context, struct slice part, struct core_fault *error) {
    (void)context;
    (void)part;
    (void)error;
    return true;
}

static bool select_is_digit(uint8_t c) {
    return c >= '0' && c <= '9';
}

static bool select_peek_is(struct core_http_json_json_u8_list *json, uint8_t a, uint8_t b) {
    struct u8_option next = core_http_json_json_u8_list_peek(json);
    return next.some && (next.value == a || next.value == b);
}

static bool select_peek_digit(struct core_http_json_json_u8_list *json) {
    struct u8_option next = core_http_json_json_u8_list_peek(json);
    return next.some && select_is_digit(next.value);
}

// Appends the next byte to the number lexeme.
static bool select_lexeme_push(struct core_http_json_json_u8_list *json, struct slice *lexeme,
                               struct core_fault *error) {
    uint8_t byte;
    TRY(core_http_json_json_u8_list_next(json, &byte, error));
    struct builder b = {};
    put(&b, *lexeme);
    put_byte(&b, (char)byte);
    *lexeme = built(&b);
    return true;
}

static bool select_lexeme_digits(struct core_http_json_json_u8_list *json, struct slice *lexeme,
                                 struct core_fault *error) {
    if (!select_peek_digit(json))
        return select_bad(error);
    while (select_peek_digit(json))
        TRY(select_lexeme_push(json, lexeme, error));
    return true;
}

// One number lexeme under the JSON number grammar: `bound::lexeme!`.
static bool select_lexeme_scan(struct core_http_json_json_u8_list *json, struct slice *lexeme,
                               struct core_fault *error) {
    *lexeme = (struct slice){};
    if (select_peek_is(json, '-', '-'))
        TRY(select_lexeme_push(json, lexeme, error));
    if (select_peek_is(json, '0', '0')) {
        TRY(select_lexeme_push(json, lexeme, error));
    } else {
        TRY(select_lexeme_digits(json, lexeme, error));
    }
    if (select_peek_is(json, '.', '.')) {
        TRY(select_lexeme_push(json, lexeme, error));
        TRY(select_lexeme_digits(json, lexeme, error));
    }
    if (select_peek_is(json, 'e', 'E')) {
        TRY(select_lexeme_push(json, lexeme, error));
        if (select_peek_is(json, '+', '-'))
            TRY(select_lexeme_push(json, lexeme, error));
        TRY(select_lexeme_digits(json, lexeme, error));
    }
    return true;
}

// The value of a scanned lexeme: an integer of at most 15 digits directly, anything else as the
// parser reads it, refused when it is not finite.
static bool select_lexeme_number(struct slice lexeme, double *out, struct core_fault *error) {
    bool negative = lexeme.length && lexeme.at[0] == '-';
    struct slice digits = negative ? slice_from(lexeme, 1) : lexeme;
    bool plain = digits.length <= 15 && !slice_is(digits, "0");
    for (uint32_t i = 0; plain && i < digits.length; i++)
        plain = is_ascii_digit((uint8_t)digits.at[i]);
    if (plain) {
        uint64_t n = 0;
        for (uint32_t i = 0; i < digits.length; i++)
            n = n * 10 + (uint64_t)((uint8_t)digits.at[i] - '0');
        *out = negative ? -(double)n : (double)n;
        return true;
    }
    struct parse_float_error refusal;
    double value;
    if (!num_parse_f64(lexeme, &value, &refusal) || !isfinite(value))
        return select_bad(error);
    *out = value;
    return true;
}

// The state of one string read: the held text while it matches, then the text copied to `out`.
struct select_text {
    size_t limit, len;
    bool differed;
    struct slice_option held;
    // The reader's numbers, charged for each piece; none for `Converted`.
    const struct bound_page *numbers;
    struct builder out;
};

static bool select_numbers_charge(const struct bound_page *numbers, size_t nodes, size_t bytes,
                                  struct core_fault *error) {
    return !numbers || bound_page_charge(*numbers, nodes, bytes, error);
}

static bool select_text_part(void *context, struct slice part, struct core_fault *error) {
    struct select_text *t = context;
    TRY(select_numbers_charge(t->numbers, 0, part.length, error));
    if (part.length > t->limit - t->len)
        return select_bad(error);
    bool same =
        t->held.some && t->held.value.length >= t->len + part.length
        && slice_equal(slice_range(t->held.value, (uint32_t)t->len, (uint32_t)(t->len + part.length)), part);
    if (!t->differed && same) {
        t->len += part.length;
        return true;
    }
    if (!t->differed) {
        if (t->held.some && t->len <= t->held.value.length)
            put(&t->out, slice_to(t->held.value, (uint32_t)t->len));
        t->differed = true;
    }
    put(&t->out, part);
    t->len += part.length;
    return true;
}

// Reads one string into `text`, with `out` false when it is the held text again. `numbers` is
// charged for the string's bytes, or none.
static bool select_text_read(struct core_http_json_json_u8_list *json, size_t limit, struct slice_option held,
                             const struct bound_page *numbers, struct slice *text, bool *out,
                             struct core_fault *error) {
    struct select_text t = {.limit = limit, .held = held, .numbers = numbers};
    TRY(core_http_json_json_u8_list_string(json, select_text_part, &t, error));
    if (!t.differed) {
        if (held.some && held.value.length == t.len) {
            *out = false;
            return true;
        }
        if (held.some && t.len <= held.value.length)
            put(&t.out, slice_to(held.value, (uint32_t)t.len));
    }
    *text = built(&t.out);
    *out = true;
    return true;
}

static bool select_omitted(const struct bound_page *numbers, const struct js_value_shape *shape,
                           struct plan_value *out, struct core_fault *error) {
    if (numbers)
        return bound_page_omitted(*numbers, shape, out, error);
    struct plan_value_option value = js_value_shape_default_value(shape);
    if (!value.some)
        return select_bad(error);
    *out = value.value;
    return true;
}

// The held option's payload, when the held value is `some`.
static const struct plan_value *select_held_some(const struct plan_value *held) {
    return held && held->kind == PLAN_VALUE_OPTION ? held->option : nullptr;
}

// The held list's elements, or none when the held value is not a list.
static struct plan_value_list select_held_list(const struct plan_value *held) {
    return held && held->kind == PLAN_VALUE_LIST ? held->list : (struct plan_value_list){};
}

// The held record's fields, when the held record has `fields` of them.
static const struct plan_value_list *select_held_record(const struct plan_value *held, uint32_t fields) {
    return held && held->kind == PLAN_VALUE_RECORD && held->record.count == fields ? &held->record : nullptr;
}

// The elements of a list that the reply selected, for the held list `kept`.
struct select_list {
    const struct js_value_shape *inner;
    size_t depth;
    struct plan_value_list kept;
    // Elements of the reply so far, and the held element at `cursor` the next one may take.
    size_t count, cursor;
    bool shifted, leading, failed, has_list;
    // The reply's own list, made once an element is not kept in place.
    struct plan_value_list list;
    // Places of held elements the reply passed over, to take back when they come again.
    struct size_list skipped;
};

enum select_list_result { SELECT_LIST_NONE, SELECT_LIST_FRESH, SELECT_LIST_HELD };

// The held element at a skipped place, when `v` equals it: taken back, and `v` becomes it.
static bool select_list_take_skipped(struct select_list *s, struct plan_value *v) {
    for (uint32_t k = 0; k < s->skipped.count; k++) {
        size_t old = s->skipped.at[k];
        if (!select_deep_identical(v, &s->kept.at[old]))
            continue;
        s->skipped.at[k] = s->skipped.at[s->skipped.count - 1];
        s->skipped.count--;
        *v = plan_value_clone(&s->kept.at[old]);
        return true;
    }
    return false;
}

// Records element `index`, whose value is `v`: kept in place when the held element at the cursor
// equals it, otherwise found among the held elements nearby, otherwise built anew.
static void select_list_add(struct select_list *s, size_t index, struct plan_value v) {
    size_t n = s->kept.count;
    bool at_cursor = s->cursor < n && select_identical(&v, &s->kept.at[s->cursor]);
    if (at_cursor) {
        s->leading = false;
        s->cursor++;
        if (!s->shifted && !s->has_list)
            return;
    } else if (n) {
        if (s->cursor + 1 < n && select_deep_identical(&v, &s->kept.at[s->cursor + 1])) {
            if (s->skipped.count < 16)
                PUSH(&s->skipped, s->cursor);
            v = plan_value_clone(&s->kept.at[s->cursor + 1]);
            s->cursor += 2;
            s->shifted = true;
        } else if (s->cursor > 0 && select_deep_identical(&v, &s->kept.at[s->cursor - 1])) {
            v = plan_value_clone(&s->kept.at[s->cursor - 1]);
            s->shifted = true;
        } else if (s->leading && !s->shifted && s->cursor > 1 && select_deep_identical(&v, &s->kept.at[0])) {
            v = plan_value_clone(&s->kept.at[0]);
            s->cursor = 1;
            s->shifted = true;
        } else if (select_list_take_skipped(s, &v)) {
            s->shifted = true;
        } else if (index == 0 && n > 1 && select_deep_identical(&v, &s->kept.at[n - 1])) {
            v = plan_value_clone(&s->kept.at[n - 1]);
            s->shifted = true;
        } else if (s->cursor < n) {
            s->cursor++;
        }
    }
    if (!s->has_list) {
        for (size_t k = 0; k < index; k++)
            PUSH(&s->list, plan_value_clone(&s->kept.at[k]));
        s->has_list = true;
    }
    PUSH(&s->list, v);
}

// The list that the element pass made: `FRESH` with the new list in `fresh`, `HELD` when the held
// list is the reply, `NONE` when an element was refused.
static enum select_list_result select_list_result(const struct select_list *s, const struct plan_value *held,
                                                  struct plan_value *fresh) {
    if (s->failed)
        return SELECT_LIST_NONE;
    if (s->has_list) {
        *fresh = plan_value_list(s->list);
        return SELECT_LIST_FRESH;
    }
    if (held && held->kind == PLAN_VALUE_LIST && s->count == s->kept.count)
        return SELECT_LIST_HELD;
    struct plan_value_list prefix = {};
    for (size_t k = 0; k < s->count; k++)
        PUSH(&prefix, plan_value_clone(&s->kept.at[k]));
    *fresh = plan_value_list(prefix);
    return SELECT_LIST_FRESH;
}

// What a field of a held record was read as: nothing, a value, or a value the shape refuses.
enum select_found_state { SELECT_FOUND_NONE, SELECT_FOUND_VALUE, SELECT_FOUND_REFUSED };
struct select_found {
    enum select_found_state state;
    struct plan_value value;
};
LIST(select_found_list, struct select_found);

// The fields of a record that the reply selected, for the held record `kept`.
struct select_record {
    struct slice_js_value_shape_pair_list fields;
    size_t depth;
    const struct plan_value_list *kept;
    struct select_found_list found;
};

static struct select_found select_found_of(struct plan_value_option value) {
    if (!value.some)
        return (struct select_found){.state = SELECT_FOUND_REFUSED};
    return (struct select_found){.state = SELECT_FOUND_VALUE, .value = value.value};
}

// Whether the held record is the one these fields make: each field as held, and each missing field as
// its default.
static bool select_record_same(const struct select_record *r, const struct bound_page *numbers) {
    if (!r->kept)
        return false;
    for (uint32_t i = 0; i < r->fields.count; i++) {
        const struct js_value_shape *shape = &r->fields.at[i].second;
        const struct plan_value *k = &r->kept->at[i];
        const struct select_found *f = &r->found.at[i];
        if (f->state == SELECT_FOUND_VALUE) {
            if (!select_identical(&f->value, k))
                return false;
        } else if (f->state == SELECT_FOUND_NONE && shape->kind == JS_VALUE_SHAPE_OPTION) {
            if (!select_identical(&PLAN_VALUE_NONE, k))
                return false;
        } else if (f->state == SELECT_FOUND_NONE && js_value_shape_has_default(shape)) {
            struct plan_value omitted;
            struct core_fault ignored;
            if (!select_omitted(numbers, shape, &omitted, &ignored) || !select_deep_identical(&omitted, k))
                return false;
        } else {
            return false;
        }
    }
    return true;
}

// The values of the fields in order: each one found, or its default, or none when a field the shape
// refuses is missing (`complete` false).
static bool select_record_values(const struct select_record *r, const struct bound_page *numbers,
                                 struct plan_value_list *values, bool *complete, struct core_fault *error) {
    *complete = true;
    for (uint32_t i = 0; i < r->fields.count; i++) {
        const struct js_value_shape *shape = &r->fields.at[i].second;
        const struct select_found *f = &r->found.at[i];
        if (f->state == SELECT_FOUND_VALUE) {
            PUSH(values, f->value);
        } else if (f->state == SELECT_FOUND_NONE && js_value_shape_has_default(shape)) {
            struct plan_value omitted;
            TRY(select_omitted(numbers, shape, &omitted, error));
            PUSH(values, omitted);
        } else if (f->state == SELECT_FOUND_NONE && shape->kind == JS_VALUE_SHAPE_OPTION) {
            PUSH(values, PLAN_VALUE_NONE);
        } else {
            *complete = false;
            return true;
        }
    }
    return true;
}

struct select_any {
    bool any;
    size_t depth;
};

static bool select_bound_element(void *context, struct core_fetch_select_reader_bound_page *self,
                                 size_t index, struct core_fault *error) {
    struct select_list *s = context;
    if (s->failed)
        return core_fetch_select_reader_bound_page_skip(self, s->depth + 1, error);
    TRY(bound_page_element(self->numbers, index, error));
    const struct plan_value *kept = s->cursor < s->kept.count ? &s->kept.at[s->cursor] : nullptr;
    struct plan_value_option value;
    TRY(core_fetch_select_reader_bound_page_child(self, 0, s->inner, s->depth + 1, kept, &value, error));
    if (!value.some) {
        s->failed = true;
        return true;
    }
    s->count = index + 1;
    select_list_add(s, index, value.value);
    return true;
}

static bool select_converted_element(void *context, struct core_fetch_select_reader_converted *self,
                                     size_t index, struct core_fault *error) {
    struct select_list *s = context;
    if (s->failed)
        return core_fetch_select_reader_converted_skip(self, s->depth + 1, error);
    const struct plan_value *kept = s->cursor < s->kept.count ? &s->kept.at[s->cursor] : nullptr;
    struct plan_value_option value;
    TRY(core_fetch_select_reader_converted_child(self, 0, s->inner, s->depth + 1, kept, &value, error));
    if (!value.some) {
        s->failed = true;
        return true;
    }
    s->count = index + 1;
    select_list_add(s, index, value.value);
    return true;
}

static bool select_bound_member(void *context, struct core_fetch_select_reader_bound_page *self,
                                struct size_option index, struct core_fault *error) {
    struct select_record *r = context;
    if (!index.some)
        return core_fetch_select_reader_bound_page_skip(self, r->depth + 1, error);
    size_t i = index.value;
    const struct plan_value *kept = r->kept ? &r->kept->at[i] : nullptr;
    struct plan_value_option value;
    TRY(core_fetch_select_reader_bound_page_child(self, i, &r->fields.at[i].second, r->depth + 1, kept,
                                                  &value, error));
    r->found.at[i] = select_found_of(value);
    return true;
}

static bool select_converted_member(void *context, struct core_fetch_select_reader_converted *self,
                                    struct size_option index, struct core_fault *error) {
    struct select_record *r = context;
    if (!index.some)
        return core_fetch_select_reader_converted_skip(self, r->depth + 1, error);
    size_t i = index.value;
    const struct plan_value *kept = r->kept ? &r->kept->at[i] : nullptr;
    struct plan_value_option value;
    TRY(core_fetch_select_reader_converted_child(self, i, &r->fields.at[i].second, r->depth + 1, kept, &value,
                                                 error));
    r->found.at[i] = select_found_of(value);
    return true;
}

// select.rs:371-631
bool core_fetch_select_reader_bound_page_project(struct core_fetch_select_reader_bound_page *self,
                                                 const struct js_value_shape *shape, size_t depth,
                                                 const struct plan_value *held, struct plan_value_option *out,
                                                 struct core_fault *error) {
    shape = js_value_shape_without_default(shape);
    core_http_json_json_u8_list_space(&self->json);
    struct u8_option next = core_http_json_json_u8_list_peek(&self->json);
    if (!next.some)
        return select_bad(error);
    if (shape->kind == JS_VALUE_SHAPE_OPTION && next.value != 'n') {
        const struct plan_value *kept = select_held_some(held);
        struct plan_value_option inner;
        TRY(core_fetch_select_reader_bound_page_child(self, 0, shape->option, depth, kept, &inner, error));
        if (inner.some && kept && select_identical(&inner.value, kept))
            *out = (struct plan_value_option){true, plan_value_clone(held)};
        else if (inner.some)
            *out = (struct plan_value_option){true, plan_value_some(inner.value)};
        else
            *out = (struct plan_value_option){};
        return true;
    }
    struct plan_value_option value = {};
    if (next.value == 'n') {
        TRY(core_http_json_json_u8_list_literal(&self->json, bytes_of_text(TEXT("null")), error));
        if (shape->kind == JS_VALUE_SHAPE_OPTION)
            value = (struct plan_value_option){true, PLAN_VALUE_NONE};
        else if (shape->kind == JS_VALUE_SHAPE_UNIT)
            value = (struct plan_value_option){true, plan_value_default()};
    } else if (next.value == 't' || next.value == 'f') {
        bool truth = next.value == 't';
        TRY(core_http_json_json_u8_list_literal(&self->json,
                                                bytes_of_text(truth ? TEXT("true") : TEXT("false")), error));
        if (shape->kind == JS_VALUE_SHAPE_BOOL)
            value = (struct plan_value_option){true, {.kind = PLAN_VALUE_BOOL, .bool_ = truth}};
    } else if (shape->kind == JS_VALUE_SHAPE_STRING && next.value == '"') {
        struct slice_option held_text = held ? plan_value_as_str(held) : (struct slice_option){};
        bool changed;
        TRY(core_fetch_select_reader_bound_page_text(self, held_text, &changed, error));
        if (!changed) {
            if (held)
                value = (struct plan_value_option){true, plan_value_clone(held)};
        } else {
            value = (struct plan_value_option){
                true, core_fetch_select_reader_bound_page_built(self, plan_value_str(self->text))};
        }
    } else if (next.value == '"') {
        TRY(core_http_json_json_u8_list_string(&self->json, select_emit_nothing, nullptr, error));
    } else if (next.value == '-' || select_is_digit(next.value)) {
        TRY(bound_page_number(self, shape, &value, error));
    } else if (shape->kind == JS_VALUE_SHAPE_LIST && next.value == '[') {
        TRY(core_fetch_select_reader_bound_page_open(self, depth, error));
        struct select_list pass = {
            .inner = shape->list,
            .depth = depth,
            .kept = select_held_list(held),
            .leading = true,
        };
        TRY(core_fetch_select_reader_bound_page_elements(self, select_bound_element, &pass, error));
        if (pass.shifted)
            self->shifted = true;
        struct plan_value fresh;
        switch (select_list_result(&pass, held, &fresh)) {
        case SELECT_LIST_FRESH:
            value = (struct plan_value_option){true, core_fetch_select_reader_bound_page_built(self, fresh)};
            break;
        case SELECT_LIST_HELD:
            value = (struct plan_value_option){true, plan_value_clone(held)};
            break;
        case SELECT_LIST_NONE:
            break;
        }
    } else if (shape->kind == JS_VALUE_SHAPE_RECORD && next.value == '{') {
        TRY(core_fetch_select_reader_bound_page_open(self, depth, error));
        TRY(select_numbers_charge(&self->numbers, shape->record.value.count, 0, error));
        struct select_record record = {
            .fields = shape->record.value,
            .depth = depth,
            .kept = select_held_record(held, shape->record.value.count),
        };
        struct slice_list names = {};
        for (uint32_t i = 0; i < record.fields.count; i++) {
            PUSH(&names, record.fields.at[i].first);
            PUSH(&record.found, (struct select_found){});
        }
        TRY(core_fetch_select_reader_bound_page_members(self, select_bound_member, &record, names, error));
        if (select_record_same(&record, &self->numbers)) {
            value = (struct plan_value_option){true, plan_value_clone(held)};
        } else {
            struct plan_value_list values = {};
            bool complete;
            TRY(select_record_values(&record, &self->numbers, &values, &complete, error));
            if (complete)
                value = (struct plan_value_option){
                    true, core_fetch_select_reader_bound_page_built(self, plan_value_record(values))};
        }
    } else {
        TRY(core_fetch_select_reader_bound_page_skip(self, depth, error));
    }
    *out = value;
    return true;
}

// select.rs:371-631
bool core_fetch_select_reader_converted_project(struct core_fetch_select_reader_converted *self,
                                                const struct js_value_shape *shape, size_t depth,
                                                const struct plan_value *held, struct plan_value_option *out,
                                                struct core_fault *error) {
    shape = js_value_shape_without_default(shape);
    core_http_json_json_u8_list_space(&self->json);
    struct u8_option next = core_http_json_json_u8_list_peek(&self->json);
    if (!next.some)
        return select_bad(error);
    if (shape->kind == JS_VALUE_SHAPE_OPTION && next.value != 'n') {
        const struct plan_value *kept = select_held_some(held);
        struct plan_value_option inner;
        TRY(core_fetch_select_reader_converted_child(self, 0, shape->option, depth, kept, &inner, error));
        if (inner.some && kept && select_identical(&inner.value, kept))
            *out = (struct plan_value_option){true, plan_value_clone(held)};
        else if (inner.some)
            *out = (struct plan_value_option){true, plan_value_some(inner.value)};
        else
            *out = (struct plan_value_option){};
        return true;
    }
    struct plan_value_option value = {};
    if (next.value == 'n') {
        TRY(core_http_json_json_u8_list_literal(&self->json, bytes_of_text(TEXT("null")), error));
        if (shape->kind == JS_VALUE_SHAPE_OPTION)
            value = (struct plan_value_option){true, PLAN_VALUE_NONE};
        else if (shape->kind == JS_VALUE_SHAPE_UNIT)
            value = (struct plan_value_option){true, plan_value_default()};
    } else if (next.value == 't' || next.value == 'f') {
        bool truth = next.value == 't';
        TRY(core_http_json_json_u8_list_literal(&self->json,
                                                bytes_of_text(truth ? TEXT("true") : TEXT("false")), error));
        if (shape->kind == JS_VALUE_SHAPE_BOOL)
            value = (struct plan_value_option){true, {.kind = PLAN_VALUE_BOOL, .bool_ = truth}};
    } else if (shape->kind == JS_VALUE_SHAPE_STRING && next.value == '"') {
        struct slice_option held_text = held ? plan_value_as_str(held) : (struct slice_option){};
        bool changed;
        TRY(core_fetch_select_reader_converted_text(self, held_text, &changed, error));
        if (!changed) {
            if (held)
                value = (struct plan_value_option){true, plan_value_clone(held)};
        } else {
            value = (struct plan_value_option){
                true, core_fetch_select_reader_converted_built(self, plan_value_str(self->text))};
        }
    } else if (next.value == '"') {
        TRY(core_http_json_json_u8_list_string(&self->json, select_emit_nothing, nullptr, error));
    } else if (next.value == '-' || select_is_digit(next.value)) {
        TRY(converted_number(self, shape, &value, error));
    } else if (shape->kind == JS_VALUE_SHAPE_LIST && next.value == '[') {
        TRY(core_fetch_select_reader_converted_open(self, depth, error));
        struct select_list pass = {
            .inner = shape->list,
            .depth = depth,
            .kept = select_held_list(held),
            .leading = true,
        };
        TRY(core_fetch_select_reader_converted_elements(self, select_converted_element, &pass, error));
        if (pass.shifted)
            self->shifted = true;
        struct plan_value fresh;
        switch (select_list_result(&pass, held, &fresh)) {
        case SELECT_LIST_FRESH:
            value = (struct plan_value_option){true, core_fetch_select_reader_converted_built(self, fresh)};
            break;
        case SELECT_LIST_HELD:
            value = (struct plan_value_option){true, plan_value_clone(held)};
            break;
        case SELECT_LIST_NONE:
            break;
        }
    } else if (shape->kind == JS_VALUE_SHAPE_RECORD && next.value == '{') {
        TRY(core_fetch_select_reader_converted_open(self, depth, error));
        struct select_record record = {
            .fields = shape->record.value,
            .depth = depth,
            .kept = select_held_record(held, shape->record.value.count),
        };
        struct slice_list names = {};
        for (uint32_t i = 0; i < record.fields.count; i++) {
            PUSH(&names, record.fields.at[i].first);
            PUSH(&record.found, (struct select_found){});
        }
        TRY(core_fetch_select_reader_converted_members(self, select_converted_member, &record, names, error));
        if (select_record_same(&record, nullptr)) {
            value = (struct plan_value_option){true, plan_value_clone(held)};
        } else {
            struct plan_value_list values = {};
            bool complete;
            TRY(select_record_values(&record, nullptr, &values, &complete, error));
            if (complete)
                value = (struct plan_value_option){
                    true, core_fetch_select_reader_converted_built(self, plan_value_record(values))};
        }
    } else {
        TRY(core_fetch_select_reader_converted_skip(self, depth, error));
    }
    *out = value;
    return true;
}

// select.rs:635-674
bool core_fetch_select_reader_bound_page_text(struct core_fetch_select_reader_bound_page *self,
                                              struct slice_option held, bool *out, struct core_fault *error) {
    return select_text_read(&self->json, self->limit, held, &self->numbers, &self->text, out, error);
}

// select.rs:635-674
bool core_fetch_select_reader_converted_text(struct core_fetch_select_reader_converted *self,
                                             struct slice_option held, bool *out, struct core_fault *error) {
    return select_text_read(&self->json, self->limit, held, nullptr, &self->text, out, error);
}

// select.rs:677-683
struct plan_value core_fetch_select_reader_bound_page_built(struct core_fetch_select_reader_bound_page *self,
                                                            struct plan_value v) {
    (void)self;
    return v;
}

// select.rs:677-683
struct plan_value core_fetch_select_reader_converted_built(struct core_fetch_select_reader_converted *self,
                                                           struct plan_value v) {
    (void)self;
    return v;
}

// select.rs:685-690
bool core_fetch_select_reader_bound_page_open(struct core_fetch_select_reader_bound_page *self, size_t depth,
                                              struct core_fault *error) {
    if (depth >= DEPTH) {
        *error = (struct core_fault){.kind = CORE_FAULT_DEPTH_BUDGET_EXCEEDED};
        return false;
    }
    uint8_t byte;
    return core_http_json_json_u8_list_next(&self->json, &byte, error);
}

// select.rs:685-690
bool core_fetch_select_reader_converted_open(struct core_fetch_select_reader_converted *self, size_t depth,
                                             struct core_fault *error) {
    if (depth >= DEPTH) {
        *error = (struct core_fault){.kind = CORE_FAULT_DEPTH_BUDGET_EXCEEDED};
        return false;
    }
    uint8_t byte;
    return core_http_json_json_u8_list_next(&self->json, &byte, error);
}

// select.rs:693-711
bool core_fetch_select_reader_bound_page_members(struct core_fetch_select_reader_bound_page *self,
                                                 bool (*member)(void *context,
                                                                struct core_fetch_select_reader_bound_page *,
                                                                struct size_option, struct core_fault *error),
                                                 void *context, struct slice_list names,
                                                 struct core_fault *error) {
    size_t longest = 0;
    for (uint32_t i = 0; i < names.count; i++)
        longest = names.at[i].length > longest ? names.at[i].length : longest;
    if (core_http_json_json_u8_list_take(&self->json, '}'))
        return true;
    for (;;) {
        struct size_option index;
        TRY(core_http_json_json_u8_list_name(&self->json, names, longest, &index, error));
        TRY(core_http_json_json_u8_list_expect(&self->json, ':', error));
        TRY(member(context, self, index, error));
        if (core_http_json_json_u8_list_take(&self->json, '}'))
            return true;
        TRY(core_http_json_json_u8_list_expect(&self->json, ',', error));
    }
}

// select.rs:693-711
bool core_fetch_select_reader_converted_members(struct core_fetch_select_reader_converted *self,
                                                bool (*member)(void *context,
                                                               struct core_fetch_select_reader_converted *,
                                                               struct size_option, struct core_fault *error),
                                                void *context, struct slice_list names,
                                                struct core_fault *error) {
    size_t longest = 0;
    for (uint32_t i = 0; i < names.count; i++)
        longest = names.at[i].length > longest ? names.at[i].length : longest;
    if (core_http_json_json_u8_list_take(&self->json, '}'))
        return true;
    for (;;) {
        struct size_option index;
        TRY(core_http_json_json_u8_list_name(&self->json, names, longest, &index, error));
        TRY(core_http_json_json_u8_list_expect(&self->json, ':', error));
        TRY(member(context, self, index, error));
        if (core_http_json_json_u8_list_take(&self->json, '}'))
            return true;
        TRY(core_http_json_json_u8_list_expect(&self->json, ',', error));
    }
}

// select.rs:713-728
bool core_fetch_select_reader_bound_page_elements(
    struct core_fetch_select_reader_bound_page *self,
    bool (*element)(void *context, struct core_fetch_select_reader_bound_page *, size_t,
                    struct core_fault *error),
    void *context, struct core_fault *error) {
    if (core_http_json_json_u8_list_take(&self->json, ']'))
        return true;
    for (size_t i = 0;; i++) {
        TRY(element(context, self, i, error));
        if (core_http_json_json_u8_list_take(&self->json, ']'))
            return true;
        TRY(core_http_json_json_u8_list_expect(&self->json, ',', error));
    }
}

// select.rs:713-728
bool core_fetch_select_reader_converted_elements(struct core_fetch_select_reader_converted *self,
                                                 bool (*element)(void *context,
                                                                 struct core_fetch_select_reader_converted *,
                                                                 size_t, struct core_fault *error),
                                                 void *context, struct core_fault *error) {
    if (core_http_json_json_u8_list_take(&self->json, ']'))
        return true;
    for (size_t i = 0;; i++) {
        TRY(element(context, self, i, error));
        if (core_http_json_json_u8_list_take(&self->json, ']'))
            return true;
        TRY(core_http_json_json_u8_list_expect(&self->json, ',', error));
    }
}

static bool select_bound_any_element(void *context, struct core_fetch_select_reader_bound_page *self,
                                     size_t index, struct core_fault *error) {
    struct select_any *a = context;
    (void)index;
    a->any = true;
    return core_fetch_select_reader_bound_page_skip(self, a->depth + 1, error);
}

static bool select_converted_any_element(void *context, struct core_fetch_select_reader_converted *self,
                                         size_t index, struct core_fault *error) {
    struct select_any *a = context;
    (void)index;
    a->any = true;
    return core_fetch_select_reader_converted_skip(self, a->depth + 1, error);
}

// select.rs:730-743
bool core_fetch_select_reader_bound_page_nonempty_array(struct core_fetch_select_reader_bound_page *self,
                                                        size_t depth, bool *out, struct core_fault *error) {
    core_http_json_json_u8_list_space(&self->json);
    struct u8_option next = core_http_json_json_u8_list_peek(&self->json);
    if (!next.some || next.value != '[') {
        TRY(core_fetch_select_reader_bound_page_skip(self, depth, error));
        *out = false;
        return true;
    }
    TRY(core_fetch_select_reader_bound_page_open(self, depth, error));
    struct select_any any = {.depth = depth};
    TRY(core_fetch_select_reader_bound_page_elements(self, select_bound_any_element, &any, error));
    *out = any.any;
    return true;
}

// select.rs:730-743
bool core_fetch_select_reader_converted_nonempty_array(struct core_fetch_select_reader_converted *self,
                                                       size_t depth, bool *out, struct core_fault *error) {
    core_http_json_json_u8_list_space(&self->json);
    struct u8_option next = core_http_json_json_u8_list_peek(&self->json);
    if (!next.some || next.value != '[') {
        TRY(core_fetch_select_reader_converted_skip(self, depth, error));
        *out = false;
        return true;
    }
    TRY(core_fetch_select_reader_converted_open(self, depth, error));
    struct select_any any = {.depth = depth};
    TRY(core_fetch_select_reader_converted_elements(self, select_converted_any_element, &any, error));
    *out = any.any;
    return true;
}

static bool select_bound_skip_element(void *context, struct core_fetch_select_reader_bound_page *self,
                                      size_t index, struct core_fault *error) {
    (void)index;
    return core_fetch_select_reader_bound_page_skip(self, *(size_t *)context + 1, error);
}

static bool select_bound_skip_member(void *context, struct core_fetch_select_reader_bound_page *self,
                                     struct size_option index, struct core_fault *error) {
    (void)index;
    return core_fetch_select_reader_bound_page_skip(self, *(size_t *)context + 1, error);
}

static bool select_converted_skip_element(void *context, struct core_fetch_select_reader_converted *self,
                                          size_t index, struct core_fault *error) {
    (void)index;
    return core_fetch_select_reader_converted_skip(self, *(size_t *)context + 1, error);
}

static bool select_converted_skip_member(void *context, struct core_fetch_select_reader_converted *self,
                                         struct size_option index, struct core_fault *error) {
    (void)index;
    return core_fetch_select_reader_converted_skip(self, *(size_t *)context + 1, error);
}

// select.rs:746-764
bool core_fetch_select_reader_bound_page_skip(struct core_fetch_select_reader_bound_page *self, size_t depth,
                                              struct core_fault *error) {
    core_http_json_json_u8_list_space(&self->json);
    struct u8_option next = core_http_json_json_u8_list_peek(&self->json);
    if (!next.some)
        return select_bad(error);
    if (next.value == '"')
        return core_http_json_json_u8_list_string(&self->json, select_emit_nothing, nullptr, error);
    if (next.value == 'n')
        return core_http_json_json_u8_list_literal(&self->json, bytes_of_text(TEXT("null")), error);
    if (next.value == 't')
        return core_http_json_json_u8_list_literal(&self->json, bytes_of_text(TEXT("true")), error);
    if (next.value == 'f')
        return core_http_json_json_u8_list_literal(&self->json, bytes_of_text(TEXT("false")), error);
    if (next.value == '-' || select_is_digit(next.value)) {
        double n;
        return core_fetch_select_reader_bound_page_number(self, &n, error);
    }
    if (next.value == '[') {
        TRY(core_fetch_select_reader_bound_page_open(self, depth, error));
        return core_fetch_select_reader_bound_page_elements(self, select_bound_skip_element, &depth, error);
    }
    if (next.value == '{') {
        TRY(core_fetch_select_reader_bound_page_open(self, depth, error));
        return core_fetch_select_reader_bound_page_members(self, select_bound_skip_member, &depth,
                                                           (struct slice_list){}, error);
    }
    return select_bad(error);
}

// select.rs:746-764
bool core_fetch_select_reader_converted_skip(struct core_fetch_select_reader_converted *self, size_t depth,
                                             struct core_fault *error) {
    core_http_json_json_u8_list_space(&self->json);
    struct u8_option next = core_http_json_json_u8_list_peek(&self->json);
    if (!next.some)
        return select_bad(error);
    if (next.value == '"')
        return core_http_json_json_u8_list_string(&self->json, select_emit_nothing, nullptr, error);
    if (next.value == 'n')
        return core_http_json_json_u8_list_literal(&self->json, bytes_of_text(TEXT("null")), error);
    if (next.value == 't')
        return core_http_json_json_u8_list_literal(&self->json, bytes_of_text(TEXT("true")), error);
    if (next.value == 'f')
        return core_http_json_json_u8_list_literal(&self->json, bytes_of_text(TEXT("false")), error);
    if (next.value == '-' || select_is_digit(next.value)) {
        double n;
        return core_fetch_select_reader_converted_number(self, &n, error);
    }
    if (next.value == '[') {
        TRY(core_fetch_select_reader_converted_open(self, depth, error));
        return core_fetch_select_reader_converted_elements(self, select_converted_skip_element, &depth,
                                                           error);
    }
    if (next.value == '{') {
        TRY(core_fetch_select_reader_converted_open(self, depth, error));
        return core_fetch_select_reader_converted_members(self, select_converted_skip_member, &depth,
                                                          (struct slice_list){}, error);
    }
    return select_bad(error);
}

// select.rs:767-788
bool core_fetch_select_reader_bound_page_number(struct core_fetch_select_reader_bound_page *self, double *out,
                                                struct core_fault *error) {
    TRY(select_lexeme_scan(&self->json, &self->lexeme, error));
    return select_lexeme_number(self->lexeme, out, error);
}

// select.rs:767-788
bool core_fetch_select_reader_converted_number(struct core_fetch_select_reader_converted *self, double *out,
                                               struct core_fault *error) {
    TRY(select_lexeme_scan(&self->json, &self->lexeme, error));
    return select_lexeme_number(self->lexeme, out, error);
}

// select.rs:790-794
bool core_fetch_select_reader_bound_page_push(struct core_fetch_select_reader_bound_page *self,
                                              struct core_fault *error) {
    return select_lexeme_push(&self->json, &self->lexeme, error);
}

// select.rs:790-794
bool core_fetch_select_reader_converted_push(struct core_fetch_select_reader_converted *self,
                                             struct core_fault *error) {
    return select_lexeme_push(&self->json, &self->lexeme, error);
}

// select.rs:796-804
bool core_fetch_select_reader_bound_page_digits(struct core_fetch_select_reader_bound_page *self,
                                                struct core_fault *error) {
    return select_lexeme_digits(&self->json, &self->lexeme, error);
}

// select.rs:796-804
bool core_fetch_select_reader_converted_digits(struct core_fetch_select_reader_converted *self,
                                               struct core_fault *error) {
    return select_lexeme_digits(&self->json, &self->lexeme, error);
}

// select.rs:809-813
bool select_identical(const struct plan_value *a, const struct plan_value *b) {
    return core_eval_same(a, b);
}

// select.rs:817-828
// Sign-preserving structural equality used to resync a shifted list element to a held allocation
// during one-pass decoding.
static bool select_deep_identical(const struct plan_value *a, const struct plan_value *b) {
    if (select_identical(a, b))
        return true;
    if (a->kind == b->kind && (a->kind == PLAN_VALUE_LIST || a->kind == PLAN_VALUE_RECORD)) {
        const struct plan_value_list *x = a->kind == PLAN_VALUE_LIST ? &a->list : &a->record;
        const struct plan_value_list *y = b->kind == PLAN_VALUE_LIST ? &b->list : &b->record;
        if (x->count != y->count)
            return false;
        for (uint32_t i = 0; i < x->count; i++)
            if (!select_deep_identical(&x->at[i], &y->at[i]))
                return false;
        return true;
    }
    if (a->kind == PLAN_VALUE_OPTION && b->kind == PLAN_VALUE_OPTION && a->option && b->option)
        return select_deep_identical(a->option, b->option);
    struct slice_option x = plan_value_as_str(a);
    struct slice_option y = plan_value_as_str(b);
    return x.some && y.some && slice_equal(x.value, y.value);
}
