// motion/src/gesture/dsl.rs
#include "../motion.h"

static bool dsl_invalid(struct gesture_error *error, struct slice message);
static bool height_drag_kv(void *context, struct slice k, struct slice v, struct gesture_error *error);
static bool photo_transform_kv(void *context, struct slice k, struct slice v, struct gesture_error *error);
static bool tap_kv(void *context, struct slice k, struct slice v, struct gesture_error *error);
static bool long_press_kv(void *context, struct slice k, struct slice v, struct gesture_error *error);
static bool pinch_kv(void *context, struct slice k, struct slice v, struct gesture_error *error);
static bool rotate_kv(void *context, struct slice k, struct slice v, struct gesture_error *error);

static bool dsl_invalid(struct gesture_error *error, struct slice message) {
    *error = (struct gesture_error){GESTURE_ERROR_INVALID_SPEC, .invalid_spec = message};
    return false;
}

// dsl.rs:404-416
bool dsl_parse_knee(struct slice text, struct f64_f64_option_pair *out, struct gesture_error *error) {
#if MOTION_PERCENT_KNEE
    struct slice percent_text = {};
    if (slice_strip_suffix(text, TEXT("%"), &percent_text)) {
        double percent;
        TRY(dsl_parse_f64(percent_text, &percent, error));
        if (!(percent > 0.0 && percent <= 100.0))
            return dsl_invalid(error, TEXT("a knee in percent must be over 0% and at most 100%"));
        *out = (struct f64_f64_option_pair){SWIPE_KNEE, {true, percent}};
        return true;
    }
#endif
    double distance;
    TRY(dsl_parse_f64(text, &distance, error));
    *out = (struct f64_f64_option_pair){distance, {}};
    return true;
}

// dsl.rs:418-452
bool dsl_parse_detents(struct slice_list args, struct gesture_program *out, struct gesture_error *error) {
    if (!args.count)
        return dsl_invalid(error, TEXT("detents() requires property and at least one detent"));
    enum property_property prop = PROPERTY_PROPERTY_TRANSLATE;
    struct f64_list detents = {};
    double resistance = SWIPE_RESISTANCE;
    enum scroll_policy scroll = SCROLL_POLICY_DIRECTIONAL_LOCK;
    uint32_t start_idx = 0;
    if (slice_is(args.at[0], "translate")) {
        start_idx = 1;
    } else if (slice_is(args.at[0], "height")) {
        prop = PROPERTY_PROPERTY_HEIGHT;
        start_idx = 1;
    }
    for (uint32_t i = start_idx; i < args.count; i++) {
        struct slice key = {}, value = {};
        if (!slice_split_once(args.at[i], TEXT("="), &key, &value)) {
            double detent;
            TRY(dsl_parse_f64(args.at[i], &detent, error));
            PUSH(&detents, detent);
            continue;
        }
        struct slice name = slice_trim(key), text = slice_trim(value);
        if (slice_is(name, "resistance"))
            TRY(dsl_parse_f64(text, &resistance, error));
        else if (slice_is(name, "scroll"))
            TRY(dsl_parse_scroll(text, &scroll, error));
        else
            return dsl_invalid(error, TEXT("unknown detents parameter"));
    }
    *out = dsl_with_scroll(gesture_program_sheet_detents(0, prop, detents, resistance), scroll);
    return true;
}

struct height_drag_options {
    double *min_h, *max_h;
    struct f64_list *detents;
    enum scroll_policy *scroll;
};

static bool height_drag_kv(void *context, struct slice k, struct slice v, struct gesture_error *error) {
    struct height_drag_options *o = context;
    if (slice_is(k, "min"))
        return dsl_parse_f64(v, o->min_h, error);
    if (slice_is(k, "max"))
        return dsl_parse_f64(v, o->max_h, error);
    if (slice_is(k, "detents")) {
        struct slice_list tokens = slice_split_whitespace(v);
        EACH (tok, tokens) {
            double detent;
            TRY(dsl_parse_f64(*tok, &detent, error));
            PUSH(o->detents, detent);
        }
        return true;
    }
    if (slice_is(k, "scroll"))
        return dsl_parse_scroll(v, o->scroll, error);
    return dsl_invalid(error, TEXT("unknown height-drag parameter"));
}

