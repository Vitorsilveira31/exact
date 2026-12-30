// kernel/style/src/style.rs
#include "style.h"

#define DIMENSION_FORMS                                                                                      \
    "number, px, rem or em length, viewport length (vw/vh/vmin/vmax/svw/svh/lvw/lvh/dvw/dvh), "              \
    "container length (cqw/cqh/cqi/cqb/cqmin/cqmax), percent, auto, env(safe-area-inset-*), "                \
    "env(viewport-segment-* x y), a calc() of these (+ and - between lengths, * and / by a number), "        \
    "or min()/max()/clamp() of these"

static struct color_value_option parse_light_dark_or_fixed(void *context, struct slice text);

// A parse refusal of a length text, as the row reports it.
static struct style_value_error refused_by(enum generated_style_id style, struct parse_refused refused) {
    if (refused.kind == PARSE_REFUSED_ENV)
        return (struct style_value_error){.kind = STYLE_VALUE_ERROR_BAD_ENV, .bad_env = {style, refused.env}};
    return (struct style_value_error){.kind = STYLE_VALUE_ERROR_BAD_COMPARISON,
                                      .bad_comparison = {style, refused.comparison}};
}

// style.rs:520-640
bool style_value_dimension(const struct style_value *self, enum generated_style_id style, bool admits_auto,
                           struct dimension *out, struct style_value_error *error) {
    bool text = self->kind == STYLE_VALUE_TEXT;
    bool is_plain_text = text && !slice_contains(self->text, TEXT("("));
    bool max_size = style == GENERATED_STYLE_ID_MAX_WIDTH || style == GENERATED_STYLE_ID_MAX_HEIGHT;
    struct slice trimmed = text ? slice_trim_of(self->text, TEXT("\t\n\f\r ")) : (struct slice){};
    // An `env()` with a fallback is substituted before this row's grammar reads the value (CSS Environment
    // Variables 1 §3): held as written, its syntax checked. Only a text with a `(` can hold one, so the other
    // arms never reach this check.
    bool substitutes = false;
    if (text && !is_plain_text) {
        struct parse_refused refused;
        if (!owner_substitutes(self->text, &substitutes, &refused)) {
            *error = refused_by(style, refused);
            return false;
        }
    }
    struct dimension value;
    if (self->kind == STYLE_VALUE_NUMBER && isfinite((float)self->number)) {
        value = (struct dimension){.kind = DIMENSION_POINTS, .points = (float)self->number};
    } else if (self->kind == STYLE_VALUE_PERCENT && isfinite((float)self->percent)) {
        value = (struct dimension){.kind = DIMENSION_PERCENT, .percent = (float)self->percent};
    } else if (self->kind == STYLE_VALUE_AUTO && admits_auto) {
        value = (struct dimension){.kind = DIMENSION_AUTO};
    } else if (self->kind == STYLE_VALUE_AUTO) {
        *error = (struct style_value_error){.kind = STYLE_VALUE_ERROR_AUTO_NOT_ADMITTED,
                                            .auto_not_admitted = {style}};
        return false;
    } else if (text && max_size && slice_equal_ignore_case(trimmed, TEXT("none"))) {
        // CSS's initial maximum, the unbounded one `auto` already names here (LLP 1102 §3.11).
        value = (struct dimension){.kind = DIMENSION_AUTO};
    } else if (text && substitutes) {
        // Refuse a text the wire's string cannot carry
        if (trimmed.length > CODEC_MAX_STRING_BYTES) {
            *error = (struct style_value_error){.kind = STYLE_VALUE_ERROR_BAD_COMPARISON,
                                                .bad_comparison = {style, TOO_LONG}};
            return false;
        }
        *out = (struct dimension){.kind = DIMENSION_COMPARE,
                                  .compare = calc_comparison_substitution(trimmed, style)};
        return true;
    } else if (text) {
        // Container units all contain q. CSS escapes can spell it indirectly.
        bool maybe_container = false;
        for (uint32_t i = 0; i < trimmed.length; i++)
            maybe_container |= trimmed.at[i] == 'q' || trimmed.at[i] == 'Q' || trimmed.at[i] == '\\';
        struct dimension_option parsed = {};
        if (!is_plain_text || maybe_container) {
            struct parse_refused refused;
            if (!parse(self->text, &parsed, &refused)) {
                *error = refused_by(style, refused);
                return false;
            }
            if (!parsed.some && !is_plain_text) {
                enum env_refusal refusal;
                if (!env_parse(self->text, &parsed, &refusal)) {
                    *error = (struct style_value_error){.kind = STYLE_VALUE_ERROR_BAD_ENV,
                                                        .bad_env = {style, refusal}};
                    return false;
                }
            }
        }
        struct dimension_option found = parsed;
        if (!found.some && intrinsic_size_admitted(style)) {
            struct intrinsic_size_option size = intrinsic_size_parse(trimmed);
            if (size.some)
                found =
                    (struct dimension_option){true, {.kind = DIMENSION_INTRINSIC, .intrinsic = size.value}};
        }
        if (!found.some)
            found = viewport_parse(trimmed);
        if (!found.some) {
            struct f32_option pixels = style_parse_pixel_length(trimmed);
            if (pixels.some)
                found = (struct dimension_option){true, {.kind = DIMENSION_POINTS, .points = pixels.value}};
        }
        // CSS's absolute units (96 px to the inch) and a percentage written as text (LLP 1055.000 D4).
        if (!found.some)
            found = style_absolute_length(trimmed);
        if (!found.some) {
            struct slice expected;
            if (max_size)
                expected = TEXT("`none`, `min-content`, `max-content`, `fit-content`, " DIMENSION_FORMS);
            else if (intrinsic_size_admitted(style) && style != GENERATED_STYLE_ID_FLEX_BASIS)
                expected = TEXT("`min-content`, `max-content`, `fit-content`, " DIMENSION_FORMS);
            else
                expected = TEXT(DIMENSION_FORMS);
            *error = (struct style_value_error){.kind = STYLE_VALUE_ERROR_WRONG_KIND,
                                                .wrong_kind = {style, expected}};
            return false;
        }
        value = found.value;
    } else {
        *error = (struct style_value_error){
            .kind = STYLE_VALUE_ERROR_WRONG_KIND,
            .wrong_kind = {style,
                           TEXT("number, percent, auto, env(safe-area-inset-*), env(viewport-segment-* x y), "
                                "a calc() of these (+ and - between lengths, * and / by a number), "
                                "or min()/max()/clamp()")}};
        return false;
    }
    // A row CSS gives no percentage refuses one inside a math function
    // too: there is no basis to resolve it against (CSS Values 4 §10.9)
    if (generated_style_id_refuses_percent(style) && dimension_has_percent(&value)) {
        *error = (struct style_value_error){
            .kind = STYLE_VALUE_ERROR_WRONG_KIND,
            .wrong_kind = {style,
                           TEXT("a length or auto: CSS takes no percentage here, nor one inside calc(), "
                                "min(), max() or clamp()")}};
        return false;
    }
    // CSS clamps a math function to the row's range (CSS Values 4 §9.1)
    bool math = text && !is_plain_text && parse_names_math(self->text) && !parse_is_env(self->text);
    if (!cells_admits_lines(style))
        value = dimension_in_rows(value);
    return parse_signed(style, value, math, out, error);
}

