// motion/src/animation.rs
#include "motion.h"

const struct animations ANIMATIONS_NONE = {.value = {}};

static const struct slice DIRECTION_NAMES[] = {
    TEXT("normal"),
    TEXT("reverse"),
    TEXT("alternate"),
    TEXT("alternate-reverse"),
};
static const struct slice FILL_MODE_NAMES[] = {TEXT("none"), TEXT("forwards"), TEXT("backwards"),
                                               TEXT("both")};

static struct u32_list animation_keyframe_axis_tags(const struct animation_keyframe *self);
static double animation_active_duration(const struct animation *self);

static bool animation_refuse(struct animation_error *error, struct animation_error refusal) {
    *error = refusal;
    return false;
}

static bool keyframe_sets(const struct animation_keyframe *frame, enum property_property property) {
    EACH (pair, frame->values) {
        if (pair->first == property)
            return true;
    }
    return false;
}

// animation.rs:67-69
struct slice animation_direction_name(enum animation_direction self) {
    return DIRECTION_NAMES[self];
}

// animation.rs:85-87
struct slice fill_mode_name(enum fill_mode self) {
    return FILL_MODE_NAMES[self];
}

// animation.rs:129-136
// The `font-variation-settings` axes it sets, sorted.
static struct u32_list animation_keyframe_axis_tags(const struct animation_keyframe *self) {
    struct u32_list tags = {};
    EACH (pair, self->values) {
        if (pair->first == PROPERTY_PROPERTY_FONT_VARIATION_SETTINGS)
            PUSH(&tags, motion_property_value_axis_tag(pair->second));
    }
    SORT(&tags, u32_order);
    return tags;
}

// animation.rs:139-151
struct motion_property_value_option animation_keyframe_get(const struct animation_keyframe *self,
                                                           enum property_property property, bool dark) {
    const struct property_property_motion_property_value_pair *light = nullptr;
    EACH (pair, self->values) {
        if (pair->first == property) {
            light = pair;
            break;
        }
    }
    if (!light)
        return (struct motion_property_value_option){};
    if (dark && self->dark.count) {
        EACH (pair, self->dark) {
            if (pair->first == property)
                return (struct motion_property_value_option){true, pair->second};
        }
    }
    return (struct motion_property_value_option){true, light->second};
}

// animation.rs:230-275
void animation_error_put(struct builder *b, struct animation_error self) {
    switch (self.kind) {
    case ANIMATION_ERROR_TOO_MANY:
        put_format(b, "a node takes at most {} animations", MAX_ANIMATIONS);
        break;
    case ANIMATION_ERROR_TOO_MANY_KEYFRAMES:
        put_format(b, "keyframes hold at most {} keyframes", MAX_KEYFRAMES);
        break;
    case ANIMATION_ERROR_TOO_MANY_VALUES:
        put_format(b, "a keyframe sets at most {} values", ANIMATION_MAX_VALUES);
        break;
    case ANIMATION_ERROR_REPEATED:
        if (self.repeated == PROPERTY_PROPERTY_FONT_VARIATION_SETTINGS)
            put(b, TEXT("a keyframe sets each `font-variation-settings` axis once"));
        else
            put_format(b, "a keyframe sets `{}` once", property_property_name(self.repeated));
        break;
    case ANIMATION_ERROR_NON_FINITE:
        if (slice_is(self.non_finite, "iteration count"))
            put(b, TEXT("an iteration count is a number or `infinite`"));
        else
            put_format(b, "an animation's {} is finite", self.non_finite);
        break;
    case ANIMATION_ERROR_NEGATIVE_DURATION:
        put(b, TEXT("a duration is 0 or more"));
        break;
    case ANIMATION_ERROR_NEGATIVE_COUNT:
        put(b, TEXT("an iteration count is 0 or more"));
        break;
    case ANIMATION_ERROR_OFFSET_OUT_OF_RANGE:
        put(b, TEXT("a keyframe's offset is from 0% to 100%"));
        break;
    case ANIMATION_ERROR_UNORDERED:
        put(b, TEXT("keyframes are in the order of their offsets"));
        break;
    case ANIMATION_ERROR_VALUE_SHAPE:
        put(b, TEXT("a property is given more numbers than it takes"));
        break;
    case ANIMATION_ERROR_EASING:
        easing_error_put(b, self.easing);
        break;
    case ANIMATION_ERROR_HALF_SHADOW:
        put(b, TEXT("a keyframe sets a `box-shadow`'s geometry and colour together"));
        break;
    case ANIMATION_ERROR_DARK_WITHOUT_LIGHT:
        if (!property_property_is_color(self.dark_without_light))
            put_format(b, "`{}` is no colour, and only a colour takes a dark value",
                       property_property_name(self.dark_without_light));
        else
            put_format(b, "a keyframe gives `{}` a dark value only beside its light one",
                       property_property_name(self.dark_without_light));
        break;
    // LLP 1019 §13 D10: the axes interpolate one by one.
    case ANIMATION_ERROR_AXES_DIFFER:
        put(b, TEXT("every keyframe that sets `font-variation-settings` names the same axes, "
                    "which interpolate one by one"));
        break;
    case ANIMATION_ERROR_TRANSFORMS_DIFFER:
        put(b, TEXT("Give each stop the same functions in the same order in `transform`, or `none`. "
                    "A function that a stop does not need takes its neutral value, as `scaleY(1)` or "
                    "`skewX(0deg)`"));
        break;
    case ANIMATION_ERROR_ENDLESS:
        put(b, TEXT("an exit animation ends: it is not `infinite` and not `paused`"));
        break;
    }
}

