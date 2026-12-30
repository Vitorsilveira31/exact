// web/motion/src/lib.rs and abi.rs. Each document creates its own WebAssembly instance.
#include "motion-abi.h"

struct playing {
    uint64_t node;
    enum property_property property;
    struct spring_descriptor descriptor;
    double end;
};
LIST(playing_list, struct playing);
LIST(held_tokens, struct hold_token);
LIST(held_pairs, struct transform_hold);

#ifdef EXACT_MOTION_TAP
enum { INPUT_LIMIT = 3 * 64 };
#else
enum { INPUT_LIMIT = 64 };
#endif

struct motion_session {
    struct engine engine;
    struct gesture_runtime gestures;
    struct u64_set enabled;
    struct playing_list playing;
    struct held_tokens holds;
    struct held_pairs pairs;
    struct velocity_tracker pan;
    uint32_t pan_view;
    bool tracking;
    struct u8_list text;
    struct f64_list ops, events;
    double scratch[4], input[INPUT_LIMIT];
    uint32_t count;
};

// JavaScript reads memory.buffer before m_out and m_gp_events_out. A collection
// in either getter could grow the memory and detach that buffer.
static struct motion_session *session(void) {
    static struct motion_session state;
    return &state;
}

static struct motion_session *motion(void) {
    struct motion_session *state = session();
    if (!state->engine.links) {
        heap_root(state, sizeof *state);
        state->engine = engine_new();
        memset(&state->engine.lowered, 1, sizeof state->engine.lowered);
        state->gestures = gesture_runtime_new();
    } else {
        heap_rest();
    }
    return state;
}

struct f64_list *motion_ops(void) {
    return &motion()->ops;
}

MOTION_EXPORT(m_in)
uint8_t *m_in(uint32_t length) {
    struct u8_list *text = &motion()->text;
    if (length > INT32_MAX)
        return nullptr;
    if (length > text->room)
        array_reserve_bytes((void **)&text->at, &text->room, length, 1);
    if (length)
        memset(text->at, 0, length);
    text->count = length;
    return text->at;
}

MOTION_EXPORT(m_out)
double *m_out(void) {
    return session()->ops.at;
}

MOTION_EXPORT(m_scratch)
double m_scratch(uint32_t i) {
    return session()->scratch[i & 3];
}

static struct slice input_text(const struct motion_session *state, uint32_t length) {
    const char *bytes = (const char *)state->text.at;
    return valid_utf8(bytes, length) ? (struct slice){bytes, length} : lossy_utf8(bytes, length);
}

static bool node_id(double value) {
    return value >= 0 && value <= 9007199254740991.0 && value == floor(value);
}

static bool translates(const struct engine *engine, uint64_t id) {
    const struct transitions *rows = u64_transitions_map_get(engine->transitions, id);
    const struct transition *row = rows ? transitions_matching(rows, PROPERTY_PROPERTY_TRANSLATE) : nullptr;
    return row && transition_governing(row, PROPERTY_PROPERTY_TRANSLATE).timing.kind == TIMING_FUNCTION_SPRING;
}

MOTION_EXPORT(m_transitions)
uint32_t m_transitions(double id, uint32_t length) {
    struct motion_session *state = motion();
    if (!node_id(id) || length > state->text.count)
        return 0;
    struct slice text = input_text(state, length);
    struct parse_error refused;
    struct transitions rows;
    struct slice trimmed = slice_trim(text);
    bool initial = !trimmed.length || slice_is(slice_ascii_lower(trimmed), "unset");
    bool valid = initial || transitions_parse(text, &rows, &refused);
    if (initial || !valid)
        rows.value = LIST_OF(struct transition_list, TRANSITION_INITIAL);
    bool before = translates(&state->engine, id);
    struct engine_error error;
    bool applied = engine_set_transitions(&state->engine, id, rows, &error);
    if (!before && translates(&state->engine, id))
        u64_set_add(&state->enabled, id);
    else
        u64_set_remove(&state->enabled, id);
    return valid && applied;
}

MOTION_EXPORT(m_translate_box)
void m_translate_box(double id, double width, double height) {
    if (node_id(id))
        engine_set_translate_box(&motion()->engine, id, (struct f64_f64_pair_option){true, {width, height}});
}

