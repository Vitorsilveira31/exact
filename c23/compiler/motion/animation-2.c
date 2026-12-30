// motion/src/animation.rs
#include "motion.h"

static struct size_bool_pair keyframes_fill_track_declared(
    const struct keyframes *self,
    struct motion_property_value_option (*get)(void *context, const struct animation_keyframe *),
    void *context, struct motion_property_value underlying, const struct easing *easing,
    struct f64_easing_ref_motion_property_value_triple_list *track);
static struct motion_property_value animation_sample_track(
    struct f64_easing_ref_motion_property_value_triple_list track, double p, bool before);

struct track_property {
    enum property_property property;
    bool dark;
};

struct track_sample {
    double p;
    bool before;
};

static struct motion_property_value_option track_keyframe_get(void *context,
                                                              const struct animation_keyframe *frame) {
    const struct track_property *want = context;
    return animation_keyframe_get(frame, want->property, want->dark);
}

// `as i64` for a finite number: saturates, and truncates toward zero.
static int64_t saturating_i64(double x) {
    if (x >= 9223372036854775808.0)
        return INT64_MAX;
    if (x <= -9223372036854775808.0)
        return INT64_MIN;
    return (int64_t)x;
}

// animation.rs:558-564
// The active duration: duration × iteration count (0 when either is 0).
static double animation_active_duration(const struct animation *self) {
    if (self->duration == 0.0 || self->iterations == 0.0)
        return 0.0;
    return self->duration * self->iterations;
}

// animation.rs:99-101
bool fill_mode_backwards(enum fill_mode self) {
    return self == FILL_MODE_BACKWARDS || self == FILL_MODE_BOTH;
}

// animation.rs:102-104
bool fill_mode_forwards(enum fill_mode self) {
    return self == FILL_MODE_FORWARDS || self == FILL_MODE_BOTH;
}

// The track of `self` for `property`, with room for both implicit endpoints. `declared` tells whether a
// keyframe sets the property.
static struct f64_easing_ref_motion_property_value_triple_list keyframes_track(
    const struct keyframes *self, enum property_property property, struct motion_property_value underlying,
    bool dark, const struct easing *easing, bool *declared) {
    struct track_property want = {property, dark};
    uint32_t room = self->value.count + 2;
    struct f64_easing_ref_motion_property_value_triple_list track = {
        allocate(sizeof(struct f64_easing_ref_motion_property_value_triple) * room), 0, room};
    struct size_bool_pair filled =
        keyframes_fill_track_declared(self, track_keyframe_get, &want, underlying, easing, &track);
    track.count = (uint32_t)filled.first;
    *declared = filled.second;
    return track;
}

// animation.rs:464-483
struct f64_option keyframes_with_track_f64_option(
    const struct keyframes *self, enum property_property property, struct motion_property_value underlying,
    bool dark, const struct easing *easing,
    struct f64_option (*f)(void *context, struct f64_easing_ref_motion_property_value_triple_list, bool),
    void *context) {
    bool declared;
    struct f64_easing_ref_motion_property_value_triple_list track =
        keyframes_track(self, property, underlying, dark, easing, &declared);
    return f(context, track, declared);
}

// animation.rs:464-483
struct motion_property_value_option keyframes_with_track_motion_property_value_option(
    const struct keyframes *self, enum property_property property, struct motion_property_value underlying,
    bool dark, const struct easing *easing,
    struct motion_property_value_option (*f)(void *context,
                                             struct f64_easing_ref_motion_property_value_triple_list, bool),
    void *context) {
    bool declared;
    struct f64_easing_ref_motion_property_value_triple_list track =
        keyframes_track(self, property, underlying, dark, easing, &declared);
    return f(context, track, declared);
}

