// motion/src/color.rs
#include "motion.h"

static double unit_clamp(double x) {
    return x < 0.0 ? 0.0 : x > 1.0 ? 1.0 : x;
}

// The OKLab component `x` divided by the alpha `a`, as CSS writes it; zero when transparent.
static struct slice oklab_component(double x, double a) {
    return shortest_text((struct shortest){a == 0.0 ? 0.0 : x / a});
}

// color.rs:14-22
struct motion_property_value_option motion_color_parse(struct slice text) {
    struct color_parsed_option parsed = color_parse(text);
    if (!parsed.some)
        return (struct motion_property_value_option){};
    if (parsed.value.kind == COLOR_PARSED_WIDE)
        return css_motion_value(parsed.value.wide);
    if (parsed.value.kind == COLOR_PARSED_CURRENT)
        return (struct motion_property_value_option){};
    struct rgba8 c = parsed.value.legacy.srgb;
    return (struct motion_property_value_option){
        true, motion_property_value_rgba((double)c.r / 255.0, (double)c.g / 255.0, (double)c.b / 255.0, c.a)};
}

// color.rs:26-30
struct slice color_css(struct motion_property_value v) {
    struct builder out = {};
    color_write_css(&out, v);
    return built(&out);
}

// color.rs:32-49
void color_write_css(struct builder *out, struct motion_property_value v) {
    double a = unit_clamp(v.w);
    if (v.oklab) {
        put_format(out, "oklab({} {} {} / {})", oklab_component(v.x, a), oklab_component(v.y, a),
                   oklab_component(v.z, a), shortest_text((struct shortest){a}));
    } else {
        struct u8_x4 rgba = motion_property_value_to_rgba8(v);
        put_format(out, "rgba({}, {}, {}, {})", rgba.at[0], rgba.at[1], rgba.at[2],
                   shortest_text((struct shortest){a}));
    }
}
