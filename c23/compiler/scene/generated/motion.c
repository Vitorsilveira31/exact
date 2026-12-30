// exact-scene/out/motion.rs
#include "../scene.h"

// motion.rs:17-17
static const uint8_t WIRE_MAGIC_1[] = {69, 88, 75, 65};
const struct u8_list WIRE_MAGIC = {(void *)WIRE_MAGIC_1, 4, 0};


// motion.rs:93-101
bool wire_timeline_validate(const struct wire_timeline *self, struct slice *error) {
    bool contains_zero = false;
    for (uint32_t i = 0; i < self->scope.count; i++)
        contains_zero |= self->scope.at[i] == 0;
    if (self->percent_mask > 3 || !isfinite(self->range.at[0]) || !isfinite(self->range.at[1])
        || (self->source == 0 && self->consumer == 0 && self->scope.count == 0)
        || (self->scope.count > 1 && contains_zero)) {
        *error = TEXT("invalid animation timeline");
        return false;
    }
    return true;
}

// motion.rs:104-129
bool motion_validate_easing(const struct wire_easing *e, struct slice *error) {
    switch (e->kind) {
    case WIRE_EASING_CUBIC_BEZIER: {
        float x1 = e->cubic_bezier.x1, y1 = e->cubic_bezier.y1;
        float x2 = e->cubic_bezier.x2, y2 = e->cubic_bezier.y2;
        if (!isfinite(x1) || !isfinite(y1) || !isfinite(x2) || !isfinite(y2)) {
            *error = TEXT("non-finite cubic-bezier control point");
            return false;
        }
        if (!(x1 >= 0.0f && x1 <= 1.0f) || !(x2 >= 0.0f && x2 <= 1.0f)) {
            *error = TEXT("cubic-bezier x control point outside 0..=1");
            return false;
        }
        break;
    }
    case WIRE_EASING_PIECEWISE_LINEAR: {
        const struct f32_f32_pair_list stops = e->piecewise_linear;
        if (stops.count < 2 || stops.count > MOTION_MAX_LINEAR_STOPS) {
            *error = TEXT("invalid piecewise-linear stop count");
            return false;
        }
        float prev = 0.0f;
        for (uint32_t i = 0; i < stops.count; i++) {
            float input = stops.at[i].first, output = stops.at[i].second;
            if (!isfinite(input) || !isfinite(output) || !(input >= 0.0f && input <= 1.0f) || input < prev) {
                *error = TEXT("invalid piecewise-linear stop");
                return false;
            }
            prev = input;
        }
        break;
    }
    default:
        break;
    }
    return true;
}

// motion.rs:131-188
bool motion_validate_anim(const struct wire_anim *a, struct slice *error) {
    if (a->name.length > UINT16_MAX) {
        *error = TEXT("animation name too long");
        return false;
    }
    if (!isfinite(a->duration_ms) || a->duration_ms < 0.0f) {
        *error = TEXT("invalid animation duration");
        return false;
    }
    if (!isfinite(a->delay_ms)) {
        *error = TEXT("non-finite animation delay");
        return false;
    }
    if (!isfinite(a->iterations) || a->iterations < 0.0f) {
        *error = TEXT("invalid animation iterations");
        return false;
    }
    if (a->direction > MAX_DIRECTION) {
        *error = TEXT("invalid animation direction");
        return false;
    }
    if (a->fill_mode > MAX_FILL_MODE) {
        *error = TEXT("invalid animation fill mode");
        return false;
    }
    TRY(motion_validate_easing(&a->easing, error));
    if (a->stops.count > MOTION_MAX_STOPS) {
        *error = TEXT("too many keyframe stops");
        return false;
    }
    float prev_offset = 0.0f;
    for (uint32_t i = 0; i < a->stops.count; i++) {
        const struct wire_stop *stop = &a->stops.at[i];
        if (!isfinite(stop->offset) || !(stop->offset >= 0.0f && stop->offset <= 1.0f)) {
            *error = TEXT("invalid keyframe stop offset");
            return false;
        }
        if (stop->offset < prev_offset) {
            *error = TEXT("keyframe stops are not monotonically ordered");
            return false;
        }
        prev_offset = stop->offset;
        if (stop->easing.some)
            TRY(motion_validate_easing(&stop->easing.value, error));
        if (stop->opacity.some) {
            float op = stop->opacity.value;
            if (!isfinite(op) || !(op >= 0.0f && op <= 1.0f)) {
                *error = TEXT("invalid keyframe opacity");
                return false;
            }
        }
        if (stop->translate.some) {
            for (uint32_t k = 0; k < 4; k++) {
                if (!isfinite(stop->translate.value.at[k])) {
                    *error = TEXT("non-finite keyframe translate");
                    return false;
                }
            }
        }
        if (stop->scale.some) {
            for (uint32_t k = 0; k < 2; k++) {
                if (!isfinite(stop->scale.value.at[k])) {
                    *error = TEXT("non-finite keyframe scale");
                    return false;
                }
            }
        }
        if (stop->rotate.some && !isfinite(stop->rotate.value)) {
            *error = TEXT("non-finite keyframe rotate");
            return false;
        }
    }
    return true;
}

// motion.rs:190-192
void motion_push_f32(struct u8_list *out, float v) {
    motion_push_u32(out, float_bits(v));
}

// motion.rs:194-196
void motion_push_u32(struct u8_list *out, uint32_t v) {
    PUSH(out, (uint8_t)v);
    PUSH(out, (uint8_t)(v >> 8));
    PUSH(out, (uint8_t)(v >> 16));
    PUSH(out, (uint8_t)(v >> 24));
}

