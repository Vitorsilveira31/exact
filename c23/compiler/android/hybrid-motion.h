#ifndef EXACT_ANDROID_HYBRID_MOTION_H
#define EXACT_ANDROID_HYBRID_MOTION_H
#include "../motion/host-style.h"

static inline bool hybrid_transition(struct transition_property property, int curve, double duration,
                                     double delay, const double p[4], struct transition *out) {
    *out = (struct transition){.property = property,
                               .duration = curve == 5 ? 0 : duration,
                               .delay = delay};
    if (curve == 5)
        out->timing = (struct timing_function){TIMING_FUNCTION_SPRING, .spring = {p[0], p[1], p[2]}};
    else if (curve == 6)
        out->timing = (struct timing_function){
            TIMING_FUNCTION_EASING,
            .easing = {EASING_CUBIC_BEZIER, .cubic_bezier = {p[0], p[1], p[2], p[3]}}};
    else if (curve >= 0 && curve <= 4) {
        static const enum easing_kind kinds[] = {EASING_LINEAR, EASING_EASE, EASING_EASE_IN,
                                                  EASING_EASE_OUT, EASING_EASE_IN_OUT};
        out->timing = (struct timing_function){TIMING_FUNCTION_EASING, .easing = {.kind = kinds[curve]}};
    } else
        return false;
    return true;
}

#if EXACT_ANDROID_KEYFRAMES || EXACT_EXIT_MOTION
// android/hybrid/src/keyframes.rs (LLP 1055 D5)
static struct easing keyframe_easing(const struct wire_easing *wire) {
    static const enum easing_kind kinds[] = {
        [WIRE_EASING_LINEAR] = EASING_LINEAR,
        [WIRE_EASING_EASE] = EASING_EASE,
        [WIRE_EASING_EASE_IN] = EASING_EASE_IN,
        [WIRE_EASING_EASE_OUT] = EASING_EASE_OUT,
        [WIRE_EASING_EASE_IN_OUT] = EASING_EASE_IN_OUT,
        [WIRE_EASING_CUBIC_BEZIER] = EASING_CUBIC_BEZIER,
        [WIRE_EASING_PIECEWISE_LINEAR] = EASING_PIECEWISE_LINEAR,
    };
    struct easing easing = {.kind = kinds[wire->kind]};
    if (wire->kind == WIRE_EASING_CUBIC_BEZIER) {
        easing.cubic_bezier.x1 = wire->cubic_bezier.x1;
        easing.cubic_bezier.y1 = wire->cubic_bezier.y1;
        easing.cubic_bezier.x2 = wire->cubic_bezier.x2;
        easing.cubic_bezier.y2 = wire->cubic_bezier.y2;
    } else if (wire->kind == WIRE_EASING_PIECEWISE_LINEAR) {
        EACH (stop, wire->piecewise_linear)
            PUSH(&easing.piecewise_linear, ((struct linear_stop){stop->first, stop->second}));
    }
    return easing;
}

static void add_value(struct animation_keyframe *frame, enum property_property property,
                      struct motion_property_value value) {
    struct property_property_motion_property_value_pair entry = {property, value};
    PUSH(&frame->values, entry);
}

static struct animation_keyframe keyframe(const struct wire_stop *stop) {
    struct animation_keyframe result = {.offset = stop->offset};
    if (stop->easing.some)
        result.easing = (struct easing_option){true, keyframe_easing(&stop->easing.value)};
    // The canvas owns the resting background.
    if (stop->opacity.some)
        add_value(&result, PROPERTY_PROPERTY_OPACITY, motion_property_value_new(stop->opacity.value, 0));
    if (stop->translate.some) {
        const float *tr = stop->translate.value.at;
        add_value(&result, PROPERTY_PROPERTY_TRANSLATE, motion_property_value_four(tr[0], tr[1], tr[2], tr[3]));
    }
    if (stop->scale.some) {
        const float *scale = stop->scale.value.at;
        add_value(&result, PROPERTY_PROPERTY_SCALE, motion_property_value_new(scale[0], scale[1]));
    }
    if (stop->rotate.some)
        add_value(&result, PROPERTY_PROPERTY_ROTATE, motion_property_value_new(stop->rotate.value, 0));
    return result;
}

static inline struct animation hybrid_keyframe_animation(const struct wire_anim *wire) {
    struct animation_direction_option direction = animation_direction_from_wire(wire->direction);
    struct fill_mode_option fill = fill_mode_from_wire(wire->fill_mode);
    struct animation result = {
        .name = wire->name,
        .duration = wire->duration_ms / 1000.0,
        .delay = wire->delay_ms / 1000.0,
        .easing = keyframe_easing(&wire->easing),
        .iterations = wire->infinite ? INFINITY : wire->iterations,
        .direction = direction.some ? direction.value : ANIMATION_DIRECTION_NORMAL,
        .fill = fill.some ? fill.value : FILL_MODE_NONE,
        .paused = wire->paused,
    };
    EACH (stop, wire->stops)
        PUSH(&result.keyframes.value, keyframe(stop));
    return result;
}
#endif
#endif
