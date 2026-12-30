// motion/src/property.rs
#include "motion.h"

static const enum property_property PROPERTY_PROPERTY_ALL_1[] = {
    PROPERTY_PROPERTY_TRANSLATE,
    PROPERTY_PROPERTY_SCALE,
    PROPERTY_PROPERTY_ROTATE,
    PROPERTY_PROPERTY_OPACITY,
    PROPERTY_PROPERTY_HEIGHT,
    PROPERTY_PROPERTY_STROKE_DASHOFFSET,
    PROPERTY_PROPERTY_R,
    PROPERTY_PROPERTY_COLOR,
    PROPERTY_PROPERTY_BACKGROUND_COLOR,
    PROPERTY_PROPERTY_FILL,
    PROPERTY_PROPERTY_STROKE,
    PROPERTY_PROPERTY_CX,
    PROPERTY_PROPERTY_CY,
    PROPERTY_PROPERTY_X,
    PROPERTY_PROPERTY_Y,
    PROPERTY_PROPERTY_RX,
    PROPERTY_PROPERTY_RY,
    PROPERTY_PROPERTY_BORDER_TOP_COLOR,
    PROPERTY_PROPERTY_BORDER_RIGHT_COLOR,
    PROPERTY_PROPERTY_BORDER_BOTTOM_COLOR,
    PROPERTY_PROPERTY_BORDER_LEFT_COLOR,
    PROPERTY_PROPERTY_TINT_COLOR,
    PROPERTY_PROPERTY_BOX_SHADOW,
    PROPERTY_PROPERTY_SHADOW_COLOR,
    PROPERTY_PROPERTY_FONT_WEIGHT,
    PROPERTY_PROPERTY_FONT_STRETCH,
    PROPERTY_PROPERTY_FONT_VARIATION_SETTINGS,
};
const struct property_property_list PROPERTY_PROPERTY_ALL = {(void *)PROPERTY_PROPERTY_ALL_1, 27, 0};
const size_t PROPERTY_PROPERTY_SLOTS = (PROPERTY_PROPERTY_COUNT + 2);
static const enum property_property PROPERTY_PROPERTY_PAINT_1[] = {
    PROPERTY_PROPERTY_COLOR,
    PROPERTY_PROPERTY_BACKGROUND_COLOR,
    PROPERTY_PROPERTY_FILL,
    PROPERTY_PROPERTY_STROKE,
    PROPERTY_PROPERTY_BORDER_TOP_COLOR,
    PROPERTY_PROPERTY_BORDER_RIGHT_COLOR,
    PROPERTY_PROPERTY_BORDER_BOTTOM_COLOR,
    PROPERTY_PROPERTY_BORDER_LEFT_COLOR,
    PROPERTY_PROPERTY_TINT_COLOR,
    PROPERTY_PROPERTY_BOX_SHADOW,
    PROPERTY_PROPERTY_SHADOW_COLOR,
};
const struct property_property_list PROPERTY_PROPERTY_PAINT = {(void *)PROPERTY_PROPERTY_PAINT_1, 11, 0};

// The clamp of Rust's `f64::clamp(0.0, 1.0)`: a NaN stays NaN.
static double unit_clamp(double x) {
    return x < 0.0 ? 0.0 : x > 1.0 ? 1.0 : x;
}

// `(v * 255.0).round().clamp(0.0, 255.0) as u8`: NaN gives zero.
static uint8_t channel_u8(double v) {
    double c = round(v * 255.0);
    return !(c > 0.0) ? 0 : c > 255.0 ? 255 : (uint8_t)c;
}

// `v as u32`: truncated, saturating at both ends, NaN gives zero.
static uint32_t saturating_u32(double v) {
    if (!(v > 0.0))
        return 0;
    if (v >= 4294967295.0)
        return UINT32_MAX;
    return (uint32_t)v;
}

// property.rs:140-146
enum property_property property_property_from_slot(uint32_t slot) {
    if (slot == 27)
        return PROPERTY_PROPERTY_LAYOUT;
    if (slot == 28)
        return PROPERTY_PROPERTY_D;
    if (slot >= PROPERTY_PROPERTY_ALL.count)
        panic(format("index out of bounds: the len is {} but the index is {}", PROPERTY_PROPERTY_ALL.count,
                     slot));
    return PROPERTY_PROPERTY_ALL.at[slot];
}

// property.rs:149-155
bool property_property_is_svg(enum property_property self) {
    switch (self) {
    case PROPERTY_PROPERTY_FILL:
    case PROPERTY_PROPERTY_STROKE:
    case PROPERTY_PROPERTY_STROKE_DASHOFFSET:
    case PROPERTY_PROPERTY_D:
    case PROPERTY_PROPERTY_R:
    case PROPERTY_PROPERTY_CX:
    case PROPERTY_PROPERTY_CY:
    case PROPERTY_PROPERTY_X:
    case PROPERTY_PROPERTY_Y:
    case PROPERTY_PROPERTY_RX:
    case PROPERTY_PROPERTY_RY:
        return true;
    default:
        return false;
    }
}