// animation.rs:279-291
struct animation animation_default(void) {
    return (struct animation){
        .easing = {.kind = EASING_EASE},
        .iterations = 1.0,
        .direction = ANIMATION_DIRECTION_NORMAL,
        .fill = FILL_MODE_NONE,
    };
}

// animation.rs:305-311
struct property_property_list animation_properties_in_mask(uint32_t mask) {
    struct property_property_list properties = {};
    for (uint32_t slot = 0; slot < 32; slot++) {
        if (mask >> slot & 1)
            PUSH(&properties, property_property_from_slot(slot));
    }
    return properties;
}

// animation.rs:315-323
uint32_t keyframes_property_mask(const struct keyframes *self) {
    uint32_t mask = 0;
    EACH (frame, self->value) {
        EACH (pair, frame->values)
            mask |= UINT32_C(1) << pair->first;
    }
    return mask;
}

// animation.rs:326-328
struct property_property_list keyframes_properties(const struct keyframes *self) {
    return animation_properties_in_mask(keyframes_property_mask(self));
}

// animation.rs:331-336
bool keyframes_has_scale_pair(const struct keyframes *self) {
    EACH (frame, self->value) {
        EACH (pair, frame->values) {
            if (pair->first == PROPERTY_PROPERTY_SCALE && pair->second.x != pair->second.y)
                return true;
        }
    }
    return false;
}

// animation.rs:339-341
struct transform_list_ref_list keyframes_transforms(const struct keyframes *self) {
    struct transform_list_ref_list transforms = {};
    EACH (frame, self->value) {
        if (frame->transform.some)
            PUSH(&transforms, &frame->transform.value);
    }
    return transforms;
}

// animation.rs:344-436
bool keyframes_validate(const struct keyframes *self, struct animation_error *error) {
    if (self->value.count > MAX_KEYFRAMES)
        return animation_refuse(error, (struct animation_error){.kind = ANIMATION_ERROR_TOO_MANY_KEYFRAMES});
    struct transform_list_ref_list transforms = keyframes_transforms(self);
    EACH (transform, transforms) {
        if (!transform_list_is_finite(*transform))
            return animation_refuse(error, (struct animation_error){.kind = ANIMATION_ERROR_NON_FINITE,
                                                                    .non_finite = TEXT("keyframe value")});
    }
    const struct transform_list *first = nullptr;
    EACH (transform, transforms) {
        if (!(*transform)->value.count)
            continue;
        if (!first)
            first = *transform;
        else if (!transform_list_matches(*transform, first))
            return animation_refuse(error,
                                    (struct animation_error){.kind = ANIMATION_ERROR_TRANSFORMS_DIFFER});
    }

    double last = 0.0;
    struct u32_list axes = {};
    EACH (frame, self->value) {
        if (!isfinite(frame->offset))
            return animation_refuse(error, (struct animation_error){.kind = ANIMATION_ERROR_NON_FINITE,
                                                                    .non_finite = TEXT("keyframe offset")});
        if (frame->offset < 0.0 || frame->offset > 1.0)
            return animation_refuse(error,
                                    (struct animation_error){.kind = ANIMATION_ERROR_OFFSET_OUT_OF_RANGE});
        if (frame->offset < last)
            return animation_refuse(error, (struct animation_error){.kind = ANIMATION_ERROR_UNORDERED});
        last = frame->offset;
        if (frame->easing.some) {
            enum easing_error failure;
            if (!easing_validate(&frame->easing.value, &failure))
                return animation_refuse(
                    error, (struct animation_error){.kind = ANIMATION_ERROR_EASING, .easing = failure});
        }
        if (frame->values.count > ANIMATION_MAX_VALUES)
            return animation_refuse(error, (struct animation_error){.kind = ANIMATION_ERROR_TOO_MANY_VALUES});
        for (uint32_t i = 0; i < frame->values.count; i++) {
            enum property_property p = frame->values.at[i].first;
            struct motion_property_value v = frame->values.at[i].second;
            // One value per property; `font-variation-settings` has one per axis.
            for (uint32_t j = 0; j < i; j++) {
                const struct property_property_motion_property_value_pair *q = &frame->values.at[j];
                if (q->first == p
                    && (p != PROPERTY_PROPERTY_FONT_VARIATION_SETTINGS
                        || motion_property_value_axis_tag(q->second) == motion_property_value_axis_tag(v)))
                    return animation_refuse(
                        error, (struct animation_error){.kind = ANIMATION_ERROR_REPEATED, .repeated = p});
            }
            if (!motion_property_value_is_finite(v))
                return animation_refuse(error,
                                        (struct animation_error){.kind = ANIMATION_ERROR_NON_FINITE,
                                                                 .non_finite = TEXT("keyframe value")});
            bool fits =
                p == PROPERTY_PROPERTY_SCALE ? (v.z == 0. && v.w == 0.) : motion_property_value_fits(v, p);
            if (!fits)
                return animation_refuse(error, (struct animation_error){.kind = ANIMATION_ERROR_VALUE_SHAPE});
            // `box-shadow` is one declaration: its geometry and colour are set together or not at all (LLP 1062 D9).
            bool shadow = p == PROPERTY_PROPERTY_BOX_SHADOW || p == PROPERTY_PROPERTY_SHADOW_COLOR;
            enum property_property half = p == PROPERTY_PROPERTY_BOX_SHADOW ? PROPERTY_PROPERTY_SHADOW_COLOR
                                                                            : PROPERTY_PROPERTY_BOX_SHADOW;
            if (shadow && !keyframe_sets(frame, half))
                return animation_refuse(error, (struct animation_error){.kind = ANIMATION_ERROR_HALF_SHADOW});
        }
        // Axes interpolate one by one (CSS Fonts 4 §7.2), so every keyframe that sets them names the same ones.
        if (keyframe_sets(frame, PROPERTY_PROPERTY_FONT_VARIATION_SETTINGS)) {
            struct u32_list tags = animation_keyframe_axis_tags(frame);
            if (tags.count) {
                if (!axes.count)
                    axes = tags;
                else if (!u32_list_equal(axes, tags))
                    return animation_refuse(error,
                                            (struct animation_error){.kind = ANIMATION_ERROR_AXES_DIFFER});
            }
        }
        for (uint32_t i = 0; i < frame->dark.count; i++) {
            enum property_property p = frame->dark.at[i].first;
            struct motion_property_value v = frame->dark.at[i].second;
            if (!property_property_is_color(p) || !keyframe_sets(frame, p))
                return animation_refuse(error,
                                        (struct animation_error){.kind = ANIMATION_ERROR_DARK_WITHOUT_LIGHT,
                                                                 .dark_without_light = p});
            for (uint32_t j = 0; j < i; j++) {
                if (frame->dark.at[j].first == p)
                    return animation_refuse(
                        error, (struct animation_error){.kind = ANIMATION_ERROR_REPEATED, .repeated = p});
            }
            if (!motion_property_value_is_finite(v))
                return animation_refuse(error,
                                        (struct animation_error){.kind = ANIMATION_ERROR_NON_FINITE,
                                                                 .non_finite = TEXT("keyframe value")});
        }
    }
    return true;
}