// style.rs:646-653
bool style_value_color_value(const struct style_value *self, enum generated_style_id style,
                             struct color_value *out, struct style_value_error *error) {
    if (self->kind == STYLE_VALUE_TEXT) {
        struct color_value_option pair = color_value_parse_light_dark(self->text);
        if (pair.some) {
            *out = pair.value;
            return true;
        }
    }
    struct style_color color;
    if (!style_value_color(self, style, &color, error))
        return false;
    *out = color_value_from_style_color(color);
    return true;
}

// style.rs:656-674
// A colour keyword remains distinct from transparent paint.
bool style_value_keyword_color(const struct style_value *self,
                                                       enum generated_style_id style, struct slice keyword,
                                                       struct color_value_option *out,
                                                       struct style_value_error *error) {
    if (self->kind == STYLE_VALUE_AUTO && slice_is(keyword, "auto")) {
        *out = (struct color_value_option){};
        return true;
    }
    if (self->kind == STYLE_VALUE_TEXT && slice_equal_ignore_case(self->text, keyword)) {
        *out = (struct color_value_option){};
        return true;
    }
    // @ref LLP 1077 D7 — a colour, else the shorthand's colour part.
    if (self->kind == STYLE_VALUE_TEXT && style == GENERATED_STYLE_ID_TEXT_STROKE_COLOR) {
        struct color_value color;
        if (style_value_color_value(self, style, &color, error)) {
            *out = (struct color_value_option){true, color};
            return true;
        }
        struct f32_color_value_option_pair stroke;
        struct slice reason;
        if (!stroke_parse(self->text, &stroke, &reason)) {
            *error = (struct style_value_error){.kind = STYLE_VALUE_ERROR_BAD_TEXT_STROKE,
                                                .bad_text_stroke = {style, reason}};
            return false;
        }
        *out = stroke.second;
        return true;
    }
    struct color_value color;
    if (!style_value_color_value(self, style, &color, error))
        return false;
    *out = (struct color_value_option){true, color};
    return true;
}

