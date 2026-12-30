// motion/src/native.rs
#include "motion.h"

// native.rs:27-67
struct native_timing_option transition_native(const struct transition *self) {
    struct native_timing t = {.duration = (float)self->duration, .delay = (float)self->delay};
    if (!isfinite(t.delay) || !isfinite(t.duration))
        return (struct native_timing_option){};
    if (self->timing.kind == TIMING_FUNCTION_SPRING) {
        const struct spring_config spring = self->timing.spring;
        t.stiffness = (float)spring.stiffness;
        t.damping = (float)spring.damping;
        t.mass = (float)spring.mass;
        if (!isfinite(t.stiffness) || t.stiffness <= 0.0f || !isfinite(t.damping) || !isfinite(t.mass)
            || t.mass <= 0.0f)
            return (struct native_timing_option){};
        t.duration = (float)spring_config_settle_time(spring, 1.0, 0.0);
        t.curve = 5;
        return (struct native_timing_option){true, t};
    }
    const struct easing *easing = &self->timing.easing;
    switch (easing->kind) {
    case EASING_LINEAR:
        t.curve = 0;
        break;
    case EASING_EASE:
        t.curve = 1;
        break;
    case EASING_EASE_IN:
        t.curve = 2;
        break;
    case EASING_EASE_OUT:
        t.curve = 3;
        break;
    case EASING_EASE_IN_OUT:
        t.curve = 4;
        break;
    case EASING_CUBIC_BEZIER:
        t.points.at[0] = (float)easing->cubic_bezier.x1;
        t.points.at[1] = (float)easing->cubic_bezier.y1;
        t.points.at[2] = (float)easing->cubic_bezier.x2;
        t.points.at[3] = (float)easing->cubic_bezier.y2;
        if (!isfinite(t.points.at[1]) || !isfinite(t.points.at[3]))
            return (struct native_timing_option){};
        t.curve = 6;
        break;
    default:
        return (struct native_timing_option){};
    }
    return (struct native_timing_option){true, t};
}
