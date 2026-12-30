// motion/src/gesture/runtime/haptics.rs
#include "../../motion.h"

// Orders signed keys as `f64::total_cmp` does, so that -0 sorts before +0 and NaN after all numbers.
static int64_t total_key(double x) {
    int64_t bits = (int64_t)double_bits(x);
    int64_t sign = bits >> 63;
    return bits ^ (int64_t)((uint64_t)sign >> 1);
}

static double crossing_distance(struct haptic_threshold_list thresholds, uint32_t i, double prev) {
    return fabs(thresholds.at[i].value - prev);
}

// haptics.rs:27-37
struct schmitt_tracker schmitt_tracker_new(struct haptic_threshold_list thresholds, double start) {
    struct schmitt_tracker self = {};
    for (uint32_t i = 0; i < MAX_HAPTIC_THRESHOLDS; i++)
        self.sides.at[i] = HAPTIC_SIDE_NEUTRAL;
    for (uint32_t i = 0; i < thresholds.count && i < MAX_HAPTIC_THRESHOLDS; i++) {
        const struct haptic_threshold *t = &thresholds.at[i];
        if (start < t->value - t->hysteresis)
            self.sides.at[i] = HAPTIC_SIDE_BELOW;
        else if (start > t->value + t->hysteresis)
            self.sides.at[i] = HAPTIC_SIDE_ABOVE;
    }
    return self;
}

// haptics.rs:39-104
void schmitt_tracker_update(struct schmitt_tracker *self, struct haptic_threshold_list thresholds,
                            double prev, double x, uint64_t node, struct gesture_program_event_list *out) {
    if (!thresholds.count)
        return;
    // Registration bounds the threshold count. Sort indices so ties keep declaration order.
    uint32_t crossed[MAX_HAPTIC_THRESHOLDS];
    uint32_t len = 0;
    for (uint32_t i = 0; i < thresholds.count && i < MAX_HAPTIC_THRESHOLDS; i++) {
        const struct haptic_threshold *t = &thresholds.at[i];
        enum haptic_side *side = &self->sides.at[i];
        double h = t->hysteresis;
        enum haptic_side was = *side;
        bool below = x < t->value - h;
        bool above = x > t->value + h;
        bool cue = false;
        if (was == HAPTIC_SIDE_BELOW && x >= t->value) {
            *side = above ? HAPTIC_SIDE_ABOVE : HAPTIC_SIDE_ROSE;
            cue = t->direction == CROSSING_DIRECTION_RISING || t->direction == CROSSING_DIRECTION_BOTH
                  || t->direction == CROSSING_DIRECTION_PAIRED;
        } else if (was == HAPTIC_SIDE_ABOVE && x <= t->value) {
            *side = below ? HAPTIC_SIDE_BELOW : HAPTIC_SIDE_FELL;
            cue = t->direction == CROSSING_DIRECTION_FALLING || t->direction == CROSSING_DIRECTION_BOTH
                  || t->direction == CROSSING_DIRECTION_PAIRED;
        } else if ((was == HAPTIC_SIDE_NEUTRAL || was == HAPTIC_SIDE_ROSE || was == HAPTIC_SIDE_FELL)
                   && below) {
            *side = HAPTIC_SIDE_BELOW;
            cue = was == HAPTIC_SIDE_ROSE && t->direction == CROSSING_DIRECTION_PAIRED;
        } else if ((was == HAPTIC_SIDE_NEUTRAL || was == HAPTIC_SIDE_ROSE || was == HAPTIC_SIDE_FELL)
                   && above) {
            *side = HAPTIC_SIDE_ABOVE;
            cue = was == HAPTIC_SIDE_FELL && t->direction == CROSSING_DIRECTION_PAIRED;
        }
        if (cue)
            crossed[len++] = i;
    }
    // Stable insertion sort by distance from the previous value.
    for (uint32_t i = 1; i < len; i++)
        for (uint32_t j = i; j > 0; j--) {
            double a = crossing_distance(thresholds, crossed[j - 1], prev);
            double b = crossing_distance(thresholds, crossed[j], prev);
            if (total_key(a) <= total_key(b))
                break;
            uint32_t swap = crossed[j - 1];
            crossed[j - 1] = crossed[j];
            crossed[j] = swap;
        }
    // The lifecycle and presentation events follow the haptics.
    for (uint32_t i = 0; i < len; i++)
        PUSH(out, ((struct gesture_program_event){GESTURE_PROGRAM_EVENT_HAPTIC,
                                                  .haptic = {node, thresholds.at[crossed[i]].kind}}));
}