// animation.rs:486-526
static struct size_bool_pair keyframes_fill_track_declared(
    const struct keyframes *self,
    struct motion_property_value_option (*get)(void *context, const struct animation_keyframe *),
    void *context, struct motion_property_value underlying, const struct easing *easing,
    struct f64_easing_ref_motion_property_value_triple_list *track) {
    // Leave room for both implicit endpoints in the caller's buffer.
    uint32_t len = 0;
    EACH (f, self->value) {
        struct motion_property_value_option value = get(context, f);
        if (!value.some)
            continue;
        const struct easing *e = f->easing.some ? &f->easing.value : easing;
        bool merged = false;
        for (uint32_t i = len; i-- > 0;) {
            struct f64_easing_ref_motion_property_value_triple *k = &track->at[i];
            if (k->first != f->offset)
                break;
            if (easing_equal(k->second, e)) {
                k->third = value.value;
                merged = true;
                break;
            }
        }
        if (!merged) {
            track->at[len] = (struct f64_easing_ref_motion_property_value_triple){f->offset, e, value.value};
            len++;
        }
    }
    bool declared = len > 0;
    if (len == 0 || track->at[0].first > 0.0) {
        for (uint32_t i = len; i > 0; i--)
            track->at[i] = track->at[i - 1];
        track->at[0] = (struct f64_easing_ref_motion_property_value_triple){0.0, easing, underlying};
        len++;
    }
    if (track->at[len - 1].first < 1.0) {
        track->at[len] = (struct f64_easing_ref_motion_property_value_triple){1.0, easing, underlying};
        len++;
    }
    return (struct size_bool_pair){len, declared};
}

// animation.rs:573-584
enum phase animation_phase(const struct animation *self, double t) {
    double end = animation_end_time(self);
    double before = fmax(fmin(self->delay, end), 0.0);
    double after = fmax(fmin(self->delay + animation_active_duration(self), end), 0.0);
    if (t < before)
        return PHASE_BEFORE;
    if (t >= after)
        return PHASE_AFTER;
    return PHASE_ACTIVE;
}

// animation.rs:588-590
struct f64_option animation_directed_progress(const struct animation *self, double t) {
    struct f64_bool_pair_option directed = animation_directed(self, t);
    if (!directed.some)
        return (struct f64_option){};
    return (struct f64_option){true, directed.value.first};
}

// animation.rs:593-602
struct phase_f64_pair animation_sample_time(const struct animation *self, double t) {
    enum phase phase = animation_phase(self, t);
    double elapsed = t - self->delay;
    double active = elapsed;
    switch (phase) {
    case PHASE_BEFORE:
        active = fmax(elapsed, 0.0);
        break;
    case PHASE_ACTIVE:
        break;
    case PHASE_AFTER:
        active = fmax(fmin(elapsed, animation_active_duration(self)), 0.0);
        break;
    }
    return (struct phase_f64_pair){phase, active};
}