static bool seek(struct engine *engine, double now) {
    struct engine_error error;
    return engine_advance(engine, fmax(now, engine_now(engine)), &error);
}

MOTION_EXPORT(m_observe_cause)
uint32_t m_observe_cause(double id, double x, double y, double px, double py, double scale,
                         double rotate, double opacity, uint32_t supplied, double vx, double vy,
                         uint32_t cause, double now) {
    struct motion_session *state = motion();
    if (!node_id(id) || !seek(&state->engine, now))
        return 0;
    struct motion_property_value targets[] = {
        motion_property_value_four(x, y, px, py), motion_property_value_scalar(scale),
        motion_property_value_scalar(rotate), motion_property_value_scalar(opacity)
    };
    bool enabled = u64_set_remove(&state->enabled, id);
    enum layout_cause why = cause == 1 ? LAYOUT_CAUSE_ENVIRONMENT : LAYOUT_CAUSE_APPLICATION;
    for (unsigned i = 0; i < 4; ++i) {
        struct change change = {.node = id, .property = i, .value = targets[i]};
        if (!i && supplied) {
            struct motion_property_value_option previous = engine_target(&state->engine, id, i);
            if (enabled || !previous.some || !motion_property_value_equal(&previous.value, &targets[i]))
                change.velocity = (struct motion_property_value_option){true, motion_property_value_new(vx, vy)};
        }
        struct engine_error error;
        if (!engine_observe_full(&state->engine, change, why, &error))
            return 0;
    }
    return 1;
}

MOTION_EXPORT(m_observe)
uint32_t m_observe(double id, double x, double y, double px, double py, double scale, double rotate,
                   double opacity, uint32_t supplied, double vx, double vy, double now) {
    return m_observe_cause(id, x, y, px, py, scale, rotate, opacity, supplied, vx, vy, 0, now);
}

MOTION_EXPORT(m_set_visible)
void m_set_visible(double id, uint32_t visible) {
    if (node_id(id))
        engine_set_visible_full(&motion()->engine, id, visible != 0);
}

MOTION_EXPORT(m_set_still)
void m_set_still(uint32_t still) {
    engine_set_still(&motion()->engine, still != 0);
}

MOTION_EXPORT(m_gp_translate_target)
uint32_t m_gp_translate_target(double id) {
    struct motion_session *state = motion();
    if (!node_id(id) || engine_is_held(&state->engine, id, PROPERTY_PROPERTY_TRANSLATE))
        return 0;
    struct motion_property_value_option target = engine_target(&state->engine, id, PROPERTY_PROPERTY_TRANSLATE);
    if (!target.some)
        return 0;
    struct f64_x4 values = motion_property_value_components(target.value);
    memcpy(state->scratch, values.at, sizeof values.at);
    return 1;
}

MOTION_EXPORT(m_height)
uint32_t m_height(double id, double height, double now) {
    struct engine *engine = &motion()->engine;
    struct engine_error error;
    struct change change = {.property = PROPERTY_PROPERTY_HEIGHT, .value = motion_property_value_scalar(height)};
    if (!node_id(id))
        return 0;
    change.node = id;
    return seek(engine, now) && engine_observe(engine, change, &error);
}

static struct playing *playing(struct motion_session *state, uint64_t id, enum property_property property) {
    EACH (item, state->playing)
        if (item->node == id && item->property == property)
            return item;
    return nullptr;
}

static void forget(struct motion_session *state, struct playing *item) {
    if (item)
        *item = state->playing.at[--state->playing.count];
}

static void prune(struct motion_session *state) {
    struct held_tokens *holds = &state->holds;
    for (uint32_t i = holds->count; i-- != 0;)
        if (!engine_has_hold(&state->engine, holds->at[i]))
            holds->at[i] = holds->at[--holds->count];
    struct held_pairs *pairs = &state->pairs;
    for (uint32_t i = pairs->count; i-- != 0;) {
        struct transform_hold *pair = &pairs->at[i];
        if (!engine_has_hold(&state->engine, pair->translate.token) &&
            !engine_has_hold(&state->engine, pair->scale.token))
            *pair = pairs->at[--pairs->count];
    }
}

