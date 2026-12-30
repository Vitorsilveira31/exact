// engine/core-plan/src/lists/margin.rs
#include "../core-plan.h"

// margin.rs:17-19
struct margin margin_default(void) {
    struct margin_length side = {MARGIN_LENGTH_PERCENT, .percent = 100.0};
    return (struct margin){.value = {.at = {side, side}}};
}

// One side of the text: a nonnegative finite px or % length.
static bool margin_length_parse(struct slice part, struct margin_length *out) {
    struct slice lower = slice_ascii_lower(part), number;
    if (slice_strip_suffix(lower, TEXT("px"), &number)) {
        out->kind = MARGIN_LENGTH_PX;
    } else if (slice_strip_suffix(lower, TEXT("%"), &number)) {
        out->kind = MARGIN_LENGTH_PERCENT;
    } else {
        return false;
    }
    double n;
    if (!slice_f64(number, &n) || !(isfinite(n) && n >= 0.0))
        return false;
    if (out->kind == MARGIN_LENGTH_PX)
        out->px = n;
    else
        out->percent = n;
    return true;
}

// margin.rs:25-41
struct margin_option margin_parse(struct slice text) {
    struct slice_list parts = slice_split_ascii_whitespace(text);
    if (parts.count != 1 && parts.count != 2)
        return (struct margin_option){};
    struct margin_length lengths[2];
    for (uint32_t i = 0; i < parts.count; i++) {
        if (!margin_length_parse(parts.at[i], &lengths[i]))
            return (struct margin_option){};
    }
    if (parts.count == 1)
        lengths[1] = lengths[0];
    return (struct margin_option){true, {.value = {.at = {lengths[0], lengths[1]}}}};
}

// margin.rs:43-48
struct f64_x2 margin_resolve(struct margin self, double port) {
    struct f64_x2 out;
    for (uint32_t i = 0; i < 2; i++) {
        struct margin_length side = self.value.at[i];
        out.at[i] = side.kind == MARGIN_LENGTH_PX ? side.px : port * side.percent / 100.0;
    }
    return out;
}
