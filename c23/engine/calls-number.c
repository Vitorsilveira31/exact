// The library functions `floor`, `ceil`, `round`, `max`, `min`, `sin`, `cos`, `sqrt`, `cbrt`,
// `atan2`, `exp`, `log`, `pow` and `parseNumber`.
#include "calls.h"
#include "real.h"
#include "number.h"
#include "../compiler/stdlib/stdlib.h"

bool call_floor(struct call *c, struct value *out) {
    double n;
    if (!number_argument(c, 0, &n)) return false;
    return give_number(floor(n), out);
}

bool call_ceil(struct call *c, struct value *out) {
    double n;
    if (!number_argument(c, 0, &n)) return false;
    return give_number(ceil(n), out);
}

bool call_round(struct call *c, struct value *out) {
    double n;
    if (!number_argument(c, 0, &n)) return false;
    return give_number(number_js_round(n), out);
}

bool call_max(struct call *c, struct value *out) {
    double a, b;
    if (!number_argument(c, 0, &a) || !number_argument(c, 1, &b)) return false;
    return give_number(number_js_max(a, b), out);
}

bool call_min(struct call *c, struct value *out) {
    double a, b;
    if (!number_argument(c, 0, &a) || !number_argument(c, 1, &b)) return false;
    return give_number(number_js_min(a, b), out);
}

bool call_sin(struct call *c, struct value *out) {
    double n;
    if (!number_argument(c, 0, &n)) return false;
    return give_number(real_sin(n), out);
}

bool call_cos(struct call *c, struct value *out) {
    double n;
    if (!number_argument(c, 0, &n)) return false;
    return give_number(real_cos(n), out);
}

bool call_sqrt(struct call *c, struct value *out) {
    double n;
    if (!number_argument(c, 0, &n)) return false;
    return give_number(sqrt(n), out);
}

bool call_cbrt(struct call *c, struct value *out) {
    double n;
    if (!number_argument(c, 0, &n)) return false;
    return give_number(real_cbrt(n), out);
}

bool call_atan2(struct call *c, struct value *out) {
    double y, x;
    if (!number_argument(c, 0, &y) || !number_argument(c, 1, &x)) return false;
    return give_number(real_atan2(y, x), out);
}

bool call_exp(struct call *c, struct value *out) {
    double n;
    if (!number_argument(c, 0, &n)) return false;
    return give_number(real_exp(n), out);
}

bool call_log(struct call *c, struct value *out) {
    double n;
    if (!number_argument(c, 0, &n)) return false;
    return give_number(real_log(n), out);
}

bool call_pow(struct call *c, struct value *out) {
    double x, y;
    if (!number_argument(c, 0, &x) || !number_argument(c, 1, &y)) return false;
    return give_number(real_pow(x, y), out);
}

bool call_parse_number(struct call *c, struct value *out) {
    struct slice text;
    if (!text_argument(c, 0, &text)) return false;
    struct f64_option parsed = number_parse_number(text);
    *out = parsed.some ? some_value(number_value(parsed.value)) : absent_value();
    return true;
}