static const struct hold_token *live(const struct motion_session *state, double serial) {
    EACH (token, state->holds)
        if (token->serial == serial && engine_has_hold(&state->engine, *token))
            return token;
    return nullptr;
}

static void capture(struct motion_session *state, struct hold_token token) {
    PUSH(&state->holds, token);
    forget(state, playing(state, token.node, token.property));
}

static void write_point(struct motion_session *state, struct motion_property_value point) {
    state->scratch[0] = point.x;
    state->scratch[1] = point.y;
}

MOTION_EXPORT(m_begin)
double m_begin(double id, uint32_t property, double x, double y, double now) {
    struct motion_session *state = motion();
    if (!node_id(id) || property > PROPERTY_PROPERTY_HEIGHT ||
        !engine_value(&state->engine, id, property).some)
        return 0;
    struct hold_start_option start;
    struct engine_error error;
    struct motion_property_value_option shown = {true, motion_property_value_new(x, y)};
    if (!engine_begin_hold(&state->engine, id, property, now, shown, &start, &error) || !start.some)
        return 0;
    prune(state);
    capture(state, start.value.token);
    write_point(state, start.value.value);
    return start.value.token.serial;
}

static struct motion_property_value_x2 transform(double x, double y, double scale) {
    return (struct motion_property_value_x2){
        .at = {motion_property_value_new(x, y), motion_property_value_scalar(scale)}
    };
}

MOTION_EXPORT(m_pair_begin)
double m_pair_begin(double id, double x, double y, double scale, double now) {
    struct motion_session *state = motion();
    if (!node_id(id))
        return 0;
    struct transform_hold_option pair;
    struct engine_error error;
    struct motion_property_value_x2_option shown = {true, transform(x, y, scale)};
    if (!engine_begin_transform_hold(&state->engine, id, now, shown, &pair, &error) || !pair.some)
        return 0;
    prune(state);
    capture(state, pair.value.translate.token);
    capture(state, pair.value.scale.token);
    PUSH(&state->pairs, pair.value);
    write_point(state, pair.value.translate.value);
    state->scratch[2] = pair.value.scale.value.x;
    state->scratch[3] = pair.value.scale.token.serial;
    return pair.value.translate.token.serial;
}

MOTION_EXPORT(m_pair_update)
uint32_t m_pair_update(double serial, double x, double y, double scale, double now) {
    struct motion_session *state = motion();
    EACH (pair, state->pairs) {
        if (pair->translate.token.serial != serial)
            continue;
        bool accepted;
        struct engine_error error;
        return engine_update_transform_hold(&state->engine, *pair, now, transform(x, y, scale),
                                            &accepted, &error) && accepted;
    }
    return 0;
}

MOTION_EXPORT(m_update)
uint32_t m_update(double serial, double x, double y, double now) {
    struct motion_session *state = motion();
    const struct hold_token *token = live(state, serial);
    bool accepted;
    struct engine_error error;
    return token && engine_update_hold(&state->engine, *token, now, motion_property_value_new(x, y),
                                       &accepted, &error) && accepted;
}

static struct motion_property_value finite_velocity(struct motion_property_value v) {
    return isfinite(v.x) && isfinite(v.y) ? v : (struct motion_property_value){};
}

static struct motion_property_value measured(const struct motion_session *state,
                                             const struct hold_token *token, double now) {
    if (token) {
        struct motion_property_value_option v = engine_hold_velocity(&state->engine, *token, now);
        if (v.some)
            return finite_velocity(v.value);
    }
    return (struct motion_property_value){};
}

MOTION_EXPORT(m_end)
uint32_t m_end(double serial, double vx, double vy, uint32_t mode, double now) {
    struct motion_session *state = motion();
    const struct hold_token *token = live(state, serial);
    if (!token)
        return 0;
    struct hold_end end = {.kind = HOLD_END_CANCEL};
    if (mode == 0 || mode == 2) {
        end.kind = HOLD_END_RELEASE;
        end.release.velocity = mode == 2 ? measured(state, token, now) : motion_property_value_new(vx, vy);
    }
    bool accepted;
    struct engine_error error;
    if (!engine_end_hold(&state->engine, *token, now, end, &accepted, &error))
        return 2;
    if (accepted)
        prune(state);
    return accepted;
}