// dsl.rs:454-475
bool dsl_parse_height_drag(struct slice_list args, struct gesture_program *out, struct gesture_error *error) {
    double min_h = 0.0, max_h = 600.0;
    struct f64_list detents = {};
    enum scroll_policy scroll = SCROLL_POLICY_BLOCK_SCROLL;
    struct height_drag_options options = {&min_h, &max_h, &detents, &scroll};
    TRY(dsl_for_each_kv(args, TEXT("height-drag() expects key=value arguments"), height_drag_kv, &options,
                        error));
    *out = dsl_with_scroll(gesture_program_height_drag(0, min_h, max_h, detents), scroll);
    return true;
}

struct photo_transform_options {
    double *min_scale, *max_scale, *cx, *cy;
    enum scroll_policy *scroll;
};

static bool photo_transform_kv(void *context, struct slice k, struct slice v, struct gesture_error *error) {
    struct photo_transform_options *o = context;
    if (slice_is(k, "min-scale"))
        return dsl_parse_f64(v, o->min_scale, error);
    if (slice_is(k, "max-scale"))
        return dsl_parse_f64(v, o->max_scale, error);
    if (slice_is(k, "cx"))
        return dsl_parse_f64(v, o->cx, error);
    if (slice_is(k, "cy"))
        return dsl_parse_f64(v, o->cy, error);
    if (slice_is(k, "scroll"))
        return dsl_parse_scroll(v, o->scroll, error);
    return dsl_invalid(error, TEXT("unknown photo-transform parameter"));
}

// dsl.rs:477-503
bool dsl_parse_photo_transform(struct slice_list args, struct gesture_program *out,
                               struct gesture_error *error) {
    double min_scale = 1.0, max_scale = 4.0, cx = 0.0, cy = 0.0;
    enum scroll_policy scroll = SCROLL_POLICY_BLOCK_SCROLL;
    struct photo_transform_options options = {&min_scale, &max_scale, &cx, &cy, &scroll};
    TRY(dsl_for_each_kv(args, TEXT("photo-transform() expects key=value arguments"), photo_transform_kv,
                        &options, error));
    *out = dsl_with_scroll(
        gesture_program_photo_transform(0, (struct f64_x2){{cx, cy}}, min_scale, max_scale), scroll);
    return true;
}

struct tap_options {
    uint8_t *required_taps;
    double *max_slop, *max_duration_s, *max_tap_gap_s;
    enum scroll_policy *scroll;
};

static bool tap_kv(void *context, struct slice k, struct slice v, struct gesture_error *error) {
    struct tap_options *o = context;
    if (slice_is(k, "taps")) {
        if (!slice_u8(v, o->required_taps))
            return dsl_invalid(error, TEXT("taps must be an integer 1..=5"));
        return true;
    }
    if (slice_is(k, "slop"))
        return dsl_parse_f64(v, o->max_slop, error);
    if (slice_is(k, "max-duration"))
        return dsl_parse_f64(v, o->max_duration_s, error);
    if (slice_is(k, "gap"))
        return dsl_parse_f64(v, o->max_tap_gap_s, error);
    if (slice_is(k, "scroll"))
        return dsl_parse_scroll(v, o->scroll, error);
    return dsl_invalid(error, TEXT("unknown tap parameter"));
}

// dsl.rs:505-533
bool dsl_parse_tap(struct slice_list args, struct gesture_clause *out, struct gesture_error *error) {
    uint8_t required_taps = 1;
    double max_slop = SLOP, max_duration_s = 0.35, max_tap_gap_s = 0.30;
    enum scroll_policy scroll = SCROLL_POLICY_DIRECTIONAL_LOCK;
    struct tap_options options = {&required_taps, &max_slop, &max_duration_s, &max_tap_gap_s, &scroll};
    TRY(dsl_for_each_kv(args, TEXT("tap() expects key=value arguments"), tap_kv, &options, error));
    struct gesture_spec spec = {GESTURE_SPEC_TAP,
                                .tap = {max_slop, max_duration_s, required_taps, max_tap_gap_s, 40.0}};
    *out = (struct gesture_clause){GESTURE_CLAUSE_RECOGNIZER, .recognizer = {spec, scroll}};
    return true;
}

struct long_press_options {
    double *min_duration_s, *max_slop;
    enum scroll_policy *scroll;
};