// property.rs:214-241
struct property_property_option property_property_from_author_name(struct slice name) {
    for (uint32_t i = 0; i < PROPERTY_PROPERTY_ALL.count; i++) {
        enum property_property property = PROPERTY_PROPERTY_ALL.at[i];
        // The internal name `box-shadow-color` is not an author's.
        if (property != PROPERTY_PROPERTY_SHADOW_COLOR && slice_equal(name, property_property_name(property)))
            return (struct property_property_option){true, property};
    }
    return (struct property_property_option){};
}

// property.rs:214-241
struct slice property_property_name(enum property_property self) {
    switch (self) {
    case PROPERTY_PROPERTY_TRANSLATE:
        return TEXT("translate");
    case PROPERTY_PROPERTY_SCALE:
        return TEXT("scale");
    case PROPERTY_PROPERTY_ROTATE:
        return TEXT("rotate");
    case PROPERTY_PROPERTY_OPACITY:
        return TEXT("opacity");
    case PROPERTY_PROPERTY_HEIGHT:
        return TEXT("height");
    case PROPERTY_PROPERTY_STROKE_DASHOFFSET:
        return TEXT("stroke-dashoffset");
    case PROPERTY_PROPERTY_R:
        return TEXT("r");
    case PROPERTY_PROPERTY_COLOR:
        return TEXT("color");
    case PROPERTY_PROPERTY_BACKGROUND_COLOR:
        return TEXT("background-color");
    case PROPERTY_PROPERTY_FILL:
        return TEXT("fill");
    case PROPERTY_PROPERTY_STROKE:
        return TEXT("stroke");
    case PROPERTY_PROPERTY_CX:
        return TEXT("cx");
    case PROPERTY_PROPERTY_CY:
        return TEXT("cy");
    case PROPERTY_PROPERTY_X:
        return TEXT("x");
    case PROPERTY_PROPERTY_Y:
        return TEXT("y");
    case PROPERTY_PROPERTY_RX:
        return TEXT("rx");
    case PROPERTY_PROPERTY_RY:
        return TEXT("ry");
    case PROPERTY_PROPERTY_BORDER_TOP_COLOR:
        return TEXT("border-top-color");
    case PROPERTY_PROPERTY_BORDER_RIGHT_COLOR:
        return TEXT("border-right-color");
    case PROPERTY_PROPERTY_BORDER_BOTTOM_COLOR:
        return TEXT("border-bottom-color");
    case PROPERTY_PROPERTY_BORDER_LEFT_COLOR:
        return TEXT("border-left-color");
    case PROPERTY_PROPERTY_TINT_COLOR:
        return TEXT("-exact-tint-color");
    case PROPERTY_PROPERTY_BOX_SHADOW:
        return TEXT("box-shadow");
    case PROPERTY_PROPERTY_SHADOW_COLOR:
        return TEXT("box-shadow-color");
    case PROPERTY_PROPERTY_FONT_WEIGHT:
        return TEXT("font-weight");
    case PROPERTY_PROPERTY_FONT_STRETCH:
        return TEXT("font-stretch");
    case PROPERTY_PROPERTY_FONT_VARIATION_SETTINGS:
        return TEXT("font-variation-settings");
    case PROPERTY_PROPERTY_LAYOUT:
        return TEXT("layout");
    case PROPERTY_PROPERTY_D:
        return TEXT("d");
    }
    UNREACHABLE("property name");
}

// property.rs:246-251
struct slice property_property_css_name(enum property_property self) {
    if (self == PROPERTY_PROPERTY_TINT_COLOR)
        return TEXT("--exact-tint");
    return property_property_name(self);
}

// property.rs:257-263
struct property_property_option property_property_from_name(struct slice name) {
    if (slice_equal(name, property_property_css_name(PROPERTY_PROPERTY_TINT_COLOR)))
        return (struct property_property_option){true, PROPERTY_PROPERTY_TINT_COLOR};
    return property_property_from_author_name(name);
}

// property.rs:271-285
bool property_property_is_color(enum property_property self) {
    switch (self) {
    case PROPERTY_PROPERTY_COLOR:
    case PROPERTY_PROPERTY_BACKGROUND_COLOR:
    case PROPERTY_PROPERTY_FILL:
    case PROPERTY_PROPERTY_STROKE:
    case PROPERTY_PROPERTY_BORDER_TOP_COLOR:
    case PROPERTY_PROPERTY_BORDER_RIGHT_COLOR:
    case PROPERTY_PROPERTY_BORDER_BOTTOM_COLOR:
    case PROPERTY_PROPERTY_BORDER_LEFT_COLOR:
    case PROPERTY_PROPERTY_TINT_COLOR:
    case PROPERTY_PROPERTY_SHADOW_COLOR:
        return true;
    default:
        return false;
    }
}

