// motion/src/animation/schedule.rs
#include "../motion.h"

// `f64::next_up`, which `core` lacks in C: the least float above `x`; NaN stays NaN.
static double schedule_next_up(double x) {
    return isnan(x) ? x : nextafter(x, INFINITY);
}

// `f64::clamp(0.0, 1.0)`: NaN stays NaN.
static double schedule_clamp_unit(double x) {
    if (x < 0.0)
        return 0.0;
    if (x > 1.0)
        return 1.0;
    return x;
}

// `x as i64`: saturates, and NaN is zero.
static int64_t schedule_i64(double x) {
    if (isnan(x))
        return 0;
    if (x >= 9223372036854775807.0)
        return INT64_MAX;
    if (x < -9223372036854775808.0)
        return INT64_MIN;
    return (int64_t)x;
}

struct schedule_search {
    double progress;
    bool forwards;
};

// The edge of a step in `track` that `progress` falls in, for the track's interval; none when that
// interval is not a step.
static struct f64_option schedule_edge(void *context,
                                       struct f64_easing_ref_motion_property_value_triple_list track,
                                       bool ignored) {
    (void)ignored;
    const struct schedule_search *search = context;
    double progress = search->progress;
    bool forwards = search->forwards;
    size_t interval = track.count >= 2 ? track.count - 2 : 0;
    for (size_t i = 0; i + 1 < track.count; i++) {
        if (track.at[i].first <= progress && progress < track.at[i + 1].first) {
            interval = i;
            break;
        }
    }
    const struct f64_easing_ref_motion_property_value_triple *a = &track.at[interval];
    const struct f64_easing_ref_motion_property_value_triple *b = &track.at[interval + 1];
    double span = b->first - a->first;
    if (motion_property_value_equal(&a->third, &b->third) || span <= 0.0)
        return (struct f64_option){true, forwards ? b->first : a->first};
    if (a->second->kind != EASING_STEPS)
        return (struct f64_option){};
    double local = (progress - a->first) / span;
    double n = a->second->steps.count;
    double step;
    if (forwards) {
        step = floor(local * n) + 1.0;
    } else {
        // At a reverse boundary the closed-form sampler still holds the upper step. Cross it before
        // sleeping again.
        step = floor(local * n);
        // jump-none has no jump at progress 1, including the start of a reverse or alternate
        // iteration.
        if (a->second->steps.position == STEP_POSITION_JUMP_NONE)
            step = fmin(step, n - 1.0);
    }
    return (struct f64_option){true, a->first + schedule_clamp_unit(step / n) * span};
}

// schedule.rs:12-93
struct f64_option animation_next_change(const struct animation *self, double t,
                                        enum property_property property,
                                        struct motion_property_value underlying, bool dark) {
    if (self->paused || !isfinite(t) || self->keyframes.value.count == 0)
        return (struct f64_option){};
    switch (animation_phase(self, t)) {
    case PHASE_AFTER:
        return (struct f64_option){};
    case PHASE_BEFORE:
        return (struct f64_option){true, fmax(fmin(self->delay, animation_end_time(self)), 0.0)};
    case PHASE_ACTIVE:
        break;
    }
    double overall = (t - self->delay) / self->duration;
    double iteration = floor(overall);
    bool odd = schedule_i64(iteration) % 2 != 0;
    bool forwards = true;
    switch (self->direction) {
    case ANIMATION_DIRECTION_NORMAL:
        break;
    case ANIMATION_DIRECTION_REVERSE:
        forwards = false;
        break;
    case ANIMATION_DIRECTION_ALTERNATE:
        forwards = !odd;
        break;
    case ANIMATION_DIRECTION_ALTERNATE_REVERSE:
        forwards = odd;
        break;
    }
    struct f64_option directed = animation_directed_progress(self, t);
    if (!directed.some)
        return (struct f64_option){};
    struct schedule_search search = {directed.value, forwards};
    struct f64_option edge = keyframes_with_track_f64_option(&self->keyframes, property, underlying, dark,
                                                             &self->easing, schedule_edge, &search);
    if (!edge.some)
        return (struct f64_option){true, t};
    // Reverse traversal changes a step just below its boundary, because `sample_in` uses the upper
    // value at the boundary itself.
    double simple = forwards ? edge.value : 1.0 - edge.value;
    double boundary = self->delay + (iteration + simple) * self->duration;
    // Cross after converting to time: adding the iteration can erase an ULP in progress. The
    // iteration's end itself is already a phase edge.
    double next = !forwards && edge.value > 0.0 ? schedule_next_up(boundary) : boundary;
    next = fmin(next, animation_end_time(self));
    // A just-later instant can round back to `t` when a host converts to milliseconds. It then
    // requests a display frame instead of sleeping.
    return (struct f64_option){true, next > t ? next : schedule_next_up(t)};
}
