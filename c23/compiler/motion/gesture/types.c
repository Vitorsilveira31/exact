// motion/src/gesture/types.rs
#include "../motion.h"

// The text that Rust's derived `Debug` writes.
void engine_error_debug(struct builder *b, const struct engine_error *x);

static const uint8_t TYPES_TOUCH_ACTION_DOUBLE_TAP_ZOOM = (1 << 5);
const struct types_touch_action TYPES_TOUCH_ACTION_NONE = {.value = 0};

// types.rs:67-109
void gesture_error_put(struct builder *b, const struct gesture_error *self) {
    switch (self->kind) {
    case GESTURE_ERROR_INVALID_SAMPLE:
        put(b, format("gesture.invalid-sample: {}; supply finite viewport coordinates and monotonic non-negative timestamps",
                      self->invalid_sample));
        break;
    case GESTURE_ERROR_INVALID_SPEC:
        put(b, format("gesture.invalid-spec: {}; fix the recognizer or program bounds before registering",
                      self->invalid_spec));
        break;
    case GESTURE_ERROR_CONTACT_LIMIT_EXCEEDED:
        put(b, format("gesture.contact-limit: exceeded {} active contacts; end or cancel stale pointers first",
                      (size_t)MAX_CONTACTS));
        break;
    case GESTURE_ERROR_RECOGNIZER_LIMIT_EXCEEDED:
        put(b, format("gesture.recognizer-limit: exceeded {} recognizers; detach unused nodes before registering more",
                      (size_t)MAX_RECOGNIZERS));
        break;
    case GESTURE_ERROR_UNKNOWN_GESTURE:
        put(b, TEXT("gesture.unknown: gesture or program id is absent or detached; register it before referencing it"));
        break;
    case GESTURE_ERROR_CONFLICTING_RELATION:
        put(b, format("gesture.conflicting-relation: {}; remove the contradictory combinator edge",
                      self->conflicting_relation));
        break;
    case GESTURE_ERROR_CYCLIC_RELATION:
        put(b, TEXT("gesture.cyclic-relation: Sequence/RequireFailure edges form a cycle; break the cycle before registering"));
        break;
    case GESTURE_ERROR_DEPTH_EXCEEDED:
        put(b, format("gesture.depth-exceeded: combinator chain exceeds depth {}; flatten the gesture graph",
                      (size_t)MAX_COMBINATOR_DEPTH));
        break;
    case GESTURE_ERROR_UNOBSERVED_SLOT:
        put(b, format("gesture.unobserved-slot: node #{} property '{}' is not observed in Engine; call observe() first or supply initial_value",
                      self->unobserved_slot.node, property_property_name(self->unobserved_slot.property)));
        break;
    case GESTURE_ERROR_ENGINE_REFUSED:
        put(b, TEXT("gesture.engine-refused: "));
        engine_error_debug(b, &self->engine_refused);
        put(b, TEXT("; ensure monotonic engine clock and valid property value shape"));
        break;
    }
}

// types.rs:215-217
struct edge_yield edge_yield_default(void) {
    return (struct edge_yield){.kind = EDGE_YIELD_LEADING, .leading = {SWIPE_EDGE}};
}

// types.rs:253-263
struct platform_feel platform_feel_ios(void) {
    return (struct platform_feel){
        .slop = 4.0,
        .deceleration_tau_s = 0.25,
        .spring = {.stiffness = 300.0, .damping = 32.0, .mass = 1.0},
    };
}

// types.rs:266-276
struct platform_feel platform_feel_android(void) {
    return (struct platform_feel){
        .slop = 8.0,
        .deceleration_tau_s = 0.20,
        .spring = {.stiffness = 320.0, .damping = 34.0, .mass = 1.0},
    };
}

// types.rs:279-289
struct platform_feel platform_feel_web(void) {
    return (struct platform_feel){
        .slop = 4.0,
        .deceleration_tau_s = 0.20,
        .spring = {.stiffness = 280.0, .damping = 30.0, .mass = 1.0},
    };
}

