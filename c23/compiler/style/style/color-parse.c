// kernel/style/src/style/color_parse.rs
#include "../style.h"

// color_parse.rs:8-10
struct style_color_option style_color_parse(struct slice text) {
    struct u32_option parsed = color_parse_srgb(text);
    if (!parsed.some)
        return (struct style_color_option){};
    return (struct style_color_option){true, {parsed.value}};
}

// `(x).round() as u8`: Rust's cast saturates, and NaN becomes zero.
static uint8_t color_round_to_byte(double x) {
    double r = round(x);
    if (!(r > 0))
        return 0;
    if (r >= 255)
        return 255;
    return (uint8_t)r;
}

// `f64::clamp(0.0, 1.0)`, which keeps NaN.
static double color_clamp_unit(double x) {
    return x < 0 ? 0 : x > 1 ? 1 : x;
}

// color_parse.rs:18-22
struct style_color style_color_from_linear_srgb(struct f64_x3 c, double a) {
    uint8_t r = color_round_to_byte(color_clamp_unit(color_linear_to_srgb(c.at[0])) * 255.0);
    uint8_t g = color_round_to_byte(color_clamp_unit(color_linear_to_srgb(c.at[1])) * 255.0);
    uint8_t b = color_round_to_byte(color_clamp_unit(color_linear_to_srgb(c.at[2])) * 255.0);
    return style_color_rgba(r, g, b, color_round_to_byte(a * 255.0));
}