// style.rs:676-689
bool style_value_color(const struct style_value *self, enum generated_style_id style, struct style_color *out,
                       struct style_value_error *error) {
    if (self->kind == STYLE_VALUE_NUMBER) {
        double n = self->number;
        if (isfinite(n) && n == trunc(n) && n >= 0.0 && n <= (double)UINT32_MAX) {
            *out = (struct style_color){(uint32_t)n};
            return true;
        }
    }
    if (self->kind == STYLE_VALUE_TEXT) {
        struct style_color_option color = style_color_parse(self->text);
        if (!color.some) {
            *error = (struct style_value_error){.kind = STYLE_VALUE_ERROR_BAD_COLOR, .bad_color = {style}};
            return false;
        }
        *out = color.value;
        return true;
    }
    *error = (struct style_value_error){.kind = STYLE_VALUE_ERROR_WRONG_KIND,
                                        .wrong_kind = {style, TEXT("color")}};
    return false;
}

// style.rs:691-733
bool style_value_vec2(const struct style_value *self, enum generated_style_id style, struct vec2 *out,
                      struct style_value_error *error) {
    bool translate = style == GENERATED_STYLE_ID_TRANSLATE || style == GENERATED_STYLE_ID_TRANSLATE_PERCENT;
    if (self->kind == STYLE_VALUE_VEC2 && isfinite(self->vec2.x) && isfinite(self->vec2.y)) {
        *out = (struct vec2){self->vec2.x, self->vec2.y};
        return true;
    }
    if (self->kind == STYLE_VALUE_TEXT && style == GENERATED_STYLE_ID_TRANSLATE_VELOCITY)
        return space_velocity(self->text, out, error);
    // @ref LLP 1077 D8 — each row sets its part of translate (lengths, percentages, z).
    if (self->kind == STYLE_VALUE_TEXT && translate) {
        struct vec2_vec2_pair_option parts = space_translate(self->text);
        if (!parts.some) {
            *error = (struct style_value_error){
                .kind = STYLE_VALUE_ERROR_WRONG_KIND,
                .wrong_kind = {
                    style,
                    TEXT("one or two lengths in px or percentages of the box (unitless zero allowed)")}};
            return false;
        }
        *out = style == GENERATED_STYLE_ID_TRANSLATE ? parts.value.first : parts.value.second;
        return true;
    }
    if (self->kind == STYLE_VALUE_NUMBER && style == GENERATED_STYLE_ID_SCALE
        && isfinite((float)self->number)) {
        *out = (struct vec2){(float)self->number, (float)self->number};
        return true;
    }
    if (self->kind == STYLE_VALUE_PERCENT && style == GENERATED_STYLE_ID_SCALE && isfinite(self->percent)) {
        float n = (float)(self->percent / 100.0);
        *out = (struct vec2){n, n};
        return true;
    }
    if (self->kind == STYLE_VALUE_TEXT && style == GENERATED_STYLE_ID_SCALE) {
        struct f32_x2_option scale = scale_parse(self->text);
        if (!scale.some) {
            *error =
                (struct style_value_error){.kind = STYLE_VALUE_ERROR_WRONG_KIND,
                                           .wrong_kind = {style, TEXT("one or two numbers or percentages")}};
            return false;
        }
        *out = (struct vec2){scale.value.at[0], scale.value.at[1]};
        return true;
    }
    // `translate: -50%`: one percentage, the x's, which the
    // compiler and the runner pass as a percentage.
    if (self->kind == STYLE_VALUE_PERCENT && isfinite(self->percent) && translate) {
        float x = style == GENERATED_STYLE_ID_TRANSLATE ? 0.0f : (float)self->percent;
        *out = (struct vec2){x, 0.0f};
        return true;
    }
    *error =
        (struct style_value_error){.kind = STYLE_VALUE_ERROR_WRONG_KIND, .wrong_kind = {style, TEXT("vec2")}};
    return false;
}

