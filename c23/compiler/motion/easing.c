// motion/src/easing.rs
#include "motion.h"

static const enum step_position STEP_POSITION_ALL_1[] = {
    STEP_POSITION_JUMP_START,
    STEP_POSITION_JUMP_END,
    STEP_POSITION_JUMP_NONE,
    STEP_POSITION_JUMP_BOTH,
};
const struct step_position_list STEP_POSITION_ALL = {(void *)STEP_POSITION_ALL_1, 4, 0};

// easing.rs:41-48
struct slice step_position_name(enum step_position self) {
    switch (self) {
    case STEP_POSITION_JUMP_START:
        return TEXT("jump-start");
    case STEP_POSITION_JUMP_END:
        return TEXT("jump-end");
    case STEP_POSITION_JUMP_NONE:
        return TEXT("jump-none");
    case STEP_POSITION_JUMP_BOTH:
        return TEXT("jump-both");
    }
    UNREACHABLE("a step position is one of four");
}

// easing.rs:120-141
void easing_error_put(struct builder *b, enum easing_error self) {
    switch (self) {
    case EASING_ERROR_NON_FINITE:
        put(b, TEXT("an easing's numbers are finite"));
        break;
    case EASING_ERROR_CONTROL_POINT_OUT_OF_RANGE:
        put(b, TEXT("a `cubic-bezier()` control point's x is from 0 to 1"));
        break;
    case EASING_ERROR_ZERO_STEPS:
        put(b, TEXT("`steps()` takes at least one step"));
        break;
    case EASING_ERROR_JUMP_NONE_NEEDS_TWO_STEPS:
        put(b, TEXT("`steps()` with `jump-none` takes at least two steps"));
        break;
    case EASING_ERROR_TOO_FEW_STOPS:
        put(b, TEXT("`linear()` takes at least two stops"));
        break;
    case EASING_ERROR_STOPS_NOT_SORTED:
        put(b, TEXT("the positions of `linear()` stops do not decrease"));
        break;
    case EASING_ERROR_STOP_OUT_OF_RANGE:
        put(b, TEXT("a `linear()` stop's position is from 0% to 100%"));
        break;
    case EASING_ERROR_TOO_MANY_STOPS:
        put_format(b, "`linear()` takes at most {} stops", MAX_LINEAR_STOPS);
        break;
    }
}

// easing.rs:147-195
bool easing_validate(const struct easing *self, enum easing_error *error) {
    switch (self->kind) {
    case EASING_LINEAR:
    case EASING_EASE:
    case EASING_EASE_IN:
    case EASING_EASE_OUT:
    case EASING_EASE_IN_OUT:
        return true;
    case EASING_CUBIC_BEZIER: {
        double x1 = self->cubic_bezier.x1, y1 = self->cubic_bezier.y1;
        double x2 = self->cubic_bezier.x2, y2 = self->cubic_bezier.y2;
        if (!isfinite(x1) || !isfinite(y1) || !isfinite(x2) || !isfinite(y2)) {
            *error = EASING_ERROR_NON_FINITE;
            return false;
        }
        if (!(x1 >= 0.0 && x1 <= 1.0) || !(x2 >= 0.0 && x2 <= 1.0)) {
            *error = EASING_ERROR_CONTROL_POINT_OUT_OF_RANGE;
            return false;
        }
        return true;
    }
    case EASING_STEPS:
        if (self->steps.count == 0) {
            *error = EASING_ERROR_ZERO_STEPS;
            return false;
        }
        if (self->steps.count == 1 && self->steps.position == STEP_POSITION_JUMP_NONE) {
            *error = EASING_ERROR_JUMP_NONE_NEEDS_TWO_STEPS;
            return false;
        }
        return true;
    case EASING_PIECEWISE_LINEAR: {
        const struct linear_stop_list *stops = &self->piecewise_linear;
        if (stops->count < 2) {
            *error = EASING_ERROR_TOO_FEW_STOPS;
            return false;
        }
        if (stops->count > MAX_LINEAR_STOPS) {
            *error = EASING_ERROR_TOO_MANY_STOPS;
            return false;
        }
        double last = 0.0;
        EACH (stop, *stops) {
            if (!isfinite(stop->input) || !isfinite(stop->output)) {
                *error = EASING_ERROR_NON_FINITE;
                return false;
            }
            if (!(stop->input >= 0.0 && stop->input <= 1.0)) {
                *error = EASING_ERROR_STOP_OUT_OF_RANGE;
                return false;
            }
            if (stop->input < last) {
                *error = EASING_ERROR_STOPS_NOT_SORTED;
                return false;
            }
            last = stop->input;
        }
        return true;
    }
    }
    UNREACHABLE("an easing is one of eight kinds");
}
