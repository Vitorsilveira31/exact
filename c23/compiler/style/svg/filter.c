// kernel/style/src/svg/filter.rs
#include "../style.h"

static struct slice_list filter_split_words(struct slice t);
static struct f32_option filter_one(struct slice arg, float fallback);

// filter.rs:45-56
struct f32_option_option filter_amount(struct slice arg) {
    struct slice t = slice_trim(arg);
    if (!t.length)
        return (struct f32_option_option){true, {}};
    struct slice n = t;
    double k = 1.0;
    if (slice_strip_suffix(t, TEXT("%"), &n))
        k = 0.01;
    struct f64_option number = num_css_f64(n);
    if (!number.some)
        return (struct f32_option_option){};
    double v = number.value * k;
    if (!(v >= 0.0 && isfinite((float)v)))
        return (struct f32_option_option){};
    return (struct f32_option_option){true, {true, (float)v}};
}

// filter.rs:59-61
struct f32_option filter_px(struct slice t) {
    return style_parse_pixel_length(slice_trim(t));
}

// filter.rs:65-80
struct f32_option filter_angle(struct slice t) {
    struct slice text = slice_trim(t);
    static const struct slice_f64_pair UNITS[] = {
        {TEXT("deg"), 1.0},
        {TEXT("grad"), 0.9},
        {TEXT("rad"), (180.0 / M_PI)},
        {TEXT("turn"), 360.0},
    };
    for (size_t i = 0; i < sizeof UNITS / sizeof *UNITS; i++) {
        struct slice unit = UNITS[i].first;
        uint32_t at = text.length > unit.length ? text.length - unit.length : 0;
        if (!slice_equal_ignore_case(slice_from(text, at), unit))
            continue;
        struct f64_option number = num_css_f64(slice_to(text, at));
        if (!number.some)
            return (struct f32_option){};
        float v = (float)(number.value * UNITS[i].second);
        if (!isfinite(v))
            return (struct f32_option){};
        return (struct f32_option){true, v};
    }
    struct f64_option number = num_css_f64(text);
    if (!number.some || number.value != 0.0)
        return (struct f32_option){};
    return (struct f32_option){true, 0.0f};
}

// filter.rs:85-87
struct filter_list_option filter_list_parse(struct slice css) {
    return filter_list_grammar(css);
}

