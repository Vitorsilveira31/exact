// kernel/style/src/style/space.rs
#include "../style.h"

static struct f32_x3_option space_axis_only(struct slice text);
static struct vec2_vec2_f32_triple_option space_translate_parts(struct slice text);
static struct f32_option space_text_fit(struct slice text);

// space.rs:24-33
bool space_velocity(struct slice text, struct vec2 *out, struct style_value_error *error) {
    struct slice_list words = slice_split_whitespace(text);
    if (words.count == 2) {
        struct f32_option x = num_css_f32(words.at[0]), y = num_css_f32(words.at[1]);
        if (x.some && y.some) {
            *out = (struct vec2){x.value, y.value};
            return true;
        }
    }
    *error =
        (struct style_value_error){.kind = STYLE_VALUE_ERROR_WRONG_KIND,
                                   .wrong_kind = {GENERATED_STYLE_ID_TRANSLATE_VELOCITY,
                                                  TEXT("two finite numbers, x and y velocity in CSS px/s")}};
    return false;
}

// space.rs:41-43
struct rotate_axis rotate_axis_default(void) {
    return (struct rotate_axis){.value = {.at = {0.0f, 0.0f, 1.0f}}};
}

// space.rs:48-53
struct f32_x3_f32_pair_option space_rotate(struct slice text) {
#if EXACT_WASM
    if (!SPACE_LINKED.some)
        return (struct f32_x3_f32_pair_option){};
    return SPACE_LINKED.value.first.call(text);
#else
    return rotation_parse(text);
#endif
}

// space.rs:59-64
struct rotate_axis_option rotate_axis_parse(struct slice css) {
#if EXACT_WASM
    if (!SPACE_LINKED.some)
        return (struct rotate_axis_option){};
    return SPACE_LINKED.value.second.call(css);
#else
    return rotate_axis_grammar(css);
#endif
}

// space.rs:66-73
struct rotate_axis_option rotate_axis_grammar(struct slice css) {
    struct f32_x3_option axis = space_axis_only(css);
    if (!axis.some) {
        struct f32_x3_f32_pair_option rotation = rotation_parse(css);
        if (!rotation.some)
            return (struct rotate_axis_option){};
        axis = (struct f32_x3_option){true, rotation.value.first};
    }
    if (axis.value.at[0] == 0.0f && axis.value.at[1] == 0.0f)
        return (struct rotate_axis_option){true, rotate_axis_default()};
    return (struct rotate_axis_option){true, {axis.value}};
}

// space.rs:97-128
// An axis on its own: `x`, `y`, `z` or three numbers.
static struct f32_x3_option space_axis_only(struct slice text) {
    struct slice_list words = slice_split_ascii_whitespace(text);
    if (words.count == 1) {
        struct slice word = words.at[0];
        if (slice_equal_ignore_case(word, TEXT("x")))
            return (struct f32_x3_option){true, {{1.0f, 0.0f, 0.0f}}};
        if (slice_equal_ignore_case(word, TEXT("y")))
            return (struct f32_x3_option){true, {{0.0f, 1.0f, 0.0f}}};
        if (slice_equal_ignore_case(word, TEXT("z")))
            return (struct f32_x3_option){true, {{0.0f, 0.0f, 1.0f}}};
        return (struct f32_x3_option){};
    }
    if (words.count == 3) {
        struct f32_option x = num_css_f32(words.at[0]), y = num_css_f32(words.at[1]),
                          z = num_css_f32(words.at[2]);
        if (x.some && y.some && z.some && (x.value != 0.0f || y.value != 0.0f || z.value != 0.0f))
            return (struct f32_x3_option){true, {{x.value, y.value, z.value}}};
    }
    return (struct f32_x3_option){};
}

// One x or y token of `translate`: `(length, percentage)`, one of the two being zero.
static struct f32_f32_pair_option space_translate_axis(struct slice token) {
    struct slice number;
    if (slice_strip_suffix(token, TEXT("%"), &number)) {
        struct f32_option percent = style_parse_pixel_length(format("{}px", number));
        return percent.some ? (struct f32_f32_pair_option){true, {0.0f, percent.value}}
                            : (struct f32_f32_pair_option){};
    }
    struct f32_option length = style_parse_pixel_length(token);
    return length.some ? (struct f32_f32_pair_option){true, {length.value, 0.0f}}
                       : (struct f32_f32_pair_option){};
}

