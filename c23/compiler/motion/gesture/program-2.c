// motion/src/gesture/program.rs
#include "../motion.h"
#include <float.h>

static bool program_check_domain_bounds(enum property_property property, double min, double max,
                                        struct gesture_error *error);

static bool program_invalid_spec(struct gesture_error *error, struct slice message) {
    *error = (struct gesture_error){GESTURE_ERROR_INVALID_SPEC, .invalid_spec = message};
    return false;
}

// program.rs:555-720
bool single_program_validate(const struct single_program *self, struct gesture_error *error) {
    enum property_property property = self->property;
    if (!(property == PROPERTY_PROPERTY_TRANSLATE || property == PROPERTY_PROPERTY_SCALE
          || property == PROPERTY_PROPERTY_ROTATE || property == PROPERTY_PROPERTY_OPACITY
          || property == PROPERTY_PROPERTY_HEIGHT))
        return program_invalid_spec(
            error, TEXT("GestureProgram property must be Translate, Scale, Rotate, Opacity, or Height"));
    if (self->channel == INPUT_CHANNEL_PAN_XY && property != PROPERTY_PROPERTY_TRANSLATE)
        return program_invalid_spec(error, TEXT("InputChannel::PanXY may only bind to Property::Translate"));
    if (!isfinite(self->input_scale) || self->input_scale == 0.0)
        return program_invalid_spec(error, TEXT("input_scale must be finite and non-zero"));
    switch (self->bounds.kind) {
    case TRANSFER_BOUNDS_UNBOUNDED:
        break;
    case TRANSFER_BOUNDS_CLAMP: {
        double min = self->bounds.clamp.min, max = self->bounds.clamp.max;
        if (!isfinite(min) || !isfinite(max) || min > max)
            return program_invalid_spec(error, TEXT("Clamp requires finite min <= max"));
        TRY(program_check_domain_bounds(property, min, max, error));
        break;
    }
    case TRANSFER_BOUNDS_RUBBER_BAND: {
        double min = self->bounds.rubber_band.min, max = self->bounds.rubber_band.max;
        double resistance = self->bounds.rubber_band.resistance;
        struct f64_option hard_min = self->bounds.rubber_band.hard_min;
        struct f64_option hard_max = self->bounds.rubber_band.hard_max;
        if (!isfinite(min) || !isfinite(max) || min > max)
            return program_invalid_spec(error, TEXT("RubberBand requires finite min <= max"));
        if (!isfinite(resistance) || resistance < MIN_RESISTANCE || resistance > 1.0)
            return program_invalid_spec(error, TEXT("RubberBand resistance must be finite in [1e-3, 1.0]"));
        if (hard_min.some && !isfinite(hard_min.value))
            return program_invalid_spec(error, TEXT("hard_min must be finite"));
        if (hard_max.some && !isfinite(hard_max.value))
            return program_invalid_spec(error, TEXT("hard_max must be finite"));
        if (hard_min.some && hard_max.some && hard_min.value > hard_max.value)
            return program_invalid_spec(error, TEXT("hard_min must be <= hard_max"));
        TRY(program_check_domain_bounds(property, min, max, error));
        break;
    }
    }
    switch (self->release.kind) {
    case RELEASE_RULE_RETURN_TO_REST:
        break;
    case RELEASE_RULE_SNAP_DETENTS: {
        const struct f64_list *detents = &self->release.snap_detents.detents;
        double projection_tau_s = self->release.snap_detents.projection_tau_s;
        if (detents->count == 0 || detents->count > MAX_DETENTS)
            return program_invalid_spec(error, TEXT("SnapDetents requires 1..=MAX_DETENTS anchors"));
        if (!isfinite(projection_tau_s) || projection_tau_s < 0.0)
            return program_invalid_spec(error, TEXT("projection_tau_s must be finite >= 0"));
        for (uint32_t i = 0; i + 1 < detents->count; i++) {
            double a = detents->at[i], b = detents->at[i + 1];
            if (!isfinite(a) || !isfinite(b) || a >= b)
                return program_invalid_spec(error,
                                            TEXT("SnapDetents must be finite and strictly increasing"));
        }
        if (!isfinite(detents->at[0]))
            return program_invalid_spec(error, TEXT("SnapDetents must be finite"));
        TRY(program_check_domain_bounds(property, detents->at[0], detents->at[detents->count - 1], error));
        break;
    }
    case RELEASE_RULE_COMMIT_THRESHOLD: {
        double threshold = self->release.commit_threshold.threshold;
        double projection_tau_s = self->release.commit_threshold.projection_tau_s;
        struct f64_option committed_target = self->release.commit_threshold.committed_target;
        struct f64_option rest_target = self->release.commit_threshold.rest_target;
        if (!isfinite(threshold) || threshold < 0.0)
            return program_invalid_spec(error, TEXT("CommitThreshold threshold must be finite >= 0"));
        if (!isfinite(projection_tau_s) || projection_tau_s < 0.0)
            return program_invalid_spec(error, TEXT("CommitThreshold projection_tau_s must be finite >= 0"));
        if (committed_target.some && !isfinite(committed_target.value))
            return program_invalid_spec(error, TEXT("committed_target must be finite"));
        if (rest_target.some && !isfinite(rest_target.value))
            return program_invalid_spec(error, TEXT("rest_target must be finite"));
        break;
    }
    }
    if (self->spring.some) {
        struct spring_error spring_refusal;
        if (!spring_config_validate(self->spring.value, &spring_refusal))
            return program_invalid_spec(error, TEXT("invalid fallback SpringConfig"));
    }
    if (self->haptics.count > MAX_HAPTIC_THRESHOLDS)
        return program_invalid_spec(error, TEXT("haptics count exceeds MAX_HAPTIC_THRESHOLDS"));
    EACH (h, self->haptics) {
        if (!isfinite(h->value) || !isfinite(h->hysteresis) || h->hysteresis < 0.0)
            return program_invalid_spec(
                error, TEXT("HapticThreshold value and hysteresis must be finite with hysteresis >= 0"));
    }
    if (self->companions.count > MAX_COMPANIONS)
        return program_invalid_spec(error, TEXT("companions count exceeds MAX_COMPANIONS"));
    EACH (c, self->companions) {
        if (!(c->property == PROPERTY_PROPERTY_SCALE || c->property == PROPERTY_PROPERTY_ROTATE
              || c->property == PROPERTY_PROPERTY_OPACITY || c->property == PROPERTY_PROPERTY_HEIGHT))
            return program_invalid_spec(
                error, TEXT("companion property must be scalar (Scale, Rotate, Opacity, Height)"));
        TRY(range_map_validate(&c->map, error));
    }
    if (self->initial_value.some) {
        struct motion_property_value value = self->initial_value.value;
        if (!motion_property_value_is_finite(value) || !motion_property_value_fits(value, property))
            return program_invalid_spec(
                error, TEXT("initial_value is non-finite or incompatible with property shape"));
    }
    return true;
}