MOTION_EXPORT(m_measured)
void m_measured(double serial, double now) {
    struct motion_session *state = motion();
    write_point(state, measured(state, live(state, serial), now));
}

MOTION_EXPORT(m_track)
uint32_t m_track(double serial, double x, double y, double now) {
    struct motion_session *state = motion();
    const struct hold_token *token = live(state, serial);
    return token && engine_track_hold_full(&state->engine, *token, now, motion_property_value_new(x, y));
}

MOTION_EXPORT(m_held)
double m_held(double serial) {
    struct motion_session *state = motion();
    const struct hold_token *token = live(state, serial);
    if (!token)
        return 0;
    state->scratch[0] = token->property;
    return token->node;
}

MOTION_EXPORT(m_unheight)
uint32_t m_unheight(double id) {
    struct motion_session *state = motion();
    if (!node_id(id))
        return 0;
    forget(state, playing(state, id, PROPERTY_PROPERTY_HEIGHT));
    return engine_remove_property(&state->engine, id, PROPERTY_PROPERTY_HEIGHT);
}

MOTION_EXPORT(m_remove)
void m_remove(double id) {
    struct motion_session *state = motion();
    if (!node_id(id))
        return;
    gesture_runtime_detach_node(&state->gestures, id, &state->engine);
    engine_remove(&state->engine, id);
    prune(state);
    u64_set_remove(&state->enabled, id);
    for (uint32_t i = state->playing.count; i-- != 0;)
        if (state->playing.at[i].node == id)
            forget(state, &state->playing.at[i]);
}

#define APPEND(destination, ...) do { \
    double values_[] = {__VA_ARGS__}; \
    for (unsigned index_ = 0; index_ < sizeof values_ / sizeof values_[0]; ++index_) \
        PUSH(destination, values_[index_]); \
} while (0)

MOTION_EXPORT(m_lower)
uint32_t m_lower(double now) {
    struct motion_session *state = motion();
    struct engine *engine = &state->engine;
    struct f64_list *out = &state->ops;
    out->count = 0;
    if (!seek(engine, now))
        return 0;
    now = engine_now(engine);
    EACH (p, engine_frame(engine)) {
        struct playing *old = playing(state, p->node, p->property);
        if (engine_is_held(engine, p->node, p->property)) {
            forget(state, old);
            continue;
        }
        unsigned property = p->property > PROPERTY_PROPERTY_HEIGHT ? PROPERTY_PROPERTY_HEIGHT : p->property;
        struct spring_descriptor_option descriptor = engine_spring_descriptor_full(engine, p->node, p->property);
        if (!descriptor.some) {
            if (old && (now < old->end || !motion_property_value_equal(&p->value, &old->descriptor.target)))
                APPEND(out, 2, (double)p->node, property);
            forget(state, old);
            continue;
        }
        if (old && spring_descriptor_equal(&old->descriptor, &descriptor.value))
            continue;
        struct spring_frames_option frames = engine_spring_frames_full(engine, p->node, p->property);
        if (!frames.some)
            continue;
        struct spring_frames f = frames.value;
        struct playing next = {p->node, p->property, descriptor.value, f.start + f.duration};
        if (old)
            *old = next;
        else
            PUSH(&state->playing, next);
        APPEND(out, 1, (double)p->node, property, now, fmax(f.start - now, 0), f.duration, f.values.count);
        EACH (v, f.values)
            APPEND(out, v->x, v->y, v->z, v->w);
    }
    return out->count;
}

MOTION_EXPORT(m_settle)
double m_settle(void) {
    struct f64_option end = engine_settle_time(&motion()->engine);
    return end.some ? end.value : -1;
}

MOTION_EXPORT(m_gesture)
double m_gesture(uint32_t index) {
    static const double values[] = {SWIPE_KNEE, SWIPE_RESISTANCE, SWIPE_EDGE, SLOP};
    return index < 4 ? values[index] : 0;
}

MOTION_EXPORT(m_pan_sample)
void m_pan_sample(uint32_t view, uint32_t first, double x, double y, double ms) {
    struct motion_session *state = motion();
    if (first || !state->tracking || state->pan_view != view) {
        state->tracking = true;
        state->pan_view = view;
        state->pan = velocity_tracker_new();
    }
    velocity_tracker_push(&state->pan, ms / 1000.0, motion_property_value_new(x, y));
}

