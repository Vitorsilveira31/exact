// motion/src/property.rs
#include "motion.h"

// property.rs:292-302
bool property_property_springs(enum property_property self) {
    switch (self) {
    case PROPERTY_PROPERTY_TRANSLATE:
    case PROPERTY_PROPERTY_SCALE:
    case PROPERTY_PROPERTY_ROTATE:
    case PROPERTY_PROPERTY_OPACITY:
    case PROPERTY_PROPERTY_HEIGHT:
    case PROPERTY_PROPERTY_LAYOUT:
        return true;
    default:
        return false;
    }
}

// property.rs:323-338
struct motion_property_value_option property_property_identity(enum property_property self) {
    switch (self) {
    case PROPERTY_PROPERTY_TRANSLATE:
        return (struct motion_property_value_option){true, motion_property_value_four(0.0, 0.0, 0.0, 0.0)};
    case PROPERTY_PROPERTY_SCALE:
    case PROPERTY_PROPERTY_OPACITY:
        return (struct motion_property_value_option){true, motion_property_value_scalar(1.0)};
    case PROPERTY_PROPERTY_ROTATE:
    case PROPERTY_PROPERTY_STROKE_DASHOFFSET:
    case PROPERTY_PROPERTY_R:
    case PROPERTY_PROPERTY_CX:
    case PROPERTY_PROPERTY_CY:
    case PROPERTY_PROPERTY_X:
    case PROPERTY_PROPERTY_Y:
    case PROPERTY_PROPERTY_RX:
    case PROPERTY_PROPERTY_RY:
        return (struct motion_property_value_option){true, motion_property_value_scalar(0.0)};
    default:
        return (struct motion_property_value_option){};
    }
}

static double clamp_unit(double v) {
    return v < 0.0 ? 0.0 : v > 1.0 ? 1.0 : v;
}

// property.rs:405-416
struct motion_property_value motion_property_value_to_oklab(struct motion_property_value self) {
    if (self.oklab)
        return self;
    double alpha = clamp_unit(self.w);
    if (alpha == 0.0)
        return motion_property_value_oklab(0.0, 0.0, 0.0, 0.0);
    struct f64_x3 rgb = {{
        color_srgb_to_linear(self.x / alpha),
        color_srgb_to_linear(self.y / alpha),
        color_srgb_to_linear(self.z / alpha),
    }};
    struct f64_x3 lab = mix_space_from_linear_srgb(MIX_SPACE_OKLAB, rgb);
    return motion_property_value_oklab(lab.at[0], lab.at[1], lab.at[2], alpha);
}

static bool components_equal(struct motion_property_value a, struct motion_property_value b) {
    return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w && a.oklab == b.oklab;
}

// property.rs:420-426
bool motion_property_value_same(struct motion_property_value self, struct motion_property_value other) {
    if (self.oklab == other.oklab)
        return components_equal(self, other);
    return components_equal(motion_property_value_to_oklab(self), motion_property_value_to_oklab(other));
}

static double lerp_one(void *context, double a, double b) {
    const double *progress = context;
    return a + (b - a) * *progress;
}

// property.rs:492-494
struct motion_property_value motion_property_value_lerp(struct motion_property_value self,
                                                        struct motion_property_value to, double progress) {
    return motion_property_value_zip(self, to, lerp_one, &progress);
}

// property.rs:504-509
struct motion_property_value motion_property_value_map(struct motion_property_value self,
                                                       double (*f)(void *context, double), void *context) {
    struct motion_property_value out = {};
    out.x = f(context, self.x);
    out.y = f(context, self.y);
    out.z = f(context, self.z);
    out.w = f(context, self.w);
    out.oklab = self.oklab;
    return out;
}

// property.rs:512-522
struct motion_property_value motion_property_value_zip(struct motion_property_value self,
                                                       struct motion_property_value other,
                                                       double (*f)(void *context, double, double),
                                                       void *context) {
    struct motion_property_value a = self, b = other;
    if (self.oklab != other.oklab) {
        a = motion_property_value_to_oklab(self);
        b = motion_property_value_to_oklab(other);
    }
    struct motion_property_value out = {};
    out.x = f(context, a.x, b.x);
    out.y = f(context, a.y, b.y);
    out.z = f(context, a.z, b.z);
    out.w = f(context, a.w, b.w);
    out.oklab = a.oklab;
    return out;
}

static double subtract_one(void *context, double a, double b) {
    (void)context;
    return a - b;
}

// property.rs:534-536
struct motion_property_value motion_property_value_sub(struct motion_property_value self,
                                                       struct motion_property_value other) {
    return motion_property_value_zip(self, other, subtract_one, nullptr);
}

static double add_one(void *context, double a, double b) {
    (void)context;
    return a + b;
}

// property.rs:543-545
struct motion_property_value motion_property_value_add(struct motion_property_value self,
                                                       struct motion_property_value other) {
    return motion_property_value_zip(self, other, add_one, nullptr);
}