// space.rs:134-153
// `translate`'s x, y and z: x and y are each a length in px (unitless zero allowed) or a
// percentage of the node's own border box, and optional z is a length in px. `none` is
// deliberately not zero: CSS gives the two different containing-block and stacking semantics;
// `calc()` is refused.
static struct vec2_vec2_f32_triple_option space_translate_parts(struct slice text) {
    // CSS whitespace is TAB, LF, FF, CR and SPACE; ASCII VT is not included.
    struct slice_list parts = slice_split_ascii_whitespace(text);
    if (parts.count == 0 || parts.count > 3)
        return (struct vec2_vec2_f32_triple_option){};
    struct f32_f32_pair_option x = space_translate_axis(parts.at[0]);
    if (!x.some)
        return (struct vec2_vec2_f32_triple_option){};
    struct f32_f32_pair_option y = {true, {0.0f, 0.0f}};
    if (parts.count > 1) {
        y = space_translate_axis(parts.at[1]);
        if (!y.some)
            return (struct vec2_vec2_f32_triple_option){};
    }
    float z = 0.0f;
    if (parts.count > 2) {
        struct f32_option depth = style_parse_pixel_length(parts.at[2]);
        if (!depth.some)
            return (struct vec2_vec2_f32_triple_option){};
        z = depth.value;
    }
    return (struct vec2_vec2_f32_triple_option){
        true,
        {{x.value.first, y.value.first}, {x.value.second, y.value.second}, z},
    };
}

// space.rs:156-159
// `translate`'s x and y as `(lengths, percentages)`.
struct vec2_vec2_pair_option space_translate(struct slice text) {
    struct vec2_vec2_f32_triple_option parts = space_translate_parts(text);
    if (!parts.some)
        return (struct vec2_vec2_pair_option){};
    return (struct vec2_vec2_pair_option){true, {parts.value.first, parts.value.second}};
}

// space.rs:163-166
// `translate`'s z: its third length, 0 when it has two or fewer, validating x and y with the same
// reader as `translate`.
struct f32_option space_translate_z(struct slice text) {
    struct vec2_vec2_f32_triple_option parts = space_translate_parts(text);
    if (!parts.some)
        return (struct f32_option){};
    return (struct f32_option){true, parts.value.third};
}

// space.rs:169-175
struct f32_option space_perspective(struct slice text) {
    struct slice t = slice_trim(text);
    if (slice_equal_ignore_case(t, TEXT("none")))
        return (struct f32_option){true, 0.0f};
    struct f32_option length = style_parse_pixel_length(t);
    if (length.some && length.value >= 0.0f)
        return length;
    return (struct f32_option){};
}

// space.rs:179-201
struct f32_option space_font_stretch(struct slice text) {
    static const struct slice_f32_pair KEYWORDS[] = {
        {TEXT("ultra-condensed"), 50.0f}, {TEXT("extra-condensed"), 62.5f}, {TEXT("condensed"), 75.0f},
        {TEXT("semi-condensed"), 87.5f},  {TEXT("normal"), 100.0f},         {TEXT("semi-expanded"), 112.5f},
        {TEXT("expanded"), 125.0f},       {TEXT("extra-expanded"), 150.0f}, {TEXT("ultra-expanded"), 200.0f},
    };
    struct slice t = slice_trim(text);
    struct slice number;
    if (slice_strip_suffix(t, TEXT("%"), &number)) {
        float value;
        struct parse_float_error error = {};
        if (!num_css_f64(number).some || !num_parse_f32(number, &value, &error) || !isfinite(value)
            || value < 0.0f)
            return (struct f32_option){};
        return (struct f32_option){true, value};
    }
    for (size_t i = 0; i < sizeof KEYWORDS / sizeof KEYWORDS[0]; i++)
        if (slice_equal_ignore_case(t, KEYWORDS[i].first))
            return (struct f32_option){true, KEYWORDS[i].second};
    return (struct f32_option){};
}

// space.rs:205-217
// `text-fit` (CSS Text 5) as the smallest size it draws a line at, in percent of the font size:
// `none` is 100. A line that shrinks names its limit.
static struct f32_option space_text_fit(struct slice text) {
    struct slice_list words = slice_split_ascii_whitespace(text);
    if (words.count == 1 && slice_equal_ignore_case(words.at[0], TEXT("none")))
        return (struct f32_option){true, 100.0f};
    if (words.count != 2 || !slice_equal_ignore_case(words.at[0], TEXT("shrink")))
        return (struct f32_option){};
    struct slice limit = {};
    if (!slice_strip_suffix(words.at[1], TEXT("%"), &limit))
        return (struct f32_option){};
    struct f64_option css = num_css_f64(limit);
    float value;
    struct parse_float_error error = {};
    if (!css.some || !(css.value > 0.0 && css.value <= 100.0) || !num_parse_f32(limit, &value, &error)
        || !(value > 0.0f))
        return (struct f32_option){};
    return (struct f32_option){true, value};
}

// Results of `space_f32_row`: the value, or the error it reports.
static struct f32_style_value_error_result_option space_row_ok(float value) {
    return (struct f32_style_value_error_result_option){true, {.ok = true, .value = value}};
}

