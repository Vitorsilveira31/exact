// motion/src/easing.rs
#include "motion.h"

static double easing_bezier_axis(double c1, double c2, double t);
static double easing_bezier_axis_derivative(double c1, double c2, double t);
static double easing_solve_bezier_t(double x1, double x2, double x);

// easing.rs:254-256
double easing_progress(const struct easing *self, double input) {
    return easing_progress_from(self, input, false);
}

// easing.rs:260-272
double easing_progress_from(const struct easing *self, double input, bool before) {
    double x = input < 0.0 ? 0.0 : input > 1.0 ? 1.0 : input;
    switch (self->kind) {
    case EASING_LINEAR:
        return x;
    case EASING_EASE:
        return easing_bezier(0.25, 0.1, 0.25, 1.0, x);
    case EASING_EASE_IN:
        return easing_bezier(0.42, 0.0, 1.0, 1.0, x);
    case EASING_EASE_OUT:
        return easing_bezier(0.0, 0.0, 0.58, 1.0, x);
    case EASING_EASE_IN_OUT:
        return easing_bezier(0.42, 0.0, 0.58, 1.0, x);
    case EASING_CUBIC_BEZIER:
        return easing_bezier(self->cubic_bezier.x1, self->cubic_bezier.y1, self->cubic_bezier.x2,
                             self->cubic_bezier.y2, x);
    case EASING_STEPS:
        return easing_steps(self->steps.count, self->steps.position, x, before);
    case EASING_PIECEWISE_LINEAR:
        return easing_piecewise(self->piecewise_linear, x);
    }
    UNREACHABLE("an easing is one of eight kinds");
}

// easing.rs:287-296
double easing_bezier(double x1, double y1, double x2, double y2, double x) {
    if (x <= 0.0)
        return 0.0;
    if (x >= 1.0)
        return 1.0;
    double t = easing_solve_bezier_t(x1, x2, x);
    return easing_bezier_axis(y1, y2, t);
}

// easing.rs:298-301
static double easing_bezier_axis(double c1, double c2, double t) {
    double inverse = 1.0 - t;
    return 3.0 * inverse * inverse * t * c1 + 3.0 * inverse * t * t * c2 + t * t * t;
}

// easing.rs:303-306
static double easing_bezier_axis_derivative(double c1, double c2, double t) {
    double inverse = 1.0 - t;
    return 3.0 * inverse * inverse * c1 + 6.0 * inverse * t * (c2 - c1) + 3.0 * t * t * (1.0 - c2);
}

// easing.rs:310-338
// Newton's method with a bisection fallback, the way browsers solve it. With `x1`, `x2` in `[0,
// 1]` the input axis is monotonic, so the root is unique.
static double easing_solve_bezier_t(double x1, double x2, double x) {
    const double epsilon = 1e-7;
    double t = x;
    for (int i = 0; i < 8; i++) {
        double error = easing_bezier_axis(x1, x2, t) - x;
        if (fabs(error) < epsilon)
            return t;
        double slope = easing_bezier_axis_derivative(x1, x2, t);
        if (fabs(slope) < 1e-6)
            break;
        t -= error / slope;
    }
    double low = 0.0, high = 1.0;
    t = x;
    for (int i = 0; i < 64; i++) {
        if (high - low <= epsilon)
            break;
        if (easing_bezier_axis(x1, x2, t) < x)
            low = t;
        else
            high = t;
        t = (low + high) * 0.5;
    }
    return t;
}

// easing.rs:341-362
double easing_steps(uint16_t count, enum step_position position, double x, bool before) {
    double intervals = count;
    double current = floor(x * intervals);
    if (position == STEP_POSITION_JUMP_START || position == STEP_POSITION_JUMP_BOTH)
        current += 1.0;
    if (before && fmod(x * intervals, 1.0) == 0.0)
        current -= 1.0;
    if (current < 0.0)
        current = 0.0;
    double jumps = intervals;
    if (position == STEP_POSITION_JUMP_NONE)
        jumps = intervals - 1.0;
    else if (position == STEP_POSITION_JUMP_BOTH)
        jumps = intervals + 1.0;
    if (current > jumps)
        current = jumps;
    return current / jumps;
}

// easing.rs:372-394
double easing_piecewise(struct linear_stop_list stops, double x) {
    if (!stops.count)
        return x;
    if (stops.count == 1)
        return stops.at[0].output;
    // The stops are sorted by input: the first index whose input is past `x`, by binary search.
    uint32_t low = 0, high = stops.count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (stops.at[middle].input <= x)
            low = middle + 1;
        else
            high = middle;
    }
    uint32_t index = low;
    if (index > 0 && stops.at[index - 1].input == x)
        return stops.at[index - 1].output;
    struct linear_stop a, b;
    if (index == 0) {
        a = stops.at[0];
        b = stops.at[1];
    } else if (index == stops.count) {
        a = stops.at[stops.count - 2];
        b = stops.at[stops.count - 1];
    } else {
        a = stops.at[index - 1];
        b = stops.at[index];
    }
    if (a.input == b.input)
        return b.output;
    return a.output + (b.output - a.output) * (x - a.input) / (b.input - a.input);
}
