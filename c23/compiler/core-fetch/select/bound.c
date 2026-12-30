// engine/core-fetch/src/select/bound.rs
#include "../core-fetch.h"

// The fault of a read that does not fit the plan: `Bad` in the Rust is `MalformedRecord`.
static bool bound_bad(struct core_fault *error) {
    *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_RECORD};
    return false;
}

// bound.rs:175-178 converted
static void converted_value(double n, const struct js_value_shape *shape, struct plan_value_option *out) {
    bool keep = shape->kind == JS_VALUE_SHAPE_NUMBER && isfinite(n);
    *out = keep ? (struct plan_value_option){true, {.kind = PLAN_VALUE_NUMBER, .number = n}}
                : (struct plan_value_option){};
}

// bound.rs:121-131
bool bound_page_omitted(struct bound_page self, const struct js_value_shape *shape, struct plan_value *out,
                        struct core_fault *error) {
    struct plan_value_option value = js_value_shape_default_value(shape);
    if (!value.some)
        return bound_bad(error);
    const struct plan_value *scalar = &value.value;
    if (scalar->kind == PLAN_VALUE_OPTION && scalar->option)
        scalar = scalar->option;
    struct slice_option text = plan_value_as_str(scalar);
    if (text.some && !bound_page_charge(self, 0, text.value.length, error))
        return false;
    *out = value.value;
    return true;
}

// bound.rs:133-141
bool bound_page_charge(struct bound_page self, size_t nodes, size_t bytes, struct core_fault *error) {
    struct u64_size_pair_bound_limit_result next = *self.left;
    if (next.ok) {
        if (next.value.first < nodes || next.value.second < bytes)
            next = (struct u64_size_pair_bound_limit_result){.ok = false,
                                                             .error = {.kind = BOUND_LIMIT_AGGREGATE}};
        else
            next.value = (struct u64_size_pair){next.value.first - nodes, next.value.second - bytes};
    }
    *self.left = next;
    if (!next.ok)
        return bound_bad(error);
    return true;
}

// bound.rs:143-149
bool bound_page_element(struct bound_page self, size_t index, struct core_fault *error) {
    struct u32_option maximum = plan_list_length_violation(self.plan, self.ty, index + 1);
    if (maximum.some) {
        *self.left = (struct u64_size_pair_bound_limit_result){
            .ok = false, .error = {.kind = BOUND_LIMIT_LIST, .list = maximum.value}};
        return bound_bad(error);
    }
    return bound_page_charge(self, 1, 0, error);
}

// bound.rs:151-158
struct bound_page bound_page_child(struct bound_page self, size_t slot) {
    const struct types_row *row = plan_type(self.plan, self.ty);
    if ((row->kind == TYPE_KIND_OPTION || row->kind == TYPE_KIND_LIST) && row->elem.some)
        self.ty = row->elem.value;
    else
        self.ty = self.plan->fields.at[row->fields.start + slot].ty;
    return self;
}

// bound.rs:160-162
bool bound_page_number(struct core_fetch_select_reader_bound_page *reader, const struct js_value_shape *shape,
                       struct plan_value_option *out, struct core_fault *error) {
    double n;
    if (!core_fetch_select_reader_bound_page_number(reader, &n, error))
        return false;
    converted_value(n, shape, out);
    return true;
}

// bound.rs:169-171
bool converted_number(struct core_fetch_select_reader_converted *reader, const struct js_value_shape *shape,
                      struct plan_value_option *out, struct core_fault *error) {
    double n;
    if (!core_fetch_select_reader_converted_number(reader, &n, error))
        return false;
    converted_value(n, shape, out);
    return true;
}

// bound.rs: `lexeme!`, the number grammar scanned as the macro scans it. Its bytes go to `text` when one is given.
static bool lexeme_peek_is(struct core_http_json_json_u8_list *json, uint8_t c) {
    struct u8_option p = core_http_json_json_u8_list_peek(json);
    return p.some && p.value == c;
}

static bool lexeme_peek_digit(struct core_http_json_json_u8_list *json) {
    struct u8_option p = core_http_json_json_u8_list_peek(json);
    return p.some && is_ascii_digit(p.value);
}

static bool lexeme_push(struct core_http_json_json_u8_list *json, struct builder *text,
                        struct core_fault *error) {
    uint8_t b = 0;
    if (!core_http_json_json_u8_list_next(json, &b, error))
        return false;
    if (text)
        put_byte(text, (char)b);
    return true;
}

static bool lexeme_digits(struct core_http_json_json_u8_list *json, struct builder *text,
                          struct core_fault *error) {
    if (!lexeme_peek_digit(json))
        return bound_bad(error);
    while (lexeme_peek_digit(json)) {
        if (!lexeme_push(json, text, error))
            return false;
    }
    return true;
}

static bool lexeme_read(struct core_http_json_json_u8_list *json, struct builder *text,
                        struct core_fault *error) {
    if (lexeme_peek_is(json, '-') && !lexeme_push(json, text, error))
        return false;
    if (lexeme_peek_is(json, '0')) {
        if (!lexeme_push(json, text, error))
            return false;
    } else if (!lexeme_digits(json, text, error)) {
        return false;
    }
    if (lexeme_peek_is(json, '.') && (!lexeme_push(json, text, error) || !lexeme_digits(json, text, error)))
        return false;
    if (lexeme_peek_is(json, 'e') || lexeme_peek_is(json, 'E')) {
        if (!lexeme_push(json, text, error))
            return false;
        if ((lexeme_peek_is(json, '+') || lexeme_peek_is(json, '-')) && !lexeme_push(json, text, error))
            return false;
        if (!lexeme_digits(json, text, error))
            return false;
    }
    return true;
}

// bound.rs: `Reader::number` refuses a lexeme that no `f64` holds, as the parser does.
static bool lexeme_checked(struct slice lexeme, struct core_fault *error) {
    double value;
    struct parse_float_error refusal;
    if (!num_parse_f64(lexeme, &value, &refusal) || !isfinite(value))
        return bound_bad(error);
    return true;
}

// bound.rs:192-194
bool spelled_number(struct core_fetch_select_reader_spelled *reader, const struct js_value_shape *shape,
                    struct plan_value_option *out, struct core_fault *error) {
    struct builder text = {};
    if (!lexeme_read(&reader->json, &text, error))
        return false;
    struct slice lexeme = built(&text);
    if (shape->kind != JS_VALUE_SHAPE_NUMBER) {
        if (!lexeme_checked(lexeme, error))
            return false;
        *out = (struct plan_value_option){};
        return true;
    }
    *out = (struct plan_value_option){.some = true, .value = {.kind = PLAN_VALUE_STR, .str = lexeme}};
    return true;
}

// bound.rs:221-224
bool bound_checked_ignored(struct core_fetch_select_reader_bound_checked *reader, struct core_fault *error) {
    return lexeme_read(&reader->json, nullptr, error);
}
