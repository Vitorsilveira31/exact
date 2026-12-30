// motion/src/transition.rs
#include "motion.h"

static struct running_sample running_sample_inner(const struct running *self, double now, bool with_velocity);

struct frame_pushes {
    struct motion_property_value_list *values;
    struct motion_property_value to;
};

// A helper for `scale_by`: each component times the slope.
static double scale_by(void *context, double d) {
    return d * *(double *)context;
}

// A helper for `running_spring_frames`: one frame, from the spring's displacement, on `to`.
static void push_frame(void *context, struct f64_x4 c) {
    struct frame_pushes *pushes = context;
    PUSH(pushes->values, motion_property_value_add(
                             pushes->to, motion_property_value_four(c.at[0], c.at[1], c.at[2], c.at[3])));
}

// A helper for `transition_settle_time`: the components in points when the box is translated.
static struct f64_x4 settle_resolved(struct motion_property_value value,
                                     struct f64_f64_pair_option translate_box) {
    if (!translate_box.some)
        return motion_property_value_components(value);
    double width = translate_box.value.first, height = translate_box.value.second;
    return (struct f64_x4){
        {value.x + value.z * (width / 100.0), value.y + value.w * (height / 100.0), 0.0, 0.0}};
}

// transition.rs:150-157
struct transition transition_new(struct transition_property property, double duration,
                                 struct timing_function timing) {
    return (struct transition){property, duration, 0.0, timing};
}

// transition.rs:199-211
struct transition transition_governing(const struct transition *self, enum property_property property) {
    if (self->timing.kind != TIMING_FUNCTION_SPRING || property_property_springs(property))
        return transition_clone(self);
    struct f64_easing_pair curve = spring_config_easing(self->timing.spring);
    return (struct transition){
        .property = self->property,
        .duration = curve.first,
        .delay = self->delay,
        .timing = {.kind = TIMING_FUNCTION_EASING, .easing = curve.second},
    };
}

// transition.rs:216-221
bool transition_starts(const struct transition *self) {
    if (self->timing.kind == TIMING_FUNCTION_EASING)
        return fmax(self->duration, 0.0) + self->delay > 0.0;
    return true;
}

// transition.rs:304-373
struct running running_start(const struct transition *declaration,
                             struct motion_property_value_motion_property_value_pair arg1,
                             struct motion_property_value to, double now,
                             struct motion_property_value reversing_adjusted_start,
                             double reversing_shortening, struct f64_f64_pair_option translate_box) {
    struct motion_property_value from = arg1.first, velocity = arg1.second;
    struct curve curve = {};
    double delay = declaration->delay;
    if (declaration->timing.kind == TIMING_FUNCTION_EASING) {
        curve.kind = CURVE_EASING;
        curve.easing.easing = easing_clone(&declaration->timing.easing);
        curve.easing.duration = declaration->duration * reversing_shortening;
        // CSS §3.2: a negative delay is scaled by the shortening factor.
        delay = declaration->delay >= 0.0 ? declaration->delay : declaration->delay * reversing_shortening;
    } else {
        curve.kind = CURVE_SPRING;
        curve.spring.config = declaration->timing.spring;
        curve.spring.velocity = velocity;
    }
    // A modern colour at either end moves both in Oklab (CSS Color 4 §12.1).
    if (from.oklab != to.oklab) {
        if (curve.kind == CURVE_SPRING) {
            curve.spring.velocity = motion_property_value_oklab(0.0, 0.0, 0.0, 0.0);
            curve.spring.settle = 0.0;
        }
        from = motion_property_value_to_oklab(from);
        to = motion_property_value_to_oklab(to);
        reversing_adjusted_start = motion_property_value_to_oklab(reversing_adjusted_start);
    }
    if (curve.kind == CURVE_SPRING)
        curve.spring.settle = transition_settle_time(curve.spring.config, motion_property_value_sub(from, to),
                                                     curve.spring.velocity, translate_box);
    return (struct running){
        .from = from,
        .to = to,
        .start = now + delay,
        .curve = curve,
        .reversing_adjusted_start = reversing_adjusted_start,
        .reversing_shortening = reversing_shortening,
    };
}

// transition.rs:377-391
double running_easing_progress(const struct running *self, double now) {
    now = self->pending.some ? self->pending.value : now;
    if (self->curve.kind != CURVE_EASING)
        return 1.0;
    const struct easing *easing = &self->curve.easing.easing;
    double duration = self->curve.easing.duration;
    if (now <= self->start)
        return easing_progress(easing, 0.0);
    if (duration <= 0.0)
        return 1.0;
    return easing_progress(easing, (now - self->start) / duration);
}

// transition.rs:395-398
struct motion_property_value_bool_pair running_sample_value(const struct running *self, double now) {
    struct running_sample s = running_sample_inner(self, now, false);
    return (struct motion_property_value_bool_pair){s.value, s.done};
}

// transition.rs:403-405
struct running_sample running_sample(const struct running *self, double now) {
    return running_sample_inner(self, now, true);
}

