// contract/lower/src/warnings/contrast.rs
#include "../lower.h"

static struct f32_f32_f32_triple_option contrast_parse_opaque_srgb(struct slice raw);
static struct u8_x4_option contrast_parse_rgba(struct slice raw);
static float contrast_linear_channel(float c);
static bool contrast_meets_white_contrast(struct slice raw);

// contrast.rs:6-32
struct slice_slice_pair_option contrast_split_light_dark(struct slice raw) {
    struct slice trimmed = slice_trim(raw);
    if (!slice_starts(slice_ascii_lower(trimmed), TEXT("light-dark(")) || !slice_ends(trimmed, TEXT(")")))
        return (struct slice_slice_pair_option){};
    struct slice inner = slice_range(trimmed, TEXT("light-dark(").length, trimmed.length - 1);
    uint32_t depth = 0, comma = 0;
    bool has_comma = false;
    for (uint32_t i = 0; i < inner.length;) {
        uint32_t at = i, c = next_code_point(inner, &i);
        if (c == '(')
            depth++;
        else if (c == ')')
            depth = depth > 0 ? depth - 1 : 0;
        else if (c == ',' && depth == 0) {
            if (has_comma)
                return (struct slice_slice_pair_option){};
            has_comma = true;
            comma = at;
        }
    }
    if (!has_comma)
        return (struct slice_slice_pair_option){};
    struct slice a = slice_trim(slice_to(inner, comma));
    struct slice b = slice_trim(slice_from(inner, comma + 1));
    if (!a.length || !b.length)
        return (struct slice_slice_pair_option){};
    return (struct slice_slice_pair_option){true, {a, b}};
}

// contrast.rs:34-44
static struct f32_f32_f32_triple_option contrast_parse_opaque_srgb(struct slice raw) {
    struct color_parsed_option parsed = color_parse(slice_ascii_lower(slice_trim(raw)));
    if (!parsed.some || parsed.value.kind != COLOR_PARSED_LEGACY)
        return (struct f32_f32_f32_triple_option){};
    struct rgba8 c = parsed.value.legacy.srgb;
    if (!(fabs(c.a - 1.0) < 1e-4))
        return (struct f32_f32_f32_triple_option){};
    return (struct f32_f32_f32_triple_option){
        true, {(float)c.r / 255.0f, (float)c.g / 255.0f, (float)c.b / 255.0f}};
}

// contrast.rs:46-54
static struct u8_x4_option contrast_parse_rgba(struct slice raw) {
    struct color_parsed_option parsed = color_parse(slice_ascii_lower(slice_trim(raw)));
    if (!parsed.some || parsed.value.kind != COLOR_PARSED_LEGACY)
        return (struct u8_x4_option){};
    struct rgba8 c = parsed.value.legacy.srgb;
    uint8_t alpha = (uint8_t)round(fmin(fmax(c.a, 0.0), 1.0) * 255.0);
    return (struct u8_x4_option){true, {{c.r, c.g, c.b, alpha}}};
}

// contrast.rs:56-62
static float contrast_linear_channel(float c) {
    if (c <= 0.04045f)
        return c / 12.92f;
    return powf((c + 0.055f) / 1.055f, 2.4f);
}

// contrast.rs:65-67
float contrast_relative_luminance(float r, float g, float b) {
    return 0.2126f * contrast_linear_channel(r) + 0.7152f * contrast_linear_channel(g)
           + 0.0722f * contrast_linear_channel(b);
}

// contrast.rs:71-77
// True when `raw` is an opaque sRGB colour achieving >= 3:1 WCAG contrast against `#ffffff` (`LLP
// 1116.020 D7` / `LLP 1261.000`).
static bool contrast_meets_white_contrast(struct slice raw) {
    struct f32_f32_f32_triple_option rgb = contrast_parse_opaque_srgb(raw);
    if (!rgb.some)
        return false;
    float lum = contrast_relative_luminance(rgb.value.first, rgb.value.second, rgb.value.third);
    return (1.0f + 0.05f) / (lum + 0.05f) >= 3.0f;
}

// contrast.rs:81-89
bool contrast_same_light_dark(struct slice raw) {
    struct slice_slice_pair_option sides = contrast_split_light_dark(raw);
    if (!sides.some)
        return false;
    struct u8_x4_option left = contrast_parse_rgba(sides.value.first);
    struct u8_x4_option right = contrast_parse_rgba(sides.value.second);
    return left.some && right.some && u8_x4_equal(&left.value, &right.value) && left.value.at[3] > 0;
}

// contrast.rs:93-108
bool contrast_dark_accent_fill(const struct expr *e) {
    switch (e->kind) {
    case EXPR_STR: {
        if (slice_is(e->str.text, "AccentColor"))
            return true;
        struct slice_slice_pair_option sides = contrast_split_light_dark(e->str.text);
        return sides.some && contrast_meets_white_contrast(sides.value.first)
               && contrast_meets_white_contrast(sides.value.second);
    }
    case EXPR_TERNARY:
        return contrast_dark_accent_fill(e->ternary.yes) && contrast_dark_accent_fill(e->ternary.no);
    case EXPR_LET:
        return contrast_dark_accent_fill(e->let.body);
    default:
        return false;
    }
}

// contrast.rs:112-127
// One arm of a conditional label, against the matching arm of its fill.
static bool contrast_paired_arm(const struct expr *text, const struct expr *fill) {
    if (text->kind != EXPR_STR)
        return false;
    if (warnings_white(text->str.text))
        return contrast_dark_accent_fill(fill);
    return roles_role(text->str.text).some;
}

bool contrast_paired_label(const struct expr *foreground, const struct expr *background) {
    if (foreground->kind != EXPR_TERNARY || background->kind != EXPR_TERNARY)
        return false;
    const struct expr *fg = foreground->ternary.condition, *bg = background->ternary.condition;
    if (fg->kind != EXPR_IDENT || bg->kind != EXPR_IDENT || !slice_equal(fg->ident.name, bg->ident.name))
        return false;
    return contrast_paired_arm(foreground->ternary.yes, background->ternary.yes)
           && contrast_paired_arm(foreground->ternary.no, background->ternary.no);
}
