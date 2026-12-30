// motion/src/gesture/program.rs
#include "../motion.h"

// Clamps `x` to `[lo, hi]` as Rust's `f64::clamp` does: a NaN stays NaN.
static double clamp_f64(double x, double lo, double hi) {
    if (x < lo)
        return lo;
    if (x > hi)
        return hi;
    return x;
}

// program.rs:15-23
double program_rubber_band(double raw, double min, double max, double resistance) {
    if (raw < min)
        return min - (min - raw) * resistance;
    if (raw > max)
        return max + (raw - max) * resistance;
    return raw;
}

// program.rs:27-35
double program_rubber_band_inv(double presented, double min, double max, double resistance) {
    if (presented < min)
        return min - (min - presented) / resistance;
    if (presented > max)
        return max + (presented - max) / resistance;
    return presented;
}

// program.rs:39-48
double program_scale_rubber_band(double raw, double min, double max, double resistance) {
    double s = fmax(raw, 1e-6);
    if (s < min)
        return min * pow(s / min, resistance);
    if (s > max)
        return max * pow(s / max, resistance);
    return s;
}

// program.rs:52-61
double program_scale_rubber_band_inv(double presented, double min, double max, double resistance) {
    double p = fmax(presented, 1e-6);
    if (p < min)
        return min * pow(p / min, 1.0 / resistance);
    if (p > max)
        return max * pow(p / max, 1.0 / resistance);
    return p;
}

// program.rs:122-128
double range_map_eval(struct range_map self, double x) {
    double t = (x - self.in_min) / (self.in_max - self.in_min);
    if (self.clamp)
        t = clamp_f64(t, 0.0, 1.0);
    return self.out_min + t * (self.out_max - self.out_min);
}

// program.rs:173-179
bool commit_direction_commits(enum commit_direction self, double x, double threshold) {
    switch (self) {
    case COMMIT_DIRECTION_POSITIVE:
        return x >= threshold;
    case COMMIT_DIRECTION_NEGATIVE:
        return x <= -threshold;
    case COMMIT_DIRECTION_EITHER:
        return fabs(x) >= threshold;
    }
    UNREACHABLE("commit direction");
}

// program.rs:823-872
double program_eval_scalar_bounds(double caught, double origin, double delta, struct transfer_bounds bounds,
                                  enum property_property property, double *dyn_clamp_min,
                                  double *dyn_clamp_max) {
    if (delta == 0.0)
        return caught;
    double out;
    switch (bounds.kind) {
    case TRANSFER_BOUNDS_UNBOUNDED:
        out = caught + delta;
        break;
    case TRANSFER_BOUNDS_CLAMP: {
        double min = bounds.clamp.min, max = bounds.clamp.max;
        double raw = caught + delta;
        double clamped = clamp_f64(raw, *dyn_clamp_min, *dyn_clamp_max);
        if (*dyn_clamp_min < min && clamped > *dyn_clamp_min)
            *dyn_clamp_min = fmin(clamped, min);
        if (*dyn_clamp_max > max && clamped < *dyn_clamp_max)
            *dyn_clamp_max = fmax(clamped, max);
        out = clamped;
        break;
    }
    case TRANSFER_BOUNDS_RUBBER_BAND: {
        double v = program_rubber_band(origin + delta, *dyn_clamp_min, *dyn_clamp_max,
                                       bounds.rubber_band.resistance);
        if (bounds.rubber_band.hard_min.some)
            v = fmax(v, bounds.rubber_band.hard_min.value);
        if (bounds.rubber_band.hard_max.some)
            v = fmin(v, bounds.rubber_band.hard_max.value);
        out = v;
        break;
    }
    }
    struct f64_option_f64_option_pair floors = program_domain_floors(property);
    if (floors.first.some)
        out = fmax(out, floors.first.value);
    if (floors.second.some)
        out = fmin(out, floors.second.value);
    return out;
}

// Finite components are clamped to the release velocity bound; the others are zero.
static double clamp_velocity_component(double c) {
    if (isfinite(c))
        return clamp_f64(c, -MAX_RELEASE_VELOCITY, MAX_RELEASE_VELOCITY);
    return 0.0;
}

// program.rs:874-886
struct motion_property_value program_clamp_velocity(struct motion_property_value v) {
    return motion_property_value_four(clamp_velocity_component(v.x), clamp_velocity_component(v.y), 0.0, 0.0);
}

// program.rs:888-900
struct motion_property_value program_mask_and_clamp_velocity(enum property_property property,
                                                             enum input_channel channel,
                                                             struct motion_property_value v) {
    v = program_clamp_velocity(v);
    if (property == PROPERTY_PROPERTY_TRANSLATE) {
        switch (channel) {
        case INPUT_CHANNEL_PAN_X:
            return motion_property_value_four(v.x, 0.0, 0.0, 0.0);
        case INPUT_CHANNEL_PAN_Y:
            return motion_property_value_four(0.0, v.y, 0.0, 0.0);
        case INPUT_CHANNEL_PAN_XY:
            return motion_property_value_four(v.x, v.y, 0.0, 0.0);
        default:
            break;
        }
    }
    return motion_property_value_scalar(v.x);
}

// program.rs:902-922
double program_select_detent(double current, double velocity, double tau_s, struct f64_list detents) {
    double projected = current + velocity * tau_s;
    if (!isfinite(projected))
        return signbit(projected) ? detents.at[0] : detents.at[detents.count - 1];
    double best = detents.at[0];
    double best_dist = fabs(projected - best);
    for (uint32_t i = 1; i < detents.count; i++) {
        double d = detents.at[i];
        double dist = fabs(projected - d);
        bool tie_prefer_higher = fabs(dist - best_dist) <= 1e-9 && velocity > 0.0;
        if (dist < best_dist - 1e-9 || tie_prefer_higher) {
            best = d;
            best_dist = dist;
        }
    }
    return best;
}