// program.rs:724-759
bool transform_program_validate(const struct transform_program *self, struct gesture_error *error) {
    if (!isfinite(self->center.at[0]) || !isfinite(self->center.at[1]))
        return program_invalid_spec(error, TEXT("TransformPair center must be finite"));
    if (!isfinite(self->min_scale) || !isfinite(self->max_scale) || self->min_scale <= 0.0
        || self->min_scale > self->max_scale)
        return program_invalid_spec(error, TEXT("TransformPair requires finite 0 < min_scale <= max_scale"));
    if (!isfinite(self->scale_resistance) || self->scale_resistance < MIN_RESISTANCE
        || self->scale_resistance > 1.0)
        return program_invalid_spec(error, TEXT("TransformPair scale_resistance must lie in [1e-3, 1.0]"));
    if (self->pan_bounds.some) {
        const double *b = self->pan_bounds.value.at;
        bool all_finite = true;
        for (int i = 0; i < 4; i++)
            all_finite = all_finite && isfinite(b[i]);
        if (!all_finite || b[0] > b[1] || b[2] > b[3])
            return program_invalid_spec(error, TEXT("TransformPair pan_bounds require finite min <= max"));
    }
    if (self->spring.some) {
        struct spring_error spring_refusal;
        if (!spring_config_validate(self->spring.value, &spring_refusal))
            return program_invalid_spec(error, TEXT("invalid fallback SpringConfig"));
    }
    return true;
}

// program.rs:762-769
struct f64_option_f64_option_pair program_domain_floors(enum property_property property) {
    switch (property) {
    case PROPERTY_PROPERTY_HEIGHT:
        return (struct f64_option_f64_option_pair){{true, 0.0}, {true, FLT_MAX}};
    case PROPERTY_PROPERTY_OPACITY:
        return (struct f64_option_f64_option_pair){{true, 0.0}, {true, 1.0}};
    case PROPERTY_PROPERTY_SCALE:
        return (struct f64_option_f64_option_pair){{true, 1e-4}, {}};
    default:
        return (struct f64_option_f64_option_pair){};
    }
}

// program.rs:771-784
static bool program_check_domain_bounds(enum property_property property, double min, double max,
                                        struct gesture_error *error) {
    if (property == PROPERTY_PROPERTY_HEIGHT && (min < 0.0 || max > FLT_MAX))
        return program_invalid_spec(error, TEXT("Height bounds must lie within [0.0, f32::MAX]"));
    if (property == PROPERTY_PROPERTY_SCALE && min <= 0.0)
        return program_invalid_spec(error, TEXT("Scale bounds must be strictly positive"));
    if (property == PROPERTY_PROPERTY_OPACITY && (min < 0.0 || max > 1.0))
        return program_invalid_spec(error, TEXT("Opacity bounds must lie within [0.0, 1.0]"));
    return true;
}