MOTION_EXPORT(m_pan_release)
void m_pan_release(uint32_t view, double ms) {
    struct motion_session *state = motion();
    struct motion_property_value velocity = {};
    if (state->tracking && state->pan_view == view)
        velocity = velocity_tracker_estimate(&state->pan, ms / 1000.0);
    state->tracking = false;
    write_point(state, finite_velocity(velocity));
}

static double *input_buffer(uint32_t count, uint32_t limit) {
    if (count > limit)
        return nullptr;
    struct motion_session *state = motion();
    state->count = count;
    memset(state->input, 0, count * sizeof(double));
    return state->input;
}

MOTION_EXPORT(m_in_f64)
double *m_in_f64(uint32_t count) {
    return input_buffer(count, 64);
}

#ifdef EXACT_MOTION_TAP
MOTION_EXPORT(m_gp_tap_positions)
double *m_gp_tap_positions(uint32_t count) {
    return input_buffer(count, INPUT_LIMIT);
}
#endif

MOTION_EXPORT(m_gp_events)
uint32_t m_gp_events(void) {
    return session()->events.count;
}

MOTION_EXPORT(m_gp_events_out)
double *m_gp_events_out(void) {
    return session()->events.at;
}

MOTION_EXPORT(m_gp_register_dsl)
uint32_t m_gp_register_dsl(double id, uint32_t length) {
    struct motion_session *state = motion();
    if (!node_id(id) || length > state->text.count)
        return 0;
    struct slice text = input_text(state, length);
    struct gesture_error error;
    struct program_id_list ids = {};
    if (!gesture_runtime_register_dsl(&state->gestures, id, text, &ids, &error))
        return 0;
    return ids.count ? ids.at[0].value : 0;
}

static uint32_t register_program(struct motion_session *state, struct gesture_program program) {
    struct program_id result;
    struct gesture_error error;
    return gesture_runtime_register(&state->gestures, program, &result, &error) ? result.value : 0;
}

MOTION_EXPORT(m_gp_register_swipe)
uint32_t m_gp_register_swipe(double id, uint32_t direction, double knee, double resistance,
                             uint32_t committed, double target) {
    if (!node_id(id) || direction > COMMIT_DIRECTION_EITHER)
        return 0;
    struct motion_session *state = motion();
    struct f64_option finish = {committed != 0, target};
    return register_program(state, gesture_program_swipe(id, direction, knee, resistance, finish));
}

MOTION_EXPORT(m_gp_register_detents)
uint32_t m_gp_register_detents(double id, uint32_t property, uint32_t count, double resistance) {
    struct motion_session *state = motion();
    if (!node_id(id) || property > PROPERTY_PROPERTY_HEIGHT || !count || count > state->count)
        return 0;
    struct f64_list detents = {copied(state->input, count * sizeof(double)), count, count};
    return register_program(state, gesture_program_sheet_detents(id, property, detents, resistance));
}

MOTION_EXPORT(m_gp_register_photo_transform)
uint32_t m_gp_register_photo_transform(double id, double x, double y, double min_scale, double max_scale) {
    if (!node_id(id))
        return 0;
    struct motion_session *state = motion();
    struct f64_x2 point = {.at = {x, y}};
    return register_program(state, gesture_program_photo_transform(id, point, min_scale, max_scale));
}

MOTION_EXPORT(m_gp_register_photo_drag)
uint32_t m_gp_register_photo_drag(double id) {
    struct program_id result;
    struct gesture_error error;
    if (node_id(id) && gesture_runtime_register_photo_drag(&motion()->gestures, id, &result, &error))
        return result.value;
    return 0;
}