static struct f32_style_value_error_result_option space_row_err(struct style_value_error error) {
    return (struct f32_style_value_error_result_option){true, {.ok = false, .error = error}};
}

static struct f32_style_value_error_result_option space_row_wrong(enum generated_style_id style,
                                                                  struct slice expected) {
    return space_row_err((struct style_value_error){
        .kind = STYLE_VALUE_ERROR_WRONG_KIND,
        .wrong_kind = {style, expected},
    });
}

// space.rs:225-298
struct f32_style_value_error_result_option space_f32_row(const struct style_value *value,
                                                         enum generated_style_id style) {
    switch (style) {
    // A -z axis is z with the angle turned the other way (`RotateAxis`).
    case GENERATED_STYLE_ID_ROTATE:
        if (value->kind == STYLE_VALUE_TEXT) {
            struct f32_x3_f32_pair_option rotation = space_rotate(value->text);
            if (!rotation.some)
                return space_row_wrong(
                    style, TEXT("an angle, and optionally an axis: `x`, `y`, `z` or three numbers"));
            struct f32_x3 axis = rotation.value.first;
            float deg = rotation.value.second;
            if (axis.at[0] == 0.0f && axis.at[1] == 0.0f && axis.at[2] < 0.0f)
                deg = -deg;
            return space_row_ok(deg);
        }
        break;
    case GENERATED_STYLE_ID_TRANSLATE_Z:
        if (value->kind == STYLE_VALUE_TEXT) {
            struct f32_option z = space_translate_z(value->text);
            if (!z.some)
                return space_row_wrong(style, TEXT("up to three lengths in px"));
            return space_row_ok(z.value);
        }
        // `translate: -50%` has no z.
        if (value->kind == STYLE_VALUE_PERCENT && isfinite(value->percent))
            return space_row_ok(0.0f);
        break;
    case GENERATED_STYLE_ID_PERSPECTIVE:
        if (value->kind == STYLE_VALUE_TEXT) {
            struct f32_option perspective = space_perspective(value->text);
            if (!perspective.some)
                return space_row_wrong(style, TEXT("`none` or a nonnegative length"));
            return space_row_ok(perspective.value);
        }
        if (value->kind == STYLE_VALUE_NUMBER && (isnan(value->number) || value->number < 0.0))
            return space_row_wrong(style, TEXT("`none` or a nonnegative length"));
        break;
    case GENERATED_STYLE_ID_SYMBOL_VALUE:
        if (value->kind == STYLE_VALUE_TEXT && slice_equal_ignore_case(slice_trim(value->text), TEXT("none")))
            return space_row_ok(-1.0f);
        if (value->kind == STYLE_VALUE_NUMBER
            && ((value->number >= 0.0 && value->number <= 1.0) || value->number == -1.0))
            return space_row_ok((float)value->number);
        return space_row_wrong(style, TEXT("`none` or a number from 0 to 1"));
    case GENERATED_STYLE_ID_TEXT_STROKE_WIDTH:
        if (value->kind == STYLE_VALUE_NUMBER && isfinite((float)value->number) && value->number >= 0.0)
            return space_row_ok((float)value->number);
        if (value->kind == STYLE_VALUE_TEXT) {
            struct f32_color_value_option_pair stroke = {};
            struct slice reason = {};
            if (!stroke_parse(value->text, &stroke, &reason))
                return space_row_err((struct style_value_error){
                    .kind = STYLE_VALUE_ERROR_BAD_TEXT_STROKE,
                    .bad_text_stroke = {style, reason},
                });
            return space_row_ok(stroke.first);
        }
        return space_row_wrong(style, TEXT("a nonnegative width in px"));
    // CSS Fonts 4 §2.4: a nonnegative percentage or a keyword, never a bare number (LLP 1019 D8).
    case GENERATED_STYLE_ID_FONT_STRETCH:
        if (value->kind == STYLE_VALUE_PERCENT && isfinite((float)value->percent) && value->percent >= 0.0)
            return space_row_ok((float)value->percent);
        if (value->kind == STYLE_VALUE_TEXT) {
            struct f32_option stretch = space_font_stretch(value->text);
            if (!stretch.some)
                return space_row_wrong(style,
                                       TEXT("a nonnegative percentage or a keyword such as `condensed`"));
            return space_row_ok(stretch.value);
        }
        return space_row_wrong(style, TEXT("a nonnegative percentage or a keyword such as `condensed`"));
    case GENERATED_STYLE_ID_FIT: {
        struct f32_option limit = {};
        if (value->kind == STYLE_VALUE_TEXT)
            limit = space_text_fit(value->text);
        if (!limit.some)
            return space_row_wrong(
                style, TEXT("`none`, or `shrink` with the smallest size to draw at, such as `shrink 90%`"));
        return space_row_ok(limit.value);
    }
    default:
        break;
    }
    return (struct f32_style_value_error_result_option){};
}