// transition.rs:408-473
static struct running_sample running_sample_inner(const struct running *self, double now,
                                                  bool with_velocity) {
    now = self->pending.some ? self->pending.value : now;
    if (self->curve.kind == CURVE_EASING) {
        const struct easing *easing = &self->curve.easing.easing;
        double duration = self->curve.easing.duration;
        if (now < self->start)
            return (struct running_sample){
                .value = self->from, .velocity = MOTION_PROPERTY_VALUE_ZERO, .done = false};
        if (duration <= 0.0 || now - self->start >= duration)
            return (struct running_sample){
                .value = self->to, .velocity = MOTION_PROPERTY_VALUE_ZERO, .done = true};
        double progress = easing_progress(easing, (now - self->start) / duration);
        struct motion_property_value velocity = MOTION_PROPERTY_VALUE_ZERO;
        if (with_velocity) {
            // Velocity by a central difference over one sample step; only
            // a spring started from this value reads it.
            double step = 1.0 / SAMPLE_RATE;
            double before = easing_progress(easing, fmax((now - self->start) - step, 0.0) / duration);
            double after = easing_progress(easing, fmin((now - self->start) + step, duration) / duration);
            double slope = (after - before) / (2.0 * step);
            velocity =
                motion_property_value_map(motion_property_value_sub(self->to, self->from), scale_by, &slope);
        }
        return (struct running_sample){
            .value = motion_property_value_lerp(self->from, self->to, progress),
            .velocity = velocity,
            .done = false,
        };
    }
    if (now < self->start)
        return (struct running_sample){
            .value = self->from, .velocity = self->curve.spring.velocity, .done = false};
    double elapsed = now - self->start;
    if (elapsed >= self->curve.spring.settle)
        return (struct running_sample){
            .value = self->to, .velocity = MOTION_PROPERTY_VALUE_ZERO, .done = true};
    struct motion_property_value_motion_property_value_pair moved =
        transition_spring(self->curve.spring.config, motion_property_value_sub(self->from, self->to),
                          self->curve.spring.velocity, elapsed);
    return (struct running_sample){
        .value = motion_property_value_add(self->to, moved.first),
        .velocity = moved.second,
        .done = false,
    };
}

// transition.rs:482-505
struct f64_motion_property_value_list_pair_option running_spring_frames(const struct running *self) {
    if (self->curve.kind != CURVE_SPRING)
        return (struct f64_motion_property_value_list_pair_option){};
    double duration = running_end_time(self) - self->start;
    struct motion_property_value_list values = {};
    if (duration <= 0.0) {
        PUSH(&values, self->from);
        PUSH(&values, self->to);
        return (struct f64_motion_property_value_list_pair_option){true, {0.0, values}};
    }
    struct motion_property_value displacement = motion_property_value_sub(self->from, self->to);
    double rounded = round(duration * SAMPLE_RATE);
    // `as usize` saturates, and NaN gives zero.
    size_t count = rounded > 0.0 ? (rounded < (double)SIZE_MAX ? (size_t)rounded : SIZE_MAX) : 0;
    struct frame_pushes pushes = {&values, self->to};
    spring_config_push_component_frames(
        self->curve.spring.config, motion_property_value_components(displacement),
        motion_property_value_components(self->curve.spring.velocity), count, push_frame, &pushes);
    PUSH(&values, self->to);
    return (struct f64_motion_property_value_list_pair_option){true, {duration, values}};
}

// transition.rs:509-511
double running_end_at(const struct running *self, double now) {
    return running_end_time(self) + running_wait(self, now);
}

// transition.rs:514-516
double running_start_at(const struct running *self, double now) {
    return self->start + running_wait(self, now);
}

// transition.rs:518-520
double running_wait(const struct running *self, double now) {
    return self->pending.some ? fmax(now - self->pending.value, 0.0) : 0.0;
}

// transition.rs:524-529
double running_end_time(const struct running *self) {
    if (self->curve.kind == CURVE_EASING)
        return self->start + fmax(self->curve.easing.duration, 0.0);
    return self->start + self->curve.spring.settle;
}

// transition.rs:534-555
double transition_settle_time(struct spring_config config, struct motion_property_value displacement,
                              struct motion_property_value velocity,
                              struct f64_f64_pair_option translate_box) {
    // Rest thresholds are in points. Keep the original four components for sampling.
    struct f64_x4 d = settle_resolved(displacement, translate_box);
    struct f64_x4 v = settle_resolved(velocity, translate_box);
    double settle = 0.0;
    for (size_t i = 0; i < 4; i++)
        if (d.at[i] != 0.0 || v.at[i] != 0.0)
            settle = fmax(settle, spring_config_settle_time(config, d.at[i], v.at[i]));
    return settle;
}

// transition.rs:559-566
struct motion_property_value_motion_property_value_pair transition_spring(
    struct spring_config config, struct motion_property_value displacement,
    struct motion_property_value velocity, double t) {
    struct f64_x4_f64_x4_pair sampled =
        spring_config_sample_components(config, motion_property_value_components(displacement),
                                        motion_property_value_components(velocity), t);
    struct f64_x4 moved = sampled.first, speed = sampled.second;
    return (struct motion_property_value_motion_property_value_pair){
        motion_property_value_four(moved.at[0], moved.at[1], moved.at[2], moved.at[3]),
        motion_property_value_four(speed.at[0], speed.at[1], speed.at[2], speed.at[3]),
    };
}