// CSS touch-action uses bits 0..3 for pan, bit 4 for pinch and bit 5 for double tap.
static uint32_t touch_action(const struct recognizer *recognizer) {
    const struct gesture_spec *spec = &recognizer->spec;
    bool multi = spec->kind == GESTURE_SPEC_TAP && spec->tap.required_taps >= 2;
    bool pan = spec->kind == GESTURE_SPEC_PAN;
    switch (recognizer->scroll) {
    case SCROLL_POLICY_BLOCK_SCROLL:
        return multi || (pan && spec->pan.axes != PAN_AXES_ANY) ? 16 : 0;
    case SCROLL_POLICY_DIRECTIONAL_LOCK:
    case SCROLL_POLICY_HANDOFF_SCROLL:
        if (pan) {
            if (spec->pan.axes == PAN_AXES_HORIZONTAL)
                return 12 | 16;
            if (spec->pan.axes == PAN_AXES_VERTICAL)
                return 3 | 16;
            return 16;
        }
        break;
    default:
        break;
    }
    if (spec->kind == GESTURE_SPEC_PINCH || spec->kind == GESTURE_SPEC_ROTATE)
        return 15;
    return multi ? 31 : 63;
}

MOTION_EXPORT(m_gp_touch_action)
uint32_t m_gp_touch_action(double id) {
    struct gesture_arena *arena = &motion()->gestures.arena;
    uint32_t mask = 63;
    if (!node_id(id) || u64_set_has(arena->disabled_nodes, id))
        return mask;
    struct gesture_id_list *ids = u64_gesture_id_list_map_get(arena->by_node, id);
    if (ids) {
        EACH (key, *ids) {
            struct recognizer *one = gesture_id_recognizer_map_get(arena->recognizers, *key);
            if (one)
                mask &= touch_action(one);
        }
    }
    return mask;
}

static void commit_event(const struct gesture_commit *commit, struct f64_list *out) {
    const struct gesture_commit_kind *kind = &commit->kind;
    double x = 0, y = 0, z = 0, u = 0, v = 0, w = 0;
    switch (kind->kind) {
    case GESTURE_COMMIT_KIND_DOUBLE_TAP:
#ifdef EXACT_MOTION_TAP
        x = kind->double_tap.x;
        y = kind->double_tap.y;
#endif
        break;
    case GESTURE_COMMIT_KIND_DETENT_RELEASE:
        x = kind->detent_release.target;
        y = kind->detent_release.velocity;
        break;
    case GESTURE_COMMIT_KIND_HEIGHT_RELEASE:
        x = kind->height_release.height;
        y = kind->height_release.velocity;
        break;
    case GESTURE_COMMIT_KIND_PAN_RELEASE:
        x = kind->pan_release.vx;
        y = kind->pan_release.vy;
        z = kind->pan_release.dx;
        u = kind->pan_release.dy;
        v = kind->pan_release.clause;
        break;
    case GESTURE_COMMIT_KIND_TRANSFORM_RELEASE:
        x = kind->transform_release.x;
        y = kind->transform_release.y;
        z = kind->transform_release.scale;
        u = kind->transform_release.vx;
        v = kind->transform_release.vy;
        w = kind->transform_release.vscale;
        break;
    default:
        break;
    }
    APPEND(out, 4, (double)commit->node, gesture_commit_wire_id(commit), x, y, z, u, v, w);
}

static int wire_property(enum property_property property) {
    return property <= PROPERTY_PROPERTY_HEIGHT ? (int)property : -1;
}

static uint32_t encode(struct motion_session *state, struct gesture_program_event_list events) {
    struct f64_list *out = &state->events;
    out->count = 0;
    uint32_t status = events.count ? 3 : 1;
    EACH (event, events) {
        switch (event->kind) {
        case GESTURE_PROGRAM_EVENT_LIFECYCLE: {
            const auto row = event->lifecycle;
            if (row.kind == GESTURE_EVENT_KIND_ENDED || row.kind == GESTURE_EVENT_KIND_CANCELLED)
                status |= 4;
            if (row.kind == GESTURE_EVENT_KIND_BEGAN)
                forget(state, playing(state, row.node, row.property));
            struct motion_property_value_option target = row.committed_target;
            APPEND(out, 1, row.program_id.value, (double)row.node, wire_property(row.property), row.kind,
                   target.some, target.some ? target.value.x : 0, target.some ? target.value.y : 0,
                   row.velocity.at[0], row.velocity.at[1]);
            break;
        }
        case GESTURE_PROGRAM_EVENT_PRESENT: {
            const auto row = event->present;
            forget(state, playing(state, row.node, row.property));
            bool relative = row.value.z != 0 || row.value.w != 0;
            APPEND(out, relative ? 5 : 2, row.program_id.value, (double)row.node, wire_property(row.property),
                   row.value.x, row.value.y);
            if (relative)
                APPEND(out, row.value.z, row.value.w);
            break;
        }
        case GESTURE_PROGRAM_EVENT_HAPTIC:
            APPEND(out, 3, (double)event->haptic.node, event->haptic.kind);
            break;
        case GESTURE_PROGRAM_EVENT_COMMIT:
            commit_event(&event->commit, out);
            break;
        }
    }
    return status;
}

