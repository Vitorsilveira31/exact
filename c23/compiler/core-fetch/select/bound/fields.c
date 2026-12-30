// engine/core-fetch/src/select/bound/fields.rs
#include "../../core-fetch.h"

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
    if (!lexeme_peek_digit(json)) {
        *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_RECORD};
        return false;
    }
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

// fields.rs:49-51, which calls bound.rs `spelled_number`
bool fields_mapped_number(struct core_fetch_select_reader_fields_mapped *r,
                          const struct js_value_shape *shape, struct plan_value_option *out,
                          struct core_fault *error) {
    struct builder text = {};
    if (!lexeme_read(&r->json, &text, error))
        return false;
    struct slice lexeme = built(&text);
    if (shape->kind != JS_VALUE_SHAPE_NUMBER) {
        double value;
        struct parse_float_error refusal;
        if (!num_parse_f64(lexeme, &value, &refusal) || !isfinite(value)) {
            *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_RECORD};
            return false;
        }
        *out = (struct plan_value_option){};
        return true;
    }
    *out = (struct plan_value_option){.some = true, .value = {.kind = PLAN_VALUE_STR, .str = lexeme}};
    return true;
}