// style.rs:744-768
bool style_takes_text(enum generated_style_id style) {
    switch (generated_style_id_codec(style)) {
    case STYLE_CODEC_F32:
        return relative_admits_relative(style) || style == GENERATED_STYLE_ID_STROKE_WIDTH
               || style == GENERATED_STYLE_ID_STROKE_DASHOFFSET || style == GENERATED_STYLE_ID_ROTATE
               || style == GENERATED_STYLE_ID_TRANSLATE_Z || style == GENERATED_STYLE_ID_PERSPECTIVE
               || style == GENERATED_STYLE_ID_SYMBOL_VALUE || style == GENERATED_STYLE_ID_TEXT_STROKE_WIDTH
               || style == GENERATED_STYLE_ID_SHAPE_MARGIN || style == GENERATED_STYLE_ID_FONT_STRETCH
               || style == GENERATED_STYLE_ID_FIT;
    case STYLE_CODEC_U16:
        return style == GENERATED_STYLE_ID_SCROLL_EDGE_EFFECT;
    case STYLE_CODEC_U32:
    case STYLE_CODEC_I32:
        return false;
    default:
        return true;
    }
}

// CSS pixel length or unitless zero, shared by dimensions and translation.
// style.rs:774-779
// A CSS length in an absolute unit (96 px to the inch), or a percentage
// written as text, with the CSS number grammar `px` lengths use (LLP
// 1055.000 D4). Unitless text stays refused.
struct dimension_option style_absolute_length(struct slice token) {
    struct slice number;
    if (slice_strip_suffix(token, TEXT("%"), &number)) {
        struct f32_option percent = style_parse_css_f32(number);
        if (percent.some)
            return (struct dimension_option){true, {.kind = DIMENSION_PERCENT, .percent = percent.value}};
        return (struct dimension_option){};
    }
    struct f32_option points = svg_absolute_length(token, false);
    if (points.some)
        return (struct dimension_option){true, {.kind = DIMENSION_POINTS, .points = points.value}};
    return (struct dimension_option){};
}

// style.rs:781-784
struct f32_option style_parse_css_f32(struct slice number) {
    struct f64_option value = num_css_f64(number);
    if (!value.some || !(fabs(value.value) <= FLT_MAX))
        return (struct f32_option){};
    return (struct f32_option){true, (float)value.value};
}

// style.rs:786-803
struct f32_option style_parse_pixel_length(struct slice token) {
    bool pixels =
        token.length >= 2 && slice_equal_ignore_case(slice_from(token, token.length - 2), TEXT("px"));
    struct slice number = pixels ? slice_to(token, token.length - 2) : token;
    struct f64_option parsed = num_css_f64(number);
    if (!parsed.some)
        return (struct f32_option){};
    double value = parsed.value;
    uint32_t mantissa_end = 0;
    while (mantissa_end < number.length && number.at[mantissa_end] != 'e' && number.at[mantissa_end] != 'E')
        mantissa_end++;
    bool nonzero_digit = false;
    for (uint32_t i = 0; i < mantissa_end; i++)
        nonzero_digit |= is_ascii_digit((unsigned char)number.at[i]) && number.at[i] != '0';
    if (fabs(value) > FLT_MAX || (!pixels && nonzero_digit))
        return (struct f32_option){};
    return (struct f32_option){true, (float)value};
}