// types.rs:341-341
const struct types_touch_action TYPES_TOUCH_ACTION_AUTO = {.value = 0b0011'1111};

// types.rs:348-350
struct types_touch_action types_touch_action_from_bits(uint8_t bits) {
    return (struct types_touch_action){.value = bits & 0b0011'1111};
}

// types.rs:353-355
uint8_t types_touch_action_bits(struct types_touch_action self) {
    return self.value;
}

// types.rs:358-366
struct types_touch_action types_touch_action_intersect(struct types_touch_action self,
                                                       struct types_touch_action other) {
    uint8_t m = self.value & other.value;
    // CSS cannot preserve double-tap-zoom when any pan or pinch bit is restricted.
    if (m == TYPES_TOUCH_ACTION_AUTO.value)
        return TYPES_TOUCH_ACTION_AUTO;
    return (struct types_touch_action){.value = m & ~TYPES_TOUCH_ACTION_DOUBLE_TAP_ZOOM};
}

// types.rs:494-508
struct gesture_spec gesture_spec_pan(enum pan_axes axes) {
    struct edge_yield edge = {.kind = EDGE_YIELD_NONE};
    if (axes == PAN_AXES_HORIZONTAL)
        edge = edge_yield_default();
    return (struct gesture_spec){
        .kind = GESTURE_SPEC_PAN,
        .pan =
            {
                .axes = axes,
                .min_distance = SLOP,
                .min_pointers = 1,
                .max_pointers = 1,
                .lock_angle_rad = M_PI_4,
                .cross_slop = {},
                .edge_yield = edge,
            },
    };
}

// types.rs:511-524
void gesture_spec_raise_to_slop(struct gesture_spec *self, double slop) {
    switch (self->kind) {
    case GESTURE_SPEC_PAN:
        self->pan.min_distance = fmax(self->pan.min_distance, slop);
        if (self->pan.cross_slop.some)
            self->pan.cross_slop.value = fmax(self->pan.cross_slop.value, slop);
        break;
    case GESTURE_SPEC_TAP:
        self->tap.max_slop = fmax(self->tap.max_slop, slop);
        break;
    default:
        break;
    }
}

// types.rs:527-531
struct gesture_spec gesture_spec_pinch(void) {
    return (struct gesture_spec){.kind = GESTURE_SPEC_PINCH, .pinch = {.min_scale_delta = 0.02}};
}

// types.rs:534-538
struct gesture_spec gesture_spec_rotate(void) {
    return (struct gesture_spec){.kind = GESTURE_SPEC_ROTATE, .rotate = {.min_angle_rad = 0.05}};
}

// The closures `check`, `non_neg` and `pos` of `validate`: a refused check writes its error.
static bool validate_check(bool ok, struct slice message, struct gesture_error *error) {
    if (!ok)
        *error = (struct gesture_error){.kind = GESTURE_ERROR_INVALID_SPEC, .invalid_spec = message};
    return ok;
}

static bool validate_non_neg(double v, struct slice message, struct gesture_error *error) {
    return validate_check(isfinite(v) && v >= 0.0, message, error);
}

static bool validate_pos(double v, struct slice message, struct gesture_error *error) {
    return validate_check(isfinite(v) && v > 0.0, message, error);
}

// types.rs:541-623
bool gesture_spec_validate(const struct gesture_spec *self, struct gesture_error *error) {
    switch (self->kind) {
    case GESTURE_SPEC_TAP:
        TRY(validate_non_neg(self->tap.max_slop, TEXT("tap max_slop must be finite >= 0"), error));
        TRY(validate_pos(self->tap.max_duration_s, TEXT("tap max_duration_s must be finite > 0"), error));
        TRY(validate_check(self->tap.required_taps != 0, TEXT("tap required_taps must be >= 1"), error));
        TRY(validate_non_neg(self->tap.max_tap_gap_s, TEXT("tap max_tap_gap_s must be finite >= 0"), error));
        TRY(validate_pos(self->tap.max_tap_distance, TEXT("tap max_tap_distance must be finite > 0"), error));
        break;
    case GESTURE_SPEC_LONG_PRESS:
        TRY(validate_non_neg(self->long_press.min_duration_s,
                             TEXT("long_press min_duration_s must be finite >= 0"), error));
        TRY(validate_non_neg(self->long_press.max_slop, TEXT("long_press max_slop must be finite >= 0"),
                             error));
        break;
    case GESTURE_SPEC_PAN:
        TRY(validate_non_neg(self->pan.min_distance, TEXT("pan min_distance must be finite >= 0"), error));
        if (self->pan.cross_slop.some) {
            TRY(validate_pos(self->pan.cross_slop.value, TEXT("pan cross-slop must be finite > 0"), error));
            TRY(validate_check(self->pan.axes != PAN_AXES_ANY, TEXT("pan cross-slop needs the axis x or y"),
                               error));
        }
        TRY(validate_check(
            self->pan.min_pointers != 0 && self->pan.max_pointers >= self->pan.min_pointers
                && (size_t)self->pan.max_pointers <= MAX_CONTACTS,
            TEXT("pan pointer counts must satisfy 1 <= min_pointers <= max_pointers <= MAX_CONTACTS"),
            error));
        TRY(validate_check(isfinite(self->pan.lock_angle_rad) && self->pan.lock_angle_rad > 0.0
                               && self->pan.lock_angle_rad < M_PI_2,
                           TEXT("pan lock_angle_rad must lie strictly in (0, pi/2)"), error));
        switch (self->pan.edge_yield.kind) {
        case EDGE_YIELD_NONE:
            break;
        case EDGE_YIELD_LEADING:
            TRY(validate_non_neg(self->pan.edge_yield.leading.inset,
                                 TEXT("edge_yield inset must be finite >= 0"), error));
            break;
        case EDGE_YIELD_BOTH_EDGES:
            TRY(validate_non_neg(self->pan.edge_yield.both_edges.leading_inset,
                                 TEXT("edge_yield insets must be finite >= 0"), error));
            TRY(validate_non_neg(self->pan.edge_yield.both_edges.trailing_inset,
                                 TEXT("edge_yield insets must be finite >= 0"), error));
            break;
        }
        break;
    case GESTURE_SPEC_PINCH:
        TRY(validate_non_neg(self->pinch.min_scale_delta, TEXT("pinch min_scale_delta must be finite >= 0"),
                             error));
        break;
    case GESTURE_SPEC_ROTATE:
        TRY(validate_non_neg(self->rotate.min_angle_rad, TEXT("rotate min_angle_rad must be finite >= 0"),
                             error));
        break;
    }
    return true;
}