// filter.rs:90-189
struct filter_list_option filter_list_grammar(struct slice css) {
    struct slice t = slice_trim(css);
    if (slice_is_ignore_case(t, "none"))
        return (struct filter_list_option){true, {}};
    struct filter_fn_list out = {};
    struct slice rest = t;
    while (rest.length) {
        uint32_t open = slice_find(rest, TEXT("("), 0);
        if (open == NONE)
            return (struct filter_list_option){};
        // A function's name meets its parenthesis: `saturate (2)` is not a function.
        struct slice name = slice_ascii_lower(slice_to(rest, open));
        // The matching parenthesis: a colour may hold its own.
        int32_t depth = 0;
        bool found = false;
        uint32_t close = 0;
        for (uint32_t i = open; i < rest.length && !found;) {
            uint32_t at = i, c = next_code_point(rest, &i);
            if (c == '(')
                depth++;
            else if (c == ')')
                depth--;
            if (depth == 0) {
                close = at;
                found = true;
            }
        }
        if (!found)
            return (struct filter_list_option){};
        struct slice arg = slice_range(rest, open + 1, close);
        rest = slice_trim_start(slice_from(rest, close + 1));

        struct filter_fn fn = {};
        if (slice_is(name, "url")) {
            struct slice id = slice_trim_of(slice_trim(arg), TEXT("\"'"));
            struct slice target;
            if (!slice_strip_prefix(id, TEXT("#"), &target) || !target.length)
                return (struct filter_list_option){};
            fn = (struct filter_fn){.kind = FILTER_FN_URL, .url = target};
        } else if (slice_is(name, "blur")) {
            float blur = 0.0f;
            if (slice_trim(arg).length) {
                struct f32_option length = filter_px(arg);
                if (!length.some || !(length.value >= 0.0f))
                    return (struct filter_list_option){};
                blur = length.value;
            }
            fn = (struct filter_fn){.kind = FILTER_FN_BLUR, .blur = blur};
        } else if (slice_is(name, "brightness")) {
            struct f32_option value = filter_one(arg, 1.0f);
            if (!value.some)
                return (struct filter_list_option){};
            fn = (struct filter_fn){.kind = FILTER_FN_BRIGHTNESS, .brightness = value.value};
        } else if (slice_is(name, "contrast")) {
            struct f32_option value = filter_one(arg, 1.0f);
            if (!value.some)
                return (struct filter_list_option){};
            fn = (struct filter_fn){.kind = FILTER_FN_CONTRAST, .contrast = value.value};
        } else if (slice_is(name, "grayscale")) {
            struct f32_option value = filter_one(arg, 1.0f);
            if (!value.some)
                return (struct filter_list_option){};
            fn = (struct filter_fn){.kind = FILTER_FN_GRAYSCALE, .grayscale = fminf(value.value, 1.0f)};
        } else if (slice_is(name, "invert")) {
            struct f32_option value = filter_one(arg, 1.0f);
            if (!value.some)
                return (struct filter_list_option){};
            fn = (struct filter_fn){.kind = FILTER_FN_INVERT, .invert = fminf(value.value, 1.0f)};
        } else if (slice_is(name, "opacity")) {
            struct f32_option value = filter_one(arg, 1.0f);
            if (!value.some)
                return (struct filter_list_option){};
            fn = (struct filter_fn){.kind = FILTER_FN_OPACITY, .opacity = fminf(value.value, 1.0f)};
        } else if (slice_is(name, "saturate")) {
            struct f32_option value = filter_one(arg, 1.0f);
            if (!value.some)
                return (struct filter_list_option){};
            fn = (struct filter_fn){.kind = FILTER_FN_SATURATE, .saturate = value.value};
        } else if (slice_is(name, "sepia")) {
            struct f32_option value = filter_one(arg, 1.0f);
            if (!value.some)
                return (struct filter_list_option){};
            fn = (struct filter_fn){.kind = FILTER_FN_SEPIA, .sepia = fminf(value.value, 1.0f)};
        } else if (slice_is(name, "hue-rotate")) {
            float degrees = 0.0f;
            if (slice_trim(arg).length) {
                struct f32_option angle = filter_angle(arg);
                if (!angle.some)
                    return (struct filter_list_option){};
                degrees = angle.value;
            }
            fn = (struct filter_fn){.kind = FILTER_FN_HUE_ROTATE, .hue_rotate = degrees};
        } else if (slice_is(name, "drop-shadow")) {
            float lengths[3] = {};
            uint32_t nlen = 0;
            // Option<Option<ColorValue>>: `some` once a colour word is seen, `value` empty for `currentcolor`.
            struct color_value_option_option color = {};
            // The lengths are together: a colour after the first ends them (`<color>? && <length>{2,3}`).
            bool ended = false;
            EACH (word, filter_split_words(arg)) {
                struct f32_option length = filter_px(*word);
                if (length.some && nlen < 3 && !ended) {
                    lengths[nlen] = length.value;
                    nlen++;
                } else if (!color.some) {
                    ended = nlen > 0;
                    color.some = true;
                    if (slice_equal_ignore_case(*word, TEXT("currentcolor"))) {
                        color.value = (struct color_value_option){};
                    } else {
                        struct color_value_option value = color_value_parse_light_dark(*word);
                        if (!value.some) {
                            struct style_color_option plain = style_color_parse(*word);
                            if (!plain.some)
                                return (struct filter_list_option){};
                            value = (struct color_value_option){
                                true, {.kind = COLOR_VALUE_FIXED, .fixed = plain.value}};
                        }
                        color.value = value;
                    }
                } else {
                    return (struct filter_list_option){};
                }
            }
            if (nlen < 2 || (nlen == 3 && lengths[2] < 0.0f))
                return (struct filter_list_option){};
            fn =
                (struct filter_fn){.kind = FILTER_FN_DROP_SHADOW,
                                   .drop_shadow = {lengths[0], lengths[1], nlen == 3 ? lengths[2] : 0.0f,
                                                   color.some ? color.value : (struct color_value_option){}}};
        } else {
            return (struct filter_list_option){};
        }
        PUSH(&out, fn);
    }
    return (struct filter_list_option){true, {out}};
}

// filter.rs:247-259
// Words separated by white space, a function's parentheses kept whole.
static struct slice_list filter_split_words(struct slice t) {
    struct slice_list words = {};
    int32_t depth = 0;
    uint32_t start = 0;
    for (uint32_t i = 0; i < t.length;) {
        uint32_t at = i, c = next_code_point(t, &i);
        if (c == '(')
            depth++;
        else if (c == ')')
            depth--;
        else if (is_whitespace(c) && depth == 0) {
            if (at > start)
                PUSH(&words, slice_range(t, start, at));
            start = i;
        }
    }
    if (t.length > start)
        PUSH(&words, slice_range(t, start, t.length));
    return words;
}

// filter.rs:126: `amount(arg).map(|a| a.unwrap_or(d))`, the number of a filter function.
static struct f32_option filter_one(struct slice arg, float fallback) {
    struct f32_option_option amount = filter_amount(arg);
    if (!amount.some)
        return (struct f32_option){};
    return (struct f32_option){true, amount.value.some ? amount.value.value : fallback};
}