// style.rs:848-876
struct style_color color_value_resolve(struct color_value self, bool dark) {
    struct style_color_option accent = roles_painted_accent(self, dark);
    if (accent.some)
        return accent.value;
    // @ref LLP 1095 D4 — a role the theme replaces is what replaces it.
    struct color_value_option override = roles_painted_override(self);
    if (override.some)
        return color_value_resolve(override.value, dark);
    // @ref LLP 1095 D1 — a reference is what the host reported, else
    // its fallback pair.
    struct style_color_option reported = roles_reported(self, dark);
    if (reported.some)
        return reported.value;
    struct color_value fallback = color_value_fallback(self);
    if (fallback.kind == COLOR_VALUE_LIGHT_DARK)
        return dark ? fallback.light_dark.dark : fallback.light_dark.light;
    if (fallback.kind == COLOR_VALUE_FIXED)
        return fallback.fixed;
    return STYLE_COLOR_TRANSPARENT;
}

// style.rs:895-902
struct f64_x3_f64_pair_option color_value_moving_linear(struct color_value self) {
    if (self.kind != COLOR_VALUE_MOVING)
        return (struct f64_x3_f64_pair_option){};
    struct f64_x3 channels;
    for (uint32_t i = 0; i < 3; i++)
        channels.at[i] = self.moving.offsets.at[i] / 2048.0;
    return (struct f64_x3_f64_pair_option){true, {channels, self.moving.count / 255.0}};
}

// style.rs:907-936
struct color_value_option color_value_parse_light_dark(struct slice text) {
    struct slice start = slice_trim_start(text);
    // A hex colour cannot name a role, a profile or another colour
    // space. Leave it to the plain parser without scanning those
    // vocabularies (animated terminal runs use hex on every frame).
    if (slice_starts(start, TEXT("#")))
        return (struct color_value_option){};
    // @ref LLP 1095 D4 — a theme name, or a role the theme overrides,
    // reads the colour its entry stands for.
    struct color_value_option_option themed = theme_resolved(text, parse_light_dark_or_fixed, NULL);
    if (themed.some)
        return themed.value;
    struct u8_option role = roles_role(text);
    if (role.some)
        return (struct color_value_option){true, {.kind = COLOR_VALUE_ROLE, .role = role.value}};
    if (slice_starts(start, TEXT("-exact-platform-color(")))
        return roles_parse_platform(text);
    if (start.length >= 8 && slice_equal_ignore_case(slice_to(start, 8), TEXT("color(--")))
        return profiled_parse_profiled(text);
    struct color_value_option wide = wide_parse_wide(text);
    if (wide.some)
        return wide;
    return color_value_parse_pair(text);
}

// The callback of `theme_resolved`: a light-dark pair, else one legacy colour.
static struct color_value_option parse_light_dark_or_fixed(void *context, struct slice text) {
    (void)context;
    struct color_value_option pair = color_value_parse_light_dark(text);
    if (pair.some)
        return pair;
    struct style_color_option color = style_color_parse(text);
    if (color.some)
        return (struct color_value_option){true, color_value_from_style_color(color.value)};
    return (struct color_value_option){};
}

// style.rs:940-947
struct color_value_option color_value_parse_pair(struct slice text) {
    struct slice_option inner = color_light_dark_args(slice_trim(text));
    if (!inner.some)
        return (struct color_value_option){};
    struct size_option comma = color_top_level_comma(inner.value);
    if (!comma.some)
        return (struct color_value_option){};
    struct style_color_option light = style_color_parse(slice_to(inner.value, (uint32_t)comma.value));
    if (!light.some)
        return (struct color_value_option){};
    struct style_color_option dark = style_color_parse(slice_from(inner.value, (uint32_t)comma.value + 1));
    if (!dark.some)
        return (struct color_value_option){};
    return (struct color_value_option){
        true, {.kind = COLOR_VALUE_LIGHT_DARK, .light_dark = {light.value, dark.value}}};
}

// style.rs:953-955
struct color_value color_value_from_style_color(struct style_color c) {
    return (struct color_value){.kind = COLOR_VALUE_FIXED, .fixed = c};
}

// style.rs:1049-1055
bool style_set_grid_dynamic(struct style_props *style, enum generated_style_id id,
                                                    const struct style_value *value,
                                                    struct style_value_error *error) {
    return grid_set_dynamic(style, id, value, error);
}