MOTION_EXPORT(m_gp_remove)
uint32_t m_gp_remove(uint32_t program) {
    if (!program)
        return 0;
    struct motion_session *state = motion();
    struct program_id id = {program};
    return encode(state, gesture_runtime_unregister(&state->gestures, id, &state->engine));
}

#ifdef EXACT_MOTION_TAP
struct tap_positions {
    double *coordinates;
    uint32_t count;
    struct f64_x2 point;
};

static struct f64_x2_option position(void *context, uint64_t id) {
    const struct tap_positions *rows = context;
    for (uint32_t i = 0; i < rows->count; i += 3) {
        const double *point = rows->coordinates + i;
        if (point[0] == (double)id)
            return (struct f64_x2_option){true, {.at = {point[1], point[2]}}};
    }
    return (struct f64_x2_option){true, rows->point};
}
#endif

MOTION_EXPORT(m_gp_pointer)
uint32_t m_gp_pointer(uint32_t pointer, uint32_t phase, double x, double y, double time,
                      double leading, double trailing, uint32_t count) {
    struct motion_session *state = motion();
    state->events.count = 0;
    if (phase > POINTER_PHASE_LOST_CAPTURE)
        return 0;
    struct pointer_sample sample = {pointer, phase, x, y, time, {leading, trailing}};
    struct gesture_program_event_list events = {};
    struct gesture_error error;
    struct gesture_runtime *runtime = &state->gestures;
    bool ok;
    if (phase == POINTER_PHASE_DOWN) {
        uint64_t stack[64];
        if (count > 64 || count > state->count)
            return 0;
        for (uint32_t i = 0; i < count; ++i) {
            if (!node_id(state->input[i]))
                return 0;
            stack[i] = state->input[i];
        }
        struct u64_list chain = {stack, count, 0};
        ok = gesture_runtime_step_down(runtime, sample, chain, &state->engine, &events, &error);
#ifdef EXACT_MOTION_TAP
    } else if (phase == POINTER_PHASE_UP && count) {
        if (count % 3 || count > state->count)
            return 0;
        struct tap_positions taps = {state->input, count, {.at = {x, y}}};
        ok = gesture_runtime_step_at(runtime, sample, position, &taps, &state->engine, &events, &error);
#endif
    } else {
        ok = gesture_runtime_step(runtime, sample, &state->engine, &events, &error);
    }
    return ok ? encode(state, events) : 0;
}

MOTION_EXPORT(m_gp_cancel_pointer)
uint32_t m_gp_cancel_pointer(uint32_t pointer) {
    double now = motion()->gestures.arena.last_time_s;
    return m_gp_pointer(pointer, POINTER_PHASE_CANCEL, 0, 0, now, INFINITY, INFINITY, 0);
}

MOTION_EXPORT(m_gp_advance)
uint32_t m_gp_advance(double now) {
    struct motion_session *state = motion();
    struct gesture_error error;
    struct gesture_program_event_list events = {};
    state->events.count = 0;
    if (!gesture_runtime_advance(&state->gestures, now, &state->engine, &events, &error))
        return 0;
    return encode(state, events);
}

MOTION_EXPORT(m_gp_next_deadline)
double m_gp_next_deadline(void) {
    struct f64_option deadline = gesture_runtime_next_deadline(&motion()->gestures);
    return deadline.some ? deadline.value : -1;
}

MOTION_EXPORT(m_gp_cancel_node)
uint32_t m_gp_cancel_node(double id) {
    struct motion_session *state = motion();
    state->events.count = 0;
    if (!node_id(id))
        return 0;
    return encode(state, gesture_runtime_detach_node(&state->gestures, id, &state->engine));
}