// property.rs:309-318
size_t property_property_components(enum property_property self) {
    switch (self) {
    case PROPERTY_PROPERTY_TRANSLATE:
        return 4;
    case PROPERTY_PROPERTY_SCALE:
        return 2;
    case PROPERTY_PROPERTY_BOX_SHADOW:
    case PROPERTY_PROPERTY_FONT_VARIATION_SETTINGS:
        return 3;
    case PROPERTY_PROPERTY_LAYOUT:
        return 4;
    default:
        return property_property_is_color(self) ? 4 : 1;
    }
}

// property.rs:362-362
const struct motion_property_value MOTION_PROPERTY_VALUE_ZERO = {.x = 0.0, .y = 0.0, .z = 0.0, .w = 0.0};

// property.rs:365-367
struct motion_property_value motion_property_value_scalar(double x) {
    return motion_property_value_four(x, 0.0, 0.0, 0.0);
}

// property.rs:370-372
struct motion_property_value motion_property_value_new(double x, double y) {
    return motion_property_value_four(x, y, 0.0, 0.0);
}

// property.rs:375-383
struct motion_property_value motion_property_value_four(double x, double y, double z, double w) {
    return (struct motion_property_value){.x = x, .y = y, .z = z, .w = w};
}

// property.rs:387-389
struct motion_property_value motion_property_value_axis(uint32_t tag, double value) {
    return motion_property_value_four(value, (double)(tag >> 16), (double)(tag & 0xffff), 0.0);
}

// property.rs:392-394
uint32_t motion_property_value_axis_tag(struct motion_property_value self) {
    return (saturating_u32(self.y) << 16) | (saturating_u32(self.z) & 0xffff);
}

// property.rs:397-402
struct motion_property_value motion_property_value_oklab(double l, double a, double b, double alpha) {
    struct motion_property_value value = motion_property_value_four(l * alpha, a * alpha, b * alpha, alpha);
    value.oklab = true;
    return value;
}

// property.rs:429-440
struct f64_x3_f64_pair motion_property_value_linear_srgb(struct motion_property_value self) {
    double alpha = unit_clamp(self.w);
    if (alpha == 0.0)
        return (struct f64_x3_f64_pair){};
    struct f64_x3 c = {{self.x / alpha, self.y / alpha, self.z / alpha}};
    if (self.oklab)
        return (struct f64_x3_f64_pair){mix_space_to_linear_srgb(MIX_SPACE_OKLAB, c), alpha};
    for (int i = 0; i < 3; i++)
        c.at[i] = color_srgb_to_linear(c.at[i]);
    return (struct f64_x3_f64_pair){c, alpha};
}

// property.rs:444-446
struct motion_property_value motion_property_value_rgba(double r, double g, double b, double a) {
    return motion_property_value_four(r * a, g * a, b * a, a);
}

// property.rs:455-467
struct u8_x4 motion_property_value_to_rgba8(struct motion_property_value self) {
    if (self.oklab) {
        struct f64_x4 s = motion_property_value_straight(self);
        return (struct u8_x4){
            {channel_u8(s.at[0]), channel_u8(s.at[1]), channel_u8(s.at[2]), channel_u8(s.at[3])}};
    }
    double a = unit_clamp(self.w);
    if (a <= 0.0)
        return (struct u8_x4){};
    return (struct u8_x4){
        {channel_u8(self.x / a), channel_u8(self.y / a), channel_u8(self.z / a), channel_u8(a)}};
}

// The sRGB encoding of a linear component, clamped to 0-1.
static double srgb_clamped(double v) {
    return unit_clamp(color_linear_to_srgb(v));
}

// property.rs:472-484
struct f64_x4 motion_property_value_straight(struct motion_property_value self) {
    double a = unit_clamp(self.w);
    if (a == 0.0)
        return (struct f64_x4){};
    if (self.oklab) {
        struct f64_x3_f64_pair linear = motion_property_value_linear_srgb(self);
        return (struct f64_x4){{srgb_clamped(linear.first.at[0]), srgb_clamped(linear.first.at[1]),
                                srgb_clamped(linear.first.at[2]), linear.second}};
    }
    return (struct f64_x4){{unit_clamp(self.x / a), unit_clamp(self.y / a), unit_clamp(self.z / a), a}};
}

// property.rs:487-489
bool motion_property_value_is_finite(struct motion_property_value self) {
    struct f64_x4 c = motion_property_value_components(self);
    for (int i = 0; i < 4; i++)
        if (!isfinite(c.at[i]))
            return false;
    return true;
}

// property.rs:497-501
bool motion_property_value_fits(struct motion_property_value self, enum property_property property) {
    struct f64_x4 c = motion_property_value_components(self);
    for (size_t i = property_property_components(property); i < 4; i++)
        if (c.at[i] != 0.0)
            return false;
    return true;
}

// property.rs:525-527
struct f64_x4 motion_property_value_components(struct motion_property_value self) {
    return (struct f64_x4){{self.x, self.y, self.z, self.w}};
}
