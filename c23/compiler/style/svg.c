// kernel/style/src/svg/mod.rs
#include "style.h"

const struct paint PAINT_BLACK = {.kind = PAINT_COLOR,
                                  .color = {.kind = COLOR_VALUE_FIXED, .fixed = {.value = 255}}};
const struct paint PAINT_WHITE = {.kind = PAINT_COLOR,
                                  .color = {.kind = COLOR_VALUE_FIXED, .fixed = {.value = 4294967295u}}};

// mod.rs:105-122
struct paint_option paint_parse(struct slice css) {
    struct slice t = slice_trim(css);
    if (t.length < 4 || !slice_equal_ignore_case(slice_to(t, 4), TEXT("url(")))
        return paint_parse_non_url(t);
    struct slice_slice_pair_option server = color_paint_url(slice_from(t, 4));
    if (!server.some)
        return (struct paint_option){};
    struct paint_fallback fallback = {.kind = PAINT_FALLBACK_DEFAULT};
    struct slice rest = server.value.second;
    if (rest.length) {
        struct paint_option inner = paint_parse_non_url(rest);
        if (!inner.some)
            return (struct paint_option){};
        switch (inner.value.kind) {
        case PAINT_NONE:
            fallback = (struct paint_fallback){.kind = PAINT_FALLBACK_NONE};
            break;
        case PAINT_CURRENT_COLOR:
            fallback = (struct paint_fallback){.kind = PAINT_FALLBACK_CURRENT_COLOR};
            break;
        case PAINT_COLOR:
            fallback = (struct paint_fallback){.kind = PAINT_FALLBACK_COLOR, .color = inner.value.color};
            break;
        case PAINT_URL:
            UNREACHABLE("a paint fallback is not a paint server");
        }
    }
    return (struct paint_option){true, {.kind = PAINT_URL, .url = {server.value.first, fallback}}};
}

// mod.rs:124-137
struct paint_option paint_parse_non_url(struct slice t) {
    if (slice_is_ignore_case(t, "none"))
        return (struct paint_option){true, {.kind = PAINT_NONE}};
    if (slice_is_ignore_case(t, "currentcolor"))
        return (struct paint_option){true, {.kind = PAINT_CURRENT_COLOR}};
    struct color_value_option pair = color_value_parse_light_dark(t);
    if (pair.some)
        return (struct paint_option){true, {.kind = PAINT_COLOR, .color = pair.value}};
    // Named colours other than `transparent` are refused, as on every colour row (`Color::parse`).
    struct style_color_option plain = style_color_parse(t);
    if (!plain.some)
        return (struct paint_option){};
    struct color_value fixed = {.kind = COLOR_VALUE_FIXED, .fixed = plain.value};
    return (struct paint_option){true, {.kind = PAINT_COLOR, .color = fixed}};
}

// mod.rs:214-216
struct paint_order paint_order_default(void) {
    return (struct paint_order){{{0, 1, 2}}};
}

// mod.rs:222-258
struct paint_order_option paint_order_parse(struct slice css) {
    struct slice t = slice_trim(css);
    if (slice_is_ignore_case(t, "normal"))
        return (struct paint_order_option){true, paint_order_default()};
    struct u8_x3 order = {};
    uint32_t len = 0;
    uint8_t seen = 0;
    EACH (w, slice_split_whitespace(t)) {
        uint8_t v;
        if (slice_equal_ignore_case(*w, TEXT("fill")))
            v = 0;
        else if (slice_equal_ignore_case(*w, TEXT("stroke")))
            v = 1;
        else if (slice_equal_ignore_case(*w, TEXT("markers")))
            v = 2;
        else
            return (struct paint_order_option){};
        uint8_t bit = 1u << v;
        if (seen & bit)
            return (struct paint_order_option){};
        seen |= bit;
        order.at[len++] = v;
    }
    if (!len)
        return (struct paint_order_option){};
    // The keywords not written follow in their normal order.
    for (uint8_t v = 0; v < 3; v++)
        if (!(seen & (1u << v)))
            order.at[len++] = v;
    return (struct paint_order_option){true, {.value = order}};
}

// mod.rs:283-295
struct marker_ref_option marker_ref_parse(struct slice css) {
    struct slice t = slice_trim(css);
    if (slice_is_ignore_case(t, "none"))
        return (struct marker_ref_option){true, {}};
    struct slice inner;
    if (t.length < 4 || !slice_equal_ignore_case(slice_to(t, 4), TEXT("url("))
        || !slice_strip_suffix(slice_from(t, 4), TEXT(")"), &inner))
        return (struct marker_ref_option){};
    struct slice id = slice_trim_of(slice_trim(inner), TEXT("\"'"));
    struct slice target;
    if (!slice_strip_prefix(id, TEXT("#"), &target) || !target.length)
        return (struct marker_ref_option){};
    struct marker_ref marker = {{true, target}};
    return (struct marker_ref_option){true, marker};
}

// mod.rs:332-353
struct dash_array_option dash_array_parse(struct slice css) {
    struct slice t = slice_trim(css);
    if (slice_is_ignore_case(t, "none"))
        return (struct dash_array_option){true, {}};
    struct f32_list values = {};
    EACH (group, slice_split(t, TEXT(","))) {
        struct slice_list parts = slice_split_ascii_whitespace(*group);
        // A comma stands between two numbers.
        if (!parts.count)
            return (struct dash_array_option){};
        EACH (part, parts) {
            if (values.count == DASH_ARRAY_MAX)
                return (struct dash_array_option){};
            struct slice_option unit = word_strip_unit(*part, TEXT("px"));
            struct f32_option number = num_css_f32(unit.some ? unit.value : *part);
            if (!number.some || !(number.value >= 0.0f))
                return (struct dash_array_option){};
            PUSH(&values, number.value);
        }
    }
    return (struct dash_array_option){true, {values}};
}