static bool long_press_kv(void *context, struct slice k, struct slice v, struct gesture_error *error) {
    struct long_press_options *o = context;
    if (slice_is(k, "duration"))
        return dsl_parse_f64(v, o->min_duration_s, error);
    if (slice_is(k, "slop"))
        return dsl_parse_f64(v, o->max_slop, error);
    if (slice_is(k, "scroll"))
        return dsl_parse_scroll(v, o->scroll, error);
    return dsl_invalid(error, TEXT("unknown long-press parameter"));
}

// dsl.rs:535-553
bool dsl_parse_long_press(struct slice_list args, struct gesture_clause *out, struct gesture_error *error) {
    double min_duration_s = 0.40, max_slop = 10.0;
    enum scroll_policy scroll = SCROLL_POLICY_BLOCK_SCROLL;
    struct long_press_options options = {&min_duration_s, &max_slop, &scroll};
    TRY(dsl_for_each_kv(args, TEXT("long-press() expects key=value arguments"), long_press_kv, &options,
                        error));
    struct gesture_spec spec = {GESTURE_SPEC_LONG_PRESS, .long_press = {min_duration_s, max_slop}};
    *out = (struct gesture_clause){GESTURE_CLAUSE_RECOGNIZER, .recognizer = {spec, scroll}};
    return true;
}

// dsl.rs:555-617
bool dsl_parse_pan(struct slice_list args, struct gesture_clause *out, struct gesture_error *error) {
    enum pan_axes axes = PAN_AXES_ANY;
    double min_distance = SLOP;
    struct f64_option cross_slop = {};
    uint8_t min_pointers = 1, max_pointers = 1;
    enum scroll_policy scroll = SCROLL_POLICY_DIRECTIONAL_LOCK;
    for (uint32_t idx = 0; idx < args.count; idx++) {
        struct slice arg = args.at[idx];
        struct slice key = {}, value = {};
        if (slice_split_once(arg, TEXT("="), &key, &value)) {
            struct slice name = slice_trim(key), text = slice_trim(value);
            if (slice_is(name, "slop")) {
                TRY(dsl_parse_f64(text, &min_distance, error));
            } else if (slice_is(name, "cross-slop")) {
                double slop;
                TRY(dsl_parse_f64(text, &slop, error));
                cross_slop = (struct f64_option){true, slop};
            } else if (slice_is(name, "pointers")) {
                struct slice from = {}, to = {};
                if (slice_split_once(text, TEXT(".."), &from, &to)) {
                    if (!slice_u8(from, &min_pointers))
                        return dsl_invalid(error, TEXT("invalid min pointers"));
                    if (!slice_u8(to, &max_pointers))
                        return dsl_invalid(error, TEXT("invalid max pointers"));
                } else {
                    if (!slice_u8(text, &min_pointers))
                        return dsl_invalid(error, TEXT("invalid pointer count"));
                    max_pointers = min_pointers;
                }
            } else if (slice_is(name, "scroll")) {
                TRY(dsl_parse_scroll(text, &scroll, error));
            } else {
                return dsl_invalid(error, TEXT("unknown pan parameter"));
            }
        } else if (idx == 0) {
            if (slice_is(arg, "x") || slice_is(arg, "horizontal"))
                axes = PAN_AXES_HORIZONTAL;
            else if (slice_is(arg, "y") || slice_is(arg, "vertical"))
                axes = PAN_AXES_VERTICAL;
            else if (slice_is(arg, "any"))
                axes = PAN_AXES_ANY;
            else
                return dsl_invalid(error, TEXT("pan axis must be x, y, or any"));
        } else {
            return dsl_invalid(error, TEXT("unexpected positional argument in pan()"));
        }
    }
    struct edge_yield edge_yield = {EDGE_YIELD_NONE};
    if (axes == PAN_AXES_HORIZONTAL)
        edge_yield = (struct edge_yield){EDGE_YIELD_LEADING, .leading = {SWIPE_EDGE}};
    struct gesture_spec spec = {GESTURE_SPEC_PAN, .pan = {axes, min_distance, min_pointers, max_pointers,
                                                          M_PI / 4.0, cross_slop, edge_yield}};
    *out = (struct gesture_clause){GESTURE_CLAUSE_RECOGNIZER, .recognizer = {spec, scroll}};
    return true;
}

struct pinch_options {
    double *min_scale_delta;
    enum scroll_policy *scroll;
};