// animation.rs:607-660
struct f64_bool_pair_option animation_directed(const struct animation *self, double t) {
    // An unresolved local time (NaN) is the idle phase: no effect (Web
    // Animations 1, animation effect phases).
    if (isnan(t))
        return (struct f64_bool_pair_option){};
    struct phase_f64_pair sampled = animation_sample_time(self, t);
    enum phase phase = sampled.first;
    double active = sampled.second;
    if ((phase == PHASE_BEFORE && !fill_mode_backwards(self->fill))
        || (phase == PHASE_AFTER && !fill_mode_forwards(self->fill)))
        return (struct f64_bool_pair_option){};
    double overall;
    if (self->duration == 0.0)
        overall = phase == PHASE_BEFORE ? 0.0 : self->iterations;
    else
        overall = active / self->duration;
    double simple = isinf(overall) ? 0.0 : fmod(overall, 1.0);
    if (simple == 0.0 && phase != PHASE_BEFORE && active == animation_active_duration(self)
        && self->iterations != 0.0)
        simple = 1.0;
    double iteration;
    if (phase == PHASE_AFTER && isinf(self->iterations))
        iteration = INFINITY;
    else if (simple == 1.0)
        iteration = floor(overall) - 1.0;
    else
        iteration = floor(overall);
    bool odd = false;
    if (isfinite(iteration)) {
        int64_t parity = saturating_i64(iteration) % 2;
        odd = (parity + 2) % 2 == 1;
    }
    bool forwards = true;
    switch (self->direction) {
    case ANIMATION_DIRECTION_NORMAL:
        forwards = true;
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
    bool before = false;
    switch (phase) {
    case PHASE_BEFORE:
        before = forwards;
        break;
    case PHASE_ACTIVE:
        before = false;
        break;
    case PHASE_AFTER:
        before = !forwards;
        break;
    }
    return (struct f64_bool_pair_option){true, {forwards ? simple : 1.0 - simple, before}};
}

// The track sampler of `with_track`: nothing when no keyframe sets the property.
static struct motion_property_value_option sample_declared_track(
    void *context, struct f64_easing_ref_motion_property_value_triple_list track, bool declared) {
    const struct track_sample *sample = context;
    if (!declared)
        return (struct motion_property_value_option){};
    return (struct motion_property_value_option){true,
                                                 animation_sample_track(track, sample->p, sample->before)};
}

// animation.rs:671-686
struct motion_property_value_option animation_sample_in(const struct animation *self, double t,
                                                        enum property_property property,
                                                        struct motion_property_value underlying, bool dark) {
    struct f64_bool_pair_option directed = animation_directed(self, t);
    if (!directed.some)
        return (struct motion_property_value_option){};
    struct track_sample sample = {directed.value.first, directed.value.second};
    return keyframes_with_track_motion_property_value_option(&self->keyframes, property, underlying, dark,
                                                             &self->easing, sample_declared_track, &sample);
}

// animation.rs:727-730
static struct motion_property_value animation_sample_track(
    struct f64_easing_ref_motion_property_value_triple_list track, double p, bool before) {
    struct motion_property_value_motion_property_value_f64_triple segment =
        animation_segment(track, p, before);
    return motion_property_value_lerp(segment.first, segment.second, segment.third);
}

// animation.rs:734-760
struct motion_property_value_motion_property_value_f64_triple animation_segment(
    struct f64_easing_ref_motion_property_value_triple_list track, double p, bool before) {
    // The interval: the last keyframe at or before p (the last of equal
    // offsets), and the next one after it; at p = 1 the final interval,
    // or, when more than one keyframe is at 1, the last of them (Web
    // Animations 1, "the effect value of a keyframe effect").
    uint32_t start = 0;
    for (uint32_t i = 0; i < track.count; i++) {
        if (track.at[i].first <= p && i + 1 < track.count)
            start = i;
    }
    if (p >= 1.0) {
        uint32_t n = track.count;
        if (n >= 2 && track.at[n - 2].first >= 1.0)
            return (struct motion_property_value_motion_property_value_f64_triple){
                track.at[n - 1].third, track.at[n - 1].third, 0.0};
        start = n > 2 ? n - 2 : 0;
    }
    uint32_t next = start + 1 < track.count ? start + 1 : track.count - 1;
    const struct f64_easing_ref_motion_property_value_triple *a = &track.at[start];
    const struct f64_easing_ref_motion_property_value_triple *b = &track.at[next];
    double span = b->first - a->first;
    if (span <= 0.0) {
        struct motion_property_value held = p >= b->first ? b->third : a->third;
        return (struct motion_property_value_motion_property_value_f64_triple){held, held, 0.0};
    }
    double local = (p - a->first) / span;
    return (struct motion_property_value_motion_property_value_f64_triple){
        a->third, b->third, easing_progress_from(a->second, local, before)};
}

// animation.rs:781-783
double animations_end_time(const struct animations *self) {
    double end = 0.0;
    EACH (entry, self->value)
        end = fmax(end, animation_end_time(entry));
    return end;
}
