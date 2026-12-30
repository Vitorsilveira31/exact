// host/svg-file/src/values.rs
#include "svg-file.h"

static struct u16_option values_relative_font_weight(struct slice keyword, uint16_t inherited);

// values.rs:4-23
struct slice values_presentation(struct slice name, struct slice value, uint16_t weight) {
    value = slice_trim(value);
    if (slice_is(name, "font-weight")) {
        struct slice keyword = slice_ascii_lower(value);
        struct u16_option converted = {};
        if (slice_is(keyword, "normal"))
            converted = (struct u16_option){true, 400};
        else if (slice_is(keyword, "bold"))
            converted = (struct u16_option){true, 700};
        else
            converted = values_relative_font_weight(keyword, weight);
        if (!converted.some)
            return value;
        return format("{}", converted.value);
    }
    if (slice_is(name, "font-style") && slice_is_ignore_case(value, "oblique"))
        return TEXT("italic");
    if (slice_is(name, "font-size")) {
        struct f32_option length = svg_file_length_pixels(value, false);
        if (!length.some)
            return value;
        return format("{}", length.value);
    }
    if (slice_in(name, "opacity", "fill-opacity", "stroke-opacity", "stop-opacity", "flood-opacity")) {
        struct slice number = {};
        if (!slice_strip_suffix(value, TEXT("%"), &number))
            return value;
        double n = 0;
        struct parse_float_error error = {};
        if (!num_parse_f64(slice_trim(number), &n, &error) || !isfinite(n))
            return value;
        return format("{}", n / 100.0);
    }
    return value;
}

// CSS Fonts 4 §2.2.1: a relative weight against the parent's computed weight.
static struct u16_option values_relative_font_weight(struct slice keyword, uint16_t inherited) {
    if (slice_is(keyword, "bolder")) {
        if (inherited < 350)
            return (struct u16_option){true, 400};
        if (inherited < 550)
            return (struct u16_option){true, 700};
        return (struct u16_option){true, (uint16_t)(inherited > 900 ? inherited : 900)};
    }
    if (slice_is(keyword, "lighter")) {
        if (inherited < 550)
            return (struct u16_option){true, (uint16_t)(inherited < 100 ? inherited : 100)};
        if (inherited < 750)
            return (struct u16_option){true, 400};
        return (struct u16_option){true, 700};
    }
    return (struct u16_option){};
}

// One family of a comma-separated list, as the closure of values.rs:47-82 reads it. `count` is its place in the
// list; a list of more than 64 families is refused.
static bool family_item(struct css_parser *p, uint32_t count, struct bool_slice_pair *out,
                        struct css_error *error) {
    if (count > 64)
        return false;
    struct css_state start = css_state(p);
    struct slice text = {};
    struct css_error ignored = {};
    if (css_expect_string(p, &text, &ignored)) {
        if (text.length == 0)
            return false;
        *out = (struct bool_slice_pair){true, text};
        return true;
    }
    css_reset(p, start);
    struct slice name = {};
    if (!css_expect_ident(p, &name, error))
        return false;
    // The family list has at least one member for every name; `remove(0)` cannot fail here.
    struct bool_slice_pair_list members = typeface_family_members(name);
    bool generic = !members.at[0].first;
    struct slice canonical = members.at[0].second;
    while (!css_is_exhausted(p)) {
        if (generic)
            return false;
        struct css_token token = {};
        if (!css_next(p, &token, error) || token.kind != CSS_IDENT)
            return false;
        name = format("{} {}", name, token.text);
    }
    if (slice_in(slice_ascii_lower(name), "initial", "inherit", "unset", "revert", "revert-layer", "default"))
        return false;
    if (generic)
        name = canonical;
    *out = (struct bool_slice_pair){!generic, name};
    return true;
}

// values.rs:42-85
struct bool_slice_pair_list_option values_families(struct slice value) {
    struct css_parser p = css_parser_new(value);
    struct bool_slice_pair_list families = {};
    uint32_t count = 0;
    for (;;) {
        css_skip_whitespace(&p);
        struct css_parser inner = css_until(&p, CSS_BEFORE_COMMA);
        struct bool_slice_pair family = {};
        struct css_error error = {};
        count++;
        bool ok = family_item(&inner, count, &family, &error);
        if (!css_end_until(&p, &inner, ok, &error))
            return (struct bool_slice_pair_list_option){};
        PUSH(&families, family);
        struct css_token comma = {};
        struct css_error end = {};
        if (!css_next(&p, &comma, &end))
            break;
    }
    return (struct bool_slice_pair_list_option){true, families};
}
