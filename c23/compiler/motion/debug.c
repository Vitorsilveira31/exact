// The `{:?}` text of types of motion.h: what messages and tests show.
#include "motion.h"

void easing_error_debug(struct builder *b, enum easing_error x) {
    switch (x) {
    case EASING_ERROR_NON_FINITE:
        put(b, TEXT("NonFinite"));
        break;
    case EASING_ERROR_CONTROL_POINT_OUT_OF_RANGE:
        put(b, TEXT("ControlPointOutOfRange"));
        break;
    case EASING_ERROR_ZERO_STEPS:
        put(b, TEXT("ZeroSteps"));
        break;
    case EASING_ERROR_JUMP_NONE_NEEDS_TWO_STEPS:
        put(b, TEXT("JumpNoneNeedsTwoSteps"));
        break;
    case EASING_ERROR_TOO_FEW_STOPS:
        put(b, TEXT("TooFewStops"));
        break;
    case EASING_ERROR_STOPS_NOT_SORTED:
        put(b, TEXT("StopsNotSorted"));
        break;
    case EASING_ERROR_STOP_OUT_OF_RANGE:
        put(b, TEXT("StopOutOfRange"));
        break;
    case EASING_ERROR_TOO_MANY_STOPS:
        put(b, TEXT("TooManyStops"));
        break;
    }
}

void spring_error_debug(struct builder *b, struct spring_error x) {
    switch (x.kind) {
    case SPRING_ERROR_NON_FINITE:
        put(b, TEXT("NonFinite("));
        put_text_debug(b, x.non_finite);
        put(b, TEXT(")"));
        break;
    case SPRING_ERROR_NON_POSITIVE_STIFFNESS:
        put(b, TEXT("NonPositiveStiffness"));
        break;
    case SPRING_ERROR_NEGATIVE_DAMPING:
        put(b, TEXT("NegativeDamping"));
        break;
    case SPRING_ERROR_NON_POSITIVE_MASS:
        put(b, TEXT("NonPositiveMass"));
        break;
    case SPRING_ERROR_OUT_OF_RANGE:
        put(b, TEXT("OutOfRange"));
        break;
    }
}

void transition_error_debug(struct builder *b, struct transition_error x) {
    switch (x.kind) {
    case TRANSITION_ERROR_TOO_MANY:
        put(b, TEXT("TooMany"));
        break;
    case TRANSITION_ERROR_NON_FINITE:
        put(b, TEXT("NonFinite("));
        put_text_debug(b, x.non_finite);
        put(b, TEXT(")"));
        break;
    case TRANSITION_ERROR_NEGATIVE_DURATION:
        put(b, TEXT("NegativeDuration"));
        break;
    case TRANSITION_ERROR_SPRING_DECLARES_DURATION:
        put(b, TEXT("SpringDeclaresDuration"));
        break;
    case TRANSITION_ERROR_SPRING_NEGATIVE_DELAY:
        put(b, TEXT("SpringNegativeDelay"));
        break;
    case TRANSITION_ERROR_EASING:
        put(b, TEXT("Easing("));
        easing_error_debug(b, x.easing);
        put(b, TEXT(")"));
        break;
    case TRANSITION_ERROR_SPRING:
        put(b, TEXT("Spring("));
        spring_error_debug(b, x.spring);
        put(b, TEXT(")"));
        break;
    }
}

void engine_error_debug(struct builder *b, const struct engine_error *x) {
    switch (x->kind) {
    case ENGINE_ERROR_CLOCK_WENT_BACKWARDS:
        put(b, TEXT("ClockWentBackwards"));
        break;
    case ENGINE_ERROR_NON_FINITE:
        put(b, TEXT("NonFinite"));
        break;
    case ENGINE_ERROR_INVALID_VALUE_SHAPE:
        put(b, TEXT("InvalidValueShape"));
        break;
    case ENGINE_ERROR_HOLD_SERIAL_EXHAUSTED:
        put(b, TEXT("HoldSerialExhausted"));
        break;
    case ENGINE_ERROR_TRANSITION:
        put(b, TEXT("Transition("));
        transition_error_debug(b, x->transition);
        put(b, TEXT(")"));
        break;
    case ENGINE_ERROR_INVALID_ANIMATION:
        put(b, TEXT("InvalidAnimation"));
        break;
    }
}
