// kernel/style/src/style/backdrop.rs
#include "../style.h"

thread_local bool (*BACKDROP_LINKED)(struct slice, struct backdrop_filter *out, struct slice *error);

// backdrop.rs:35-40
bool backdrop_filter_check(struct slice text, struct backdrop_filter *out, struct slice *error) {
    if (!BACKDROP_LINKED) {
        *error = TEXT("`backdrop-filter` is not linked into this artifact (LLP 1053.000 §2)");
        return false;
    }
    return backdrop_parse(text, out, error);
}

// backdrop.rs:78-80
void backdrop_link(void) {
    clear_at_end(&BACKDROP_LINKED, sizeof BACKDROP_LINKED);
    BACKDROP_LINKED = backdrop_parse;
}

// backdrop.rs:83-143
bool backdrop_parse(struct slice text, struct backdrop_filter *out, struct slice *error) {
    text = slice_trim(text);
    if (slice_is_ignore_case(text, "none")) {
        *out = (struct backdrop_filter){};
        return true;
    }
    bool blur = false, saturation = false;
    struct backdrop_op_list ops = {};
    struct slice rest = text;
    while (rest.length) {
        uint32_t open = slice_find(rest, TEXT("("), 0);
        if (open == NONE) {
            *error = BACKDROP_EXPECTED;
            return false;
        }
        struct slice name = slice_to(rest, open);
        uint32_t close = slice_find(slice_from(rest, open), TEXT(")"), 0);
        if (close == NONE) {
            *error = BACKDROP_EXPECTED;
            return false;
        }
        close += open;
        struct slice argument = slice_trim(slice_range(rest, open + 1, close));
        rest = slice_trim_start(slice_from(rest, close + 1));
        if (slice_is_ignore_case(name, "blur")) {
            if (blur) {
                *error = TEXT("`backdrop-filter` takes one `blur()` in exact2 (LLP 1053.000 D1)");
                return false;
            }
            float sigma = 0.0f;
            if (argument.length) {
                struct f32_option length = style_parse_pixel_length(argument);
                if (!length.some) {
                    *error = TEXT("`blur()` takes a length in px (unitless zero)");
                    return false;
                }
                sigma = length.value;
            }
            if (!(isfinite(sigma) && sigma >= 0.0f)) {
                *error = TEXT("`blur()` takes a nonnegative length");
                return false;
            }
            blur = true;
            PUSH(&ops, (struct backdrop_op){BACKDROP_OP_BLUR, .blur = sigma});
        } else if (slice_is_ignore_case(name, "saturate")) {
            if (saturation) {
                *error = TEXT("`backdrop-filter` takes one `saturate()` in exact2 (LLP 1053.000 D1)");
                return false;
            }
            double amount = 1.0;
            if (argument.length) {
                struct slice number = argument;
                double divisor = 1.0;
                struct slice without_percent;
                if (slice_strip_suffix(argument, TEXT("%"), &without_percent)) {
                    number = without_percent;
                    divisor = 100.0;
                }
                struct f64_option parsed = num_css_f64(number);
                if (!parsed.some) {
                    *error = TEXT("`saturate()` takes a nonnegative number or percentage");
                    return false;
                }
                amount = parsed.value / divisor;
            }
            if (!isfinite((float)amount) || amount < 0.0) {
                *error = TEXT("`saturate()` takes a finite nonnegative number or percentage");
                return false;
            }
            saturation = true;
            PUSH(&ops, (struct backdrop_op){BACKDROP_OP_SATURATE, .saturate = (float)amount});
        } else {
            *error = backdrop_refused(slice_ascii_lower(name));
            return false;
        }
    }
    if (!ops.count) {
        *error = BACKDROP_EXPECTED;
        return false;
    }
    out->value = ops;
    return true;
}

// backdrop.rs:148-161
struct slice backdrop_refused(struct slice name) {
    if (slice_is(name, "brightness"))
        return TEXT("`brightness()` is CSS, but exact2's `backdrop-filter` builds only "
                    "`blur()` and `saturate()` (LLP 1053.000 D1)");
    if (slice_is(name, "contrast"))
        return TEXT("`contrast()` is CSS, but exact2's `backdrop-filter` builds only "
                    "`blur()` and `saturate()` (LLP 1053.000 D1)");
    if (slice_is(name, "grayscale"))
        return TEXT("`grayscale()` is CSS, but exact2's `backdrop-filter` builds only "
                    "`blur()` and `saturate()` (LLP 1053.000 D1)");
    if (slice_is(name, "hue-rotate"))
        return TEXT("`hue-rotate()` is CSS, but exact2's `backdrop-filter` builds only "
                    "`blur()` and `saturate()` (LLP 1053.000 D1)");
    if (slice_is(name, "invert"))
        return TEXT("`invert()` is CSS, but exact2's `backdrop-filter` builds only "
                    "`blur()` and `saturate()` (LLP 1053.000 D1)");
    if (slice_is(name, "opacity"))
        return TEXT("`opacity()` is CSS, but exact2's `backdrop-filter` builds only "
                    "`blur()` and `saturate()` (LLP 1053.000 D1)");
    if (slice_is(name, "sepia"))
        return TEXT("`sepia()` is CSS, but exact2's `backdrop-filter` builds only "
                    "`blur()` and `saturate()` (LLP 1053.000 D1)");
    if (slice_is(name, "drop-shadow"))
        return TEXT("`drop-shadow()` is CSS, but exact2's `backdrop-filter` builds only "
                    "`blur()` and `saturate()` (LLP 1053.000 D1)");
    if (slice_is(name, "url"))
        return TEXT("`url()` is CSS, but exact2's `backdrop-filter` builds only "
                    "`blur()` and `saturate()`; an SVG filter on a backdrop is not built (LLP 1053.000 D1)");
    return BACKDROP_EXPECTED;
}