// animation.rs:531-549
bool animation_validate(const struct animation *self, struct animation_error *error) {
    if (!isfinite(self->duration))
        return animation_refuse(error, (struct animation_error){.kind = ANIMATION_ERROR_NON_FINITE,
                                                                .non_finite = TEXT("duration")});
    if (!isfinite(self->delay))
        return animation_refuse(
            error, (struct animation_error){.kind = ANIMATION_ERROR_NON_FINITE, .non_finite = TEXT("delay")});
    if (isnan(self->iterations))
        return animation_refuse(error, (struct animation_error){.kind = ANIMATION_ERROR_NON_FINITE,
                                                                .non_finite = TEXT("iteration count")});
    if (self->duration < 0.0)
        return animation_refuse(error, (struct animation_error){.kind = ANIMATION_ERROR_NEGATIVE_DURATION});
    if (self->iterations < 0.0)
        return animation_refuse(error, (struct animation_error){.kind = ANIMATION_ERROR_NEGATIVE_COUNT});
    enum easing_error failure;
    if (!easing_validate(&self->easing, &failure))
        return animation_refuse(error,
                                (struct animation_error){.kind = ANIMATION_ERROR_EASING, .easing = failure});
    return keyframes_validate(&self->keyframes, error);
}

// animation.rs:558-564
// The active duration: duration × iteration count (0 when either is 0).
static double animation_active_duration(const struct animation *self) {
    if (self->duration == 0.0 || self->iterations == 0.0)
        return 0.0;
    return self->duration * self->iterations;
}

// animation.rs:568-570
double animation_end_time(const struct animation *self) {
    return fmax(self->delay + animation_active_duration(self), 0.0);
}

// animation.rs:767-772
bool animations_validate(const struct animations *self, struct animation_error *error) {
    if (self->value.count > MAX_ANIMATIONS)
        return animation_refuse(error, (struct animation_error){.kind = ANIMATION_ERROR_TOO_MANY});
    EACH (entry, self->value)
        TRY(animation_validate(entry, error));
    return true;
}

// animation.rs:787-793
bool animations_validate_ending(const struct animations *self, struct animation_error *error) {
    TRY(animations_validate(self, error));
    EACH (entry, self->value) {
        if (entry->paused || !isfinite(animation_end_time(entry)))
            return animation_refuse(error, (struct animation_error){.kind = ANIMATION_ERROR_ENDLESS});
    }
    return true;
}
