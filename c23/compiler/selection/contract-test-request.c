#include "../base/json-reader.h"
#include "contract-test-request.h"

// session/src/request_json.rs. Encode decimals separately from strings so equal
// bodies stay equal even when a JSON number is too precise for a double.
static bool decimal(struct slice token, struct json *out, struct slice *error) {
    bool negative = token.at[0] == '-';
    if (negative)
        token = slice_from(token, 1);
    struct slice mantissa = token, exponent = TEXT("0");
    if (!slice_split_once(token, TEXT("e"), &mantissa, &exponent))
        slice_split_once(token, TEXT("E"), &mantissa, &exponent);
    struct slice whole = mantissa, fraction = {};
    slice_split_once(mantissa, TEXT("."), &whole, &fraction);
    struct slice digits = slice_trim_start_of(format("{}{}", whole, fraction), TEXT("0"));
    if (!digits.length) {
        *out = json_text(TEXT("0"));
        return true;
    }
    struct slice coefficient = slice_trim_end_of(digits, TEXT("0"));
    int64_t shift = (int64_t)digits.length - coefficient.length - fraction.length;
    int64_t scale;
    if (!slice_i64(exponent, &scale) || __builtin_add_overflow(scale, shift, &scale)) {
        *error = TEXT("the request check cannot represent this JSON exponent");
        return false;
    }
    *out = json_text(format("{}{}e{}", negative ? TEXT("-") : TEXT(""), coefficient, scale));
    return true;
}

static bool body_value(struct json_reader *r, struct json *out, uint32_t depth, bool *unsupported) {
    if (depth > 128) {
        *unsupported = true;
        *r->error = TEXT("the request check supports JSON nested up to 128 levels");
        return false;
    }
    int c = json_skip(r);
    if (c == '-' || is_ascii_digit(c)) {
        uint32_t start = r->at;
        TRY(json_skip_value(r));
        if (!decimal(slice_range(r->text, start, r->at), out, r->error)) {
            *unsupported = true;
            return false;
        }
        return true;
    }
    if (c != '{' && c != '[') {
        TRY(json_read_value(r, out));
        if (out->kind == JSON_STRING)
            out->string = format("s{}", out->string);
        return true;
    }
    bool object = c == '{';
    int close = object ? '}' : ']';
    *out = object ? json_object() : json_array((struct json_list){});
    r->at++;
    if (json_skip(r) != close) {
        for (;;) {
            struct slice key = {};
            if (object) {
                if (json_skip(r) != '"')
                    return json_refuse_next(r, "expected string key in JSON object");
                r->at++;
                TRY(json_read_string(r, &key));
                if (json_get(out, key)) {
                    *r->error = format("duplicate JSON member {:?}", key);
                    return false;
                }
                if (json_skip(r) != ':')
                    return json_refuse_next(r, "expected ':' after JSON object key");
                r->at++;
            }
            struct json value;
            TRY(body_value(r, &value, depth + 1, unsupported));
            if (object)
                json_set(out, key, value);
            else
                PUSH(&out->array, value);
            if (json_skip(r) == close)
                break;
            if (json_peek(r) != ',')
                return json_refuse_next(r, "expected comma or closing bracket");
            r->at++;
        }
    }
    r->at++;
    return true;
}

bool contract_test_request_body(struct slice text, struct json *out, bool *unsupported, struct slice *error) {
    struct json_reader r = {.text = text, .bytes = true, .error = error};
    TRY(body_value(&r, out, 0, unsupported));
    if (json_skip(&r) >= 0) {
        *error = TEXT("trailing characters after JSON value");
        return false;
    }
    return true;
}
