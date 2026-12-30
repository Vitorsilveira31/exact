// num/src/js.rs
#include "num.h"

// js.rs:15-19
struct slice js(double n) {
    struct builder out = {};
    js_push_js(n, &out);
    return built(&out);
}

// js.rs:22-42
void js_push_js(double n, struct builder *out) {
    if (isnan(n)) {
        put(out, TEXT("NaN"));
        return;
    }
    if (n == 0.0) {
        put(out, TEXT("0"));
        return;
    }
    if (isinf(n)) {
        put(out, n > 0.0 ? TEXT("Infinity") : TEXT("-Infinity"));
        return;
    }
    if (n < 0.0)
        put(out, TEXT("-"));
    uint64_t bits;
    double magnitude = fabs(n);
    memcpy(&bits, &magnitude, sizeof bits);
    struct u64_i32_pair shortest = text_shortest_f64_even(bits);
    struct u8_x20 buf = {};
    struct slice digits = text_ascii(shortest.first, &buf);
    js_layout(digits, shortest.second - 1, out);
}

// js.rs:45-70
void js_layout(struct slice digits, int32_t exponent, struct builder *out) {
    int32_t k = (int32_t)digits.length;
    int32_t point = exponent + 1;
    if (k <= point && point <= 21) {
        put(out, digits);
        text_push_zeros(out, (size_t)(point - k));
    } else if (0 < point && point <= 21) {
        put(out, slice_to(digits, (uint32_t)point));
        put(out, TEXT("."));
        put(out, slice_from(digits, (uint32_t)point));
    } else if (-6 < point && point <= 0) {
        put(out, TEXT("0."));
        text_push_zeros(out, (size_t)-point);
        put(out, digits);
    } else {
        put(out, slice_to(digits, 1));
        if (k > 1) {
            put(out, TEXT("."));
            put(out, slice_from(digits, 1));
        }
        put(out, TEXT("e"));
        put(out, exponent < 0 ? TEXT("-") : TEXT("+"));
        uint64_t magnitude = (uint64_t)(exponent < 0 ? -(int64_t)exponent : exponent);
        struct u8_x20 ebuf = {};
        put(out, text_ascii(magnitude, &ebuf));
    }
}
