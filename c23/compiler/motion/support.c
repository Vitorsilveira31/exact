// Copies, equality and order of the types of motion.h.
#include "motion.h"

struct linear_stop_list linear_stop_list_clone(struct linear_stop_list x) {
    struct linear_stop_list copy = COPY(x);
    return copy;
}
bool linear_stop_list_equal(struct linear_stop_list a, struct linear_stop_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(linear_stop_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int linear_stop_list_compare(struct linear_stop_list a, struct linear_stop_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = linear_stop_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct easing easing_clone(const struct easing *x) {
    struct easing copy = *x;
    switch (copy.kind) {
    case EASING_PIECEWISE_LINEAR:
        copy.piecewise_linear = linear_stop_list_clone(copy.piecewise_linear);
        break;
    default:
        break;
    }
    return copy;
}
bool easing_equal(const struct easing *a, const struct easing *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case EASING_CUBIC_BEZIER:
        return a->cubic_bezier.x1 == b->cubic_bezier.x1 && a->cubic_bezier.y1 == b->cubic_bezier.y1 && a->cubic_bezier.x2 == b->cubic_bezier.x2 && a->cubic_bezier.y2 == b->cubic_bezier.y2;
    case EASING_STEPS:
        return a->steps.count == b->steps.count && a->steps.position == b->steps.position;
    case EASING_PIECEWISE_LINEAR:
        return linear_stop_list_equal(a->piecewise_linear, b->piecewise_linear);
    default:
        return true;
    }
}
int easing_compare(const struct easing *a, const struct easing *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case EASING_CUBIC_BEZIER: {
        int order = (a->cubic_bezier.x1 > b->cubic_bezier.x1) - (a->cubic_bezier.x1 < b->cubic_bezier.x1);
        if (!order) order = (a->cubic_bezier.y1 > b->cubic_bezier.y1) - (a->cubic_bezier.y1 < b->cubic_bezier.y1);
        if (!order) order = (a->cubic_bezier.x2 > b->cubic_bezier.x2) - (a->cubic_bezier.x2 < b->cubic_bezier.x2);
        return order ? order : (a->cubic_bezier.y2 > b->cubic_bezier.y2) - (a->cubic_bezier.y2 < b->cubic_bezier.y2);
    }
    case EASING_STEPS: {
        int order = (a->steps.count > b->steps.count) - (a->steps.count < b->steps.count);
        return order ? order : (a->steps.position > b->steps.position) - (a->steps.position < b->steps.position);
    }
    case EASING_PIECEWISE_LINEAR: {
        return linear_stop_list_compare(a->piecewise_linear, b->piecewise_linear);
    }
    default:
        return 0;
    }
}
struct easing_option easing_option_clone(struct easing_option x) {
    struct easing_option copy = x;
    if (copy.some) copy.value = easing_clone(&copy.value);
    return copy;
}
bool easing_option_equal(struct easing_option a, struct easing_option b) {
    return a.some == b.some && (!a.some || easing_equal(&a.value, &b.value));
}
int easing_option_compare(struct easing_option a, struct easing_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return easing_compare(&a.value, &b.value);
}
struct property_property_motion_property_value_pair_list property_property_motion_property_value_pair_list_clone(struct property_property_motion_property_value_pair_list x) {
    struct property_property_motion_property_value_pair_list copy = COPY(x);
    return copy;
}
bool property_property_motion_property_value_pair_list_equal(struct property_property_motion_property_value_pair_list a, struct property_property_motion_property_value_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(property_property_motion_property_value_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int property_property_motion_property_value_pair_list_compare(struct property_property_motion_property_value_pair_list a, struct property_property_motion_property_value_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = property_property_motion_property_value_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct animation_keyframe animation_keyframe_clone(const struct animation_keyframe *x) {
    struct animation_keyframe copy = *x;
    copy.easing = easing_option_clone(copy.easing);
    copy.values = property_property_motion_property_value_pair_list_clone(copy.values);
    copy.dark = property_property_motion_property_value_pair_list_clone(copy.dark);
    copy.transform = transform_list_option_clone(copy.transform);
    return copy;
}
bool animation_keyframe_equal(const struct animation_keyframe *a, const struct animation_keyframe *b) {
    return a->offset == b->offset && easing_option_equal(a->easing, b->easing) && property_property_motion_property_value_pair_list_equal(a->values, b->values) && property_property_motion_property_value_pair_list_equal(a->dark, b->dark) && transform_list_option_equal(a->transform, b->transform);
}
int animation_keyframe_compare(const struct animation_keyframe *a, const struct animation_keyframe *b) {
    int order = (a->offset > b->offset) - (a->offset < b->offset);
    if (!order) order = easing_option_compare(a->easing, b->easing);
    if (!order) order = property_property_motion_property_value_pair_list_compare(a->values, b->values);
    if (!order) order = property_property_motion_property_value_pair_list_compare(a->dark, b->dark);
    return order ? order : transform_list_option_compare(a->transform, b->transform);
}
struct animation_keyframe_list animation_keyframe_list_clone(struct animation_keyframe_list x) {
    struct animation_keyframe_list copy = COPY(x);
    EACH (item, copy) *item = animation_keyframe_clone(item);
    return copy;
}
bool animation_keyframe_list_equal(struct animation_keyframe_list a, struct animation_keyframe_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(animation_keyframe_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int animation_keyframe_list_compare(struct animation_keyframe_list a, struct animation_keyframe_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = animation_keyframe_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct keyframes keyframes_clone(const struct keyframes *x) {
    struct keyframes copy = *x;
    copy.value = animation_keyframe_list_clone(copy.value);
    return copy;
}
bool keyframes_equal(const struct keyframes *a, const struct keyframes *b) {
    return animation_keyframe_list_equal(a->value, b->value);
}
int keyframes_compare(const struct keyframes *a, const struct keyframes *b) {
    return animation_keyframe_list_compare(a->value, b->value);
}
struct animation animation_clone(const struct animation *x) {
    struct animation copy = *x;
    copy.easing = easing_clone(&copy.easing);
    copy.keyframes = keyframes_clone(&copy.keyframes);
    return copy;
}
bool animation_equal(const struct animation *a, const struct animation *b) {
    return slice_equal(a->name, b->name) && a->duration == b->duration && a->delay == b->delay && easing_equal(&a->easing, &b->easing) && a->iterations == b->iterations && a->direction == b->direction && a->fill == b->fill && a->paused == b->paused && keyframes_equal(&a->keyframes, &b->keyframes);
}
int animation_compare(const struct animation *a, const struct animation *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = (a->duration > b->duration) - (a->duration < b->duration);
    if (!order) order = (a->delay > b->delay) - (a->delay < b->delay);
    if (!order) order = easing_compare(&a->easing, &b->easing);
    if (!order) order = (a->iterations > b->iterations) - (a->iterations < b->iterations);
    if (!order) order = (a->direction > b->direction) - (a->direction < b->direction);
    if (!order) order = (a->fill > b->fill) - (a->fill < b->fill);
    if (!order) order = (a->paused > b->paused) - (a->paused < b->paused);
    return order ? order : keyframes_compare(&a->keyframes, &b->keyframes);
}
struct animation_list animation_list_clone(struct animation_list x) {
    struct animation_list copy = COPY(x);
    EACH (item, copy) *item = animation_clone(item);
    return copy;
}
bool animation_list_equal(struct animation_list a, struct animation_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(animation_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int animation_list_compare(struct animation_list a, struct animation_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = animation_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct animations animations_clone(const struct animations *x) {
    struct animations copy = *x;
    copy.value = animation_list_clone(copy.value);
    return copy;
}
bool animations_equal(const struct animations *a, const struct animations *b) {
    return animation_list_equal(a->value, b->value);
}
int animations_compare(const struct animations *a, const struct animations *b) {
    return animation_list_compare(a->value, b->value);
}
struct animation_error animation_error_clone(struct animation_error x) {
    return x;
}
bool animation_error_equal(struct animation_error a, struct animation_error b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case ANIMATION_ERROR_REPEATED:
        return a.repeated == b.repeated;
    case ANIMATION_ERROR_NON_FINITE:
        return slice_equal(a.non_finite, b.non_finite);
    case ANIMATION_ERROR_EASING:
        return a.easing == b.easing;
    case ANIMATION_ERROR_DARK_WITHOUT_LIGHT:
        return a.dark_without_light == b.dark_without_light;
    default:
        return true;
    }
}
int animation_error_compare(struct animation_error a, struct animation_error b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case ANIMATION_ERROR_REPEATED: {
        return (a.repeated > b.repeated) - (a.repeated < b.repeated);
    }
    case ANIMATION_ERROR_NON_FINITE: {
        return slice_compare(a.non_finite, b.non_finite);
    }
    case ANIMATION_ERROR_EASING: {
        return (a.easing > b.easing) - (a.easing < b.easing);
    }
    case ANIMATION_ERROR_DARK_WITHOUT_LIGHT: {
        return (a.dark_without_light > b.dark_without_light) - (a.dark_without_light < b.dark_without_light);
    }
    default:
        return 0;
    }
}
struct grammars grammars_clone(const struct grammars *x) {
    return *x;
}
bool grammars_equal(const struct grammars *a, const struct grammars *b) {
    return a->animations == b->animations && a->keyframes == b->keyframes;
}
int grammars_compare(const struct grammars *a, const struct grammars *b) {
    int order = 0;
    return order ? order : 0;
}
struct parse_slots parse_slots_clone(const struct parse_slots *x) {
    return *x;
}
bool parse_slots_equal(const struct parse_slots *a, const struct parse_slots *b) {
    return a->times == b->times && a->eased == b->eased && a->counted == b->counted && a->directed == b->directed && a->filled == b->filled && a->stated == b->stated && a->named == b->named;
}
int parse_slots_compare(const struct parse_slots *a, const struct parse_slots *b) {
    int order = (a->times > b->times) - (a->times < b->times);
    if (!order) order = (a->eased > b->eased) - (a->eased < b->eased);
    if (!order) order = (a->counted > b->counted) - (a->counted < b->counted);
    if (!order) order = (a->directed > b->directed) - (a->directed < b->directed);
    if (!order) order = (a->filled > b->filled) - (a->filled < b->filled);
    if (!order) order = (a->stated > b->stated) - (a->stated < b->stated);
    return order ? order : (a->named > b->named) - (a->named < b->named);
}
struct motion_property_value motion_property_value_clone(const struct motion_property_value *x) {
    return *x;
}
bool motion_property_value_equal(const struct motion_property_value *a, const struct motion_property_value *b) {
    return a->x == b->x && a->y == b->y && a->z == b->z && a->w == b->w && a->oklab == b->oklab;
}
int motion_property_value_compare(const struct motion_property_value *a, const struct motion_property_value *b) {
    int order = (a->x > b->x) - (a->x < b->x);
    if (!order) order = (a->y > b->y) - (a->y < b->y);
    if (!order) order = (a->z > b->z) - (a->z < b->z);
    if (!order) order = (a->w > b->w) - (a->w < b->w);
    return order ? order : (a->oklab > b->oklab) - (a->oklab < b->oklab);
}
struct motion_property_value_option motion_property_value_option_clone(struct motion_property_value_option x) {
    return x;
}
bool motion_property_value_option_equal(struct motion_property_value_option a, struct motion_property_value_option b) {
    return a.some == b.some && (!a.some || motion_property_value_equal(&a.value, &b.value));
}
int motion_property_value_option_compare(struct motion_property_value_option a, struct motion_property_value_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return motion_property_value_compare(&a.value, &b.value);
}
struct property_property_motion_property_value_motion_property_value_option_triple property_property_motion_property_value_motion_property_value_option_triple_clone(const struct property_property_motion_property_value_motion_property_value_option_triple *x) {
    return *x;
}
bool property_property_motion_property_value_motion_property_value_option_triple_equal(const struct property_property_motion_property_value_motion_property_value_option_triple *a, const struct property_property_motion_property_value_motion_property_value_option_triple *b) {
    return a->first == b->first && motion_property_value_equal(&a->second, &b->second) && motion_property_value_option_equal(a->third, b->third);
}
int property_property_motion_property_value_motion_property_value_option_triple_compare(const struct property_property_motion_property_value_motion_property_value_option_triple *a, const struct property_property_motion_property_value_motion_property_value_option_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = motion_property_value_compare(&a->second, &b->second);
    return order ? order : motion_property_value_option_compare(a->third, b->third);
}
struct property_property_motion_property_value_motion_property_value_option_triple_x1 property_property_motion_property_value_motion_property_value_option_triple_x1_clone(const struct property_property_motion_property_value_motion_property_value_option_triple_x1 *x) {
    return *x;
}
bool property_property_motion_property_value_motion_property_value_option_triple_x1_equal(const struct property_property_motion_property_value_motion_property_value_option_triple_x1 *a, const struct property_property_motion_property_value_motion_property_value_option_triple_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(property_property_motion_property_value_motion_property_value_option_triple_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int property_property_motion_property_value_motion_property_value_option_triple_x1_compare(const struct property_property_motion_property_value_motion_property_value_option_triple_x1 *a, const struct property_property_motion_property_value_motion_property_value_option_triple_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = property_property_motion_property_value_motion_property_value_option_triple_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct property_property_motion_property_value_motion_property_value_option_triple_x2 property_property_motion_property_value_motion_property_value_option_triple_x2_clone(const struct property_property_motion_property_value_motion_property_value_option_triple_x2 *x) {
    return *x;
}
bool property_property_motion_property_value_motion_property_value_option_triple_x2_equal(const struct property_property_motion_property_value_motion_property_value_option_triple_x2 *a, const struct property_property_motion_property_value_motion_property_value_option_triple_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(property_property_motion_property_value_motion_property_value_option_triple_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int property_property_motion_property_value_motion_property_value_option_triple_x2_compare(const struct property_property_motion_property_value_motion_property_value_option_triple_x2 *a, const struct property_property_motion_property_value_motion_property_value_option_triple_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = property_property_motion_property_value_motion_property_value_option_triple_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct property_property_motion_property_value_motion_property_value_option_triple_list property_property_motion_property_value_motion_property_value_option_triple_list_clone(struct property_property_motion_property_value_motion_property_value_option_triple_list x) {
    struct property_property_motion_property_value_motion_property_value_option_triple_list copy = COPY(x);
    return copy;
}
bool property_property_motion_property_value_motion_property_value_option_triple_list_equal(struct property_property_motion_property_value_motion_property_value_option_triple_list a, struct property_property_motion_property_value_motion_property_value_option_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(property_property_motion_property_value_motion_property_value_option_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int property_property_motion_property_value_motion_property_value_option_triple_list_compare(struct property_property_motion_property_value_motion_property_value_option_triple_list a, struct property_property_motion_property_value_motion_property_value_option_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = property_property_motion_property_value_motion_property_value_option_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct parsed_values parsed_values_clone(const struct parsed_values *x) {
    struct parsed_values copy = *x;
    switch (copy.kind) {
    case PARSED_VALUES_MANY:
        copy.many = property_property_motion_property_value_motion_property_value_option_triple_list_clone(copy.many);
        break;
    default:
        break;
    }
    return copy;
}
bool parsed_values_equal(const struct parsed_values *a, const struct parsed_values *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PARSED_VALUES_ONE:
        return property_property_motion_property_value_motion_property_value_option_triple_x1_equal(&a->one, &b->one);
    case PARSED_VALUES_TWO:
        return property_property_motion_property_value_motion_property_value_option_triple_x2_equal(&a->two, &b->two);
    case PARSED_VALUES_MANY:
        return property_property_motion_property_value_motion_property_value_option_triple_list_equal(a->many, b->many);
    default:
        return true;
    }
}
int parsed_values_compare(const struct parsed_values *a, const struct parsed_values *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PARSED_VALUES_ONE: {
        return property_property_motion_property_value_motion_property_value_option_triple_x1_compare(&a->one, &b->one);
    }
    case PARSED_VALUES_TWO: {
        return property_property_motion_property_value_motion_property_value_option_triple_x2_compare(&a->two, &b->two);
    }
    case PARSED_VALUES_MANY: {
        return property_property_motion_property_value_motion_property_value_option_triple_list_compare(a->many, b->many);
    }
    default:
        return 0;
    }
}
struct rgba rgba_clone(struct rgba x) {
    return x;
}
bool rgba_equal(struct rgba a, struct rgba b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}
int rgba_compare(struct rgba a, struct rgba b) {
    int order = (a.r > b.r) - (a.r < b.r);
    if (!order) order = (a.g > b.g) - (a.g < b.g);
    if (!order) order = (a.b > b.b) - (a.b < b.b);
    return order ? order : (a.a > b.a) - (a.a < b.a);
}
struct css_parsed css_parsed_clone(const struct css_parsed *x) {
    return *x;
}
bool css_parsed_equal(const struct css_parsed *a, const struct css_parsed *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CSS_PARSED_COLOR:
        return rgba_equal(a->color, b->color);
    case CSS_PARSED_WIDE:
        return rgba_equal(a->wide.srgb, b->wide.srgb) && slice_equal(a->wide.text, b->wide.text);
    default:
        return true;
    }
}
int css_parsed_compare(const struct css_parsed *a, const struct css_parsed *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CSS_PARSED_COLOR: {
        return rgba_compare(a->color, b->color);
    }
    case CSS_PARSED_WIDE: {
        int order = rgba_compare(a->wide.srgb, b->wide.srgb);
        return order ? order : slice_compare(a->wide.text, b->wide.text);
    }
    default:
        return 0;
    }
}
struct linear_stop linear_stop_clone(struct linear_stop x) {
    return x;
}
bool linear_stop_equal(struct linear_stop a, struct linear_stop b) {
    return a.input == b.input && a.output == b.output;
}
int linear_stop_compare(struct linear_stop a, struct linear_stop b) {
    int order = (a.input > b.input) - (a.input < b.input);
    return order ? order : (a.output > b.output) - (a.output < b.output);
}
struct change change_clone(const struct change *x) {
    return *x;
}
bool change_equal(const struct change *a, const struct change *b) {
    return a->node == b->node && a->property == b->property && motion_property_value_equal(&a->value, &b->value) && motion_property_value_option_equal(a->velocity, b->velocity);
}
int change_compare(const struct change *a, const struct change *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->property > b->property) - (a->property < b->property);
    if (!order) order = motion_property_value_compare(&a->value, &b->value);
    return order ? order : motion_property_value_option_compare(a->velocity, b->velocity);
}
struct engine_presentation engine_presentation_clone(const struct engine_presentation *x) {
    return *x;
}
bool engine_presentation_equal(const struct engine_presentation *a, const struct engine_presentation *b) {
    return a->node == b->node && a->property == b->property && motion_property_value_equal(&a->value, &b->value);
}
int engine_presentation_compare(const struct engine_presentation *a, const struct engine_presentation *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->property > b->property) - (a->property < b->property);
    return order ? order : motion_property_value_compare(&a->value, &b->value);
}
struct spring_error spring_error_clone(struct spring_error x) {
    return x;
}
bool spring_error_equal(struct spring_error a, struct spring_error b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case SPRING_ERROR_NON_FINITE:
        return slice_equal(a.non_finite, b.non_finite);
    default:
        return true;
    }
}
int spring_error_compare(struct spring_error a, struct spring_error b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SPRING_ERROR_NON_FINITE: {
        return slice_compare(a.non_finite, b.non_finite);
    }
    default:
        return 0;
    }
}
struct transition_error transition_error_clone(struct transition_error x) {
    return x;
}
bool transition_error_equal(struct transition_error a, struct transition_error b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case TRANSITION_ERROR_NON_FINITE:
        return slice_equal(a.non_finite, b.non_finite);
    case TRANSITION_ERROR_EASING:
        return a.easing == b.easing;
    case TRANSITION_ERROR_SPRING:
        return spring_error_equal(a.spring, b.spring);
    default:
        return true;
    }
}
int transition_error_compare(struct transition_error a, struct transition_error b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case TRANSITION_ERROR_NON_FINITE: {
        return slice_compare(a.non_finite, b.non_finite);
    }
    case TRANSITION_ERROR_EASING: {
        return (a.easing > b.easing) - (a.easing < b.easing);
    }
    case TRANSITION_ERROR_SPRING: {
        return spring_error_compare(a.spring, b.spring);
    }
    default:
        return 0;
    }
}
struct engine_error engine_error_clone(const struct engine_error *x) {
    return *x;
}
bool engine_error_equal(const struct engine_error *a, const struct engine_error *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ENGINE_ERROR_TRANSITION:
        return transition_error_equal(a->transition, b->transition);
    default:
        return true;
    }
}
int engine_error_compare(const struct engine_error *a, const struct engine_error *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ENGINE_ERROR_TRANSITION: {
        return transition_error_compare(a->transition, b->transition);
    }
    default:
        return 0;
    }
}
struct engine_slot engine_slot_clone(const struct engine_slot *x) {
    struct engine_slot copy = *x;
    copy.live = copy.live ? BOX(live_clone(copy.live)) : nullptr;
    return copy;
}
bool engine_slot_equal(const struct engine_slot *a, const struct engine_slot *b) {
    return motion_property_value_equal(&a->target, &b->target) && (a->live == b->live || (a->live && b->live && live_equal(a->live, b->live)));
}
int engine_slot_compare(const struct engine_slot *a, const struct engine_slot *b) {
    int order = motion_property_value_compare(&a->target, &b->target);
    return order ? order : (!a->live || !b->live ? !!a->live - !!b->live : live_compare(a->live, b->live));
}
struct spring_config spring_config_clone(struct spring_config x) {
    return x;
}
bool spring_config_equal(struct spring_config a, struct spring_config b) {
    return a.stiffness == b.stiffness && a.damping == b.damping && a.mass == b.mass;
}
int spring_config_compare(struct spring_config a, struct spring_config b) {
    int order = (a.stiffness > b.stiffness) - (a.stiffness < b.stiffness);
    if (!order) order = (a.damping > b.damping) - (a.damping < b.damping);
    return order ? order : (a.mass > b.mass) - (a.mass < b.mass);
}
struct curve curve_clone(const struct curve *x) {
    struct curve copy = *x;
    switch (copy.kind) {
    case CURVE_EASING:
        copy.easing.easing = easing_clone(&copy.easing.easing);
        break;
    default:
        break;
    }
    return copy;
}
bool curve_equal(const struct curve *a, const struct curve *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CURVE_EASING:
        return easing_equal(&a->easing.easing, &b->easing.easing) && a->easing.duration == b->easing.duration;
    case CURVE_SPRING:
        return spring_config_equal(a->spring.config, b->spring.config) && motion_property_value_equal(&a->spring.velocity, &b->spring.velocity) && a->spring.settle == b->spring.settle;
    default:
        return true;
    }
}
int curve_compare(const struct curve *a, const struct curve *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CURVE_EASING: {
        int order = easing_compare(&a->easing.easing, &b->easing.easing);
        return order ? order : (a->easing.duration > b->easing.duration) - (a->easing.duration < b->easing.duration);
    }
    case CURVE_SPRING: {
        int order = spring_config_compare(a->spring.config, b->spring.config);
        if (!order) order = motion_property_value_compare(&a->spring.velocity, &b->spring.velocity);
        return order ? order : (a->spring.settle > b->spring.settle) - (a->spring.settle < b->spring.settle);
    }
    default:
        return 0;
    }
}
struct running running_clone(const struct running *x) {
    struct running copy = *x;
    copy.curve = curve_clone(&copy.curve);
    return copy;
}
bool running_equal(const struct running *a, const struct running *b) {
    return motion_property_value_equal(&a->from, &b->from) && motion_property_value_equal(&a->to, &b->to) && a->start == b->start && curve_equal(&a->curve, &b->curve) && motion_property_value_equal(&a->reversing_adjusted_start, &b->reversing_adjusted_start) && a->reversing_shortening == b->reversing_shortening && f64_option_equal(a->pending, b->pending);
}
int running_compare(const struct running *a, const struct running *b) {
    int order = motion_property_value_compare(&a->from, &b->from);
    if (!order) order = motion_property_value_compare(&a->to, &b->to);
    if (!order) order = (a->start > b->start) - (a->start < b->start);
    if (!order) order = curve_compare(&a->curve, &b->curve);
    if (!order) order = motion_property_value_compare(&a->reversing_adjusted_start, &b->reversing_adjusted_start);
    if (!order) order = (a->reversing_shortening > b->reversing_shortening) - (a->reversing_shortening < b->reversing_shortening);
    return order ? order : f64_option_compare(a->pending, b->pending);
}
struct running_option running_option_clone(struct running_option x) {
    struct running_option copy = x;
    if (copy.some) copy.value = running_clone(&copy.value);
    return copy;
}
bool running_option_equal(struct running_option a, struct running_option b) {
    return a.some == b.some && (!a.some || running_equal(&a.value, &b.value));
}
int running_option_compare(struct running_option a, struct running_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return running_compare(&a.value, &b.value);
}
struct engine_owner engine_owner_clone(struct engine_owner x) {
    return x;
}
bool engine_owner_equal(struct engine_owner a, struct engine_owner b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case ENGINE_OWNER_HELD:
        return a.held == b.held;
    case ENGINE_OWNER_RETURNING:
        return a.returning == b.returning;
    default:
        return true;
    }
}
int engine_owner_compare(struct engine_owner a, struct engine_owner b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case ENGINE_OWNER_HELD: {
        return (a.held > b.held) - (a.held < b.held);
    }
    case ENGINE_OWNER_RETURNING: {
        return (a.returning > b.returning) - (a.returning < b.returning);
    }
    default:
        return 0;
    }
}
struct engine_owner_option engine_owner_option_clone(struct engine_owner_option x) {
    return x;
}
bool engine_owner_option_equal(struct engine_owner_option a, struct engine_owner_option b) {
    return a.some == b.some && (!a.some || engine_owner_equal(a.value, b.value));
}
int engine_owner_option_compare(struct engine_owner_option a, struct engine_owner_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return engine_owner_compare(a.value, b.value);
}
struct live live_clone(const struct live *x) {
    struct live copy = *x;
    copy.running = running_option_clone(copy.running);
    return copy;
}
bool live_equal(const struct live *a, const struct live *b) {
    return motion_property_value_equal(&a->presented, &b->presented) && running_option_equal(a->running, b->running) && engine_owner_option_equal(a->owner, b->owner);
}
int live_compare(const struct live *a, const struct live *b) {
    int order = motion_property_value_compare(&a->presented, &b->presented);
    if (!order) order = running_option_compare(a->running, b->running);
    return order ? order : engine_owner_option_compare(a->owner, b->owner);
}
struct spring_descriptor spring_descriptor_clone(const struct spring_descriptor *x) {
    return *x;
}
bool spring_descriptor_equal(const struct spring_descriptor *a, const struct spring_descriptor *b) {
    return a->start == b->start && motion_property_value_equal(&a->from, &b->from) && motion_property_value_equal(&a->target, &b->target) && motion_property_value_equal(&a->velocity, &b->velocity) && spring_config_equal(a->config, b->config);
}
int spring_descriptor_compare(const struct spring_descriptor *a, const struct spring_descriptor *b) {
    int order = (a->start > b->start) - (a->start < b->start);
    if (!order) order = motion_property_value_compare(&a->from, &b->from);
    if (!order) order = motion_property_value_compare(&a->target, &b->target);
    if (!order) order = motion_property_value_compare(&a->velocity, &b->velocity);
    return order ? order : spring_config_compare(a->config, b->config);
}
struct motion_property_value_list motion_property_value_list_clone(struct motion_property_value_list x) {
    struct motion_property_value_list copy = COPY(x);
    return copy;
}
bool motion_property_value_list_equal(struct motion_property_value_list a, struct motion_property_value_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(motion_property_value_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int motion_property_value_list_compare(struct motion_property_value_list a, struct motion_property_value_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = motion_property_value_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct spring_frames spring_frames_clone(const struct spring_frames *x) {
    struct spring_frames copy = *x;
    copy.values = motion_property_value_list_clone(copy.values);
    return copy;
}
bool spring_frames_equal(const struct spring_frames *a, const struct spring_frames *b) {
    return a->node == b->node && a->property == b->property && a->start == b->start && a->duration == b->duration && motion_property_value_list_equal(a->values, b->values);
}
int spring_frames_compare(const struct spring_frames *a, const struct spring_frames *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->property > b->property) - (a->property < b->property);
    if (!order) order = (a->start > b->start) - (a->start < b->start);
    if (!order) order = (a->duration > b->duration) - (a->duration < b->duration);
    return order ? order : motion_property_value_list_compare(a->values, b->values);
}
struct slot_hasher slot_hasher_clone(const struct slot_hasher *x) {
    return *x;
}
bool slot_hasher_equal(const struct slot_hasher *a, const struct slot_hasher *b) {
    return a->value == b->value;
}
int slot_hasher_compare(const struct slot_hasher *a, const struct slot_hasher *b) {
    return (a->value > b->value) - (a->value < b->value);
}
struct u64_property_property_pair_set u64_property_property_pair_set_clone(struct u64_property_property_pair_set x) {
    struct u64_property_property_pair_set copy = COPY(x);
    return copy;
}
bool u64_property_property_pair_set_equal(struct u64_property_property_pair_set a, struct u64_property_property_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_property_property_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_property_property_pair_set_compare(struct u64_property_property_pair_set a, struct u64_property_property_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_property_property_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_transitions_map u64_transitions_map_clone(struct u64_transitions_map x) {
    struct u64_transitions_map copy = COPY(x);
    EACH (item, copy) {
        item->value = transitions_clone(&item->value);
    }
    return copy;
}
bool u64_transitions_map_equal(struct u64_transitions_map a, struct u64_transitions_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && transitions_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_transitions_map_compare(struct u64_transitions_map a, struct u64_transitions_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = transitions_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_property_property_pair_engine_slot_map u64_property_property_pair_engine_slot_map_clone(struct u64_property_property_pair_engine_slot_map x) {
    struct u64_property_property_pair_engine_slot_map copy = COPY(x);
    EACH (item, copy) {
        item->value = engine_slot_clone(&item->value);
    }
    return copy;
}
bool u64_property_property_pair_engine_slot_map_equal(struct u64_property_property_pair_engine_slot_map a, struct u64_property_property_pair_engine_slot_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_property_property_pair_equal(a.at[i].key, b.at[i].key) && engine_slot_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_property_property_pair_engine_slot_map_compare(struct u64_property_property_pair_engine_slot_map a, struct u64_property_property_pair_engine_slot_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_property_property_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = engine_slot_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slots_slots slots_slots_clone(const struct slots_slots *x) {
    struct slots_slots copy = *x;
    copy.entries = u64_property_property_pair_engine_slot_map_clone(copy.entries);
    copy.held = u64_u32_map_clone(copy.held);
    copy.zero = engine_slot_clone(&copy.zero);
    copy.one = engine_slot_clone(&copy.one);
    return copy;
}
bool slots_slots_equal(const struct slots_slots *a, const struct slots_slots *b) {
    return u64_property_property_pair_engine_slot_map_equal(a->entries, b->entries) && u64_u32_map_equal(a->held, b->held) && engine_slot_equal(&a->zero, &b->zero) && engine_slot_equal(&a->one, &b->one);
}
int slots_slots_compare(const struct slots_slots *a, const struct slots_slots *b) {
    int order = u64_property_property_pair_engine_slot_map_compare(a->entries, b->entries);
    if (!order) order = u64_u32_map_compare(a->held, b->held);
    if (!order) order = engine_slot_compare(&a->zero, &b->zero);
    return order ? order : engine_slot_compare(&a->one, &b->one);
}
struct u64_animation_play_list_map u64_animation_play_list_map_clone(struct u64_animation_play_list_map x) {
    struct u64_animation_play_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = animation_play_list_clone(item->value);
    }
    return copy;
}
bool u64_animation_play_list_map_equal(struct u64_animation_play_list_map a, struct u64_animation_play_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && animation_play_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u64_animation_play_list_map_compare(struct u64_animation_play_list_map a, struct u64_animation_play_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = animation_play_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_velocity_tracker_map u64_velocity_tracker_map_clone(struct u64_velocity_tracker_map x) {
    struct u64_velocity_tracker_map copy = COPY(x);
    EACH (item, copy) {
        item->value = velocity_tracker_clone(&item->value);
    }
    return copy;
}
bool u64_velocity_tracker_map_equal(struct u64_velocity_tracker_map a, struct u64_velocity_tracker_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && velocity_tracker_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_velocity_tracker_map_compare(struct u64_velocity_tracker_map a, struct u64_velocity_tracker_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = velocity_tracker_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_transition_map u64_transition_map_clone(struct u64_transition_map x) {
    struct u64_transition_map copy = COPY(x);
    EACH (item, copy) {
        item->value = transition_clone(&item->value);
    }
    return copy;
}
bool u64_transition_map_equal(struct u64_transition_map a, struct u64_transition_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && transition_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_transition_map_compare(struct u64_transition_map a, struct u64_transition_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = transition_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_named_timeline_f64_x2_triple_list u64_named_timeline_f64_x2_triple_list_clone(struct u64_named_timeline_f64_x2_triple_list x) {
    struct u64_named_timeline_f64_x2_triple_list copy = COPY(x);
    return copy;
}
bool u64_named_timeline_f64_x2_triple_list_equal(struct u64_named_timeline_f64_x2_triple_list a, struct u64_named_timeline_f64_x2_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_named_timeline_f64_x2_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u64_named_timeline_f64_x2_triple_list_compare(struct u64_named_timeline_f64_x2_triple_list a, struct u64_named_timeline_f64_x2_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_named_timeline_f64_x2_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct timelines timelines_clone(const struct timelines *x) {
    struct timelines copy = *x;
    copy.sources = u64_bool_pair_list_clone(copy.sources);
    copy.bound = u64_named_timeline_f64_x2_triple_list_clone(copy.bound);
    copy.scrolls = u64_f64_x2_pair_list_clone(copy.scrolls);
    return copy;
}
bool timelines_equal(const struct timelines *a, const struct timelines *b) {
    return u64_bool_pair_list_equal(a->sources, b->sources) && u64_named_timeline_f64_x2_triple_list_equal(a->bound, b->bound) && u64_f64_x2_pair_list_equal(a->scrolls, b->scrolls);
}
int timelines_compare(const struct timelines *a, const struct timelines *b) {
    int order = u64_bool_pair_list_compare(a->sources, b->sources);
    if (!order) order = u64_named_timeline_f64_x2_triple_list_compare(a->bound, b->bound);
    return order ? order : u64_f64_x2_pair_list_compare(a->scrolls, b->scrolls);
}
struct u64_joining_map u64_joining_map_clone(struct u64_joining_map x) {
    struct u64_joining_map copy = COPY(x);
    EACH (item, copy) {
        item->value = joining_clone(&item->value);
    }
    return copy;
}
bool u64_joining_map_equal(struct u64_joining_map a, struct u64_joining_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && joining_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_joining_map_compare(struct u64_joining_map a, struct u64_joining_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = joining_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct clocks clocks_clone(const struct clocks *x) {
    struct clocks copy = *x;
    copy.of = u64_slice_map_clone(copy.of);
    copy.origins = slice_f64_map_clone(copy.origins);
    copy.joining = u64_joining_map_clone(copy.joining);
    copy.pending = slice_f64_map_clone(copy.pending);
    return copy;
}
bool clocks_equal(const struct clocks *a, const struct clocks *b) {
    return u64_slice_map_equal(a->of, b->of) && slice_f64_map_equal(a->origins, b->origins) && u64_joining_map_equal(a->joining, b->joining) && a->held == b->held && slice_f64_map_equal(a->pending, b->pending);
}
int clocks_compare(const struct clocks *a, const struct clocks *b) {
    int order = u64_slice_map_compare(a->of, b->of);
    if (!order) order = slice_f64_map_compare(a->origins, b->origins);
    if (!order) order = u64_joining_map_compare(a->joining, b->joining);
    if (!order) order = (a->held > b->held) - (a->held < b->held);
    return order ? order : slice_f64_map_compare(a->pending, b->pending);
}
struct u64_path_track_map u64_path_track_map_clone(struct u64_path_track_map x) {
    struct u64_path_track_map copy = COPY(x);
    EACH (item, copy) {
        item->value = path_track_clone(&item->value);
    }
    return copy;
}
bool u64_path_track_map_equal(struct u64_path_track_map a, struct u64_path_track_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && path_track_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_path_track_map_compare(struct u64_path_track_map a, struct u64_path_track_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = path_track_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct engine engine_clone(const struct engine *x) {
    struct engine copy = *x;
    copy.pending = u64_property_property_pair_set_clone(copy.pending);
    copy.transitions = u64_transitions_map_clone(copy.transitions);
    copy.slots = slots_slots_clone(&copy.slots);
    copy.running = u64_property_property_pair_set_clone(copy.running);
    copy.played = u64_property_property_pair_set_clone(copy.played);
    copy.dirty = u64_property_property_pair_set_clone(copy.dirty);
    copy.animations = u64_animation_play_list_map_clone(copy.animations);
    copy.animating = u64_set_clone(copy.animating);
    copy.forced = u64_set_clone(copy.forced);
    copy.culled = u64_set_clone(copy.culled);
    copy.held = u64_velocity_tracker_map_clone(copy.held);
    copy.layout = u64_transition_map_clone(copy.layout);
    copy.translate_boxes = u64_f64_f64_pair_map_clone(copy.translate_boxes);
    copy.node_dark = u64_bool_map_clone(copy.node_dark);
    copy.timelines = timelines_clone(&copy.timelines);
    copy.clocks = clocks_clone(&copy.clocks);
    copy.paths = u64_path_track_map_clone(copy.paths);
    return copy;
}
bool engine_equal(const struct engine *a, const struct engine *b) {
    return a->now == b->now && a->shown == b->shown && a->start_on_frame == b->start_on_frame && u64_property_property_pair_set_equal(a->pending, b->pending) && u64_transitions_map_equal(a->transitions, b->transitions) && slots_slots_equal(&a->slots, &b->slots) && u64_property_property_pair_set_equal(a->running, b->running) && u64_property_property_pair_set_equal(a->played, b->played) && u64_property_property_pair_set_equal(a->dirty, b->dirty) && u64_animation_play_list_map_equal(a->animations, b->animations) && u64_set_equal(a->animating, b->animating) && bool_x29_equal(&a->lowered, &b->lowered) && u64_set_equal(a->forced, b->forced) && u64_set_equal(a->culled, b->culled) && a->still == b->still && u64_velocity_tracker_map_equal(a->held, b->held) && u64_transition_map_equal(a->layout, b->layout) && u64_f64_f64_pair_map_equal(a->translate_boxes, b->translate_boxes) && a->dark == b->dark && u64_bool_map_equal(a->node_dark, b->node_dark) && timelines_equal(&a->timelines, &b->timelines) && clocks_equal(&a->clocks, &b->clocks) && u64_path_track_map_equal(a->paths, b->paths) && (a->links == b->links || (a->links && b->links && engine_links_equal(a->links, b->links)));
}
int engine_compare(const struct engine *a, const struct engine *b) {
    int order = (a->now > b->now) - (a->now < b->now);
    if (!order) order = (a->shown > b->shown) - (a->shown < b->shown);
    if (!order) order = (a->start_on_frame > b->start_on_frame) - (a->start_on_frame < b->start_on_frame);
    if (!order) order = u64_property_property_pair_set_compare(a->pending, b->pending);
    if (!order) order = u64_transitions_map_compare(a->transitions, b->transitions);
    if (!order) order = slots_slots_compare(&a->slots, &b->slots);
    if (!order) order = u64_property_property_pair_set_compare(a->running, b->running);
    if (!order) order = u64_property_property_pair_set_compare(a->played, b->played);
    if (!order) order = u64_property_property_pair_set_compare(a->dirty, b->dirty);
    if (!order) order = u64_animation_play_list_map_compare(a->animations, b->animations);
    if (!order) order = u64_set_compare(a->animating, b->animating);
    if (!order) order = bool_x29_compare(&a->lowered, &b->lowered);
    if (!order) order = u64_set_compare(a->forced, b->forced);
    if (!order) order = u64_set_compare(a->culled, b->culled);
    if (!order) order = (a->still > b->still) - (a->still < b->still);
    if (!order) order = u64_velocity_tracker_map_compare(a->held, b->held);
    if (!order) order = u64_transition_map_compare(a->layout, b->layout);
    if (!order) order = u64_f64_f64_pair_map_compare(a->translate_boxes, b->translate_boxes);
    if (!order) order = (a->dark > b->dark) - (a->dark < b->dark);
    if (!order) order = u64_bool_map_compare(a->node_dark, b->node_dark);
    if (!order) order = timelines_compare(&a->timelines, &b->timelines);
    if (!order) order = clocks_compare(&a->clocks, &b->clocks);
    if (!order) order = u64_path_track_map_compare(a->paths, b->paths);
    return order ? order : (!a->links || !b->links ? !!a->links - !!b->links : engine_links_compare(a->links, b->links));
}
struct animation_play animation_play_clone(const struct animation_play *x) {
    struct animation_play copy = *x;
    copy.animation = animation_clone(&copy.animation);
    return copy;
}
bool animation_play_equal(const struct animation_play *a, const struct animation_play *b) {
    return animation_equal(&a->animation, &b->animation) && a->start == b->start && f64_option_equal(a->hold, b->hold) && a->dark == b->dark && f64_option_equal(a->pending, b->pending) && a->clock_wait == b->clock_wait;
}
int animation_play_compare(const struct animation_play *a, const struct animation_play *b) {
    int order = animation_compare(&a->animation, &b->animation);
    if (!order) order = (a->start > b->start) - (a->start < b->start);
    if (!order) order = f64_option_compare(a->hold, b->hold);
    if (!order) order = (a->dark > b->dark) - (a->dark < b->dark);
    if (!order) order = f64_option_compare(a->pending, b->pending);
    return order ? order : (a->clock_wait > b->clock_wait) - (a->clock_wait < b->clock_wait);
}
struct joining joining_clone(const struct joining *x) {
    struct joining copy = *x;
    switch (copy.kind) {
    case JOINING_PLAYS:
        copy.plays.started = size_set_clone(copy.plays.started);
        copy.plays.resumed = size_set_clone(copy.plays.resumed);
        break;
    default:
        break;
    }
    return copy;
}
bool joining_equal(const struct joining *a, const struct joining *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case JOINING_PLAYS:
        return size_set_equal(a->plays.started, b->plays.started) && size_set_equal(a->plays.resumed, b->plays.resumed);
    default:
        return true;
    }
}
int joining_compare(const struct joining *a, const struct joining *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case JOINING_PLAYS: {
        int order = size_set_compare(a->plays.started, b->plays.started);
        return order ? order : size_set_compare(a->plays.resumed, b->plays.resumed);
    }
    default:
        return 0;
    }
}
struct hold_token hold_token_clone(struct hold_token x) {
    return x;
}
bool hold_token_equal(struct hold_token a, struct hold_token b) {
    return a.node == b.node && a.property == b.property && a.serial == b.serial;
}
int hold_token_compare(struct hold_token a, struct hold_token b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.property > b.property) - (a.property < b.property);
    return order ? order : (a.serial > b.serial) - (a.serial < b.serial);
}
struct hold_start hold_start_clone(const struct hold_start *x) {
    return *x;
}
bool hold_start_equal(const struct hold_start *a, const struct hold_start *b) {
    return hold_token_equal(a->token, b->token) && motion_property_value_equal(&a->value, &b->value);
}
int hold_start_compare(const struct hold_start *a, const struct hold_start *b) {
    int order = hold_token_compare(a->token, b->token);
    return order ? order : motion_property_value_compare(&a->value, &b->value);
}
struct transform_hold transform_hold_clone(const struct transform_hold *x) {
    return *x;
}
bool transform_hold_equal(const struct transform_hold *a, const struct transform_hold *b) {
    return hold_start_equal(&a->translate, &b->translate) && hold_start_equal(&a->scale, &b->scale);
}
int transform_hold_compare(const struct transform_hold *a, const struct transform_hold *b) {
    int order = hold_start_compare(&a->translate, &b->translate);
    return order ? order : hold_start_compare(&a->scale, &b->scale);
}
struct hold_end hold_end_clone(const struct hold_end *x) {
    return *x;
}
bool hold_end_equal(const struct hold_end *a, const struct hold_end *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case HOLD_END_RELEASE:
        return motion_property_value_equal(&a->release.velocity, &b->release.velocity);
    default:
        return true;
    }
}
int hold_end_compare(const struct hold_end *a, const struct hold_end *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case HOLD_END_RELEASE: {
        return motion_property_value_compare(&a->release.velocity, &b->release.velocity);
    }
    default:
        return 0;
    }
}
struct engine_links engine_links_clone(const struct engine_links *x) {
    return *x;
}
bool engine_links_equal(const struct engine_links *a, const struct engine_links *b) {
    return slice_equal(a->name, b->name) && a->observe == b->observe && a->advance == b->advance && a->next_change == b->next_change && a->set_visible == b->set_visible && a->set_transitions == b->set_transitions && a->set_layout_transition == b->set_layout_transition && a->spring_descriptor == b->spring_descriptor && a->spring_frames == b->spring_frames && a->set_animations == b->set_animations && a->animated == b->animated && a->play_exit == b->play_exit && a->set_animation_clock == b->set_animation_clock && a->hold_clock_joins == b->hold_clock_joins && a->join_clocks == b->join_clocks && a->set_drag_timeline == b->set_drag_timeline && a->set_animation_timeline == b->set_animation_timeline && a->set_scroll_offset == b->set_scroll_offset && a->seek_timelines == b->seek_timelines && a->play_transition == b->play_transition && a->observe_path == b->observe_path && a->begin_transform_hold == b->begin_transform_hold && a->update_transform_hold == b->update_transform_hold && a->begin_hold == b->begin_hold && a->update_hold == b->update_hold && a->hold_velocity == b->hold_velocity && a->track_hold == b->track_hold && a->end_hold == b->end_hold;
}
int engine_links_compare(const struct engine_links *a, const struct engine_links *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    return order ? order : 0;
}
struct path_track path_track_clone(const struct path_track *x) {
    struct path_track copy = *x;
    copy.target = SHARE(copy.target);
    copy.from = SHARE(copy.from);
    copy.reversing_adjusted_start = SHARE(copy.reversing_adjusted_start);
    return copy;
}
bool path_track_equal(const struct path_track *a, const struct path_track *b) {
    return (a->target == b->target || (a->target && b->target && path_value_equal(a->target, b->target))) && (a->from == b->from || (a->from && b->from && path_value_equal(a->from, b->from))) && (a->reversing_adjusted_start == b->reversing_adjusted_start || (a->reversing_adjusted_start && b->reversing_adjusted_start && path_value_equal(a->reversing_adjusted_start, b->reversing_adjusted_start)));
}
int path_track_compare(const struct path_track *a, const struct path_track *b) {
    int order = (!a->target || !b->target ? !!a->target - !!b->target : path_value_compare(a->target, b->target));
    if (!order) order = (!a->from || !b->from ? !!a->from - !!b->from : path_value_compare(a->from, b->from));
    return order ? order : (!a->reversing_adjusted_start || !b->reversing_adjusted_start ? !!a->reversing_adjusted_start - !!b->reversing_adjusted_start : path_value_compare(a->reversing_adjusted_start, b->reversing_adjusted_start));
}
struct played_curve played_curve_clone(const struct played_curve *x) {
    struct played_curve copy = *x;
    switch (copy.kind) {
    case PLAYED_CURVE_EASING:
        copy.easing.easing = easing_clone(&copy.easing.easing);
        break;
    case PLAYED_CURVE_FRAMES:
        copy.frames.values = motion_property_value_list_clone(copy.frames.values);
        break;
    default:
        break;
    }
    return copy;
}
bool played_curve_equal(const struct played_curve *a, const struct played_curve *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PLAYED_CURVE_EASING:
        return easing_equal(&a->easing.easing, &b->easing.easing) && a->easing.duration == b->easing.duration;
    case PLAYED_CURVE_FRAMES:
        return a->frames.duration == b->frames.duration && motion_property_value_list_equal(a->frames.values, b->frames.values);
    default:
        return true;
    }
}
int played_curve_compare(const struct played_curve *a, const struct played_curve *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PLAYED_CURVE_EASING: {
        int order = easing_compare(&a->easing.easing, &b->easing.easing);
        return order ? order : (a->easing.duration > b->easing.duration) - (a->easing.duration < b->easing.duration);
    }
    case PLAYED_CURVE_FRAMES: {
        int order = (a->frames.duration > b->frames.duration) - (a->frames.duration < b->frames.duration);
        return order ? order : motion_property_value_list_compare(a->frames.values, b->frames.values);
    }
    default:
        return 0;
    }
}
struct played_transition played_transition_clone(const struct played_transition *x) {
    struct played_transition copy = *x;
    copy.curve = played_curve_clone(&copy.curve);
    return copy;
}
bool played_transition_equal(const struct played_transition *a, const struct played_transition *b) {
    return motion_property_value_equal(&a->from, &b->from) && motion_property_value_equal(&a->to, &b->to) && a->start == b->start && played_curve_equal(&a->curve, &b->curve);
}
int played_transition_compare(const struct played_transition *a, const struct played_transition *b) {
    int order = motion_property_value_compare(&a->from, &b->from);
    if (!order) order = motion_property_value_compare(&a->to, &b->to);
    if (!order) order = (a->start > b->start) - (a->start < b->start);
    return order ? order : played_curve_compare(&a->curve, &b->curve);
}
struct named_timeline named_timeline_clone(struct named_timeline x) {
    return x;
}
bool named_timeline_equal(struct named_timeline a, struct named_timeline b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case NAMED_TIMELINE_SOURCE:
        return a.source == b.source;
    case NAMED_TIMELINE_SCROLL:
        return a.scroll.scroller == b.scroll.scroller && a.scroll.x == b.scroll.x;
    default:
        return true;
    }
}
int named_timeline_compare(struct named_timeline a, struct named_timeline b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case NAMED_TIMELINE_SOURCE: {
        return (a.source > b.source) - (a.source < b.source);
    }
    case NAMED_TIMELINE_SCROLL: {
        int order = (a.scroll.scroller > b.scroll.scroller) - (a.scroll.scroller < b.scroll.scroller);
        return order ? order : (a.scroll.x > b.scroll.x) - (a.scroll.x < b.scroll.x);
    }
    default:
        return 0;
    }
}
struct contact_key contact_key_clone(struct contact_key x) {
    return x;
}
bool contact_key_equal(struct contact_key a, struct contact_key b) {
    return a.pointer_id == b.pointer_id && a.generation == b.generation;
}
int contact_key_compare(struct contact_key a, struct contact_key b) {
    int order = (a.pointer_id > b.pointer_id) - (a.pointer_id < b.pointer_id);
    return order ? order : (a.generation > b.generation) - (a.generation < b.generation);
}
struct contact_key_x2 contact_key_x2_clone(const struct contact_key_x2 *x) {
    return *x;
}
bool contact_key_x2_equal(const struct contact_key_x2 *a, const struct contact_key_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(contact_key_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int contact_key_x2_compare(const struct contact_key_x2 *a, const struct contact_key_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = contact_key_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct contact_key_list contact_key_list_clone(struct contact_key_list x) {
    struct contact_key_list copy = COPY(x);
    return copy;
}
bool contact_key_list_equal(struct contact_key_list a, struct contact_key_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(contact_key_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int contact_key_list_compare(struct contact_key_list a, struct contact_key_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = contact_key_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct contact_set contact_set_clone(const struct contact_set *x) {
    struct contact_set copy = *x;
    switch (copy.kind) {
    case CONTACT_SET_MANY:
        copy.many = contact_key_list_clone(copy.many);
        break;
    default:
        break;
    }
    return copy;
}
bool contact_set_equal(const struct contact_set *a, const struct contact_set *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CONTACT_SET_ONE:
        return contact_key_equal(a->one, b->one);
    case CONTACT_SET_TWO:
        return contact_key_x2_equal(&a->two, &b->two);
    case CONTACT_SET_MANY:
        return contact_key_list_equal(a->many, b->many);
    default:
        return true;
    }
}
int contact_set_compare(const struct contact_set *a, const struct contact_set *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CONTACT_SET_ONE: {
        return contact_key_compare(a->one, b->one);
    }
    case CONTACT_SET_TWO: {
        return contact_key_x2_compare(&a->two, &b->two);
    }
    case CONTACT_SET_MANY: {
        return contact_key_list_compare(a->many, b->many);
    }
    default:
        return 0;
    }
}
struct gesture_id_list gesture_id_list_clone(struct gesture_id_list x) {
    struct gesture_id_list copy = COPY(x);
    return copy;
}
bool gesture_id_list_equal(struct gesture_id_list a, struct gesture_id_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(gesture_id_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int gesture_id_list_compare(struct gesture_id_list a, struct gesture_id_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = gesture_id_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct active_contact active_contact_clone(const struct active_contact *x) {
    struct active_contact copy = *x;
    copy.hit_chain = u64_list_clone(copy.hit_chain);
    copy.candidates = gesture_id_list_clone(copy.candidates);
    return copy;
}
bool active_contact_equal(const struct active_contact *a, const struct active_contact *b) {
    return contact_key_equal(a->key, b->key) && a->x == b->x && a->y == b->y && u64_list_equal(a->hit_chain, b->hit_chain) && gesture_id_list_equal(a->candidates, b->candidates);
}
int active_contact_compare(const struct active_contact *a, const struct active_contact *b) {
    int order = contact_key_compare(a->key, b->key);
    if (!order) order = (a->x > b->x) - (a->x < b->x);
    if (!order) order = (a->y > b->y) - (a->y < b->y);
    if (!order) order = u64_list_compare(a->hit_chain, b->hit_chain);
    return order ? order : gesture_id_list_compare(a->candidates, b->candidates);
}
struct gesture_payload gesture_payload_clone(const struct gesture_payload *x) {
    return *x;
}
bool gesture_payload_equal(const struct gesture_payload *a, const struct gesture_payload *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GESTURE_PAYLOAD_TAP:
        return a->tap.x == b->tap.x && a->tap.y == b->tap.y && a->tap.taps == b->tap.taps;
    case GESTURE_PAYLOAD_LONG_PRESS:
        return a->long_press.x == b->long_press.x && a->long_press.y == b->long_press.y && a->long_press.duration_s == b->long_press.duration_s;
    case GESTURE_PAYLOAD_PAN:
        return a->pan.x == b->pan.x && a->pan.y == b->pan.y && f64_x2_equal(&a->pan.translation, &b->pan.translation) && f64_x2_equal(&a->pan.velocity, &b->pan.velocity) && a->pan.pointers == b->pan.pointers;
    case GESTURE_PAYLOAD_PINCH:
        return f64_x2_equal(&a->pinch.focal, &b->pinch.focal) && a->pinch.scale == b->pinch.scale && a->pinch.scale_velocity == b->pinch.scale_velocity;
    case GESTURE_PAYLOAD_ROTATE:
        return f64_x2_equal(&a->rotate.focal, &b->rotate.focal) && a->rotate.rotation_rad == b->rotate.rotation_rad && a->rotate.angular_velocity_rad_s == b->rotate.angular_velocity_rad_s;
    default:
        return true;
    }
}
int gesture_payload_compare(const struct gesture_payload *a, const struct gesture_payload *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GESTURE_PAYLOAD_TAP: {
        int order = (a->tap.x > b->tap.x) - (a->tap.x < b->tap.x);
        if (!order) order = (a->tap.y > b->tap.y) - (a->tap.y < b->tap.y);
        return order ? order : (a->tap.taps > b->tap.taps) - (a->tap.taps < b->tap.taps);
    }
    case GESTURE_PAYLOAD_LONG_PRESS: {
        int order = (a->long_press.x > b->long_press.x) - (a->long_press.x < b->long_press.x);
        if (!order) order = (a->long_press.y > b->long_press.y) - (a->long_press.y < b->long_press.y);
        return order ? order : (a->long_press.duration_s > b->long_press.duration_s) - (a->long_press.duration_s < b->long_press.duration_s);
    }
    case GESTURE_PAYLOAD_PAN: {
        int order = (a->pan.x > b->pan.x) - (a->pan.x < b->pan.x);
        if (!order) order = (a->pan.y > b->pan.y) - (a->pan.y < b->pan.y);
        if (!order) order = f64_x2_compare(&a->pan.translation, &b->pan.translation);
        if (!order) order = f64_x2_compare(&a->pan.velocity, &b->pan.velocity);
        return order ? order : (a->pan.pointers > b->pan.pointers) - (a->pan.pointers < b->pan.pointers);
    }
    case GESTURE_PAYLOAD_PINCH: {
        int order = f64_x2_compare(&a->pinch.focal, &b->pinch.focal);
        if (!order) order = (a->pinch.scale > b->pinch.scale) - (a->pinch.scale < b->pinch.scale);
        return order ? order : (a->pinch.scale_velocity > b->pinch.scale_velocity) - (a->pinch.scale_velocity < b->pinch.scale_velocity);
    }
    case GESTURE_PAYLOAD_ROTATE: {
        int order = f64_x2_compare(&a->rotate.focal, &b->rotate.focal);
        if (!order) order = (a->rotate.rotation_rad > b->rotate.rotation_rad) - (a->rotate.rotation_rad < b->rotate.rotation_rad);
        return order ? order : (a->rotate.angular_velocity_rad_s > b->rotate.angular_velocity_rad_s) - (a->rotate.angular_velocity_rad_s < b->rotate.angular_velocity_rad_s);
    }
    default:
        return 0;
    }
}
struct gesture_payload_option gesture_payload_option_clone(struct gesture_payload_option x) {
    return x;
}
bool gesture_payload_option_equal(struct gesture_payload_option a, struct gesture_payload_option b) {
    return a.some == b.some && (!a.some || gesture_payload_equal(&a.value, &b.value));
}
int gesture_payload_option_compare(struct gesture_payload_option a, struct gesture_payload_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return gesture_payload_compare(&a.value, &b.value);
}
struct velocity_tracker velocity_tracker_clone(const struct velocity_tracker *x) {
    struct velocity_tracker copy = *x;
    copy.samples = f64_f64_f64_triple_list_clone(copy.samples);
    return copy;
}
bool velocity_tracker_equal(const struct velocity_tracker *a, const struct velocity_tracker *b) {
    return f64_f64_f64_triple_list_equal(a->samples, b->samples) && a->head == b->head;
}
int velocity_tracker_compare(const struct velocity_tracker *a, const struct velocity_tracker *b) {
    int order = f64_f64_f64_triple_list_compare(a->samples, b->samples);
    return order ? order : (a->head > b->head) - (a->head < b->head);
}
struct contact_key_x2_option contact_key_x2_option_clone(struct contact_key_x2_option x) {
    return x;
}
bool contact_key_x2_option_equal(struct contact_key_x2_option a, struct contact_key_x2_option b) {
    return a.some == b.some && (!a.some || contact_key_x2_equal(&a.value, &b.value));
}
int contact_key_x2_option_compare(struct contact_key_x2_option a, struct contact_key_x2_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return contact_key_x2_compare(&a.value, &b.value);
}
struct spec_state spec_state_clone(const struct spec_state *x) {
    struct spec_state copy = *x;
    switch (copy.kind) {
    case SPEC_STATE_PAN:
        copy.pan.tracker = velocity_tracker_clone(&copy.pan.tracker);
        break;
    case SPEC_STATE_PINCH:
        copy.pinch.tracker = velocity_tracker_clone(&copy.pinch.tracker);
        break;
    case SPEC_STATE_ROTATE:
        copy.rotate.tracker = velocity_tracker_clone(&copy.rotate.tracker);
        break;
    default:
        break;
    }
    return copy;
}
bool spec_state_equal(const struct spec_state *a, const struct spec_state *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SPEC_STATE_TAP:
        return a->tap.taps_completed == b->tap.taps_completed && f64_x2_option_equal(a->tap.first_down_pos, b->tap.first_down_pos) && f64_x2_option_equal(a->tap.down_pos, b->tap.down_pos) && f64_option_equal(a->tap.down_time_s, b->tap.down_time_s) && f64_x2_option_equal(a->tap.last_up_pos, b->tap.last_up_pos) && f64_option_equal(a->tap.last_up_time_s, b->tap.last_up_time_s) && gesture_payload_option_equal(a->tap.pending_payload, b->tap.pending_payload);
    case SPEC_STATE_LONG_PRESS:
        return f64_x2_option_equal(a->long_press.down_pos, b->long_press.down_pos) && f64_option_equal(a->long_press.down_time_s, b->long_press.down_time_s) && f64_x2_equal(&a->long_press.cur_pos, &b->long_press.cur_pos);
    case SPEC_STATE_PAN:
        return f64_x2_option_equal(a->pan.down_centroid, b->pan.down_centroid) && f64_x2_equal(&a->pan.anchor_centroid, &b->pan.anchor_centroid) && f64_x2_equal(&a->pan.accumulated, &b->pan.accumulated) && f64_x2_equal(&a->pan.cur_centroid, &b->pan.cur_centroid) && velocity_tracker_equal(&a->pan.tracker, &b->pan.tracker) && f64_x2_equal(&a->pan.last_velocity, &b->pan.last_velocity);
    case SPEC_STATE_PINCH:
        return contact_key_x2_option_equal(a->pinch.pair, b->pinch.pair) && f64_f64_x2_pair_option_equal(a->pinch.anchor, b->pinch.anchor) && a->pinch.scale == b->pinch.scale && f64_x2_equal(&a->pinch.focal, &b->pinch.focal) && velocity_tracker_equal(&a->pinch.tracker, &b->pinch.tracker) && a->pinch.last_velocity == b->pinch.last_velocity;
    case SPEC_STATE_ROTATE:
        return contact_key_x2_option_equal(a->rotate.pair, b->rotate.pair) && f64_option_equal(a->rotate.prev_angle, b->rotate.prev_angle) && a->rotate.unwrapped_total == b->rotate.unwrapped_total && a->rotate.began_offset == b->rotate.began_offset && f64_x2_equal(&a->rotate.focal, &b->rotate.focal) && velocity_tracker_equal(&a->rotate.tracker, &b->rotate.tracker) && a->rotate.last_velocity == b->rotate.last_velocity;
    default:
        return true;
    }
}
int spec_state_compare(const struct spec_state *a, const struct spec_state *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SPEC_STATE_TAP: {
        int order = (a->tap.taps_completed > b->tap.taps_completed) - (a->tap.taps_completed < b->tap.taps_completed);
        if (!order) order = f64_x2_option_compare(a->tap.first_down_pos, b->tap.first_down_pos);
        if (!order) order = f64_x2_option_compare(a->tap.down_pos, b->tap.down_pos);
        if (!order) order = f64_option_compare(a->tap.down_time_s, b->tap.down_time_s);
        if (!order) order = f64_x2_option_compare(a->tap.last_up_pos, b->tap.last_up_pos);
        if (!order) order = f64_option_compare(a->tap.last_up_time_s, b->tap.last_up_time_s);
        return order ? order : gesture_payload_option_compare(a->tap.pending_payload, b->tap.pending_payload);
    }
    case SPEC_STATE_LONG_PRESS: {
        int order = f64_x2_option_compare(a->long_press.down_pos, b->long_press.down_pos);
        if (!order) order = f64_option_compare(a->long_press.down_time_s, b->long_press.down_time_s);
        return order ? order : f64_x2_compare(&a->long_press.cur_pos, &b->long_press.cur_pos);
    }
    case SPEC_STATE_PAN: {
        int order = f64_x2_option_compare(a->pan.down_centroid, b->pan.down_centroid);
        if (!order) order = f64_x2_compare(&a->pan.anchor_centroid, &b->pan.anchor_centroid);
        if (!order) order = f64_x2_compare(&a->pan.accumulated, &b->pan.accumulated);
        if (!order) order = f64_x2_compare(&a->pan.cur_centroid, &b->pan.cur_centroid);
        if (!order) order = velocity_tracker_compare(&a->pan.tracker, &b->pan.tracker);
        return order ? order : f64_x2_compare(&a->pan.last_velocity, &b->pan.last_velocity);
    }
    case SPEC_STATE_PINCH: {
        int order = contact_key_x2_option_compare(a->pinch.pair, b->pinch.pair);
        if (!order) order = f64_f64_x2_pair_option_compare(a->pinch.anchor, b->pinch.anchor);
        if (!order) order = (a->pinch.scale > b->pinch.scale) - (a->pinch.scale < b->pinch.scale);
        if (!order) order = f64_x2_compare(&a->pinch.focal, &b->pinch.focal);
        if (!order) order = velocity_tracker_compare(&a->pinch.tracker, &b->pinch.tracker);
        return order ? order : (a->pinch.last_velocity > b->pinch.last_velocity) - (a->pinch.last_velocity < b->pinch.last_velocity);
    }
    case SPEC_STATE_ROTATE: {
        int order = contact_key_x2_option_compare(a->rotate.pair, b->rotate.pair);
        if (!order) order = f64_option_compare(a->rotate.prev_angle, b->rotate.prev_angle);
        if (!order) order = (a->rotate.unwrapped_total > b->rotate.unwrapped_total) - (a->rotate.unwrapped_total < b->rotate.unwrapped_total);
        if (!order) order = (a->rotate.began_offset > b->rotate.began_offset) - (a->rotate.began_offset < b->rotate.began_offset);
        if (!order) order = f64_x2_compare(&a->rotate.focal, &b->rotate.focal);
        if (!order) order = velocity_tracker_compare(&a->rotate.tracker, &b->rotate.tracker);
        return order ? order : (a->rotate.last_velocity > b->rotate.last_velocity) - (a->rotate.last_velocity < b->rotate.last_velocity);
    }
    default:
        return 0;
    }
}
struct gesture_id gesture_id_clone(struct gesture_id x) {
    return x;
}
bool gesture_id_equal(struct gesture_id a, struct gesture_id b) {
    return a.value == b.value;
}
int gesture_id_compare(struct gesture_id a, struct gesture_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct edge_yield edge_yield_clone(struct edge_yield x) {
    return x;
}
bool edge_yield_equal(struct edge_yield a, struct edge_yield b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case EDGE_YIELD_LEADING:
        return a.leading.inset == b.leading.inset;
    case EDGE_YIELD_BOTH_EDGES:
        return a.both_edges.leading_inset == b.both_edges.leading_inset && a.both_edges.trailing_inset == b.both_edges.trailing_inset;
    default:
        return true;
    }
}
int edge_yield_compare(struct edge_yield a, struct edge_yield b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case EDGE_YIELD_LEADING: {
        return (a.leading.inset > b.leading.inset) - (a.leading.inset < b.leading.inset);
    }
    case EDGE_YIELD_BOTH_EDGES: {
        int order = (a.both_edges.leading_inset > b.both_edges.leading_inset) - (a.both_edges.leading_inset < b.both_edges.leading_inset);
        return order ? order : (a.both_edges.trailing_inset > b.both_edges.trailing_inset) - (a.both_edges.trailing_inset < b.both_edges.trailing_inset);
    }
    default:
        return 0;
    }
}
struct gesture_spec gesture_spec_clone(const struct gesture_spec *x) {
    return *x;
}
bool gesture_spec_equal(const struct gesture_spec *a, const struct gesture_spec *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GESTURE_SPEC_TAP:
        return a->tap.max_slop == b->tap.max_slop && a->tap.max_duration_s == b->tap.max_duration_s && a->tap.required_taps == b->tap.required_taps && a->tap.max_tap_gap_s == b->tap.max_tap_gap_s && a->tap.max_tap_distance == b->tap.max_tap_distance;
    case GESTURE_SPEC_LONG_PRESS:
        return a->long_press.min_duration_s == b->long_press.min_duration_s && a->long_press.max_slop == b->long_press.max_slop;
    case GESTURE_SPEC_PAN:
        return a->pan.axes == b->pan.axes && a->pan.min_distance == b->pan.min_distance && a->pan.min_pointers == b->pan.min_pointers && a->pan.max_pointers == b->pan.max_pointers && a->pan.lock_angle_rad == b->pan.lock_angle_rad && f64_option_equal(a->pan.cross_slop, b->pan.cross_slop) && edge_yield_equal(a->pan.edge_yield, b->pan.edge_yield);
    case GESTURE_SPEC_PINCH:
        return a->pinch.min_scale_delta == b->pinch.min_scale_delta;
    case GESTURE_SPEC_ROTATE:
        return a->rotate.min_angle_rad == b->rotate.min_angle_rad;
    default:
        return true;
    }
}
int gesture_spec_compare(const struct gesture_spec *a, const struct gesture_spec *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GESTURE_SPEC_TAP: {
        int order = (a->tap.max_slop > b->tap.max_slop) - (a->tap.max_slop < b->tap.max_slop);
        if (!order) order = (a->tap.max_duration_s > b->tap.max_duration_s) - (a->tap.max_duration_s < b->tap.max_duration_s);
        if (!order) order = (a->tap.required_taps > b->tap.required_taps) - (a->tap.required_taps < b->tap.required_taps);
        if (!order) order = (a->tap.max_tap_gap_s > b->tap.max_tap_gap_s) - (a->tap.max_tap_gap_s < b->tap.max_tap_gap_s);
        return order ? order : (a->tap.max_tap_distance > b->tap.max_tap_distance) - (a->tap.max_tap_distance < b->tap.max_tap_distance);
    }
    case GESTURE_SPEC_LONG_PRESS: {
        int order = (a->long_press.min_duration_s > b->long_press.min_duration_s) - (a->long_press.min_duration_s < b->long_press.min_duration_s);
        return order ? order : (a->long_press.max_slop > b->long_press.max_slop) - (a->long_press.max_slop < b->long_press.max_slop);
    }
    case GESTURE_SPEC_PAN: {
        int order = (a->pan.axes > b->pan.axes) - (a->pan.axes < b->pan.axes);
        if (!order) order = (a->pan.min_distance > b->pan.min_distance) - (a->pan.min_distance < b->pan.min_distance);
        if (!order) order = (a->pan.min_pointers > b->pan.min_pointers) - (a->pan.min_pointers < b->pan.min_pointers);
        if (!order) order = (a->pan.max_pointers > b->pan.max_pointers) - (a->pan.max_pointers < b->pan.max_pointers);
        if (!order) order = (a->pan.lock_angle_rad > b->pan.lock_angle_rad) - (a->pan.lock_angle_rad < b->pan.lock_angle_rad);
        if (!order) order = f64_option_compare(a->pan.cross_slop, b->pan.cross_slop);
        return order ? order : edge_yield_compare(a->pan.edge_yield, b->pan.edge_yield);
    }
    case GESTURE_SPEC_PINCH: {
        return (a->pinch.min_scale_delta > b->pinch.min_scale_delta) - (a->pinch.min_scale_delta < b->pinch.min_scale_delta);
    }
    case GESTURE_SPEC_ROTATE: {
        return (a->rotate.min_angle_rad > b->rotate.min_angle_rad) - (a->rotate.min_angle_rad < b->rotate.min_angle_rad);
    }
    default:
        return 0;
    }
}
struct recognizer recognizer_clone(const struct recognizer *x) {
    struct recognizer copy = *x;
    copy.spec_state = spec_state_clone(&copy.spec_state);
    copy.bound = contact_set_clone(&copy.bound);
    copy.retired = contact_set_clone(&copy.retired);
    return copy;
}
bool recognizer_equal(const struct recognizer *a, const struct recognizer *b) {
    return gesture_id_equal(a->id, b->id) && a->node == b->node && gesture_spec_equal(&a->spec, &b->spec) && a->scroll == b->scroll && a->state == b->state && spec_state_equal(&a->spec_state, &b->spec_state) && contact_set_equal(&a->bound, &b->bound) && contact_set_equal(&a->retired, &b->retired) && a->retire_replacements == b->retire_replacements && gesture_payload_option_equal(a->last_payload, b->last_payload) && a->ended_with_survivor == b->ended_with_survivor && a->photo_handle == b->photo_handle;
}
int recognizer_compare(const struct recognizer *a, const struct recognizer *b) {
    int order = gesture_id_compare(a->id, b->id);
    if (!order) order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = gesture_spec_compare(&a->spec, &b->spec);
    if (!order) order = (a->scroll > b->scroll) - (a->scroll < b->scroll);
    if (!order) order = (a->state > b->state) - (a->state < b->state);
    if (!order) order = spec_state_compare(&a->spec_state, &b->spec_state);
    if (!order) order = contact_set_compare(&a->bound, &b->bound);
    if (!order) order = contact_set_compare(&a->retired, &b->retired);
    if (!order) order = (a->retire_replacements > b->retire_replacements) - (a->retire_replacements < b->retire_replacements);
    if (!order) order = gesture_payload_option_compare(a->last_payload, b->last_payload);
    if (!order) order = (a->ended_with_survivor > b->ended_with_survivor) - (a->ended_with_survivor < b->ended_with_survivor);
    return order ? order : (a->photo_handle > b->photo_handle) - (a->photo_handle < b->photo_handle);
}
struct sequence_mode sequence_mode_clone(struct sequence_mode x) {
    return x;
}
bool sequence_mode_equal(struct sequence_mode a, struct sequence_mode b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case SEQUENCE_MODE_ON_FIRST_ENDED:
        return a.on_first_ended.max_gap_s == b.on_first_ended.max_gap_s;
    default:
        return true;
    }
}
int sequence_mode_compare(struct sequence_mode a, struct sequence_mode b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SEQUENCE_MODE_ON_FIRST_ENDED: {
        return (a.on_first_ended.max_gap_s > b.on_first_ended.max_gap_s) - (a.on_first_ended.max_gap_s < b.on_first_ended.max_gap_s);
    }
    default:
        return 0;
    }
}
struct sequence_edge sequence_edge_clone(const struct sequence_edge *x) {
    return *x;
}
bool sequence_edge_equal(const struct sequence_edge *a, const struct sequence_edge *b) {
    return gesture_id_equal(a->first, b->first) && gesture_id_equal(a->second, b->second) && sequence_mode_equal(a->mode, b->mode) && a->unlocked == b->unlocked && f64_option_equal(a->awaiting_deadline, b->awaiting_deadline);
}
int sequence_edge_compare(const struct sequence_edge *a, const struct sequence_edge *b) {
    int order = gesture_id_compare(a->first, b->first);
    if (!order) order = gesture_id_compare(a->second, b->second);
    if (!order) order = sequence_mode_compare(a->mode, b->mode);
    if (!order) order = (a->unlocked > b->unlocked) - (a->unlocked < b->unlocked);
    return order ? order : f64_option_compare(a->awaiting_deadline, b->awaiting_deadline);
}
struct u32_active_contact_map u32_active_contact_map_clone(struct u32_active_contact_map x) {
    struct u32_active_contact_map copy = COPY(x);
    EACH (item, copy) {
        item->value = active_contact_clone(&item->value);
    }
    return copy;
}
bool u32_active_contact_map_equal(struct u32_active_contact_map a, struct u32_active_contact_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && active_contact_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u32_active_contact_map_compare(struct u32_active_contact_map a, struct u32_active_contact_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = active_contact_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct gesture_id_recognizer_map gesture_id_recognizer_map_clone(struct gesture_id_recognizer_map x) {
    struct gesture_id_recognizer_map copy = COPY(x);
    EACH (item, copy) {
        item->value = recognizer_clone(&item->value);
    }
    return copy;
}
bool gesture_id_recognizer_map_equal(struct gesture_id_recognizer_map a, struct gesture_id_recognizer_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(gesture_id_equal(a.at[i].key, b.at[i].key) && recognizer_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int gesture_id_recognizer_map_compare(struct gesture_id_recognizer_map a, struct gesture_id_recognizer_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = gesture_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = recognizer_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_gesture_id_list_map u64_gesture_id_list_map_clone(struct u64_gesture_id_list_map x) {
    struct u64_gesture_id_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = gesture_id_list_clone(item->value);
    }
    return copy;
}
bool u64_gesture_id_list_map_equal(struct u64_gesture_id_list_map a, struct u64_gesture_id_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && gesture_id_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u64_gesture_id_list_map_compare(struct u64_gesture_id_list_map a, struct u64_gesture_id_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = gesture_id_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct gesture_id_gesture_id_pair_set gesture_id_gesture_id_pair_set_clone(struct gesture_id_gesture_id_pair_set x) {
    struct gesture_id_gesture_id_pair_set copy = COPY(x);
    return copy;
}
bool gesture_id_gesture_id_pair_set_equal(struct gesture_id_gesture_id_pair_set a, struct gesture_id_gesture_id_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(gesture_id_gesture_id_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int gesture_id_gesture_id_pair_set_compare(struct gesture_id_gesture_id_pair_set a, struct gesture_id_gesture_id_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = gesture_id_gesture_id_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sequence_edge_list sequence_edge_list_clone(struct sequence_edge_list x) {
    struct sequence_edge_list copy = COPY(x);
    return copy;
}
bool sequence_edge_list_equal(struct sequence_edge_list a, struct sequence_edge_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(sequence_edge_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int sequence_edge_list_compare(struct sequence_edge_list a, struct sequence_edge_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = sequence_edge_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct gesture_id_gesture_id_pair_list gesture_id_gesture_id_pair_list_clone(struct gesture_id_gesture_id_pair_list x) {
    struct gesture_id_gesture_id_pair_list copy = COPY(x);
    return copy;
}
bool gesture_id_gesture_id_pair_list_equal(struct gesture_id_gesture_id_pair_list a, struct gesture_id_gesture_id_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(gesture_id_gesture_id_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int gesture_id_gesture_id_pair_list_compare(struct gesture_id_gesture_id_pair_list a, struct gesture_id_gesture_id_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = gesture_id_gesture_id_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct gesture_arena gesture_arena_clone(const struct gesture_arena *x) {
    struct gesture_arena copy = *x;
    copy.contacts = u32_active_contact_map_clone(copy.contacts);
    copy.recognizers = gesture_id_recognizer_map_clone(copy.recognizers);
    copy.by_node = u64_gesture_id_list_map_clone(copy.by_node);
    copy.timed = gesture_id_list_clone(copy.timed);
    copy.disabled_nodes = u64_set_clone(copy.disabled_nodes);
    copy.simultaneous = gesture_id_gesture_id_pair_set_clone(copy.simultaneous);
    copy.exclusive = gesture_id_gesture_id_pair_set_clone(copy.exclusive);
    copy.sequences = sequence_edge_list_clone(copy.sequences);
    copy.require_failure = gesture_id_gesture_id_pair_list_clone(copy.require_failure);
    return copy;
}
bool gesture_arena_equal(const struct gesture_arena *a, const struct gesture_arena *b) {
    return a->next_gesture_id == b->next_gesture_id && a->next_generation == b->next_generation && a->last_time_s == b->last_time_s && u32_active_contact_map_equal(a->contacts, b->contacts) && gesture_id_recognizer_map_equal(a->recognizers, b->recognizers) && u64_gesture_id_list_map_equal(a->by_node, b->by_node) && gesture_id_list_equal(a->timed, b->timed) && a->needs_reset_check == b->needs_reset_check && u64_set_equal(a->disabled_nodes, b->disabled_nodes) && gesture_id_gesture_id_pair_set_equal(a->simultaneous, b->simultaneous) && gesture_id_gesture_id_pair_set_equal(a->exclusive, b->exclusive) && sequence_edge_list_equal(a->sequences, b->sequences) && gesture_id_gesture_id_pair_list_equal(a->require_failure, b->require_failure);
}
int gesture_arena_compare(const struct gesture_arena *a, const struct gesture_arena *b) {
    int order = (a->next_gesture_id > b->next_gesture_id) - (a->next_gesture_id < b->next_gesture_id);
    if (!order) order = (a->next_generation > b->next_generation) - (a->next_generation < b->next_generation);
    if (!order) order = (a->last_time_s > b->last_time_s) - (a->last_time_s < b->last_time_s);
    if (!order) order = u32_active_contact_map_compare(a->contacts, b->contacts);
    if (!order) order = gesture_id_recognizer_map_compare(a->recognizers, b->recognizers);
    if (!order) order = u64_gesture_id_list_map_compare(a->by_node, b->by_node);
    if (!order) order = gesture_id_list_compare(a->timed, b->timed);
    if (!order) order = (a->needs_reset_check > b->needs_reset_check) - (a->needs_reset_check < b->needs_reset_check);
    if (!order) order = u64_set_compare(a->disabled_nodes, b->disabled_nodes);
    if (!order) order = gesture_id_gesture_id_pair_set_compare(a->simultaneous, b->simultaneous);
    if (!order) order = gesture_id_gesture_id_pair_set_compare(a->exclusive, b->exclusive);
    if (!order) order = sequence_edge_list_compare(a->sequences, b->sequences);
    return order ? order : gesture_id_gesture_id_pair_list_compare(a->require_failure, b->require_failure);
}
struct reorder_drop_commit reorder_drop_commit_clone(const struct reorder_drop_commit *x) {
    return *x;
}
bool reorder_drop_commit_equal(const struct reorder_drop_commit *a, const struct reorder_drop_commit *b) {
    return slice_equal(a->item_key, b->item_key) && slice_option_equal(a->before_key, b->before_key) && slice_equal(a->from_list_id, b->from_list_id) && slice_equal(a->to_list_id, b->to_list_id);
}
int reorder_drop_commit_compare(const struct reorder_drop_commit *a, const struct reorder_drop_commit *b) {
    int order = slice_compare(a->item_key, b->item_key);
    if (!order) order = slice_option_compare(a->before_key, b->before_key);
    if (!order) order = slice_compare(a->from_list_id, b->from_list_id);
    return order ? order : slice_compare(a->to_list_id, b->to_list_id);
}
struct gesture_commit_kind gesture_commit_kind_clone(const struct gesture_commit_kind *x) {
    struct gesture_commit_kind copy = *x;
    switch (copy.kind) {
    case GESTURE_COMMIT_KIND_REORDER_DROP:
        copy.reorder_drop = copy.reorder_drop ? BOX(*copy.reorder_drop) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool gesture_commit_kind_equal(const struct gesture_commit_kind *a, const struct gesture_commit_kind *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GESTURE_COMMIT_KIND_DETENT_RELEASE:
        return a->detent_release.target == b->detent_release.target && a->detent_release.velocity == b->detent_release.velocity;
    case GESTURE_COMMIT_KIND_HEIGHT_RELEASE:
        return a->height_release.height == b->height_release.height && a->height_release.velocity == b->height_release.velocity;
    case GESTURE_COMMIT_KIND_TRANSFORM_RELEASE:
        return a->transform_release.x == b->transform_release.x && a->transform_release.y == b->transform_release.y && a->transform_release.scale == b->transform_release.scale && a->transform_release.vx == b->transform_release.vx && a->transform_release.vy == b->transform_release.vy && a->transform_release.vscale == b->transform_release.vscale;
    case GESTURE_COMMIT_KIND_DOUBLE_TAP:
        return a->double_tap.x == b->double_tap.x && a->double_tap.y == b->double_tap.y;
    case GESTURE_COMMIT_KIND_PAN_RELEASE:
        return a->pan_release.vx == b->pan_release.vx && a->pan_release.vy == b->pan_release.vy && a->pan_release.dx == b->pan_release.dx && a->pan_release.dy == b->pan_release.dy && a->pan_release.clause == b->pan_release.clause;
    case GESTURE_COMMIT_KIND_REORDER_DROP:
        return (a->reorder_drop == b->reorder_drop || (a->reorder_drop && b->reorder_drop && reorder_drop_commit_equal(a->reorder_drop, b->reorder_drop)));
    default:
        return true;
    }
}
int gesture_commit_kind_compare(const struct gesture_commit_kind *a, const struct gesture_commit_kind *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GESTURE_COMMIT_KIND_DETENT_RELEASE: {
        int order = (a->detent_release.target > b->detent_release.target) - (a->detent_release.target < b->detent_release.target);
        return order ? order : (a->detent_release.velocity > b->detent_release.velocity) - (a->detent_release.velocity < b->detent_release.velocity);
    }
    case GESTURE_COMMIT_KIND_HEIGHT_RELEASE: {
        int order = (a->height_release.height > b->height_release.height) - (a->height_release.height < b->height_release.height);
        return order ? order : (a->height_release.velocity > b->height_release.velocity) - (a->height_release.velocity < b->height_release.velocity);
    }
    case GESTURE_COMMIT_KIND_TRANSFORM_RELEASE: {
        int order = (a->transform_release.x > b->transform_release.x) - (a->transform_release.x < b->transform_release.x);
        if (!order) order = (a->transform_release.y > b->transform_release.y) - (a->transform_release.y < b->transform_release.y);
        if (!order) order = (a->transform_release.scale > b->transform_release.scale) - (a->transform_release.scale < b->transform_release.scale);
        if (!order) order = (a->transform_release.vx > b->transform_release.vx) - (a->transform_release.vx < b->transform_release.vx);
        if (!order) order = (a->transform_release.vy > b->transform_release.vy) - (a->transform_release.vy < b->transform_release.vy);
        return order ? order : (a->transform_release.vscale > b->transform_release.vscale) - (a->transform_release.vscale < b->transform_release.vscale);
    }
    case GESTURE_COMMIT_KIND_DOUBLE_TAP: {
        int order = (a->double_tap.x > b->double_tap.x) - (a->double_tap.x < b->double_tap.x);
        return order ? order : (a->double_tap.y > b->double_tap.y) - (a->double_tap.y < b->double_tap.y);
    }
    case GESTURE_COMMIT_KIND_PAN_RELEASE: {
        int order = (a->pan_release.vx > b->pan_release.vx) - (a->pan_release.vx < b->pan_release.vx);
        if (!order) order = (a->pan_release.vy > b->pan_release.vy) - (a->pan_release.vy < b->pan_release.vy);
        if (!order) order = (a->pan_release.dx > b->pan_release.dx) - (a->pan_release.dx < b->pan_release.dx);
        if (!order) order = (a->pan_release.dy > b->pan_release.dy) - (a->pan_release.dy < b->pan_release.dy);
        return order ? order : (a->pan_release.clause > b->pan_release.clause) - (a->pan_release.clause < b->pan_release.clause);
    }
    case GESTURE_COMMIT_KIND_REORDER_DROP: {
        return (!a->reorder_drop || !b->reorder_drop ? !!a->reorder_drop - !!b->reorder_drop : reorder_drop_commit_compare(a->reorder_drop, b->reorder_drop));
    }
    default:
        return 0;
    }
}
struct gesture_commit gesture_commit_clone(const struct gesture_commit *x) {
    struct gesture_commit copy = *x;
    copy.kind = gesture_commit_kind_clone(&copy.kind);
    return copy;
}
bool gesture_commit_equal(const struct gesture_commit *a, const struct gesture_commit *b) {
    return a->node == b->node && gesture_commit_kind_equal(&a->kind, &b->kind);
}
int gesture_commit_compare(const struct gesture_commit *a, const struct gesture_commit *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    return order ? order : gesture_commit_kind_compare(&a->kind, &b->kind);
}
struct transfer_bounds transfer_bounds_clone(const struct transfer_bounds *x) {
    return *x;
}
bool transfer_bounds_equal(const struct transfer_bounds *a, const struct transfer_bounds *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TRANSFER_BOUNDS_CLAMP:
        return a->clamp.min == b->clamp.min && a->clamp.max == b->clamp.max;
    case TRANSFER_BOUNDS_RUBBER_BAND:
        return a->rubber_band.min == b->rubber_band.min && a->rubber_band.max == b->rubber_band.max && a->rubber_band.resistance == b->rubber_band.resistance && f64_option_equal(a->rubber_band.hard_min, b->rubber_band.hard_min) && f64_option_equal(a->rubber_band.hard_max, b->rubber_band.hard_max);
    default:
        return true;
    }
}
int transfer_bounds_compare(const struct transfer_bounds *a, const struct transfer_bounds *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TRANSFER_BOUNDS_CLAMP: {
        int order = (a->clamp.min > b->clamp.min) - (a->clamp.min < b->clamp.min);
        return order ? order : (a->clamp.max > b->clamp.max) - (a->clamp.max < b->clamp.max);
    }
    case TRANSFER_BOUNDS_RUBBER_BAND: {
        int order = (a->rubber_band.min > b->rubber_band.min) - (a->rubber_band.min < b->rubber_band.min);
        if (!order) order = (a->rubber_band.max > b->rubber_band.max) - (a->rubber_band.max < b->rubber_band.max);
        if (!order) order = (a->rubber_band.resistance > b->rubber_band.resistance) - (a->rubber_band.resistance < b->rubber_band.resistance);
        if (!order) order = f64_option_compare(a->rubber_band.hard_min, b->rubber_band.hard_min);
        return order ? order : f64_option_compare(a->rubber_band.hard_max, b->rubber_band.hard_max);
    }
    default:
        return 0;
    }
}
struct release_rule release_rule_clone(const struct release_rule *x) {
    struct release_rule copy = *x;
    switch (copy.kind) {
    case RELEASE_RULE_SNAP_DETENTS:
        copy.snap_detents.detents = f64_list_clone(copy.snap_detents.detents);
        break;
    default:
        break;
    }
    return copy;
}
bool release_rule_equal(const struct release_rule *a, const struct release_rule *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case RELEASE_RULE_SNAP_DETENTS:
        return f64_list_equal(a->snap_detents.detents, b->snap_detents.detents) && a->snap_detents.projection_tau_s == b->snap_detents.projection_tau_s;
    case RELEASE_RULE_COMMIT_THRESHOLD:
        return a->commit_threshold.threshold == b->commit_threshold.threshold && a->commit_threshold.direction == b->commit_threshold.direction && a->commit_threshold.projection_tau_s == b->commit_threshold.projection_tau_s && f64_option_equal(a->commit_threshold.committed_target, b->commit_threshold.committed_target) && f64_option_equal(a->commit_threshold.rest_target, b->commit_threshold.rest_target);
    default:
        return true;
    }
}
int release_rule_compare(const struct release_rule *a, const struct release_rule *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case RELEASE_RULE_SNAP_DETENTS: {
        int order = f64_list_compare(a->snap_detents.detents, b->snap_detents.detents);
        return order ? order : (a->snap_detents.projection_tau_s > b->snap_detents.projection_tau_s) - (a->snap_detents.projection_tau_s < b->snap_detents.projection_tau_s);
    }
    case RELEASE_RULE_COMMIT_THRESHOLD: {
        int order = (a->commit_threshold.threshold > b->commit_threshold.threshold) - (a->commit_threshold.threshold < b->commit_threshold.threshold);
        if (!order) order = (a->commit_threshold.direction > b->commit_threshold.direction) - (a->commit_threshold.direction < b->commit_threshold.direction);
        if (!order) order = (a->commit_threshold.projection_tau_s > b->commit_threshold.projection_tau_s) - (a->commit_threshold.projection_tau_s < b->commit_threshold.projection_tau_s);
        if (!order) order = f64_option_compare(a->commit_threshold.committed_target, b->commit_threshold.committed_target);
        return order ? order : f64_option_compare(a->commit_threshold.rest_target, b->commit_threshold.rest_target);
    }
    default:
        return 0;
    }
}
struct spring_config_option spring_config_option_clone(struct spring_config_option x) {
    return x;
}
bool spring_config_option_equal(struct spring_config_option a, struct spring_config_option b) {
    return a.some == b.some && (!a.some || spring_config_equal(a.value, b.value));
}
int spring_config_option_compare(struct spring_config_option a, struct spring_config_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return spring_config_compare(a.value, b.value);
}
struct haptic_threshold_list haptic_threshold_list_clone(struct haptic_threshold_list x) {
    struct haptic_threshold_list copy = COPY(x);
    return copy;
}
bool haptic_threshold_list_equal(struct haptic_threshold_list a, struct haptic_threshold_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(haptic_threshold_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int haptic_threshold_list_compare(struct haptic_threshold_list a, struct haptic_threshold_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = haptic_threshold_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct companion_binding_list companion_binding_list_clone(struct companion_binding_list x) {
    struct companion_binding_list copy = COPY(x);
    return copy;
}
bool companion_binding_list_equal(struct companion_binding_list a, struct companion_binding_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(companion_binding_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int companion_binding_list_compare(struct companion_binding_list a, struct companion_binding_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = companion_binding_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct single_program single_program_clone(const struct single_program *x) {
    struct single_program copy = *x;
    copy.release = release_rule_clone(&copy.release);
    copy.haptics = haptic_threshold_list_clone(copy.haptics);
    copy.companions = companion_binding_list_clone(copy.companions);
    return copy;
}
bool single_program_equal(const struct single_program *a, const struct single_program *b) {
    return a->node == b->node && a->property == b->property && a->channel == b->channel && a->input_scale == b->input_scale && transfer_bounds_equal(&a->bounds, &b->bounds) && release_rule_equal(&a->release, &b->release) && spring_config_option_equal(a->spring, b->spring) && haptic_threshold_list_equal(a->haptics, b->haptics) && companion_binding_list_equal(a->companions, b->companions) && motion_property_value_option_equal(a->initial_value, b->initial_value) && a->scroll == b->scroll && f64_option_equal(a->knee_percent, b->knee_percent) && a->press_ends_at_knee == b->press_ends_at_knee;
}
int single_program_compare(const struct single_program *a, const struct single_program *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->property > b->property) - (a->property < b->property);
    if (!order) order = (a->channel > b->channel) - (a->channel < b->channel);
    if (!order) order = (a->input_scale > b->input_scale) - (a->input_scale < b->input_scale);
    if (!order) order = transfer_bounds_compare(&a->bounds, &b->bounds);
    if (!order) order = release_rule_compare(&a->release, &b->release);
    if (!order) order = spring_config_option_compare(a->spring, b->spring);
    if (!order) order = haptic_threshold_list_compare(a->haptics, b->haptics);
    if (!order) order = companion_binding_list_compare(a->companions, b->companions);
    if (!order) order = motion_property_value_option_compare(a->initial_value, b->initial_value);
    if (!order) order = (a->scroll > b->scroll) - (a->scroll < b->scroll);
    if (!order) order = f64_option_compare(a->knee_percent, b->knee_percent);
    return order ? order : (a->press_ends_at_knee > b->press_ends_at_knee) - (a->press_ends_at_knee < b->press_ends_at_knee);
}
struct transform_program transform_program_clone(const struct transform_program *x) {
    return *x;
}
bool transform_program_equal(const struct transform_program *a, const struct transform_program *b) {
    return a->node == b->node && f64_x2_equal(&a->center, &b->center) && a->min_scale == b->min_scale && a->max_scale == b->max_scale && a->scale_resistance == b->scale_resistance && f64_x4_option_equal(a->pan_bounds, b->pan_bounds) && spring_config_option_equal(a->spring, b->spring) && a->scroll == b->scroll;
}
int transform_program_compare(const struct transform_program *a, const struct transform_program *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = f64_x2_compare(&a->center, &b->center);
    if (!order) order = (a->min_scale > b->min_scale) - (a->min_scale < b->min_scale);
    if (!order) order = (a->max_scale > b->max_scale) - (a->max_scale < b->max_scale);
    if (!order) order = (a->scale_resistance > b->scale_resistance) - (a->scale_resistance < b->scale_resistance);
    if (!order) order = f64_x4_option_compare(a->pan_bounds, b->pan_bounds);
    if (!order) order = spring_config_option_compare(a->spring, b->spring);
    return order ? order : (a->scroll > b->scroll) - (a->scroll < b->scroll);
}
struct gesture_program gesture_program_clone(const struct gesture_program *x) {
    struct gesture_program copy = *x;
    switch (copy.kind) {
    case GESTURE_PROGRAM_SINGLE:
        copy.single = single_program_clone(&copy.single);
        break;
    default:
        break;
    }
    return copy;
}
bool gesture_program_equal(const struct gesture_program *a, const struct gesture_program *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GESTURE_PROGRAM_SINGLE:
        return single_program_equal(&a->single, &b->single);
    case GESTURE_PROGRAM_TRANSFORM_PAIR:
        return transform_program_equal(&a->transform_pair, &b->transform_pair);
    default:
        return true;
    }
}
int gesture_program_compare(const struct gesture_program *a, const struct gesture_program *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GESTURE_PROGRAM_SINGLE: {
        return single_program_compare(&a->single, &b->single);
    }
    case GESTURE_PROGRAM_TRANSFORM_PAIR: {
        return transform_program_compare(&a->transform_pair, &b->transform_pair);
    }
    default:
        return 0;
    }
}
struct gesture_clause gesture_clause_clone(const struct gesture_clause *x) {
    struct gesture_clause copy = *x;
    switch (copy.kind) {
    case GESTURE_CLAUSE_PROGRAM:
        copy.program = gesture_program_clone(&copy.program);
        break;
    default:
        break;
    }
    return copy;
}
bool gesture_clause_equal(const struct gesture_clause *a, const struct gesture_clause *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GESTURE_CLAUSE_PROGRAM:
        return gesture_program_equal(&a->program, &b->program);
    case GESTURE_CLAUSE_RECOGNIZER:
        return gesture_spec_equal(&a->recognizer.spec, &b->recognizer.spec) && a->recognizer.scroll == b->recognizer.scroll;
    default:
        return true;
    }
}
int gesture_clause_compare(const struct gesture_clause *a, const struct gesture_clause *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GESTURE_CLAUSE_PROGRAM: {
        return gesture_program_compare(&a->program, &b->program);
    }
    case GESTURE_CLAUSE_RECOGNIZER: {
        int order = gesture_spec_compare(&a->recognizer.spec, &b->recognizer.spec);
        return order ? order : (a->recognizer.scroll > b->recognizer.scroll) - (a->recognizer.scroll < b->recognizer.scroll);
    }
    default:
        return 0;
    }
}
struct dsl_relation dsl_relation_clone(const struct dsl_relation *x) {
    return *x;
}
bool dsl_relation_equal(const struct dsl_relation *a, const struct dsl_relation *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DSL_RELATION_SIMULTANEOUS:
        return a->simultaneous.first == b->simultaneous.first && a->simultaneous.second == b->simultaneous.second;
    case DSL_RELATION_EXCLUSIVE:
        return a->exclusive.winner == b->exclusive.winner && a->exclusive.loser == b->exclusive.loser;
    case DSL_RELATION_SEQUENCE:
        return a->sequence.first == b->sequence.first && a->sequence.second == b->sequence.second && sequence_mode_equal(a->sequence.mode, b->sequence.mode);
    case DSL_RELATION_REQUIRE_FAILURE:
        return a->require_failure.waiter == b->require_failure.waiter && a->require_failure.dependency == b->require_failure.dependency;
    default:
        return true;
    }
}
int dsl_relation_compare(const struct dsl_relation *a, const struct dsl_relation *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DSL_RELATION_SIMULTANEOUS: {
        int order = (a->simultaneous.first > b->simultaneous.first) - (a->simultaneous.first < b->simultaneous.first);
        return order ? order : (a->simultaneous.second > b->simultaneous.second) - (a->simultaneous.second < b->simultaneous.second);
    }
    case DSL_RELATION_EXCLUSIVE: {
        int order = (a->exclusive.winner > b->exclusive.winner) - (a->exclusive.winner < b->exclusive.winner);
        return order ? order : (a->exclusive.loser > b->exclusive.loser) - (a->exclusive.loser < b->exclusive.loser);
    }
    case DSL_RELATION_SEQUENCE: {
        int order = (a->sequence.first > b->sequence.first) - (a->sequence.first < b->sequence.first);
        if (!order) order = (a->sequence.second > b->sequence.second) - (a->sequence.second < b->sequence.second);
        return order ? order : sequence_mode_compare(a->sequence.mode, b->sequence.mode);
    }
    case DSL_RELATION_REQUIRE_FAILURE: {
        int order = (a->require_failure.waiter > b->require_failure.waiter) - (a->require_failure.waiter < b->require_failure.waiter);
        return order ? order : (a->require_failure.dependency > b->require_failure.dependency) - (a->require_failure.dependency < b->require_failure.dependency);
    }
    default:
        return 0;
    }
}
struct gesture_clause_list gesture_clause_list_clone(struct gesture_clause_list x) {
    struct gesture_clause_list copy = COPY(x);
    EACH (item, copy) *item = gesture_clause_clone(item);
    return copy;
}
bool gesture_clause_list_equal(struct gesture_clause_list a, struct gesture_clause_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(gesture_clause_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int gesture_clause_list_compare(struct gesture_clause_list a, struct gesture_clause_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = gesture_clause_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct dsl_relation_list dsl_relation_list_clone(struct dsl_relation_list x) {
    struct dsl_relation_list copy = COPY(x);
    return copy;
}
bool dsl_relation_list_equal(struct dsl_relation_list a, struct dsl_relation_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(dsl_relation_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int dsl_relation_list_compare(struct dsl_relation_list a, struct dsl_relation_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = dsl_relation_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct gesture_dsl gesture_dsl_clone(const struct gesture_dsl *x) {
    struct gesture_dsl copy = *x;
    copy.clauses = gesture_clause_list_clone(copy.clauses);
    copy.relations = dsl_relation_list_clone(copy.relations);
    return copy;
}
bool gesture_dsl_equal(const struct gesture_dsl *a, const struct gesture_dsl *b) {
    return gesture_clause_list_equal(a->clauses, b->clauses) && dsl_relation_list_equal(a->relations, b->relations);
}
int gesture_dsl_compare(const struct gesture_dsl *a, const struct gesture_dsl *b) {
    int order = gesture_clause_list_compare(a->clauses, b->clauses);
    return order ? order : dsl_relation_list_compare(a->relations, b->relations);
}
struct program_id_property_property_motion_property_value_triple_list program_id_property_property_motion_property_value_triple_list_clone(struct program_id_property_property_motion_property_value_triple_list x) {
    struct program_id_property_property_motion_property_value_triple_list copy = COPY(x);
    return copy;
}
bool program_id_property_property_motion_property_value_triple_list_equal(struct program_id_property_property_motion_property_value_triple_list a, struct program_id_property_property_motion_property_value_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(program_id_property_property_motion_property_value_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int program_id_property_property_motion_property_value_triple_list_compare(struct program_id_property_property_motion_property_value_triple_list a, struct program_id_property_property_motion_property_value_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = program_id_property_property_motion_property_value_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct press_claim press_claim_clone(const struct press_claim *x) {
    struct press_claim copy = *x;
    copy.contacts = u32_f64_x2_pair_list_clone(copy.contacts);
    copy.caught = program_id_property_property_motion_property_value_triple_list_clone(copy.caught);
    return copy;
}
bool press_claim_equal(const struct press_claim *a, const struct press_claim *b) {
    return u32_f64_x2_pair_list_equal(a->contacts, b->contacts) && program_id_property_property_motion_property_value_triple_list_equal(a->caught, b->caught);
}
int press_claim_compare(const struct press_claim *a, const struct press_claim *b) {
    int order = u32_f64_x2_pair_list_compare(a->contacts, b->contacts);
    return order ? order : program_id_property_property_motion_property_value_triple_list_compare(a->caught, b->caught);
}
struct range_map range_map_clone(const struct range_map *x) {
    return *x;
}
bool range_map_equal(const struct range_map *a, const struct range_map *b) {
    return a->in_min == b->in_min && a->in_max == b->in_max && a->out_min == b->out_min && a->out_max == b->out_max && a->clamp == b->clamp;
}
int range_map_compare(const struct range_map *a, const struct range_map *b) {
    int order = (a->in_min > b->in_min) - (a->in_min < b->in_min);
    if (!order) order = (a->in_max > b->in_max) - (a->in_max < b->in_max);
    if (!order) order = (a->out_min > b->out_min) - (a->out_min < b->out_min);
    if (!order) order = (a->out_max > b->out_max) - (a->out_max < b->out_max);
    return order ? order : (a->clamp > b->clamp) - (a->clamp < b->clamp);
}
struct companion_binding companion_binding_clone(const struct companion_binding *x) {
    return *x;
}
bool companion_binding_equal(const struct companion_binding *a, const struct companion_binding *b) {
    return a->node == b->node && a->property == b->property && range_map_equal(&a->map, &b->map);
}
int companion_binding_compare(const struct companion_binding *a, const struct companion_binding *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->property > b->property) - (a->property < b->property);
    return order ? order : range_map_compare(&a->map, &b->map);
}
struct haptic_threshold haptic_threshold_clone(struct haptic_threshold x) {
    return x;
}
bool haptic_threshold_equal(struct haptic_threshold a, struct haptic_threshold b) {
    return a.value == b.value && a.kind == b.kind && a.hysteresis == b.hysteresis && a.direction == b.direction;
}
int haptic_threshold_compare(struct haptic_threshold a, struct haptic_threshold b) {
    int order = (a.value > b.value) - (a.value < b.value);
    if (!order) order = (a.kind > b.kind) - (a.kind < b.kind);
    if (!order) order = (a.hysteresis > b.hysteresis) - (a.hysteresis < b.hysteresis);
    return order ? order : (a.direction > b.direction) - (a.direction < b.direction);
}
struct haptic_cue haptic_cue_clone(struct haptic_cue x) {
    return x;
}
bool haptic_cue_equal(struct haptic_cue a, struct haptic_cue b) {
    return a.node == b.node && a.kind == b.kind;
}
int haptic_cue_compare(struct haptic_cue a, struct haptic_cue b) {
    int order = (a.node > b.node) - (a.node < b.node);
    return order ? order : (a.kind > b.kind) - (a.kind < b.kind);
}
struct program_id program_id_clone(struct program_id x) {
    return x;
}
bool program_id_equal(struct program_id a, struct program_id b) {
    return a.value == b.value;
}
int program_id_compare(struct program_id a, struct program_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct gesture_program_event gesture_program_event_clone(const struct gesture_program_event *x) {
    struct gesture_program_event copy = *x;
    switch (copy.kind) {
    case GESTURE_PROGRAM_EVENT_COMMIT:
        copy.commit = gesture_commit_clone(&copy.commit);
        break;
    default:
        break;
    }
    return copy;
}
bool gesture_program_event_equal(const struct gesture_program_event *a, const struct gesture_program_event *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GESTURE_PROGRAM_EVENT_LIFECYCLE:
        return program_id_equal(a->lifecycle.program_id, b->lifecycle.program_id) && a->lifecycle.node == b->lifecycle.node && a->lifecycle.property == b->lifecycle.property && a->lifecycle.kind == b->lifecycle.kind && motion_property_value_option_equal(a->lifecycle.committed_target, b->lifecycle.committed_target) && a->lifecycle.committed == b->lifecycle.committed && f64_x2_equal(&a->lifecycle.velocity, &b->lifecycle.velocity);
    case GESTURE_PROGRAM_EVENT_PRESENT:
        return program_id_equal(a->present.program_id, b->present.program_id) && a->present.node == b->present.node && a->present.property == b->present.property && motion_property_value_equal(&a->present.value, &b->present.value);
    case GESTURE_PROGRAM_EVENT_HAPTIC:
        return haptic_cue_equal(a->haptic, b->haptic);
    case GESTURE_PROGRAM_EVENT_COMMIT:
        return gesture_commit_equal(&a->commit, &b->commit);
    default:
        return true;
    }
}
int gesture_program_event_compare(const struct gesture_program_event *a, const struct gesture_program_event *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GESTURE_PROGRAM_EVENT_LIFECYCLE: {
        int order = program_id_compare(a->lifecycle.program_id, b->lifecycle.program_id);
        if (!order) order = (a->lifecycle.node > b->lifecycle.node) - (a->lifecycle.node < b->lifecycle.node);
        if (!order) order = (a->lifecycle.property > b->lifecycle.property) - (a->lifecycle.property < b->lifecycle.property);
        if (!order) order = (a->lifecycle.kind > b->lifecycle.kind) - (a->lifecycle.kind < b->lifecycle.kind);
        if (!order) order = motion_property_value_option_compare(a->lifecycle.committed_target, b->lifecycle.committed_target);
        if (!order) order = (a->lifecycle.committed > b->lifecycle.committed) - (a->lifecycle.committed < b->lifecycle.committed);
        return order ? order : f64_x2_compare(&a->lifecycle.velocity, &b->lifecycle.velocity);
    }
    case GESTURE_PROGRAM_EVENT_PRESENT: {
        int order = program_id_compare(a->present.program_id, b->present.program_id);
        if (!order) order = (a->present.node > b->present.node) - (a->present.node < b->present.node);
        if (!order) order = (a->present.property > b->present.property) - (a->present.property < b->present.property);
        return order ? order : motion_property_value_compare(&a->present.value, &b->present.value);
    }
    case GESTURE_PROGRAM_EVENT_HAPTIC: {
        return haptic_cue_compare(a->haptic, b->haptic);
    }
    case GESTURE_PROGRAM_EVENT_COMMIT: {
        return gesture_commit_compare(&a->commit, &b->commit);
    }
    default:
        return 0;
    }
}
struct hold_outcome hold_outcome_clone(const struct hold_outcome *x) {
    return *x;
}
bool hold_outcome_equal(const struct hold_outcome *a, const struct hold_outcome *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case HOLD_OUTCOME_LANDED:
        return f64_x4_option_equal(a->landed, b->landed);
    default:
        return true;
    }
}
int hold_outcome_compare(const struct hold_outcome *a, const struct hold_outcome *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case HOLD_OUTCOME_LANDED: {
        return f64_x4_option_compare(a->landed, b->landed);
    }
    default:
        return 0;
    }
}
struct reorder_viewport reorder_viewport_clone(const struct reorder_viewport *x) {
    return *x;
}
bool reorder_viewport_equal(const struct reorder_viewport *a, const struct reorder_viewport *b) {
    return a->document_x == b->document_x && a->top_clip == b->top_clip && f64_x2_equal(&a->origin, &b->origin) && f64_x2_equal(&a->size, &b->size) && a->offset == b->offset && a->maximum == b->maximum && a->extent == b->extent;
}
int reorder_viewport_compare(const struct reorder_viewport *a, const struct reorder_viewport *b) {
    int order = (a->document_x > b->document_x) - (a->document_x < b->document_x);
    if (!order) order = (a->top_clip > b->top_clip) - (a->top_clip < b->top_clip);
    if (!order) order = f64_x2_compare(&a->origin, &b->origin);
    if (!order) order = f64_x2_compare(&a->size, &b->size);
    if (!order) order = (a->offset > b->offset) - (a->offset < b->offset);
    if (!order) order = (a->maximum > b->maximum) - (a->maximum < b->maximum);
    return order ? order : (a->extent > b->extent) - (a->extent < b->extent);
}
struct reorder_slot_list reorder_slot_list_clone(struct reorder_slot_list x) {
    struct reorder_slot_list copy = COPY(x);
    return copy;
}
bool reorder_slot_list_equal(struct reorder_slot_list a, struct reorder_slot_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(reorder_slot_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int reorder_slot_list_compare(struct reorder_slot_list a, struct reorder_slot_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = reorder_slot_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct reorder_list_desc reorder_list_desc_clone(const struct reorder_list_desc *x) {
    struct reorder_list_desc copy = *x;
    copy.slots = reorder_slot_list_clone(copy.slots);
#if MOTION_TILES && (!EXACT_CORE_PRODUCT || EXACT_TILE_REORDER)
    copy.tiles = f64_x2_list_clone(copy.tiles);
#endif
    return copy;
}
bool reorder_list_desc_equal(const struct reorder_list_desc *a, const struct reorder_list_desc *b) {
    return a->list_node == b->list_node
        && slice_equal(a->list_id, b->list_id)
        && slice_option_equal(a->group, b->group)
        && a->document_x == b->document_x
        && a->top_clip == b->top_clip
        && f64_x2_equal(&a->viewport_origin, &b->viewport_origin)
        && f64_x2_equal(&a->viewport_size, &b->viewport_size)
        && a->scroll_y == b->scroll_y
        && a->max_scroll_y == b->max_scroll_y
        && a->content_extent == b->content_extent
        && a->total_count == b->total_count
        && a->first_y == b->first_y
        && a->several == b->several
        && reorder_slot_list_equal(a->slots, b->slots)
#if MOTION_TILES && (!EXACT_CORE_PRODUCT || EXACT_TILE_REORDER)
        && f64_x2_list_equal(a->tiles, b->tiles)
#endif
        ;
}
int reorder_list_desc_compare(const struct reorder_list_desc *a, const struct reorder_list_desc *b) {
    int order = 0;
    if (!order) order = (a->list_node > b->list_node) - (a->list_node < b->list_node);
    if (!order) order = slice_compare(a->list_id, b->list_id);
    if (!order) order = slice_option_compare(a->group, b->group);
    if (!order) order = (a->document_x > b->document_x) - (a->document_x < b->document_x);
    if (!order) order = (a->top_clip > b->top_clip) - (a->top_clip < b->top_clip);
    if (!order) order = f64_x2_compare(&a->viewport_origin, &b->viewport_origin);
    if (!order) order = f64_x2_compare(&a->viewport_size, &b->viewport_size);
    if (!order) order = (a->scroll_y > b->scroll_y) - (a->scroll_y < b->scroll_y);
    if (!order) order = (a->max_scroll_y > b->max_scroll_y) - (a->max_scroll_y < b->max_scroll_y);
    if (!order) order = (a->content_extent > b->content_extent) - (a->content_extent < b->content_extent);
    if (!order) order = (a->total_count > b->total_count) - (a->total_count < b->total_count);
    if (!order) order = (a->first_y > b->first_y) - (a->first_y < b->first_y);
    if (!order) order = (a->several > b->several) - (a->several < b->several);
    if (!order) order = reorder_slot_list_compare(a->slots, b->slots);
#if MOTION_TILES && (!EXACT_CORE_PRODUCT || EXACT_TILE_REORDER)
    if (!order) order = f64_x2_list_compare(a->tiles, b->tiles);
#endif
    return order;
}
struct neighbor neighbor_clone(const struct neighbor *x) {
    return *x;
}
bool neighbor_equal(const struct neighbor *a, const struct neighbor *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case NEIGHBOR_KEY:
        return slice_equal(a->key, b->key);
    default:
        return true;
    }
}
int neighbor_compare(const struct neighbor *a, const struct neighbor *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case NEIGHBOR_KEY: {
        return slice_compare(a->key, b->key);
    }
    default:
        return 0;
    }
}
struct reorder_slot reorder_slot_clone(const struct reorder_slot *x) {
    return *x;
}
bool reorder_slot_equal(const struct reorder_slot *a, const struct reorder_slot *b) {
    return a->row_node == b->row_node && a->logical_index == b->logical_index && slice_equal(a->key, b->key) && a->y == b->y && a->height == b->height && a->selected == b->selected;
}
int reorder_slot_compare(const struct reorder_slot *a, const struct reorder_slot *b) {
    int order = (a->row_node > b->row_node) - (a->row_node < b->row_node);
    if (!order) order = (a->logical_index > b->logical_index) - (a->logical_index < b->logical_index);
    if (!order) order = slice_compare(a->key, b->key);
    if (!order) order = (a->y > b->y) - (a->y < b->y);
    if (!order) order = (a->height > b->height) - (a->height < b->height);
    return order ? order : (a->selected > b->selected) - (a->selected < b->selected);
}
struct reorder_handle_desc reorder_handle_desc_clone(const struct reorder_handle_desc *x) {
    return *x;
}
bool reorder_handle_desc_equal(const struct reorder_handle_desc *a, const struct reorder_handle_desc *b) {
    return a->handle_node == b->handle_node && a->row_node == b->row_node && a->list_node == b->list_node && a->disabled == b->disabled;
}
int reorder_handle_desc_compare(const struct reorder_handle_desc *a, const struct reorder_handle_desc *b) {
    int order = (a->handle_node > b->handle_node) - (a->handle_node < b->handle_node);
    if (!order) order = (a->row_node > b->row_node) - (a->row_node < b->row_node);
    if (!order) order = (a->list_node > b->list_node) - (a->list_node < b->list_node);
    return order ? order : (a->disabled > b->disabled) - (a->disabled < b->disabled);
}
struct lifted_visual lifted_visual_clone(const struct lifted_visual *x) {
    return *x;
}
bool lifted_visual_equal(const struct lifted_visual *a, const struct lifted_visual *b) {
    return a->origin_row_node == b->origin_row_node && a->origin_list_node == b->origin_list_node && slice_equal(a->item_key, b->item_key) && f64_x4_equal(&a->origin_rect, &b->origin_rect) && a->dx == b->dx && a->dy == b->dy && a->scale == b->scale && a->elevation == b->elevation && a->opacity == b->opacity && u64_option_equal(a->hidden_row_node, b->hidden_row_node) && a->target_list_node == b->target_list_node && slice_option_equal(a->target_before_key, b->target_before_key) && a->settling == b->settling;
}
int lifted_visual_compare(const struct lifted_visual *a, const struct lifted_visual *b) {
    int order = (a->origin_row_node > b->origin_row_node) - (a->origin_row_node < b->origin_row_node);
    if (!order) order = (a->origin_list_node > b->origin_list_node) - (a->origin_list_node < b->origin_list_node);
    if (!order) order = slice_compare(a->item_key, b->item_key);
    if (!order) order = f64_x4_compare(&a->origin_rect, &b->origin_rect);
    if (!order) order = (a->dx > b->dx) - (a->dx < b->dx);
    if (!order) order = (a->dy > b->dy) - (a->dy < b->dy);
    if (!order) order = (a->scale > b->scale) - (a->scale < b->scale);
    if (!order) order = (a->elevation > b->elevation) - (a->elevation < b->elevation);
    if (!order) order = (a->opacity > b->opacity) - (a->opacity < b->opacity);
    if (!order) order = u64_option_compare(a->hidden_row_node, b->hidden_row_node);
    if (!order) order = (a->target_list_node > b->target_list_node) - (a->target_list_node < b->target_list_node);
    if (!order) order = slice_option_compare(a->target_before_key, b->target_before_key);
    return order ? order : (a->settling > b->settling) - (a->settling < b->settling);
}
struct auto_scroll_hint auto_scroll_hint_clone(struct auto_scroll_hint x) {
    return x;
}
bool auto_scroll_hint_equal(struct auto_scroll_hint a, struct auto_scroll_hint b) {
    return a.list_node == b.list_node && a.axis == b.axis && a.velocity_dp_s == b.velocity_dp_s;
}
int auto_scroll_hint_compare(struct auto_scroll_hint a, struct auto_scroll_hint b) {
    int order = (a.list_node > b.list_node) - (a.list_node < b.list_node);
    if (!order) order = (a.axis > b.axis) - (a.axis < b.axis);
    return order ? order : (a.velocity_dp_s > b.velocity_dp_s) - (a.velocity_dp_s < b.velocity_dp_s);
}
struct reorder_step_action reorder_step_action_clone(struct reorder_step_action x) {
    return x;
}
bool reorder_step_action_equal(struct reorder_step_action a, struct reorder_step_action b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case REORDER_STEP_ACTION_MOVE_TO_LIST:
        return a.move_to_list == b.move_to_list;
    default:
        return true;
    }
}
int reorder_step_action_compare(struct reorder_step_action a, struct reorder_step_action b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case REORDER_STEP_ACTION_MOVE_TO_LIST: {
        return (a.move_to_list > b.move_to_list) - (a.move_to_list < b.move_to_list);
    }
    default:
        return 0;
    }
}
struct reorder_available_actions reorder_available_actions_clone(const struct reorder_available_actions *x) {
    struct reorder_available_actions copy = *x;
    copy.target_lists = u64_slice_pair_list_clone(copy.target_lists);
    return copy;
}
bool reorder_available_actions_equal(const struct reorder_available_actions *a, const struct reorder_available_actions *b) {
    return a->can_move_up == b->can_move_up && a->can_move_down == b->can_move_down && u64_slice_pair_list_equal(a->target_lists, b->target_lists);
}
int reorder_available_actions_compare(const struct reorder_available_actions *a, const struct reorder_available_actions *b) {
    int order = (a->can_move_up > b->can_move_up) - (a->can_move_up < b->can_move_up);
    if (!order) order = (a->can_move_down > b->can_move_down) - (a->can_move_down < b->can_move_down);
    return order ? order : u64_slice_pair_list_compare(a->target_lists, b->target_lists);
}
struct armed_state armed_state_clone(const struct armed_state *x) {
    return *x;
}
bool armed_state_equal(const struct armed_state *a, const struct armed_state *b) {
    return a->row_x == b->row_x && a->handle_node == b->handle_node && a->pointer_id == b->pointer_id && f64_x2_equal(&a->grab, &b->grab) && a->origin_list_node == b->origin_list_node && slice_equal(a->origin_list_id, b->origin_list_id) && a->origin_row_node == b->origin_row_node && slice_equal(a->origin_key, b->origin_key) && a->origin_index == b->origin_index && a->origin_height == b->origin_height && f64_x4_equal(&a->origin_rect, &b->origin_rect) && slice_option_equal(a->group, b->group) && slice_option_equal(a->next_key, b->next_key);
}
int armed_state_compare(const struct armed_state *a, const struct armed_state *b) {
    int order = (a->row_x > b->row_x) - (a->row_x < b->row_x);
    if (!order) order = (a->handle_node > b->handle_node) - (a->handle_node < b->handle_node);
    if (!order) order = (a->pointer_id > b->pointer_id) - (a->pointer_id < b->pointer_id);
    if (!order) order = f64_x2_compare(&a->grab, &b->grab);
    if (!order) order = (a->origin_list_node > b->origin_list_node) - (a->origin_list_node < b->origin_list_node);
    if (!order) order = slice_compare(a->origin_list_id, b->origin_list_id);
    if (!order) order = (a->origin_row_node > b->origin_row_node) - (a->origin_row_node < b->origin_row_node);
    if (!order) order = slice_compare(a->origin_key, b->origin_key);
    if (!order) order = (a->origin_index > b->origin_index) - (a->origin_index < b->origin_index);
    if (!order) order = (a->origin_height > b->origin_height) - (a->origin_height < b->origin_height);
    if (!order) order = f64_x4_compare(&a->origin_rect, &b->origin_rect);
    if (!order) order = slice_option_compare(a->group, b->group);
    return order ? order : slice_option_compare(a->next_key, b->next_key);
}
struct neighbor_x2 neighbor_x2_clone(const struct neighbor_x2 *x) {
    return *x;
}
bool neighbor_x2_equal(const struct neighbor_x2 *a, const struct neighbor_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(neighbor_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int neighbor_x2_compare(const struct neighbor_x2 *a, const struct neighbor_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = neighbor_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct companion_list companion_list_clone(struct companion_list x) {
    struct companion_list copy = COPY(x);
    return copy;
}
bool companion_list_equal(struct companion_list a, struct companion_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(companion_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int companion_list_compare(struct companion_list a, struct companion_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = companion_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct active_drag active_drag_clone(const struct active_drag *x) {
    struct active_drag copy = *x;
    copy.companions = companion_list_clone(copy.companions);
    return copy;
}
bool active_drag_equal(const struct active_drag *a, const struct active_drag *b) {
    return u32_option_equal(a->pointer_id, b->pointer_id) && f64_x2_equal(&a->grab, &b->grab) && f64_x2_equal(&a->pointer, &b->pointer) && a->origin_list_node == b->origin_list_node && slice_equal(a->origin_list_id, b->origin_list_id) && a->origin_row_node == b->origin_row_node && slice_equal(a->origin_key, b->origin_key) && a->origin_index == b->origin_index && a->origin_height == b->origin_height && f64_x4_equal(&a->origin_rect, &b->origin_rect) && slice_option_equal(a->group, b->group) && neighbor_x2_equal(&a->before_drop, &b->before_drop) && a->row_x == b->row_x && a->target_list_node == b->target_list_node && a->gap_resolved == b->gap_resolved && slice_option_equal(a->target_before_key, b->target_before_key) && a->dx == b->dx && a->dy == b->dy && f64_f64_f64_triple_x7_equal(&a->samples, &b->samples) && a->samples_len == b->samples_len && f64_option_equal(a->hold_deadline_s, b->hold_deadline_s) && a->settling == b->settling && a->key_mode == b->key_mode && a->fading_out == b->fading_out && a->whole == b->whole && companion_list_equal(a->companions, b->companions) && a->joined == b->joined;
}
int active_drag_compare(const struct active_drag *a, const struct active_drag *b) {
    int order = u32_option_compare(a->pointer_id, b->pointer_id);
    if (!order) order = f64_x2_compare(&a->grab, &b->grab);
    if (!order) order = f64_x2_compare(&a->pointer, &b->pointer);
    if (!order) order = (a->origin_list_node > b->origin_list_node) - (a->origin_list_node < b->origin_list_node);
    if (!order) order = slice_compare(a->origin_list_id, b->origin_list_id);
    if (!order) order = (a->origin_row_node > b->origin_row_node) - (a->origin_row_node < b->origin_row_node);
    if (!order) order = slice_compare(a->origin_key, b->origin_key);
    if (!order) order = (a->origin_index > b->origin_index) - (a->origin_index < b->origin_index);
    if (!order) order = (a->origin_height > b->origin_height) - (a->origin_height < b->origin_height);
    if (!order) order = f64_x4_compare(&a->origin_rect, &b->origin_rect);
    if (!order) order = slice_option_compare(a->group, b->group);
    if (!order) order = neighbor_x2_compare(&a->before_drop, &b->before_drop);
    if (!order) order = (a->row_x > b->row_x) - (a->row_x < b->row_x);
    if (!order) order = (a->target_list_node > b->target_list_node) - (a->target_list_node < b->target_list_node);
    if (!order) order = (a->gap_resolved > b->gap_resolved) - (a->gap_resolved < b->gap_resolved);
    if (!order) order = slice_option_compare(a->target_before_key, b->target_before_key);
    if (!order) order = (a->dx > b->dx) - (a->dx < b->dx);
    if (!order) order = (a->dy > b->dy) - (a->dy < b->dy);
    if (!order) order = f64_f64_f64_triple_x7_compare(&a->samples, &b->samples);
    if (!order) order = (a->samples_len > b->samples_len) - (a->samples_len < b->samples_len);
    if (!order) order = f64_option_compare(a->hold_deadline_s, b->hold_deadline_s);
    if (!order) order = (a->settling > b->settling) - (a->settling < b->settling);
    if (!order) order = (a->key_mode > b->key_mode) - (a->key_mode < b->key_mode);
    if (!order) order = (a->fading_out > b->fading_out) - (a->fading_out < b->fading_out);
    if (!order) order = (a->whole > b->whole) - (a->whole < b->whole);
    if (!order) order = companion_list_compare(a->companions, b->companions);
    return order ? order : (a->joined > b->joined) - (a->joined < b->joined);
}
struct companion companion_clone(const struct companion *x) {
    return *x;
}
bool companion_equal(const struct companion *a, const struct companion *b) {
    return a->id == b->id && slice_equal(a->key, b->key) && a->index == b->index && a->height == b->height && a->place == b->place;
}
int companion_compare(const struct companion *a, const struct companion *b) {
    int order = (a->id > b->id) - (a->id < b->id);
    if (!order) order = slice_compare(a->key, b->key);
    if (!order) order = (a->index > b->index) - (a->index < b->index);
    if (!order) order = (a->height > b->height) - (a->height < b->height);
    return order ? order : (a->place > b->place) - (a->place < b->place);
}
struct u64_reorder_list_desc_map u64_reorder_list_desc_map_clone(struct u64_reorder_list_desc_map x) {
    struct u64_reorder_list_desc_map copy = COPY(x);
    EACH (item, copy) {
        item->value = reorder_list_desc_clone(&item->value);
    }
    return copy;
}
bool u64_reorder_list_desc_map_equal(struct u64_reorder_list_desc_map a, struct u64_reorder_list_desc_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && reorder_list_desc_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_reorder_list_desc_map_compare(struct u64_reorder_list_desc_map a, struct u64_reorder_list_desc_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = reorder_list_desc_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_reorder_handle_desc_map u64_reorder_handle_desc_map_clone(struct u64_reorder_handle_desc_map x) {
    struct u64_reorder_handle_desc_map copy = COPY(x);
    return copy;
}
bool u64_reorder_handle_desc_map_equal(struct u64_reorder_handle_desc_map a, struct u64_reorder_handle_desc_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && reorder_handle_desc_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_reorder_handle_desc_map_compare(struct u64_reorder_handle_desc_map a, struct u64_reorder_handle_desc_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = reorder_handle_desc_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct armed_state_option armed_state_option_clone(struct armed_state_option x) {
    return x;
}
bool armed_state_option_equal(struct armed_state_option a, struct armed_state_option b) {
    return a.some == b.some && (!a.some || armed_state_equal(&a.value, &b.value));
}
int armed_state_option_compare(struct armed_state_option a, struct armed_state_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return armed_state_compare(&a.value, &b.value);
}
struct active_drag_option active_drag_option_clone(struct active_drag_option x) {
    struct active_drag_option copy = x;
    if (copy.some) copy.value = active_drag_clone(&copy.value);
    return copy;
}
bool active_drag_option_equal(struct active_drag_option a, struct active_drag_option b) {
    return a.some == b.some && (!a.some || active_drag_equal(&a.value, &b.value));
}
int active_drag_option_compare(struct active_drag_option a, struct active_drag_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return active_drag_compare(&a.value, &b.value);
}
struct u64_shift_map u64_shift_map_clone(struct u64_shift_map x) {
    struct u64_shift_map copy = COPY(x);
    return copy;
}
bool u64_shift_map_equal(struct u64_shift_map a, struct u64_shift_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && shift_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u64_shift_map_compare(struct u64_shift_map a, struct u64_shift_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = shift_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct reorder_session reorder_session_clone(const struct reorder_session *x) {
    struct reorder_session copy = *x;
    copy.lists = u64_reorder_list_desc_map_clone(copy.lists);
    copy.list_order = u64_list_clone(copy.list_order);
    copy.handles = u64_reorder_handle_desc_map_clone(copy.handles);
    copy.active = active_drag_option_clone(copy.active);
    copy.displaced_targets = u64_shift_map_clone(copy.displaced_targets);
    copy.seeded_siblings = u64_set_clone(copy.seeded_siblings);
    return copy;
}
bool reorder_session_equal(const struct reorder_session *a, const struct reorder_session *b) {
    return u64_reorder_list_desc_map_equal(a->lists, b->lists) && u64_list_equal(a->list_order, b->list_order) && u64_reorder_handle_desc_map_equal(a->handles, b->handles) && armed_state_option_equal(a->armed, b->armed) && active_drag_option_equal(a->active, b->active) && u64_shift_map_equal(a->displaced_targets, b->displaced_targets) && u64_set_equal(a->seeded_siblings, b->seeded_siblings);
}
int reorder_session_compare(const struct reorder_session *a, const struct reorder_session *b) {
    int order = u64_reorder_list_desc_map_compare(a->lists, b->lists);
    if (!order) order = u64_list_compare(a->list_order, b->list_order);
    if (!order) order = u64_reorder_handle_desc_map_compare(a->handles, b->handles);
    if (!order) order = armed_state_option_compare(a->armed, b->armed);
    if (!order) order = active_drag_option_compare(a->active, b->active);
    if (!order) order = u64_shift_map_compare(a->displaced_targets, b->displaced_targets);
    return order ? order : u64_set_compare(a->seeded_siblings, b->seeded_siblings);
}
struct shift shift_clone(struct shift x) {
    return x;
}
bool shift_equal(struct shift a, struct shift b) {
    return true
#if MOTION_TILES && (!EXACT_CORE_PRODUCT || EXACT_TILE_REORDER)
        && a.x == b.x
#endif
        && a.y == b.y;
}
int shift_compare(struct shift a, struct shift b) {
    int order = 0;
#if MOTION_TILES && (!EXACT_CORE_PRODUCT || EXACT_TILE_REORDER)
    if (!order) order = (a.x > b.x) - (a.x < b.x);
#endif
    if (!order) order = (a.y > b.y) - (a.y < b.y);
    return order;
}
struct haptic_side_x16 haptic_side_x16_clone(const struct haptic_side_x16 *x) {
    return *x;
}
bool haptic_side_x16_equal(const struct haptic_side_x16 *a, const struct haptic_side_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int haptic_side_x16_compare(const struct haptic_side_x16 *a, const struct haptic_side_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct schmitt_tracker schmitt_tracker_clone(const struct schmitt_tracker *x) {
    return *x;
}
bool schmitt_tracker_equal(const struct schmitt_tracker *a, const struct schmitt_tracker *b) {
    return haptic_side_x16_equal(&a->sides, &b->sides);
}
int schmitt_tracker_compare(const struct schmitt_tracker *a, const struct schmitt_tracker *b) {
    return haptic_side_x16_compare(&a->sides, &b->sides);
}
struct active_single active_single_clone(const struct active_single *x) {
    return *x;
}
bool active_single_equal(const struct active_single *a, const struct active_single *b) {
    return hold_token_equal(a->token, b->token) && motion_property_value_equal(&a->caught_value, &b->caught_value) && a->caught_scalar == b->caught_scalar && a->origin_scalar == b->origin_scalar && f64_x2_equal(&a->began_input, &b->began_input) && a->last_presented_scalar == b->last_presented_scalar && a->dyn_clamp_min == b->dyn_clamp_min && a->dyn_clamp_max == b->dyn_clamp_max && schmitt_tracker_equal(&a->haptics, &b->haptics);
}
int active_single_compare(const struct active_single *a, const struct active_single *b) {
    int order = hold_token_compare(a->token, b->token);
    if (!order) order = motion_property_value_compare(&a->caught_value, &b->caught_value);
    if (!order) order = (a->caught_scalar > b->caught_scalar) - (a->caught_scalar < b->caught_scalar);
    if (!order) order = (a->origin_scalar > b->origin_scalar) - (a->origin_scalar < b->origin_scalar);
    if (!order) order = f64_x2_compare(&a->began_input, &b->began_input);
    if (!order) order = (a->last_presented_scalar > b->last_presented_scalar) - (a->last_presented_scalar < b->last_presented_scalar);
    if (!order) order = (a->dyn_clamp_min > b->dyn_clamp_min) - (a->dyn_clamp_min < b->dyn_clamp_min);
    if (!order) order = (a->dyn_clamp_max > b->dyn_clamp_max) - (a->dyn_clamp_max < b->dyn_clamp_max);
    return order ? order : schmitt_tracker_compare(&a->haptics, &b->haptics);
}
struct hold_token_option hold_token_option_clone(struct hold_token_option x) {
    return x;
}
bool hold_token_option_equal(struct hold_token_option a, struct hold_token_option b) {
    return a.some == b.some && (!a.some || hold_token_equal(a.value, b.value));
}
int hold_token_option_compare(struct hold_token_option a, struct hold_token_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return hold_token_compare(a.value, b.value);
}
struct active_transform active_transform_clone(const struct active_transform *x) {
    return *x;
}
bool active_transform_equal(const struct active_transform *a, const struct active_transform *b) {
    return transform_hold_equal(&a->pair, &b->pair) && hold_token_option_equal(a->rotate_token, b->rotate_token) && motion_property_value_equal(&a->caught_translate, &b->caught_translate) && f64_x2_equal(&a->anchor_focal, &b->anchor_focal) && f64_x2_equal(&a->last_pan_tr, &b->last_pan_tr) && a->last_pinch_scale == b->last_pinch_scale && a->last_rotate_rad == b->last_rotate_rad && a->pan_active == b->pan_active && a->pinch_active == b->pinch_active && a->rotate_active == b->rotate_active && f64_x2_equal(&a->cur_translate, &b->cur_translate) && a->cur_scale == b->cur_scale && a->cur_rotate_deg == b->cur_rotate_deg;
}
int active_transform_compare(const struct active_transform *a, const struct active_transform *b) {
    int order = transform_hold_compare(&a->pair, &b->pair);
    if (!order) order = hold_token_option_compare(a->rotate_token, b->rotate_token);
    if (!order) order = motion_property_value_compare(&a->caught_translate, &b->caught_translate);
    if (!order) order = f64_x2_compare(&a->anchor_focal, &b->anchor_focal);
    if (!order) order = f64_x2_compare(&a->last_pan_tr, &b->last_pan_tr);
    if (!order) order = (a->last_pinch_scale > b->last_pinch_scale) - (a->last_pinch_scale < b->last_pinch_scale);
    if (!order) order = (a->last_rotate_rad > b->last_rotate_rad) - (a->last_rotate_rad < b->last_rotate_rad);
    if (!order) order = (a->pan_active > b->pan_active) - (a->pan_active < b->pan_active);
    if (!order) order = (a->pinch_active > b->pinch_active) - (a->pinch_active < b->pinch_active);
    if (!order) order = (a->rotate_active > b->rotate_active) - (a->rotate_active < b->rotate_active);
    if (!order) order = f64_x2_compare(&a->cur_translate, &b->cur_translate);
    if (!order) order = (a->cur_scale > b->cur_scale) - (a->cur_scale < b->cur_scale);
    return order ? order : (a->cur_rotate_deg > b->cur_rotate_deg) - (a->cur_rotate_deg < b->cur_rotate_deg);
}
struct active_single_option active_single_option_clone(struct active_single_option x) {
    return x;
}
bool active_single_option_equal(struct active_single_option a, struct active_single_option b) {
    return a.some == b.some && (!a.some || active_single_equal(&a.value, &b.value));
}
int active_single_option_compare(struct active_single_option a, struct active_single_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return active_single_compare(&a.value, &b.value);
}
struct gesture_id_option gesture_id_option_clone(struct gesture_id_option x) {
    return x;
}
bool gesture_id_option_equal(struct gesture_id_option a, struct gesture_id_option b) {
    return a.some == b.some && (!a.some || gesture_id_equal(a.value, b.value));
}
int gesture_id_option_compare(struct gesture_id_option a, struct gesture_id_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return gesture_id_compare(a.value, b.value);
}
struct active_transform_option active_transform_option_clone(struct active_transform_option x) {
    return x;
}
bool active_transform_option_equal(struct active_transform_option a, struct active_transform_option b) {
    return a.some == b.some && (!a.some || active_transform_equal(&a.value, &b.value));
}
int active_transform_option_compare(struct active_transform_option a, struct active_transform_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return active_transform_compare(&a.value, &b.value);
}
struct hold_start_option hold_start_option_clone(struct hold_start_option x) {
    return x;
}
bool hold_start_option_equal(struct hold_start_option a, struct hold_start_option b) {
    return a.some == b.some && (!a.some || hold_start_equal(&a.value, &b.value));
}
int hold_start_option_compare(struct hold_start_option a, struct hold_start_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return hold_start_compare(&a.value, &b.value);
}
struct registered_program registered_program_clone(const struct registered_program *x) {
    struct registered_program copy = *x;
    switch (copy.kind) {
    case REGISTERED_PROGRAM_SINGLE:
        copy.single.program = single_program_clone(&copy.single.program);
        break;
    default:
        break;
    }
    return copy;
}
bool registered_program_equal(const struct registered_program *a, const struct registered_program *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case REGISTERED_PROGRAM_SINGLE:
        return program_id_equal(a->single.id, b->single.id) && gesture_id_equal(a->single.gesture_id, b->single.gesture_id) && single_program_equal(&a->single.program, &b->single.program) && active_single_option_equal(a->single.active, b->single.active);
    case REGISTERED_PROGRAM_TRANSFORM_PAIR:
        return program_id_equal(a->transform_pair.id, b->transform_pair.id) && gesture_id_equal(a->transform_pair.pan_id, b->transform_pair.pan_id) && gesture_id_equal(a->transform_pair.pinch_id, b->transform_pair.pinch_id) && gesture_id_option_equal(a->transform_pair.rotate_id, b->transform_pair.rotate_id) && transform_program_equal(&a->transform_pair.program, &b->transform_pair.program) && active_transform_option_equal(a->transform_pair.active, b->transform_pair.active);
    case REGISTERED_PROGRAM_RECOGNIZER:
        return program_id_equal(a->recognizer.id, b->recognizer.id) && gesture_id_equal(a->recognizer.gesture_id, b->recognizer.gesture_id) && a->recognizer.node == b->recognizer.node && a->recognizer.clause == b->recognizer.clause && hold_start_option_equal(a->recognizer.active, b->recognizer.active) && a->recognizer.release_only == b->recognizer.release_only;
    default:
        return true;
    }
}
int registered_program_compare(const struct registered_program *a, const struct registered_program *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case REGISTERED_PROGRAM_SINGLE: {
        int order = program_id_compare(a->single.id, b->single.id);
        if (!order) order = gesture_id_compare(a->single.gesture_id, b->single.gesture_id);
        if (!order) order = single_program_compare(&a->single.program, &b->single.program);
        return order ? order : active_single_option_compare(a->single.active, b->single.active);
    }
    case REGISTERED_PROGRAM_TRANSFORM_PAIR: {
        int order = program_id_compare(a->transform_pair.id, b->transform_pair.id);
        if (!order) order = gesture_id_compare(a->transform_pair.pan_id, b->transform_pair.pan_id);
        if (!order) order = gesture_id_compare(a->transform_pair.pinch_id, b->transform_pair.pinch_id);
        if (!order) order = gesture_id_option_compare(a->transform_pair.rotate_id, b->transform_pair.rotate_id);
        if (!order) order = transform_program_compare(&a->transform_pair.program, &b->transform_pair.program);
        return order ? order : active_transform_option_compare(a->transform_pair.active, b->transform_pair.active);
    }
    case REGISTERED_PROGRAM_RECOGNIZER: {
        int order = program_id_compare(a->recognizer.id, b->recognizer.id);
        if (!order) order = gesture_id_compare(a->recognizer.gesture_id, b->recognizer.gesture_id);
        if (!order) order = (a->recognizer.node > b->recognizer.node) - (a->recognizer.node < b->recognizer.node);
        if (!order) order = (a->recognizer.clause > b->recognizer.clause) - (a->recognizer.clause < b->recognizer.clause);
        if (!order) order = hold_start_option_compare(a->recognizer.active, b->recognizer.active);
        return order ? order : (a->recognizer.release_only > b->recognizer.release_only) - (a->recognizer.release_only < b->recognizer.release_only);
    }
    default:
        return 0;
    }
}
struct program_id_registered_program_map program_id_registered_program_map_clone(struct program_id_registered_program_map x) {
    struct program_id_registered_program_map copy = COPY(x);
    EACH (item, copy) {
        item->value = registered_program_clone(&item->value);
    }
    return copy;
}
bool program_id_registered_program_map_equal(struct program_id_registered_program_map a, struct program_id_registered_program_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(program_id_equal(a.at[i].key, b.at[i].key) && registered_program_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int program_id_registered_program_map_compare(struct program_id_registered_program_map a, struct program_id_registered_program_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = program_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = registered_program_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct gesture_id_program_id_map gesture_id_program_id_map_clone(struct gesture_id_program_id_map x) {
    struct gesture_id_program_id_map copy = COPY(x);
    return copy;
}
bool gesture_id_program_id_map_equal(struct gesture_id_program_id_map a, struct gesture_id_program_id_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(gesture_id_equal(a.at[i].key, b.at[i].key) && program_id_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int gesture_id_program_id_map_compare(struct gesture_id_program_id_map a, struct gesture_id_program_id_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = gesture_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = program_id_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct platform_feel platform_feel_clone(const struct platform_feel *x) {
    return *x;
}
bool platform_feel_equal(const struct platform_feel *a, const struct platform_feel *b) {
    return a->slop == b->slop && a->deceleration_tau_s == b->deceleration_tau_s && spring_config_equal(a->spring, b->spring);
}
int platform_feel_compare(const struct platform_feel *a, const struct platform_feel *b) {
    int order = (a->slop > b->slop) - (a->slop < b->slop);
    if (!order) order = (a->deceleration_tau_s > b->deceleration_tau_s) - (a->deceleration_tau_s < b->deceleration_tau_s);
    return order ? order : spring_config_compare(a->spring, b->spring);
}
struct platform_feel_option platform_feel_option_clone(struct platform_feel_option x) {
    return x;
}
bool platform_feel_option_equal(struct platform_feel_option a, struct platform_feel_option b) {
    return a.some == b.some && (!a.some || platform_feel_equal(&a.value, &b.value));
}
int platform_feel_option_compare(struct platform_feel_option a, struct platform_feel_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return platform_feel_compare(&a.value, &b.value);
}
struct gesture_runtime gesture_runtime_clone(const struct gesture_runtime *x) {
    struct gesture_runtime copy = *x;
    copy.arena = gesture_arena_clone(&copy.arena);
    copy.programs = program_id_registered_program_map_clone(copy.programs);
    copy.by_gesture = gesture_id_program_id_map_clone(copy.by_gesture);
    copy.reorder = reorder_session_clone(&copy.reorder);
    return copy;
}
bool gesture_runtime_equal(const struct gesture_runtime *a, const struct gesture_runtime *b) {
    return gesture_arena_equal(&a->arena, &b->arena) && a->next_program_id == b->next_program_id && program_id_registered_program_map_equal(a->programs, b->programs) && gesture_id_program_id_map_equal(a->by_gesture, b->by_gesture) && platform_feel_option_equal(a->feel, b->feel) && reorder_session_equal(&a->reorder, &b->reorder);
}
int gesture_runtime_compare(const struct gesture_runtime *a, const struct gesture_runtime *b) {
    int order = gesture_arena_compare(&a->arena, &b->arena);
    if (!order) order = (a->next_program_id > b->next_program_id) - (a->next_program_id < b->next_program_id);
    if (!order) order = program_id_registered_program_map_compare(a->programs, b->programs);
    if (!order) order = gesture_id_program_id_map_compare(a->by_gesture, b->by_gesture);
    if (!order) order = platform_feel_option_compare(a->feel, b->feel);
    return order ? order : reorder_session_compare(&a->reorder, &b->reorder);
}
struct gesture_error gesture_error_clone(const struct gesture_error *x) {
    return *x;
}
bool gesture_error_equal(const struct gesture_error *a, const struct gesture_error *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GESTURE_ERROR_INVALID_SAMPLE:
        return slice_equal(a->invalid_sample, b->invalid_sample);
    case GESTURE_ERROR_INVALID_SPEC:
        return slice_equal(a->invalid_spec, b->invalid_spec);
    case GESTURE_ERROR_CONFLICTING_RELATION:
        return slice_equal(a->conflicting_relation, b->conflicting_relation);
    case GESTURE_ERROR_UNOBSERVED_SLOT:
        return a->unobserved_slot.node == b->unobserved_slot.node && a->unobserved_slot.property == b->unobserved_slot.property;
    case GESTURE_ERROR_ENGINE_REFUSED:
        return engine_error_equal(&a->engine_refused, &b->engine_refused);
    default:
        return true;
    }
}
int gesture_error_compare(const struct gesture_error *a, const struct gesture_error *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GESTURE_ERROR_INVALID_SAMPLE: {
        return slice_compare(a->invalid_sample, b->invalid_sample);
    }
    case GESTURE_ERROR_INVALID_SPEC: {
        return slice_compare(a->invalid_spec, b->invalid_spec);
    }
    case GESTURE_ERROR_CONFLICTING_RELATION: {
        return slice_compare(a->conflicting_relation, b->conflicting_relation);
    }
    case GESTURE_ERROR_UNOBSERVED_SLOT: {
        int order = (a->unobserved_slot.node > b->unobserved_slot.node) - (a->unobserved_slot.node < b->unobserved_slot.node);
        return order ? order : (a->unobserved_slot.property > b->unobserved_slot.property) - (a->unobserved_slot.property < b->unobserved_slot.property);
    }
    case GESTURE_ERROR_ENGINE_REFUSED: {
        return engine_error_compare(&a->engine_refused, &b->engine_refused);
    }
    default:
        return 0;
    }
}
struct edge_distances edge_distances_clone(struct edge_distances x) {
    return x;
}
bool edge_distances_equal(struct edge_distances a, struct edge_distances b) {
    return a.leading == b.leading && a.trailing == b.trailing;
}
int edge_distances_compare(struct edge_distances a, struct edge_distances b) {
    int order = (a.leading > b.leading) - (a.leading < b.leading);
    return order ? order : (a.trailing > b.trailing) - (a.trailing < b.trailing);
}
struct pointer_sample pointer_sample_clone(const struct pointer_sample *x) {
    return *x;
}
bool pointer_sample_equal(const struct pointer_sample *a, const struct pointer_sample *b) {
    return a->pointer_id == b->pointer_id && a->phase == b->phase && a->x == b->x && a->y == b->y && a->time_s == b->time_s && edge_distances_equal(a->edge, b->edge);
}
int pointer_sample_compare(const struct pointer_sample *a, const struct pointer_sample *b) {
    int order = (a->pointer_id > b->pointer_id) - (a->pointer_id < b->pointer_id);
    if (!order) order = (a->phase > b->phase) - (a->phase < b->phase);
    if (!order) order = (a->x > b->x) - (a->x < b->x);
    if (!order) order = (a->y > b->y) - (a->y < b->y);
    if (!order) order = (a->time_s > b->time_s) - (a->time_s < b->time_s);
    return order ? order : edge_distances_compare(a->edge, b->edge);
}
struct scroll_decision scroll_decision_clone(struct scroll_decision x) {
    return x;
}
bool scroll_decision_equal(struct scroll_decision a, struct scroll_decision b) {
    return a.allow_simultaneous == b.allow_simultaneous && a.require_scroll_failure == b.require_scroll_failure && a.block_scroll_intercept == b.block_scroll_intercept;
}
int scroll_decision_compare(struct scroll_decision a, struct scroll_decision b) {
    int order = (a.allow_simultaneous > b.allow_simultaneous) - (a.allow_simultaneous < b.allow_simultaneous);
    if (!order) order = (a.require_scroll_failure > b.require_scroll_failure) - (a.require_scroll_failure < b.require_scroll_failure);
    return order ? order : (a.block_scroll_intercept > b.block_scroll_intercept) - (a.block_scroll_intercept < b.block_scroll_intercept);
}
struct types_touch_action types_touch_action_clone(struct types_touch_action x) {
    return x;
}
bool types_touch_action_equal(struct types_touch_action a, struct types_touch_action b) {
    return a.value == b.value;
}
int types_touch_action_compare(struct types_touch_action a, struct types_touch_action b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct relation relation_clone(struct relation x) {
    return x;
}
bool relation_equal(struct relation a, struct relation b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case RELATION_SIMULTANEOUS:
        return gesture_id_equal(a.simultaneous.first, b.simultaneous.first) && gesture_id_equal(a.simultaneous.second, b.simultaneous.second);
    case RELATION_EXCLUSIVE:
        return gesture_id_equal(a.exclusive.winner, b.exclusive.winner) && gesture_id_equal(a.exclusive.loser, b.exclusive.loser);
    case RELATION_SEQUENCE:
        return gesture_id_equal(a.sequence.first, b.sequence.first) && gesture_id_equal(a.sequence.second, b.sequence.second) && sequence_mode_equal(a.sequence.mode, b.sequence.mode);
    case RELATION_REQUIRE_FAILURE:
        return gesture_id_equal(a.require_failure.waiter, b.require_failure.waiter) && gesture_id_equal(a.require_failure.dependency, b.require_failure.dependency);
    default:
        return true;
    }
}
int relation_compare(struct relation a, struct relation b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case RELATION_SIMULTANEOUS: {
        int order = gesture_id_compare(a.simultaneous.first, b.simultaneous.first);
        return order ? order : gesture_id_compare(a.simultaneous.second, b.simultaneous.second);
    }
    case RELATION_EXCLUSIVE: {
        int order = gesture_id_compare(a.exclusive.winner, b.exclusive.winner);
        return order ? order : gesture_id_compare(a.exclusive.loser, b.exclusive.loser);
    }
    case RELATION_SEQUENCE: {
        int order = gesture_id_compare(a.sequence.first, b.sequence.first);
        if (!order) order = gesture_id_compare(a.sequence.second, b.sequence.second);
        return order ? order : sequence_mode_compare(a.sequence.mode, b.sequence.mode);
    }
    case RELATION_REQUIRE_FAILURE: {
        int order = gesture_id_compare(a.require_failure.waiter, b.require_failure.waiter);
        return order ? order : gesture_id_compare(a.require_failure.dependency, b.require_failure.dependency);
    }
    default:
        return 0;
    }
}
struct gesture_event gesture_event_clone(const struct gesture_event *x) {
    return *x;
}
bool gesture_event_equal(const struct gesture_event *a, const struct gesture_event *b) {
    return gesture_id_equal(a->gesture_id, b->gesture_id) && a->node == b->node && a->kind == b->kind && a->time_s == b->time_s && gesture_payload_equal(&a->payload, &b->payload);
}
int gesture_event_compare(const struct gesture_event *a, const struct gesture_event *b) {
    int order = gesture_id_compare(a->gesture_id, b->gesture_id);
    if (!order) order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = (a->time_s > b->time_s) - (a->time_s < b->time_s);
    return order ? order : gesture_payload_compare(&a->payload, &b->payload);
}
struct native_timing native_timing_clone(const struct native_timing *x) {
    return *x;
}
bool native_timing_equal(const struct native_timing *a, const struct native_timing *b) {
    return a->curve == b->curve && a->duration == b->duration && a->delay == b->delay && a->stiffness == b->stiffness && a->damping == b->damping && a->mass == b->mass && f32_x4_equal(&a->points, &b->points);
}
int native_timing_compare(const struct native_timing *a, const struct native_timing *b) {
    int order = (a->curve > b->curve) - (a->curve < b->curve);
    if (!order) order = (a->duration > b->duration) - (a->duration < b->duration);
    if (!order) order = (a->delay > b->delay) - (a->delay < b->delay);
    if (!order) order = (a->stiffness > b->stiffness) - (a->stiffness < b->stiffness);
    if (!order) order = (a->damping > b->damping) - (a->damping < b->damping);
    if (!order) order = (a->mass > b->mass) - (a->mass < b->mass);
    return order ? order : f32_x4_compare(&a->points, &b->points);
}
struct parse_error parse_error_clone(const struct parse_error *x) {
    return *x;
}
bool parse_error_equal(const struct parse_error *a, const struct parse_error *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PARSE_ERROR_UNKNOWN_PROPERTY:
        return slice_equal(a->unknown_property, b->unknown_property);
    case PARSE_ERROR_BAD_TIME:
        return slice_equal(a->bad_time, b->bad_time);
    case PARSE_ERROR_BAD_EASING:
        return slice_equal(a->bad_easing, b->bad_easing);
    case PARSE_ERROR_BAD_SHAPE:
        return slice_equal(a->bad_shape, b->bad_shape);
    case PARSE_ERROR_BAD_ARGUMENTS:
        return slice_equal(a->bad_arguments.text, b->bad_arguments.text) && slice_equal(a->bad_arguments.function, b->bad_arguments.function);
    case PARSE_ERROR_INVALID:
        return transition_error_equal(a->invalid, b->invalid);
    case PARSE_ERROR_BAD_VALUE:
        return slice_equal(a->bad_value, b->bad_value);
    case PARSE_ERROR_INVALID_ANIMATION:
        return animation_error_equal(a->invalid_animation, b->invalid_animation);
    case PARSE_ERROR_SPRING_IN_ANIMATION:
        return slice_equal(a->spring_in_animation, b->spring_in_animation);
    default:
        return true;
    }
}
int parse_error_compare(const struct parse_error *a, const struct parse_error *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PARSE_ERROR_UNKNOWN_PROPERTY: {
        return slice_compare(a->unknown_property, b->unknown_property);
    }
    case PARSE_ERROR_BAD_TIME: {
        return slice_compare(a->bad_time, b->bad_time);
    }
    case PARSE_ERROR_BAD_EASING: {
        return slice_compare(a->bad_easing, b->bad_easing);
    }
    case PARSE_ERROR_BAD_SHAPE: {
        return slice_compare(a->bad_shape, b->bad_shape);
    }
    case PARSE_ERROR_BAD_ARGUMENTS: {
        int order = slice_compare(a->bad_arguments.text, b->bad_arguments.text);
        return order ? order : slice_compare(a->bad_arguments.function, b->bad_arguments.function);
    }
    case PARSE_ERROR_INVALID: {
        return transition_error_compare(a->invalid, b->invalid);
    }
    case PARSE_ERROR_BAD_VALUE: {
        return slice_compare(a->bad_value, b->bad_value);
    }
    case PARSE_ERROR_INVALID_ANIMATION: {
        return animation_error_compare(a->invalid_animation, b->invalid_animation);
    }
    case PARSE_ERROR_SPRING_IN_ANIMATION: {
        return slice_compare(a->spring_in_animation, b->spring_in_animation);
    }
    default:
        return 0;
    }
}
struct path_command path_command_clone(const struct path_command *x) {
    return *x;
}
bool path_command_equal(const struct path_command *a, const struct path_command *b) {
    return a->verb == b->verb && f64_x7_equal(&a->args, &b->args);
}
int path_command_compare(const struct path_command *a, const struct path_command *b) {
    int order = (a->verb > b->verb) - (a->verb < b->verb);
    return order ? order : f64_x7_compare(&a->args, &b->args);
}
struct path_command_list path_command_list_clone(struct path_command_list x) {
    struct path_command_list copy = COPY(x);
    return copy;
}
bool path_command_list_equal(struct path_command_list a, struct path_command_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(path_command_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int path_command_list_compare(struct path_command_list a, struct path_command_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = path_command_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct path_value path_value_clone(const struct path_value *x) {
    struct path_value copy = *x;
    copy.value = path_command_list_clone(copy.value);
    return copy;
}
bool path_value_equal(const struct path_value *a, const struct path_value *b) {
    return path_command_list_equal(a->value, b->value);
}
int path_value_compare(const struct path_value *a, const struct path_value *b) {
    return path_command_list_compare(a->value, b->value);
}
struct spring_sample spring_sample_clone(struct spring_sample x) {
    return x;
}
bool spring_sample_equal(struct spring_sample a, struct spring_sample b) {
    return a.displacement == b.displacement && a.velocity == b.velocity;
}
int spring_sample_compare(struct spring_sample a, struct spring_sample b) {
    int order = (a.displacement > b.displacement) - (a.displacement < b.displacement);
    return order ? order : (a.velocity > b.velocity) - (a.velocity < b.velocity);
}
struct regime regime_clone(struct regime x) {
    return x;
}
bool regime_equal(struct regime a, struct regime b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case REGIME_UNDER:
        return a.under.alpha == b.under.alpha && a.under.omega_d == b.under.omega_d;
    case REGIME_CRIT:
        return a.crit == b.crit;
    case REGIME_OVER:
        return a.over.r1 == b.over.r1 && a.over.r2 == b.over.r2;
    default:
        return true;
    }
}
int regime_compare(struct regime a, struct regime b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case REGIME_UNDER: {
        int order = (a.under.alpha > b.under.alpha) - (a.under.alpha < b.under.alpha);
        return order ? order : (a.under.omega_d > b.under.omega_d) - (a.under.omega_d < b.under.omega_d);
    }
    case REGIME_CRIT: {
        return (a.crit > b.crit) - (a.crit < b.crit);
    }
    case REGIME_OVER: {
        int order = (a.over.r1 > b.over.r1) - (a.over.r1 < b.over.r1);
        return order ? order : (a.over.r2 > b.over.r2) - (a.over.r2 < b.over.r2);
    }
    default:
        return 0;
    }
}
struct time_eval time_eval_clone(struct time_eval x) {
    return x;
}
bool time_eval_equal(struct time_eval a, struct time_eval b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case TIME_EVAL_UNDER:
        return a.under.first == b.under.first && a.under.second == b.under.second && a.under.third == b.under.third;
    case TIME_EVAL_CRIT:
        return a.crit.first == b.crit.first && a.crit.second == b.crit.second;
    case TIME_EVAL_OVER:
        return a.over.first == b.over.first && a.over.second == b.over.second;
    default:
        return true;
    }
}
int time_eval_compare(struct time_eval a, struct time_eval b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case TIME_EVAL_UNDER: {
        int order = (a.under.first > b.under.first) - (a.under.first < b.under.first);
        if (!order) order = (a.under.second > b.under.second) - (a.under.second < b.under.second);
        return order ? order : (a.under.third > b.under.third) - (a.under.third < b.under.third);
    }
    case TIME_EVAL_CRIT: {
        int order = (a.crit.first > b.crit.first) - (a.crit.first < b.crit.first);
        return order ? order : (a.crit.second > b.crit.second) - (a.crit.second < b.crit.second);
    }
    case TIME_EVAL_OVER: {
        int order = (a.over.first > b.over.first) - (a.over.first < b.over.first);
        return order ? order : (a.over.second > b.over.second) - (a.over.second < b.over.second);
    }
    default:
        return 0;
    }
}
struct lane lane_clone(struct lane x) {
    return x;
}
bool lane_equal(struct lane a, struct lane b) {
    return a.a == b.a && a.b == b.b && a.vc == b.vc && a.vs == b.vs;
}
int lane_compare(struct lane a, struct lane b) {
    int order = (a.a > b.a) - (a.a < b.a);
    if (!order) order = (a.b > b.b) - (a.b < b.b);
    if (!order) order = (a.vc > b.vc) - (a.vc < b.vc);
    return order ? order : (a.vs > b.vs) - (a.vs < b.vs);
}
struct spring_keyframe spring_keyframe_clone(struct spring_keyframe x) {
    return x;
}
bool spring_keyframe_equal(struct spring_keyframe a, struct spring_keyframe b) {
    return a.offset == b.offset && a.value == b.value;
}
int spring_keyframe_compare(struct spring_keyframe a, struct spring_keyframe b) {
    int order = (a.offset > b.offset) - (a.offset < b.offset);
    return order ? order : (a.value > b.value) - (a.value < b.value);
}
struct transition_property transition_property_clone(struct transition_property x) {
    return x;
}
bool transition_property_equal(struct transition_property a, struct transition_property b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case TRANSITION_PROPERTY_PROPERTY:
        return a.property == b.property;
    default:
        return true;
    }
}
int transition_property_compare(struct transition_property a, struct transition_property b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case TRANSITION_PROPERTY_PROPERTY: {
        return (a.property > b.property) - (a.property < b.property);
    }
    default:
        return 0;
    }
}
struct timing_function timing_function_clone(const struct timing_function *x) {
    struct timing_function copy = *x;
    switch (copy.kind) {
    case TIMING_FUNCTION_EASING:
        copy.easing = easing_clone(&copy.easing);
        break;
    default:
        break;
    }
    return copy;
}
bool timing_function_equal(const struct timing_function *a, const struct timing_function *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TIMING_FUNCTION_EASING:
        return easing_equal(&a->easing, &b->easing);
    case TIMING_FUNCTION_SPRING:
        return spring_config_equal(a->spring, b->spring);
    default:
        return true;
    }
}
int timing_function_compare(const struct timing_function *a, const struct timing_function *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TIMING_FUNCTION_EASING: {
        return easing_compare(&a->easing, &b->easing);
    }
    case TIMING_FUNCTION_SPRING: {
        return spring_config_compare(a->spring, b->spring);
    }
    default:
        return 0;
    }
}
struct transition transition_clone(const struct transition *x) {
    struct transition copy = *x;
    copy.timing = timing_function_clone(&copy.timing);
    return copy;
}
bool transition_equal(const struct transition *a, const struct transition *b) {
    return transition_property_equal(a->property, b->property) && a->duration == b->duration && a->delay == b->delay && timing_function_equal(&a->timing, &b->timing);
}
int transition_compare(const struct transition *a, const struct transition *b) {
    int order = transition_property_compare(a->property, b->property);
    if (!order) order = (a->duration > b->duration) - (a->duration < b->duration);
    if (!order) order = (a->delay > b->delay) - (a->delay < b->delay);
    return order ? order : timing_function_compare(&a->timing, &b->timing);
}
struct transition_list transition_list_clone(struct transition_list x) {
    struct transition_list copy = COPY(x);
    EACH (item, copy) *item = transition_clone(item);
    return copy;
}
bool transition_list_equal(struct transition_list a, struct transition_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(transition_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int transition_list_compare(struct transition_list a, struct transition_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = transition_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct transitions transitions_clone(const struct transitions *x) {
    struct transitions copy = *x;
    copy.value = transition_list_clone(copy.value);
    return copy;
}
bool transitions_equal(const struct transitions *a, const struct transitions *b) {
    return transition_list_equal(a->value, b->value);
}
int transitions_compare(const struct transitions *a, const struct transitions *b) {
    return transition_list_compare(a->value, b->value);
}
struct running_sample running_sample_clone(const struct running_sample *x) {
    return *x;
}
bool running_sample_equal(const struct running_sample *a, const struct running_sample *b) {
    return motion_property_value_equal(&a->value, &b->value) && motion_property_value_equal(&a->velocity, &b->velocity) && a->done == b->done;
}
int running_sample_compare(const struct running_sample *a, const struct running_sample *b) {
    int order = motion_property_value_compare(&a->value, &b->value);
    if (!order) order = motion_property_value_compare(&a->velocity, &b->velocity);
    return order ? order : (a->done > b->done) - (a->done < b->done);
}
struct property_property_motion_property_value_pair property_property_motion_property_value_pair_clone(const struct property_property_motion_property_value_pair *x) {
    return *x;
}
bool property_property_motion_property_value_pair_equal(const struct property_property_motion_property_value_pair *a, const struct property_property_motion_property_value_pair *b) {
    return a->first == b->first && motion_property_value_equal(&a->second, &b->second);
}
int property_property_motion_property_value_pair_compare(const struct property_property_motion_property_value_pair *a, const struct property_property_motion_property_value_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : motion_property_value_compare(&a->second, &b->second);
}
struct animations_parser animations_parser_clone(struct animations_parser x) {
    return x;
}
bool animations_parser_equal(struct animations_parser a, struct animations_parser b) {
    return a.call == b.call;
}
int animations_parser_compare(struct animations_parser a, struct animations_parser b) {
    return 0;
}
struct keyframes_parser keyframes_parser_clone(struct keyframes_parser x) {
    return x;
}
bool keyframes_parser_equal(struct keyframes_parser a, struct keyframes_parser b) {
    return a.call == b.call;
}
int keyframes_parser_compare(struct keyframes_parser a, struct keyframes_parser b) {
    return 0;
}
struct animation_direction_option animation_direction_option_clone(struct animation_direction_option x) {
    return x;
}
bool animation_direction_option_equal(struct animation_direction_option a, struct animation_direction_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int animation_direction_option_compare(struct animation_direction_option a, struct animation_direction_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct fill_mode_option fill_mode_option_clone(struct fill_mode_option x) {
    return x;
}
bool fill_mode_option_equal(struct fill_mode_option a, struct fill_mode_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int fill_mode_option_compare(struct fill_mode_option a, struct fill_mode_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct grammars_ref_option grammars_ref_option_clone(struct grammars_ref_option x) {
    return x;
}
bool grammars_ref_option_equal(struct grammars_ref_option a, struct grammars_ref_option b) {
    return a.some == b.some && (!a.some || (a.value == b.value || (a.value && b.value && grammars_equal(a.value, b.value))));
}
int grammars_ref_option_compare(struct grammars_ref_option a, struct grammars_ref_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (!a.value || !b.value ? !!a.value - !!b.value : grammars_compare(a.value, b.value));
}
struct property_property_list property_property_list_clone(struct property_property_list x) {
    struct property_property_list copy = COPY(x);
    return copy;
}
bool property_property_list_equal(struct property_property_list a, struct property_property_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int property_property_list_compare(struct property_property_list a, struct property_property_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f64_easing_ref_motion_property_value_triple_list f64_easing_ref_motion_property_value_triple_list_clone(struct f64_easing_ref_motion_property_value_triple_list x) {
    struct f64_easing_ref_motion_property_value_triple_list copy = COPY(x);
    return copy;
}
bool f64_easing_ref_motion_property_value_triple_list_equal(struct f64_easing_ref_motion_property_value_triple_list a, struct f64_easing_ref_motion_property_value_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(f64_easing_ref_motion_property_value_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int f64_easing_ref_motion_property_value_triple_list_compare(struct f64_easing_ref_motion_property_value_triple_list a, struct f64_easing_ref_motion_property_value_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = f64_easing_ref_motion_property_value_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f64_easing_ref_motion_property_value_triple f64_easing_ref_motion_property_value_triple_clone(const struct f64_easing_ref_motion_property_value_triple *x) {
    return *x;
}
bool f64_easing_ref_motion_property_value_triple_equal(const struct f64_easing_ref_motion_property_value_triple *a, const struct f64_easing_ref_motion_property_value_triple *b) {
    return a->first == b->first && (a->second == b->second || (a->second && b->second && easing_equal(a->second, b->second))) && motion_property_value_equal(&a->third, &b->third);
}
int f64_easing_ref_motion_property_value_triple_compare(const struct f64_easing_ref_motion_property_value_triple *a, const struct f64_easing_ref_motion_property_value_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (!a->second || !b->second ? !!a->second - !!b->second : easing_compare(a->second, b->second));
    return order ? order : motion_property_value_compare(&a->third, &b->third);
}
struct motion_property_value_motion_property_value_f64_triple motion_property_value_motion_property_value_f64_triple_clone(const struct motion_property_value_motion_property_value_f64_triple *x) {
    return *x;
}
bool motion_property_value_motion_property_value_f64_triple_equal(const struct motion_property_value_motion_property_value_f64_triple *a, const struct motion_property_value_motion_property_value_f64_triple *b) {
    return motion_property_value_equal(&a->first, &b->first) && motion_property_value_equal(&a->second, &b->second) && a->third == b->third;
}
int motion_property_value_motion_property_value_f64_triple_compare(const struct motion_property_value_motion_property_value_f64_triple *a, const struct motion_property_value_motion_property_value_f64_triple *b) {
    int order = motion_property_value_compare(&a->first, &b->first);
    if (!order) order = motion_property_value_compare(&a->second, &b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct animation_play_list animation_play_list_clone(struct animation_play_list x) {
    struct animation_play_list copy = COPY(x);
    EACH (item, copy) *item = animation_play_clone(item);
    return copy;
}
bool animation_play_list_equal(struct animation_play_list a, struct animation_play_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(animation_play_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int animation_play_list_compare(struct animation_play_list a, struct animation_play_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = animation_play_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct played_curve_option played_curve_option_clone(struct played_curve_option x) {
    struct played_curve_option copy = x;
    if (copy.some) copy.value = played_curve_clone(&copy.value);
    return copy;
}
bool played_curve_option_equal(struct played_curve_option a, struct played_curve_option b) {
    return a.some == b.some && (!a.some || played_curve_equal(&a.value, &b.value));
}
int played_curve_option_compare(struct played_curve_option a, struct played_curve_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return played_curve_compare(&a.value, &b.value);
}
struct gesture_event_list gesture_event_list_clone(struct gesture_event_list x) {
    struct gesture_event_list copy = COPY(x);
    return copy;
}
bool gesture_event_list_equal(struct gesture_event_list a, struct gesture_event_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(gesture_event_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int gesture_event_list_compare(struct gesture_event_list a, struct gesture_event_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = gesture_event_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct active_contact_ref_active_contact_ref_pair active_contact_ref_active_contact_ref_pair_clone(struct active_contact_ref_active_contact_ref_pair x) {
    return x;
}
bool active_contact_ref_active_contact_ref_pair_equal(struct active_contact_ref_active_contact_ref_pair a, struct active_contact_ref_active_contact_ref_pair b) {
    return (a.first == b.first || (a.first && b.first && active_contact_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && active_contact_equal(a.second, b.second)));
}
int active_contact_ref_active_contact_ref_pair_compare(struct active_contact_ref_active_contact_ref_pair a, struct active_contact_ref_active_contact_ref_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : active_contact_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : active_contact_compare(a.second, b.second));
}
struct active_contact_ref_active_contact_ref_pair_option active_contact_ref_active_contact_ref_pair_option_clone(struct active_contact_ref_active_contact_ref_pair_option x) {
    return x;
}
bool active_contact_ref_active_contact_ref_pair_option_equal(struct active_contact_ref_active_contact_ref_pair_option a, struct active_contact_ref_active_contact_ref_pair_option b) {
    return a.some == b.some && (!a.some || active_contact_ref_active_contact_ref_pair_equal(a.value, b.value));
}
int active_contact_ref_active_contact_ref_pair_option_compare(struct active_contact_ref_active_contact_ref_pair_option a, struct active_contact_ref_active_contact_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return active_contact_ref_active_contact_ref_pair_compare(a.value, b.value);
}
struct gesture_id_gesture_id_pair gesture_id_gesture_id_pair_clone(struct gesture_id_gesture_id_pair x) {
    return x;
}
bool gesture_id_gesture_id_pair_equal(struct gesture_id_gesture_id_pair a, struct gesture_id_gesture_id_pair b) {
    return gesture_id_equal(a.first, b.first) && gesture_id_equal(a.second, b.second);
}
int gesture_id_gesture_id_pair_compare(struct gesture_id_gesture_id_pair a, struct gesture_id_gesture_id_pair b) {
    int order = gesture_id_compare(a.first, b.first);
    return order ? order : gesture_id_compare(a.second, b.second);
}
struct u64_property_property_pair u64_property_property_pair_clone(struct u64_property_property_pair x) {
    return x;
}
bool u64_property_property_pair_equal(struct u64_property_property_pair a, struct u64_property_property_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u64_property_property_pair_compare(struct u64_property_property_pair a, struct u64_property_property_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u64_named_timeline_f64_x2_triple u64_named_timeline_f64_x2_triple_clone(const struct u64_named_timeline_f64_x2_triple *x) {
    return *x;
}
bool u64_named_timeline_f64_x2_triple_equal(const struct u64_named_timeline_f64_x2_triple *a, const struct u64_named_timeline_f64_x2_triple *b) {
    return a->first == b->first && named_timeline_equal(a->second, b->second) && f64_x2_equal(&a->third, &b->third);
}
int u64_named_timeline_f64_x2_triple_compare(const struct u64_named_timeline_f64_x2_triple *a, const struct u64_named_timeline_f64_x2_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = named_timeline_compare(a->second, b->second);
    return order ? order : f64_x2_compare(&a->third, &b->third);
}
struct spring_descriptor_option spring_descriptor_option_clone(struct spring_descriptor_option x) {
    return x;
}
bool spring_descriptor_option_equal(struct spring_descriptor_option a, struct spring_descriptor_option b) {
    return a.some == b.some && (!a.some || spring_descriptor_equal(&a.value, &b.value));
}
int spring_descriptor_option_compare(struct spring_descriptor_option a, struct spring_descriptor_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return spring_descriptor_compare(&a.value, &b.value);
}
struct spring_frames_option spring_frames_option_clone(struct spring_frames_option x) {
    struct spring_frames_option copy = x;
    if (copy.some) copy.value = spring_frames_clone(&copy.value);
    return copy;
}
bool spring_frames_option_equal(struct spring_frames_option a, struct spring_frames_option b) {
    return a.some == b.some && (!a.some || spring_frames_equal(&a.value, &b.value));
}
int spring_frames_option_compare(struct spring_frames_option a, struct spring_frames_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return spring_frames_compare(&a.value, &b.value);
}
struct named_timeline_f64_x2_pair named_timeline_f64_x2_pair_clone(const struct named_timeline_f64_x2_pair *x) {
    return *x;
}
bool named_timeline_f64_x2_pair_equal(const struct named_timeline_f64_x2_pair *a, const struct named_timeline_f64_x2_pair *b) {
    return named_timeline_equal(a->first, b->first) && f64_x2_equal(&a->second, &b->second);
}
int named_timeline_f64_x2_pair_compare(const struct named_timeline_f64_x2_pair *a, const struct named_timeline_f64_x2_pair *b) {
    int order = named_timeline_compare(a->first, b->first);
    return order ? order : f64_x2_compare(&a->second, &b->second);
}
struct named_timeline_f64_x2_pair_option named_timeline_f64_x2_pair_option_clone(struct named_timeline_f64_x2_pair_option x) {
    return x;
}
bool named_timeline_f64_x2_pair_option_equal(struct named_timeline_f64_x2_pair_option a, struct named_timeline_f64_x2_pair_option b) {
    return a.some == b.some && (!a.some || named_timeline_f64_x2_pair_equal(&a.value, &b.value));
}
int named_timeline_f64_x2_pair_option_compare(struct named_timeline_f64_x2_pair_option a, struct named_timeline_f64_x2_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return named_timeline_f64_x2_pair_compare(&a.value, &b.value);
}
struct played_transition_option played_transition_option_clone(struct played_transition_option x) {
    struct played_transition_option copy = x;
    if (copy.some) copy.value = played_transition_clone(&copy.value);
    return copy;
}
bool played_transition_option_equal(struct played_transition_option a, struct played_transition_option b) {
    return a.some == b.some && (!a.some || played_transition_equal(&a.value, &b.value));
}
int played_transition_option_compare(struct played_transition_option a, struct played_transition_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return played_transition_compare(&a.value, &b.value);
}
struct path_value_option path_value_option_clone(struct path_value_option x) {
    struct path_value_option copy = x;
    if (copy.some) copy.value = path_value_clone(&copy.value);
    return copy;
}
bool path_value_option_equal(struct path_value_option a, struct path_value_option b) {
    return a.some == b.some && (!a.some || path_value_equal(&a.value, &b.value));
}
int path_value_option_compare(struct path_value_option a, struct path_value_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return path_value_compare(&a.value, &b.value);
}
struct motion_property_value_x2 motion_property_value_x2_clone(const struct motion_property_value_x2 *x) {
    return *x;
}
bool motion_property_value_x2_equal(const struct motion_property_value_x2 *a, const struct motion_property_value_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(motion_property_value_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int motion_property_value_x2_compare(const struct motion_property_value_x2 *a, const struct motion_property_value_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = motion_property_value_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct motion_property_value_x2_option motion_property_value_x2_option_clone(struct motion_property_value_x2_option x) {
    return x;
}
bool motion_property_value_x2_option_equal(struct motion_property_value_x2_option a, struct motion_property_value_x2_option b) {
    return a.some == b.some && (!a.some || motion_property_value_x2_equal(&a.value, &b.value));
}
int motion_property_value_x2_option_compare(struct motion_property_value_x2_option a, struct motion_property_value_x2_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return motion_property_value_x2_compare(&a.value, &b.value);
}
struct transform_hold_option transform_hold_option_clone(struct transform_hold_option x) {
    return x;
}
bool transform_hold_option_equal(struct transform_hold_option a, struct transform_hold_option b) {
    return a.some == b.some && (!a.some || transform_hold_equal(&a.value, &b.value));
}
int transform_hold_option_compare(struct transform_hold_option a, struct transform_hold_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return transform_hold_compare(&a.value, &b.value);
}
struct gesture_program_event_list gesture_program_event_list_clone(struct gesture_program_event_list x) {
    struct gesture_program_event_list copy = COPY(x);
    EACH (item, copy) *item = gesture_program_event_clone(item);
    return copy;
}
bool gesture_program_event_list_equal(struct gesture_program_event_list a, struct gesture_program_event_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(gesture_program_event_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int gesture_program_event_list_compare(struct gesture_program_event_list a, struct gesture_program_event_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = gesture_program_event_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct gesture_commit_kind_option gesture_commit_kind_option_clone(struct gesture_commit_kind_option x) {
    struct gesture_commit_kind_option copy = x;
    if (copy.some) copy.value = gesture_commit_kind_clone(&copy.value);
    return copy;
}
bool gesture_commit_kind_option_equal(struct gesture_commit_kind_option a, struct gesture_commit_kind_option b) {
    return a.some == b.some && (!a.some || gesture_commit_kind_equal(&a.value, &b.value));
}
int gesture_commit_kind_option_compare(struct gesture_commit_kind_option a, struct gesture_commit_kind_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return gesture_commit_kind_compare(&a.value, &b.value);
}
struct haptic_threshold_list_option haptic_threshold_list_option_clone(struct haptic_threshold_list_option x) {
    struct haptic_threshold_list_option copy = x;
    if (copy.some) copy.value = haptic_threshold_list_clone(copy.value);
    return copy;
}
bool haptic_threshold_list_option_equal(struct haptic_threshold_list_option a, struct haptic_threshold_list_option b) {
    return a.some == b.some && (!a.some || haptic_threshold_list_equal(a.value, b.value));
}
int haptic_threshold_list_option_compare(struct haptic_threshold_list_option a, struct haptic_threshold_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return haptic_threshold_list_compare(a.value, b.value);
}
struct transition_property_option transition_property_option_clone(struct transition_property_option x) {
    return x;
}
bool transition_property_option_equal(struct transition_property_option a, struct transition_property_option b) {
    return a.some == b.some && (!a.some || transition_property_equal(a.value, b.value));
}
int transition_property_option_compare(struct transition_property_option a, struct transition_property_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return transition_property_compare(a.value, b.value);
}
struct linear_stop_list_option linear_stop_list_option_clone(struct linear_stop_list_option x) {
    struct linear_stop_list_option copy = x;
    if (copy.some) copy.value = linear_stop_list_clone(copy.value);
    return copy;
}
bool linear_stop_list_option_equal(struct linear_stop_list_option a, struct linear_stop_list_option b) {
    return a.some == b.some && (!a.some || linear_stop_list_equal(a.value, b.value));
}
int linear_stop_list_option_compare(struct linear_stop_list_option a, struct linear_stop_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return linear_stop_list_compare(a.value, b.value);
}
struct motion_property_value_motion_property_value_pair motion_property_value_motion_property_value_pair_clone(const struct motion_property_value_motion_property_value_pair *x) {
    return *x;
}
bool motion_property_value_motion_property_value_pair_equal(const struct motion_property_value_motion_property_value_pair *a, const struct motion_property_value_motion_property_value_pair *b) {
    return motion_property_value_equal(&a->first, &b->first) && motion_property_value_equal(&a->second, &b->second);
}
int motion_property_value_motion_property_value_pair_compare(const struct motion_property_value_motion_property_value_pair *a, const struct motion_property_value_motion_property_value_pair *b) {
    int order = motion_property_value_compare(&a->first, &b->first);
    return order ? order : motion_property_value_compare(&a->second, &b->second);
}
struct gesture_id_gesture_id_gesture_id_option_triple gesture_id_gesture_id_gesture_id_option_triple_clone(struct gesture_id_gesture_id_gesture_id_option_triple x) {
    return x;
}
bool gesture_id_gesture_id_gesture_id_option_triple_equal(struct gesture_id_gesture_id_gesture_id_option_triple a, struct gesture_id_gesture_id_gesture_id_option_triple b) {
    return gesture_id_equal(a.first, b.first) && gesture_id_equal(a.second, b.second) && gesture_id_option_equal(a.third, b.third);
}
int gesture_id_gesture_id_gesture_id_option_triple_compare(struct gesture_id_gesture_id_gesture_id_option_triple a, struct gesture_id_gesture_id_gesture_id_option_triple b) {
    int order = gesture_id_compare(a.first, b.first);
    if (!order) order = gesture_id_compare(a.second, b.second);
    return order ? order : gesture_id_option_compare(a.third, b.third);
}
struct scroll_decision_option scroll_decision_option_clone(struct scroll_decision_option x) {
    return x;
}
bool scroll_decision_option_equal(struct scroll_decision_option a, struct scroll_decision_option b) {
    return a.some == b.some && (!a.some || scroll_decision_equal(a.value, b.value));
}
int scroll_decision_option_compare(struct scroll_decision_option a, struct scroll_decision_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scroll_decision_compare(a.value, b.value);
}
struct program_id_property_property_motion_property_value_triple program_id_property_property_motion_property_value_triple_clone(const struct program_id_property_property_motion_property_value_triple *x) {
    return *x;
}
bool program_id_property_property_motion_property_value_triple_equal(const struct program_id_property_property_motion_property_value_triple *a, const struct program_id_property_property_motion_property_value_triple *b) {
    return program_id_equal(a->first, b->first) && a->second == b->second && motion_property_value_equal(&a->third, &b->third);
}
int program_id_property_property_motion_property_value_triple_compare(const struct program_id_property_property_motion_property_value_triple *a, const struct program_id_property_property_motion_property_value_triple *b) {
    int order = program_id_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : motion_property_value_compare(&a->third, &b->third);
}
struct property_property_x27 property_property_x27_clone(const struct property_property_x27 *x) {
    return *x;
}
bool property_property_x27_equal(const struct property_property_x27 *a, const struct property_property_x27 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int property_property_x27_compare(const struct property_property_x27 *a, const struct property_property_x27 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct property_property_x11 property_property_x11_clone(const struct property_property_x11 *x) {
    return *x;
}
bool property_property_x11_equal(const struct property_property_x11 *a, const struct property_property_x11 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int property_property_x11_compare(const struct property_property_x11 *a, const struct property_property_x11 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct property_property_option property_property_option_clone(struct property_property_option x) {
    return x;
}
bool property_property_option_equal(struct property_property_option a, struct property_property_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int property_property_option_compare(struct property_property_option a, struct property_property_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct hold_outcome_option hold_outcome_option_clone(struct hold_outcome_option x) {
    return x;
}
bool hold_outcome_option_equal(struct hold_outcome_option a, struct hold_outcome_option b) {
    return a.some == b.some && (!a.some || hold_outcome_equal(&a.value, &b.value));
}
int hold_outcome_option_compare(struct hold_outcome_option a, struct hold_outcome_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return hold_outcome_compare(&a.value, &b.value);
}
struct engine_presentation_list engine_presentation_list_clone(struct engine_presentation_list x) {
    struct engine_presentation_list copy = COPY(x);
    return copy;
}
bool engine_presentation_list_equal(struct engine_presentation_list a, struct engine_presentation_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(engine_presentation_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int engine_presentation_list_compare(struct engine_presentation_list a, struct engine_presentation_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = engine_presentation_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct reorder_list_desc_list reorder_list_desc_list_clone(struct reorder_list_desc_list x) {
    struct reorder_list_desc_list copy = COPY(x);
    EACH (item, copy) *item = reorder_list_desc_clone(item);
    return copy;
}
bool reorder_list_desc_list_equal(struct reorder_list_desc_list a, struct reorder_list_desc_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(reorder_list_desc_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int reorder_list_desc_list_compare(struct reorder_list_desc_list a, struct reorder_list_desc_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = reorder_list_desc_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct reorder_handle_desc_list reorder_handle_desc_list_clone(struct reorder_handle_desc_list x) {
    struct reorder_handle_desc_list copy = COPY(x);
    return copy;
}
bool reorder_handle_desc_list_equal(struct reorder_handle_desc_list a, struct reorder_handle_desc_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(reorder_handle_desc_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int reorder_handle_desc_list_compare(struct reorder_handle_desc_list a, struct reorder_handle_desc_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = reorder_handle_desc_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bool_gesture_program_event_list_pair bool_gesture_program_event_list_pair_clone(const struct bool_gesture_program_event_list_pair *x) {
    struct bool_gesture_program_event_list_pair copy = *x;
    copy.second = gesture_program_event_list_clone(copy.second);
    return copy;
}
bool bool_gesture_program_event_list_pair_equal(const struct bool_gesture_program_event_list_pair *a, const struct bool_gesture_program_event_list_pair *b) {
    return a->first == b->first && gesture_program_event_list_equal(a->second, b->second);
}
int bool_gesture_program_event_list_pair_compare(const struct bool_gesture_program_event_list_pair *a, const struct bool_gesture_program_event_list_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : gesture_program_event_list_compare(a->second, b->second);
}
struct auto_scroll_hint_option auto_scroll_hint_option_clone(struct auto_scroll_hint_option x) {
    return x;
}
bool auto_scroll_hint_option_equal(struct auto_scroll_hint_option a, struct auto_scroll_hint_option b) {
    return a.some == b.some && (!a.some || auto_scroll_hint_equal(a.value, b.value));
}
int auto_scroll_hint_option_compare(struct auto_scroll_hint_option a, struct auto_scroll_hint_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return auto_scroll_hint_compare(a.value, b.value);
}
struct gesture_program_event_list_option gesture_program_event_list_option_clone(struct gesture_program_event_list_option x) {
    struct gesture_program_event_list_option copy = x;
    if (copy.some) copy.value = gesture_program_event_list_clone(copy.value);
    return copy;
}
bool gesture_program_event_list_option_equal(struct gesture_program_event_list_option a, struct gesture_program_event_list_option b) {
    return a.some == b.some && (!a.some || gesture_program_event_list_equal(a.value, b.value));
}
int gesture_program_event_list_option_compare(struct gesture_program_event_list_option a, struct gesture_program_event_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return gesture_program_event_list_compare(a.value, b.value);
}
struct reorder_viewport_option reorder_viewport_option_clone(struct reorder_viewport_option x) {
    return x;
}
bool reorder_viewport_option_equal(struct reorder_viewport_option a, struct reorder_viewport_option b) {
    return a.some == b.some && (!a.some || reorder_viewport_equal(&a.value, &b.value));
}
int reorder_viewport_option_compare(struct reorder_viewport_option a, struct reorder_viewport_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return reorder_viewport_compare(&a.value, &b.value);
}
struct lifted_visual_option lifted_visual_option_clone(struct lifted_visual_option x) {
    return x;
}
bool lifted_visual_option_equal(struct lifted_visual_option a, struct lifted_visual_option b) {
    return a.some == b.some && (!a.some || lifted_visual_equal(&a.value, &b.value));
}
int lifted_visual_option_compare(struct lifted_visual_option a, struct lifted_visual_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lifted_visual_compare(&a.value, &b.value);
}
struct step_position_x4 step_position_x4_clone(const struct step_position_x4 *x) {
    return *x;
}
bool step_position_x4_equal(const struct step_position_x4 *a, const struct step_position_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int step_position_x4_compare(const struct step_position_x4 *a, const struct step_position_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct parse_role_option parse_role_option_clone(struct parse_role_option x) {
    return x;
}
bool parse_role_option_equal(struct parse_role_option a, struct parse_role_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int parse_role_option_compare(struct parse_role_option a, struct parse_role_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct program_id_list program_id_list_clone(struct program_id_list x) {
    struct program_id_list copy = COPY(x);
    return copy;
}
bool program_id_list_equal(struct program_id_list a, struct program_id_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(program_id_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int program_id_list_compare(struct program_id_list a, struct program_id_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = program_id_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct program_id_list_gesture_dsl_pair program_id_list_gesture_dsl_pair_clone(const struct program_id_list_gesture_dsl_pair *x) {
    struct program_id_list_gesture_dsl_pair copy = *x;
    copy.first = program_id_list_clone(copy.first);
    copy.second = gesture_dsl_clone(&copy.second);
    return copy;
}
bool program_id_list_gesture_dsl_pair_equal(const struct program_id_list_gesture_dsl_pair *a, const struct program_id_list_gesture_dsl_pair *b) {
    return program_id_list_equal(a->first, b->first) && gesture_dsl_equal(&a->second, &b->second);
}
int program_id_list_gesture_dsl_pair_compare(const struct program_id_list_gesture_dsl_pair *a, const struct program_id_list_gesture_dsl_pair *b) {
    int order = program_id_list_compare(a->first, b->first);
    return order ? order : gesture_dsl_compare(&a->second, &b->second);
}
struct native_timing_option native_timing_option_clone(struct native_timing_option x) {
    return x;
}
bool native_timing_option_equal(struct native_timing_option a, struct native_timing_option b) {
    return a.some == b.some && (!a.some || native_timing_equal(&a.value, &b.value));
}
int native_timing_option_compare(struct native_timing_option a, struct native_timing_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return native_timing_compare(&a.value, &b.value);
}
struct engine_slot_option engine_slot_option_clone(struct engine_slot_option x) {
    struct engine_slot_option copy = x;
    if (copy.some) copy.value = engine_slot_clone(&copy.value);
    return copy;
}
bool engine_slot_option_equal(struct engine_slot_option a, struct engine_slot_option b) {
    return a.some == b.some && (!a.some || engine_slot_equal(&a.value, &b.value));
}
int engine_slot_option_compare(struct engine_slot_option a, struct engine_slot_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return engine_slot_compare(&a.value, &b.value);
}
struct engine_slot_ref_list engine_slot_ref_list_clone(struct engine_slot_ref_list x) {
    struct engine_slot_ref_list copy = COPY(x);
    return copy;
}
bool engine_slot_ref_list_equal(struct engine_slot_ref_list a, struct engine_slot_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && engine_slot_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int engine_slot_ref_list_compare(struct engine_slot_ref_list a, struct engine_slot_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : engine_slot_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f64_easing_pair f64_easing_pair_clone(const struct f64_easing_pair *x) {
    struct f64_easing_pair copy = *x;
    copy.second = easing_clone(&copy.second);
    return copy;
}
bool f64_easing_pair_equal(const struct f64_easing_pair *a, const struct f64_easing_pair *b) {
    return a->first == b->first && easing_equal(&a->second, &b->second);
}
int f64_easing_pair_compare(const struct f64_easing_pair *a, const struct f64_easing_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : easing_compare(&a->second, &b->second);
}
struct phase_f64_pair phase_f64_pair_clone(struct phase_f64_pair x) {
    return x;
}
bool phase_f64_pair_equal(struct phase_f64_pair a, struct phase_f64_pair b) {
    return a.first == b.first && a.second == b.second;
}
int phase_f64_pair_compare(struct phase_f64_pair a, struct phase_f64_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct reorder_list_desc_ref_size_pair reorder_list_desc_ref_size_pair_clone(struct reorder_list_desc_ref_size_pair x) {
    return x;
}
bool reorder_list_desc_ref_size_pair_equal(struct reorder_list_desc_ref_size_pair a, struct reorder_list_desc_ref_size_pair b) {
    return (a.first == b.first || (a.first && b.first && reorder_list_desc_equal(a.first, b.first))) && a.second == b.second;
}
int reorder_list_desc_ref_size_pair_compare(struct reorder_list_desc_ref_size_pair a, struct reorder_list_desc_ref_size_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : reorder_list_desc_compare(a.first, b.first));
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct reorder_list_desc_ref_size_pair_option reorder_list_desc_ref_size_pair_option_clone(struct reorder_list_desc_ref_size_pair_option x) {
    return x;
}
bool reorder_list_desc_ref_size_pair_option_equal(struct reorder_list_desc_ref_size_pair_option a, struct reorder_list_desc_ref_size_pair_option b) {
    return a.some == b.some && (!a.some || reorder_list_desc_ref_size_pair_equal(a.value, b.value));
}
int reorder_list_desc_ref_size_pair_option_compare(struct reorder_list_desc_ref_size_pair_option a, struct reorder_list_desc_ref_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return reorder_list_desc_ref_size_pair_compare(a.value, b.value);
}
struct reorder_list_desc_ref_slice_option_pair reorder_list_desc_ref_slice_option_pair_clone(struct reorder_list_desc_ref_slice_option_pair x) {
    return x;
}
bool reorder_list_desc_ref_slice_option_pair_equal(struct reorder_list_desc_ref_slice_option_pair a, struct reorder_list_desc_ref_slice_option_pair b) {
    return (a.first == b.first || (a.first && b.first && reorder_list_desc_equal(a.first, b.first))) && slice_option_equal(a.second, b.second);
}
int reorder_list_desc_ref_slice_option_pair_compare(struct reorder_list_desc_ref_slice_option_pair a, struct reorder_list_desc_ref_slice_option_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : reorder_list_desc_compare(a.first, b.first));
    return order ? order : slice_option_compare(a.second, b.second);
}
struct reorder_list_desc_ref_slice_option_pair_option reorder_list_desc_ref_slice_option_pair_option_clone(struct reorder_list_desc_ref_slice_option_pair_option x) {
    return x;
}
bool reorder_list_desc_ref_slice_option_pair_option_equal(struct reorder_list_desc_ref_slice_option_pair_option a, struct reorder_list_desc_ref_slice_option_pair_option b) {
    return a.some == b.some && (!a.some || reorder_list_desc_ref_slice_option_pair_equal(a.value, b.value));
}
int reorder_list_desc_ref_slice_option_pair_option_compare(struct reorder_list_desc_ref_slice_option_pair_option a, struct reorder_list_desc_ref_slice_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return reorder_list_desc_ref_slice_option_pair_compare(a.value, b.value);
}
struct gesture_program_event_option gesture_program_event_option_clone(struct gesture_program_event_option x) {
    struct gesture_program_event_option copy = x;
    if (copy.some) copy.value = gesture_program_event_clone(&copy.value);
    return copy;
}
bool gesture_program_event_option_equal(struct gesture_program_event_option a, struct gesture_program_event_option b) {
    return a.some == b.some && (!a.some || gesture_program_event_equal(&a.value, &b.value));
}
int gesture_program_event_option_compare(struct gesture_program_event_option a, struct gesture_program_event_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return gesture_program_event_compare(&a.value, &b.value);
}
struct motion_property_value_bool_pair motion_property_value_bool_pair_clone(const struct motion_property_value_bool_pair *x) {
    return *x;
}
bool motion_property_value_bool_pair_equal(const struct motion_property_value_bool_pair *a, const struct motion_property_value_bool_pair *b) {
    return motion_property_value_equal(&a->first, &b->first) && a->second == b->second;
}
int motion_property_value_bool_pair_compare(const struct motion_property_value_bool_pair *a, const struct motion_property_value_bool_pair *b) {
    int order = motion_property_value_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct f64_motion_property_value_list_pair f64_motion_property_value_list_pair_clone(const struct f64_motion_property_value_list_pair *x) {
    struct f64_motion_property_value_list_pair copy = *x;
    copy.second = motion_property_value_list_clone(copy.second);
    return copy;
}
bool f64_motion_property_value_list_pair_equal(const struct f64_motion_property_value_list_pair *a, const struct f64_motion_property_value_list_pair *b) {
    return a->first == b->first && motion_property_value_list_equal(a->second, b->second);
}
int f64_motion_property_value_list_pair_compare(const struct f64_motion_property_value_list_pair *a, const struct f64_motion_property_value_list_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : motion_property_value_list_compare(a->second, b->second);
}
struct f64_motion_property_value_list_pair_option f64_motion_property_value_list_pair_option_clone(struct f64_motion_property_value_list_pair_option x) {
    struct f64_motion_property_value_list_pair_option copy = x;
    if (copy.some) copy.value = f64_motion_property_value_list_pair_clone(&copy.value);
    return copy;
}
bool f64_motion_property_value_list_pair_option_equal(struct f64_motion_property_value_list_pair_option a, struct f64_motion_property_value_list_pair_option b) {
    return a.some == b.some && (!a.some || f64_motion_property_value_list_pair_equal(&a.value, &b.value));
}
int f64_motion_property_value_list_pair_option_compare(struct f64_motion_property_value_list_pair_option a, struct f64_motion_property_value_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_motion_property_value_list_pair_compare(&a.value, &b.value);
}
struct parse_role_x7 parse_role_x7_clone(const struct parse_role_x7 *x) {
    return *x;
}
bool parse_role_x7_equal(const struct parse_role_x7 *a, const struct parse_role_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int parse_role_x7_compare(const struct parse_role_x7 *a, const struct parse_role_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_property_property_list_map slice_property_property_list_map_clone(struct slice_property_property_list_map x) {
    struct slice_property_property_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = property_property_list_clone(item->value);
    }
    return copy;
}
bool slice_property_property_list_map_equal(struct slice_property_property_list_map a, struct slice_property_property_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && property_property_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_property_property_list_map_compare(struct slice_property_property_list_map a, struct slice_property_property_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = property_property_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct gesture_error_option gesture_error_option_clone(struct gesture_error_option x) {
    return x;
}
bool gesture_error_option_equal(struct gesture_error_option a, struct gesture_error_option b) {
    return a.some == b.some && (!a.some || gesture_error_equal(&a.value, &b.value));
}
int gesture_error_option_compare(struct gesture_error_option a, struct gesture_error_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return gesture_error_compare(&a.value, &b.value);
}
struct animations_option animations_option_clone(struct animations_option x) {
    struct animations_option copy = x;
    if (copy.some) copy.value = animations_clone(&copy.value);
    return copy;
}
bool animations_option_equal(struct animations_option a, struct animations_option b) {
    return a.some == b.some && (!a.some || animations_equal(&a.value, &b.value));
}
int animations_option_compare(struct animations_option a, struct animations_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return animations_compare(&a.value, &b.value);
}
struct rgba_slice_option_pair rgba_slice_option_pair_clone(const struct rgba_slice_option_pair *x) {
    return *x;
}
bool rgba_slice_option_pair_equal(const struct rgba_slice_option_pair *a, const struct rgba_slice_option_pair *b) {
    return rgba_equal(a->first, b->first) && slice_option_equal(a->second, b->second);
}
int rgba_slice_option_pair_compare(const struct rgba_slice_option_pair *a, const struct rgba_slice_option_pair *b) {
    int order = rgba_compare(a->first, b->first);
    return order ? order : slice_option_compare(a->second, b->second);
}
struct rgba_option rgba_option_clone(struct rgba_option x) {
    return x;
}
bool rgba_option_equal(struct rgba_option a, struct rgba_option b) {
    return a.some == b.some && (!a.some || rgba_equal(a.value, b.value));
}
int rgba_option_compare(struct rgba_option a, struct rgba_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return rgba_compare(a.value, b.value);
}
struct slice_rgba_slice_option_triple_list slice_rgba_slice_option_triple_list_clone(struct slice_rgba_slice_option_triple_list x) {
    struct slice_rgba_slice_option_triple_list copy = COPY(x);
    return copy;
}
bool slice_rgba_slice_option_triple_list_equal(struct slice_rgba_slice_option_triple_list a, struct slice_rgba_slice_option_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_rgba_slice_option_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_rgba_slice_option_triple_list_compare(struct slice_rgba_slice_option_triple_list a, struct slice_rgba_slice_option_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_rgba_slice_option_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_rgba_slice_option_triple slice_rgba_slice_option_triple_clone(const struct slice_rgba_slice_option_triple *x) {
    return *x;
}
bool slice_rgba_slice_option_triple_equal(const struct slice_rgba_slice_option_triple *a, const struct slice_rgba_slice_option_triple *b) {
    return slice_equal(a->first, b->first) && rgba_equal(a->second, b->second) && slice_option_equal(a->third, b->third);
}
int slice_rgba_slice_option_triple_compare(const struct slice_rgba_slice_option_triple *a, const struct slice_rgba_slice_option_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = rgba_compare(a->second, b->second);
    return order ? order : slice_option_compare(a->third, b->third);
}
struct property_property_x5 property_property_x5_clone(const struct property_property_x5 *x) {
    return *x;
}
bool property_property_x5_equal(const struct property_property_x5 *a, const struct property_property_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int property_property_x5_compare(const struct property_property_x5 *a, const struct property_property_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct pointer_phase_u64_list_pair pointer_phase_u64_list_pair_clone(const struct pointer_phase_u64_list_pair *x) {
    struct pointer_phase_u64_list_pair copy = *x;
    copy.second = u64_list_clone(copy.second);
    return copy;
}
bool pointer_phase_u64_list_pair_equal(const struct pointer_phase_u64_list_pair *a, const struct pointer_phase_u64_list_pair *b) {
    return a->first == b->first && u64_list_equal(a->second, b->second);
}
int pointer_phase_u64_list_pair_compare(const struct pointer_phase_u64_list_pair *a, const struct pointer_phase_u64_list_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : u64_list_compare(a->second, b->second);
}
struct pointer_phase_u64_list_pair_option pointer_phase_u64_list_pair_option_clone(struct pointer_phase_u64_list_pair_option x) {
    struct pointer_phase_u64_list_pair_option copy = x;
    if (copy.some) copy.value = pointer_phase_u64_list_pair_clone(&copy.value);
    return copy;
}
bool pointer_phase_u64_list_pair_option_equal(struct pointer_phase_u64_list_pair_option a, struct pointer_phase_u64_list_pair_option b) {
    return a.some == b.some && (!a.some || pointer_phase_u64_list_pair_equal(&a.value, &b.value));
}
int pointer_phase_u64_list_pair_option_compare(struct pointer_phase_u64_list_pair_option a, struct pointer_phase_u64_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return pointer_phase_u64_list_pair_compare(&a.value, &b.value);
}
struct haptic_cue_list haptic_cue_list_clone(struct haptic_cue_list x) {
    struct haptic_cue_list copy = COPY(x);
    return copy;
}
bool haptic_cue_list_equal(struct haptic_cue_list a, struct haptic_cue_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(haptic_cue_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int haptic_cue_list_compare(struct haptic_cue_list a, struct haptic_cue_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = haptic_cue_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct gesture_commit_list gesture_commit_list_clone(struct gesture_commit_list x) {
    struct gesture_commit_list copy = COPY(x);
    EACH (item, copy) *item = gesture_commit_clone(item);
    return copy;
}
bool gesture_commit_list_equal(struct gesture_commit_list a, struct gesture_commit_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(gesture_commit_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int gesture_commit_list_compare(struct gesture_commit_list a, struct gesture_commit_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = gesture_commit_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct step_position_list step_position_list_clone(struct step_position_list x) {
    struct step_position_list copy = COPY(x);
    return copy;
}
bool step_position_list_equal(struct step_position_list a, struct step_position_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int step_position_list_compare(struct step_position_list a, struct step_position_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct parse_role_list parse_role_list_clone(struct parse_role_list x) {
    struct parse_role_list copy = COPY(x);
    return copy;
}
bool parse_role_list_equal(struct parse_role_list a, struct parse_role_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int parse_role_list_compare(struct parse_role_list a, struct parse_role_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
int u64_property_property_pair_order(const void *a, const void *b) {
    return u64_property_property_pair_compare((*(const struct u64_property_property_pair *)a), (*(const struct u64_property_property_pair *)b));
}
int gesture_id_order(const void *a, const void *b) {
    return gesture_id_compare((*(const struct gesture_id *)a), (*(const struct gesture_id *)b));
}
int gesture_id_gesture_id_pair_order(const void *a, const void *b) {
    return gesture_id_gesture_id_pair_compare((*(const struct gesture_id_gesture_id_pair *)a), (*(const struct gesture_id_gesture_id_pair *)b));
}
int program_id_order(const void *a, const void *b) {
    return program_id_compare((*(const struct program_id *)a), (*(const struct program_id *)b));
}