static bool pinch_kv(void *context, struct slice k, struct slice v, struct gesture_error *error) {
    struct pinch_options *o = context;
    if (slice_is(k, "min-delta"))
        return dsl_parse_f64(v, o->min_scale_delta, error);
    if (slice_is(k, "scroll"))
        return dsl_parse_scroll(v, o->scroll, error);
    return dsl_invalid(error, TEXT("unknown pinch parameter"));
}

// dsl.rs:619-633
bool dsl_parse_pinch(struct slice_list args, struct gesture_clause *out, struct gesture_error *error) {
    double min_scale_delta = 0.05;
    enum scroll_policy scroll = SCROLL_POLICY_BLOCK_SCROLL;
    struct pinch_options options = {&min_scale_delta, &scroll};
    TRY(dsl_for_each_kv(args, TEXT("pinch() expects key=value arguments"), pinch_kv, &options, error));
    struct gesture_spec spec = {GESTURE_SPEC_PINCH, .pinch = {min_scale_delta}};
    *out = (struct gesture_clause){GESTURE_CLAUSE_RECOGNIZER, .recognizer = {spec, scroll}};
    return true;
}

struct rotate_options {
    double *min_angle_rad;
    enum scroll_policy *scroll;
};

static bool rotate_kv(void *context, struct slice k, struct slice v, struct gesture_error *error) {
    struct rotate_options *o = context;
    if (slice_is(k, "min-deg")) {
        double degrees;
        TRY(dsl_parse_f64(v, &degrees, error));
        *o->min_angle_rad = degrees * (M_PI / 180.0);
        return true;
    }
    if (slice_is(k, "scroll"))
        return dsl_parse_scroll(v, o->scroll, error);
    return dsl_invalid(error, TEXT("unknown rotate parameter"));
}

// dsl.rs:635-649
bool dsl_parse_rotate(struct slice_list args, struct gesture_clause *out, struct gesture_error *error) {
    double min_angle_rad = 5.0 * (M_PI / 180.0);
    enum scroll_policy scroll = SCROLL_POLICY_BLOCK_SCROLL;
    struct rotate_options options = {&min_angle_rad, &scroll};
    TRY(dsl_for_each_kv(args, TEXT("rotate() expects key=value arguments"), rotate_kv, &options, error));
    struct gesture_spec spec = {GESTURE_SPEC_ROTATE, .rotate = {min_angle_rad}};
    *out = (struct gesture_clause){GESTURE_CLAUSE_RECOGNIZER, .recognizer = {spec, scroll}};
    return true;
}

// dsl.rs:651-661
bool dsl_parse_rel_pair(struct slice_list args, struct dsl_relation (*build)(void *context, size_t, size_t),
                        void *context, struct dsl_relation *out, struct gesture_error *error) {
    if (args.count != 2)
        return dsl_invalid(error, TEXT("combinator requires exactly 2 clause indices"));
    size_t first, second;
    TRY(dsl_parse_usize(args.at[0], &first, error));
    TRY(dsl_parse_usize(args.at[1], &second, error));
    *out = build(context, first, second);
    return true;
}

// dsl.rs:663-693
bool dsl_parse_sequence(struct slice_list args, struct dsl_relation *out, struct gesture_error *error) {
    if (args.count < 2 || args.count > 3)
        return dsl_invalid(error, TEXT("sequence() requires 2 clause indices and optional gap=<seconds>"));
    size_t first, second;
    TRY(dsl_parse_usize(args.at[0], &first, error));
    TRY(dsl_parse_usize(args.at[1], &second, error));
    struct sequence_mode mode = {SEQUENCE_MODE_ON_FIRST_BEGAN};
    if (args.count == 3) {
        struct slice key = {}, value = {};
        if (!slice_split_once(args.at[2], TEXT("="), &key, &value) || !slice_is(slice_trim(key), "gap"))
            return dsl_invalid(error, TEXT("sequence() 3rd argument must be gap=<seconds>"));
        double max_gap_s;
        TRY(dsl_parse_f64(slice_trim(value), &max_gap_s, error));
        mode = (struct sequence_mode){SEQUENCE_MODE_ON_FIRST_ENDED, .on_first_ended = {max_gap_s}};
    }
    *out = (struct dsl_relation){DSL_RELATION_SEQUENCE, .sequence = {first, second, mode}};
    return true;
}
