// motion/src/transition.rs
#include "motion.h"

const struct transition TRANSITION_INITIAL = {
    .property = {.kind = TRANSITION_PROPERTY_ALL},
    .duration = 0.0,
    .delay = 0.0,
    .timing = {.kind = TIMING_FUNCTION_EASING, .easing = {.kind = EASING_EASE}}};
const struct transitions TRANSITIONS_NONE = {.value = {}};

// transition.rs:37-53
bool transition_property_covers(struct transition_property self, enum property_property property) {
    switch (self.kind) {
    case TRANSITION_PROPERTY_ALL:
        return true;
    case TRANSITION_PROPERTY_PROPERTY:
        if (self.property == PROPERTY_PROPERTY_BOX_SHADOW)
            return property == PROPERTY_PROPERTY_BOX_SHADOW || property == PROPERTY_PROPERTY_SHADOW_COLOR;
        return self.property == property;
    case TRANSITION_PROPERTY_BORDER_COLOR:
        return property == PROPERTY_PROPERTY_BORDER_TOP_COLOR
               || property == PROPERTY_PROPERTY_BORDER_RIGHT_COLOR
               || property == PROPERTY_PROPERTY_BORDER_BOTTOM_COLOR
               || property == PROPERTY_PROPERTY_BORDER_LEFT_COLOR;
    case TRANSITION_PROPERTY_FILTER:
    case TRANSITION_PROPERTY_TRANSFORM:
        return false;
    }
    UNREACHABLE("a transition property is one of five");
}

// transition.rs:56-66
struct transition_property_option transition_property_from_name(struct slice name) {
    if (slice_is(name, "all"))
        return (struct transition_property_option){.some = true, .value = {.kind = TRANSITION_PROPERTY_ALL}};
    if (slice_is(name, "border-color"))
        return (struct transition_property_option){.some = true,
                                                   .value = {.kind = TRANSITION_PROPERTY_BORDER_COLOR}};
    if (slice_is(name, "filter"))
        return (struct transition_property_option){.some = true,
                                                   .value = {.kind = TRANSITION_PROPERTY_FILTER}};
    if (slice_is(name, "transform"))
        return (struct transition_property_option){.some = true,
                                                   .value = {.kind = TRANSITION_PROPERTY_TRANSFORM}};
    // A path's `d` transitions (LLP 1055.000 D15); no keyframe names it.
    if (slice_is(name, "d"))
        return (struct transition_property_option){
            .some = true, .value = {.kind = TRANSITION_PROPERTY_PROPERTY, .property = PROPERTY_PROPERTY_D}};
    struct property_property_option property = property_property_from_author_name(name);
    if (!property.some)
        return (struct transition_property_option){};
    return (struct transition_property_option){
        .some = true, .value = {.kind = TRANSITION_PROPERTY_PROPERTY, .property = property.value}};
}

// transition.rs:123-137
void transition_error_put(struct builder *b, struct transition_error self) {
    switch (self.kind) {
    case TRANSITION_ERROR_TOO_MANY:
        put_format(b, "a node takes at most {} transitions", MAX_TRANSITIONS);
        break;
    case TRANSITION_ERROR_NON_FINITE:
        put_format(b, "a transition's {} is finite", self.non_finite);
        break;
    case TRANSITION_ERROR_NEGATIVE_DURATION:
        put(b, TEXT("a duration is 0 or more"));
        break;
    case TRANSITION_ERROR_SPRING_DECLARES_DURATION:
        put(b,
            TEXT(
                "a spring's duration follows from its stiffness, damping and mass, and the first time beside "
                "`-exact-spring()` is a duration: write no time, or `0s` and then the delay "
                "(`opacity 0s -exact-spring() 200ms`)"));
        break;
    case TRANSITION_ERROR_SPRING_NEGATIVE_DELAY:
        put(b, TEXT("a spring's delay is 0 or more"));
        break;
    case TRANSITION_ERROR_EASING:
        easing_error_put(b, self.easing);
        break;
    case TRANSITION_ERROR_SPRING:
        spring_error_put(b, self.spring);
        break;
    }
}

// transition.rs:160-182
bool transition_validate(const struct transition *self, struct transition_error *error) {
    if (!isfinite(self->duration)) {
        *error =
            (struct transition_error){.kind = TRANSITION_ERROR_NON_FINITE, .non_finite = TEXT("duration")};
        return false;
    }
    if (!isfinite(self->delay)) {
        *error = (struct transition_error){.kind = TRANSITION_ERROR_NON_FINITE, .non_finite = TEXT("delay")};
        return false;
    }
    if (self->duration < 0.0) {
        *error = (struct transition_error){.kind = TRANSITION_ERROR_NEGATIVE_DURATION};
        return false;
    }
    if (self->timing.kind == TIMING_FUNCTION_EASING) {
        enum easing_error easing_failure;
        if (easing_validate(&self->timing.easing, &easing_failure))
            return true;
        *error = (struct transition_error){.kind = TRANSITION_ERROR_EASING, .easing = easing_failure};
        return false;
    }
    if (self->duration != 0.0) {
        *error = (struct transition_error){.kind = TRANSITION_ERROR_SPRING_DECLARES_DURATION};
        return false;
    }
    if (self->delay < 0.0) {
        *error = (struct transition_error){.kind = TRANSITION_ERROR_SPRING_NEGATIVE_DELAY};
        return false;
    }
    struct spring_error spring_failure;
    if (spring_config_validate(self->timing.spring, &spring_failure))
        return true;
    *error = (struct transition_error){.kind = TRANSITION_ERROR_SPRING, .spring = spring_failure};
    return false;
}

// transition.rs:240-242
const struct transition *transitions_matching(const struct transitions *self,
                                              enum property_property property) {
    EACH_BACK (t, self->value)
        if (transition_property_covers(t->property, property))
            return t;
    return nullptr;
}

// transition.rs:245-250
bool transitions_validate(const struct transitions *self, struct transition_error *error) {
    if (self->value.count > MAX_TRANSITIONS) {
        *error = (struct transition_error){.kind = TRANSITION_ERROR_TOO_MANY};
        return false;
    }
    EACH (t, self->value)
        if (!transition_validate(t, error))
            return false;
    return true;
}