// motion.rs:198-221
void motion_push_easing(struct u8_list *out, const struct wire_easing *e) {
    switch (e->kind) {
    case WIRE_EASING_LINEAR:
        PUSH(out, 0);
        break;
    case WIRE_EASING_EASE:
        PUSH(out, 1);
        break;
    case WIRE_EASING_EASE_IN:
        PUSH(out, 2);
        break;
    case WIRE_EASING_EASE_OUT:
        PUSH(out, 3);
        break;
    case WIRE_EASING_EASE_IN_OUT:
        PUSH(out, 4);
        break;
    case WIRE_EASING_CUBIC_BEZIER:
        PUSH(out, 5);
        motion_push_f32(out, e->cubic_bezier.x1);
        motion_push_f32(out, e->cubic_bezier.y1);
        motion_push_f32(out, e->cubic_bezier.x2);
        motion_push_f32(out, e->cubic_bezier.y2);
        break;
    case WIRE_EASING_PIECEWISE_LINEAR:
        PUSH(out, 6);
        PUSH(out, (uint8_t)e->piecewise_linear.count);
        for (uint32_t i = 0; i < e->piecewise_linear.count; i++) {
            motion_push_f32(out, e->piecewise_linear.at[i].first);
            motion_push_f32(out, e->piecewise_linear.at[i].second);
        }
        break;
    }
}

// motion.rs:223-291
bool motion_push_anim(struct u8_list *out, const struct wire_anim *a, struct slice *error) {
    TRY(motion_validate_anim(a, error));
    uint16_t name_length = (uint16_t)a->name.length;
    PUSH(out, (uint8_t)name_length);
    PUSH(out, (uint8_t)(name_length >> 8));
    for (uint32_t i = 0; i < a->name.length; i++)
        PUSH(out, (uint8_t)a->name.at[i]);
    motion_push_f32(out, a->duration_ms);
    motion_push_f32(out, a->delay_ms);
    motion_push_f32(out, a->infinite ? 0.0f : a->iterations);
    PUSH(out, a->direction);
    PUSH(out, a->fill_mode);
    uint8_t flags = 0;
    if (a->infinite)
        flags |= ENTRY_INFINITE;
    if (a->paused)
        flags |= ENTRY_PAUSED;
    PUSH(out, flags);
    motion_push_easing(out, &a->easing);
    PUSH(out, (uint8_t)a->stops.count);
    for (uint32_t i = 0; i < a->stops.count; i++) {
        const struct wire_stop *stop = &a->stops.at[i];
        motion_push_f32(out, stop->offset);
        if (stop->easing.some) {
            PUSH(out, 1);
            motion_push_easing(out, &stop->easing.value);
        } else {
            PUSH(out, 0);
        }
        uint8_t mask = 0;
        if (stop->opacity.some)
            mask |= PROP_OPACITY;
        if (stop->translate.some)
            mask |= PROP_TRANSLATE;
        if (stop->scale.some) {
            mask |= PROP_SCALE;
            if (stop->scale.value.at[0] != stop->scale.value.at[1])
                mask |= PROP_SCALE_Y;
        }
        if (stop->rotate.some)
            mask |= PROP_ROTATE;
        if (stop->background.some)
            mask |= PROP_BACKGROUND;
        PUSH(out, mask);
        if (stop->opacity.some)
            motion_push_f32(out, stop->opacity.value);
        if (stop->translate.some) {
            for (uint32_t k = 0; k < 4; k++)
                motion_push_f32(out, stop->translate.value.at[k]);
        }
        if (stop->scale.some) {
            motion_push_f32(out, stop->scale.value.at[0]);
            if (stop->scale.value.at[0] != stop->scale.value.at[1])
                motion_push_f32(out, stop->scale.value.at[1]);
        }
        if (stop->rotate.some)
            motion_push_f32(out, stop->rotate.value);
        if (stop->background.some) {
            motion_push_u32(out, stop->background.value.at[0]);
            motion_push_u32(out, stop->background.value.at[1]);
        }
    }
    return true;
}

// motion.rs:297-324
bool motion_encode_motion(struct wire_anim_list enter, struct wire_anim_list exit,
                          const struct wire_timeline *timeline, struct u8_list *out, struct slice *error) {
    if (enter.count > MAX_ANIMS || exit.count > MAX_ANIMS) {
        *error = TEXT("too many animations");
        return false;
    }
    *out = (struct u8_list){};
    EXTEND(out, WIRE_MAGIC);
    PUSH(out, timeline ? TIMELINE_VERSION : WIRE_VERSION);
    PUSH(out, (uint8_t)enter.count);
    PUSH(out, (uint8_t)exit.count);
    if (timeline) {
        TRY(wire_timeline_validate(timeline, error));
        motion_push_u32(out, timeline->source);
        motion_push_u32(out, timeline->consumer);
        PUSH(out, (uint8_t)((timeline->horizontal ? AXIS_HORIZONTAL : 0) | (timeline->drag ? AXIS_DRAG : 0)));
        PUSH(out, timeline->percent_mask);
        motion_push_f32(out, timeline->range.at[0]);
        motion_push_f32(out, timeline->range.at[1]);
        if (timeline->scope.count > UINT16_MAX) {
            *error = TEXT("too many timeline names");
            return false;
        }
        PUSH(out, (uint8_t)timeline->scope.count);
        PUSH(out, (uint8_t)(timeline->scope.count >> 8));
        for (uint32_t i = 0; i < timeline->scope.count; i++)
            motion_push_u32(out, timeline->scope.at[i]);
    }
    EACH (a, enter) {
        TRY(motion_push_anim(out, a, error));
    }
    EACH (a, exit) {
        TRY(motion_push_anim(out, a, error));
    }
    return true;
}
