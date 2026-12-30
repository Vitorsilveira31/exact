// motion/src/gesture/program.rs
#include <float.h>

#include "../motion.h"

// Haptic cue of a swipe's commit knee (`haptic_threshold` with the swipe's hysteresis).
static struct haptic_threshold commit_cue(double value, enum crossing_direction direction) {
    return (struct haptic_threshold){value, HAPTIC_KIND_COMMIT, 4.0, direction};
}

// One selection cue at each detent.
static struct haptic_threshold_list detent_haptics(struct f64_list detents) {
    struct haptic_threshold_list out = {};
    EACH (value, detents)
        PUSH(&out, {*value, HAPTIC_KIND_SELECTION, 4.0, CROSSING_DIRECTION_BOTH});
    return out;
}

// program.rs:130-146
bool range_map_validate(const struct range_map *self, struct gesture_error *error) {
    if (!isfinite(self->in_min) || !isfinite(self->in_max) || !isfinite(self->out_min)
        || !isfinite(self->out_max)) {
        *error = (struct gesture_error){GESTURE_ERROR_INVALID_SPEC,
                                        .invalid_spec = TEXT("RangeMap bounds must all be finite")};
        return false;
    }
    if (self->in_min == self->in_max) {
        *error = (struct gesture_error){GESTURE_ERROR_INVALID_SPEC,
                                        .invalid_spec = TEXT("RangeMap requires in_min != in_max")};
        return false;
    }
    return true;
}

// program.rs:344-351
struct gesture_program gesture_program_with_node(const struct gesture_program *self, uint64_t node) {
    struct gesture_program out = gesture_program_clone(self);
    switch (out.kind) {
    case GESTURE_PROGRAM_SINGLE:
        out.single.node = node;
        break;
    case GESTURE_PROGRAM_TRANSFORM_PAIR:
        out.transform_pair.node = node;
        break;
    }
    return out;
}

// program.rs:354-428
struct gesture_program gesture_program_swipe(uint64_t node, enum commit_direction direction, double knee,
                                             double resistance, struct f64_option committed_target) {
    double min = 0.0, max = 0.0;
    struct haptic_threshold_list haptics = {};
    switch (direction) {
    case COMMIT_DIRECTION_POSITIVE:
        min = 0.0;
        max = knee;
        PUSH(&haptics, commit_cue(knee, CROSSING_DIRECTION_RISING));
        break;
    case COMMIT_DIRECTION_NEGATIVE:
        min = -knee;
        max = 0.0;
        PUSH(&haptics, commit_cue(-knee, CROSSING_DIRECTION_FALLING));
        break;
    case COMMIT_DIRECTION_EITHER:
        min = -knee;
        max = knee;
        PUSH(&haptics, commit_cue(knee, CROSSING_DIRECTION_RISING));
        PUSH(&haptics, commit_cue(-knee, CROSSING_DIRECTION_FALLING));
        break;
    }
    return (struct gesture_program){
        GESTURE_PROGRAM_SINGLE,
        .single =
            {
                .node = node,
                .property = PROPERTY_PROPERTY_TRANSLATE,
                .channel = INPUT_CHANNEL_PAN_X,
                .input_scale = 1.0,
                .bounds = {TRANSFER_BOUNDS_RUBBER_BAND, .rubber_band = {min, max, resistance, {}, {}}},
                .release = {RELEASE_RULE_COMMIT_THRESHOLD,
                            .commit_threshold = {knee, direction, 0.0, committed_target, {true, 0.0}}},
                .spring = {true, spring_config_default()},
                .haptics = haptics,
                .scroll = SCROLL_POLICY_DIRECTIONAL_LOCK,
            },
    };
}

// program.rs:436-478
struct gesture_program gesture_program_sheet_detents(uint64_t node, enum property_property property,
                                                     struct f64_list detents, double resistance) {
    double min = detents.count ? detents.at[0] : 0.0;
    double max = detents.count ? detents.at[detents.count - 1] : 0.0;
    struct f64_option_f64_option_pair floors = program_domain_floors(property);
    return (struct gesture_program){
        GESTURE_PROGRAM_SINGLE,
        .single =
            {
                .node = node,
                .property = property,
                .channel = INPUT_CHANNEL_PAN_Y,
                .input_scale = 1.0,
                .bounds = {TRANSFER_BOUNDS_RUBBER_BAND,
                           .rubber_band = {min, max, resistance, floors.first, floors.second}},
                .release = {RELEASE_RULE_SNAP_DETENTS, .snap_detents = {detents, 0.15}},
                .spring = {true, spring_config_default()},
                .haptics = detent_haptics(detents),
                .scroll = SCROLL_POLICY_DIRECTIONAL_LOCK,
            },
    };
}

// program.rs:481-515
struct gesture_program gesture_program_height_drag(uint64_t node, double min_height, double max_height,
                                                   struct f64_list detents) {
    return (struct gesture_program){
        GESTURE_PROGRAM_SINGLE,
        .single =
            {
                .node = node,
                .property = PROPERTY_PROPERTY_HEIGHT,
                .channel = INPUT_CHANNEL_PAN_Y,
                .input_scale = -1.0,
                .bounds =
                    {TRANSFER_BOUNDS_RUBBER_BAND,
                     .rubber_band = {min_height, max_height, SWIPE_RESISTANCE, {true, 0.0}, {true, FLT_MAX}}},
                .release = {RELEASE_RULE_SNAP_DETENTS, .snap_detents = {detents, 0.15}},
                .spring = {true, spring_config_default()},
                .haptics = detent_haptics(detents),
                .scroll = SCROLL_POLICY_DIRECTIONAL_LOCK,
            },
    };
}

// program.rs:518-529
struct gesture_program gesture_program_photo_transform(uint64_t node, struct f64_x2 center, double min_scale,
                                                       double max_scale) {
    return (struct gesture_program){
        GESTURE_PROGRAM_TRANSFORM_PAIR,
        .transform_pair =
            {
                .node = node,
                .center = center,
                .min_scale = min_scale,
                .max_scale = max_scale,
                .scale_resistance = SWIPE_RESISTANCE,
                .spring = {true, spring_config_default()},
                .scroll = SCROLL_POLICY_BLOCK_SCROLL,
            },
    };
}

// program.rs:532-537
bool gesture_program_validate(const struct gesture_program *self, struct gesture_error *error) {
    switch (self->kind) {
    case GESTURE_PROGRAM_SINGLE:
        return single_program_validate(&self->single, error);
    case GESTURE_PROGRAM_TRANSFORM_PAIR:
        return transform_program_validate(&self->transform_pair, error);
    }
    UNREACHABLE("gesture program kind");
}

// program.rs:542-553
void single_program_set_swipe_haptic(struct single_program *self, enum swipe_haptic choice) {
    EACH (cue, self->haptics) {
        switch (choice) {
        case SWIPE_HAPTIC_OUTWARD:
            break;
        case SWIPE_HAPTIC_BOTH:
            cue->kind = HAPTIC_KIND_IMPACT_LIGHT;
            cue->direction = CROSSING_DIRECTION_PAIRED;
            break;
        case SWIPE_HAPTIC_NONE:
            cue->direction = CROSSING_DIRECTION_NEVER;
            break;
        }
    }
}
