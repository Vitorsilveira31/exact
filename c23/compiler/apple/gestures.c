// apple/src/gestures.rs
#include "apple.h"
#include "../base/host.h"

enum : uint32_t { BRIDGE_STATE_CANCELLED = 4 };
// Wire order shared by style observation, registration and display samples.
static const enum property_property CHANNELS_1[] = {
    PROPERTY_PROPERTY_TRANSLATE, PROPERTY_PROPERTY_SCALE,  PROPERTY_PROPERTY_ROTATE,
    PROPERTY_PROPERTY_OPACITY,   PROPERTY_PROPERTY_HEIGHT,
};
#if APPLE_SESSION_GESTURES
static const struct property_property_list CHANNELS = {(void *)CHANNELS_1, 5, 0};
#endif

static bool apple_gesture_session_register_with_clauses(struct apple_gesture_session *self, uint64_t node,
                                                        struct slice dsl,
                                                        struct program_id_list_gesture_dsl_pair *out,
                                                        struct slice *error);
static struct f64_option apple_gesture_session_next_deadline(const struct apple_gesture_session *self);
static struct u64_list_option gestures_borrowed_slice(const uint64_t *ptr, size_t len);

// Whether a list of nodes holds `node`.
static bool gestures_has_node(struct u64_list nodes, uint64_t node) {
    EACH (n, nodes)
        if (*n == node)
            return true;
    return false;
}

// Equality of values as `PartialEq` derives it: every component with `==`, and the colour space.
static bool gestures_same_value(struct motion_property_value a, struct motion_property_value b) {
    return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w && a.oklab == b.oklab;
}

#if APPLE_SESSION_GESTURES
// gestures.rs:66-78
struct apple_gesture_session apple_gesture_session_new(void) {
    struct gesture_runtime runtime = gesture_runtime_new();
    gesture_runtime_set_platform_feel(&runtime, platform_feel_ios());
    return (struct apple_gesture_session){
        .engine = engine_new(),
        .runtime = runtime,
    };
}

// gestures.rs:81-83
bool apple_gesture_session_observe(struct apple_gesture_session *self, uint64_t node,
                                   enum property_property property, struct motion_property_value value,
                                   double time_s) {
    return host_observe_style(&self->engine, node, property, value, time_s);
}

// gestures.rs:92-103
static bool apple_gesture_session_register_with_clauses(struct apple_gesture_session *self, uint64_t node,
                                                        struct slice dsl,
                                                        struct program_id_list_gesture_dsl_pair *out,
                                                        struct slice *error) {
    struct gesture_error failure = {};
    if (!gesture_runtime_register_host(&self->runtime, &self->engine, node, dsl, out, &failure)) {
        *error = gesture_error_text(&failure);
        return false;
    }
    self->height_nodes = gesture_runtime_height_program_nodes(&self->runtime);
    return true;
}

// gestures.rs:107-123
struct f64_x6_bool_pair apple_gesture_session_sample_transform(struct apple_gesture_session *self,
                                                               uint64_t node, double now_s) {
    struct engine_error error = {};
    engine_advance(&self->engine, fmax(now_s, engine_now(&self->engine)), &error);
    engine_frame(&self->engine);
    struct motion_property_value values[5] = {};
    for (uint32_t i = 0; i < CHANNELS.count; i++) {
        enum property_property prop = CHANNELS.at[i];
        if (prop == PROPERTY_PROPERTY_HEIGHT && !gestures_has_node(self->height_nodes, node)) {
            values[i] = motion_property_value_scalar(NAN);
            continue;
        }
        struct motion_property_value_option value = engine_value(&self->engine, node, prop);
        if (!value.some)
            value = property_property_identity(prop);
        values[i] = value.some ? value.value : motion_property_value_scalar(NAN);
    }
    bool active = engine_settle_time(&self->engine).some;
    for (uint32_t i = 0; !active && i < PROPERTY_PROPERTY_ALL.count; i++)
        active = engine_is_held(&self->engine, node, PROPERTY_PROPERTY_ALL.at[i]);
    struct f64_x6 transform = {
        {values[0].x, values[0].y, values[1].x, values[2].x, values[3].x, values[4].x}};
    return (struct f64_x6_bool_pair){transform, active};
}

// gestures.rs:133-139
uint32_t apple_gesture_session_scroll_arbitration(const struct apple_gesture_session *self,
                                                  struct gesture_id gesture_id,
                                                  enum scroll_axes scroller_axes) {
    const struct gesture_arena *arena = gesture_runtime_arena(&self->runtime);
    struct scroll_decision_option decision =
        gesture_arena_scroll_arbitration(arena, gesture_id, scroller_axes);
    if (!decision.some)
        return 0;
    return (uint32_t)decision.value.allow_simultaneous * SCROLL_ALLOW_SIMULTANEOUS
           | (uint32_t)decision.value.require_scroll_failure * SCROLL_REQUIRE_FAILURE
           | (uint32_t)decision.value.block_scroll_intercept * SCROLL_BLOCK_INTERCEPT;
}

// gestures.rs:142-152
bool apple_gesture_session_step_pointer(struct apple_gesture_session *self, struct pointer_sample sample,
                                        struct u64_list hit_chain, uint32_t *out, struct slice *error) {
    struct gesture_program_event_list evs = {};
    struct gesture_error failure = {};
    if (!gesture_runtime_step_host(&self->runtime, sample, hit_chain, &self->engine, &evs, &failure)) {
        *error = gesture_error_text(&failure);
        return false;
    }
    *out = apple_gesture_session_record_events(self, evs);
    return true;
}

// gestures.rs:155-161
bool apple_gesture_session_advance(struct apple_gesture_session *self, double now_s, uint32_t *out,
                                   struct slice *error) {
    struct gesture_program_event_list evs = {};
    struct gesture_error failure = {};
    if (!gesture_runtime_advance(&self->runtime, now_s, &self->engine, &evs, &failure)) {
        *error = gesture_error_text(&failure);
        return false;
    }
    *out = apple_gesture_session_record_events(self, evs);
    return true;
}

// gestures.rs:164-166
// Earliest active deadline in seconds (`None` when idle).
static struct f64_option apple_gesture_session_next_deadline(const struct apple_gesture_session *self) {
    return gesture_runtime_next_deadline(&self->runtime);
}

// gestures.rs:169-179
void apple_gesture_session_detach_node(struct apple_gesture_session *self, uint64_t node) {
    struct gesture_program_event_list evs = gesture_runtime_detach_node(&self->runtime, node, &self->engine);
    engine_remove(&self->engine, node);
    RETAIN(n, &self->height_nodes, *n != node);
    RETAIN(commit, &self->pending_commits, commit->node != node);
    RETAIN(cue, &self->pending_haptics, cue->node != node);
    apple_gesture_session_record_events(self, evs);
}

// gestures.rs:183-193
bool apple_gesture_session_observe_authored(struct apple_gesture_session *self, uint64_t node,
                                            enum property_property property,
                                            struct motion_property_value value, double now_s) {
    if (property == PROPERTY_PROPERTY_HEIGHT && !gestures_has_node(self->height_nodes, node))
        return false;
    struct motion_property_value_option target = engine_target(&self->engine, node, property);
    if (target.some && gestures_same_value(target.value, value))
        return false;
    return apple_gesture_session_observe(self, node, property, value, now_s)
           && !engine_is_held(&self->engine, node, property);
}

// gestures.rs:201-203
struct gesture_commit_list apple_gesture_session_take_commits(struct apple_gesture_session *self) {
    return TAKE(&self->pending_commits);
}

// gestures.rs:210-233
uint32_t apple_gesture_session_record_events(struct apple_gesture_session *self,
                                             struct gesture_program_event_list evs) {
    uint32_t state = BRIDGE_STATE_POSSIBLE;
    EACH (ev, evs) {
        switch (ev->kind) {
        case GESTURE_PROGRAM_EVENT_LIFECYCLE:
            switch (ev->lifecycle.kind) {
            case GESTURE_EVENT_KIND_BEGAN:
                state = BRIDGE_STATE_BEGAN;
                break;
            case GESTURE_EVENT_KIND_CHANGED:
                state = BRIDGE_STATE_CHANGED;
                break;
            case GESTURE_EVENT_KIND_ENDED:
                state = BRIDGE_STATE_ENDED;
                break;
            case GESTURE_EVENT_KIND_CANCELLED:
                state = BRIDGE_STATE_CANCELLED;
                break;
            }
            break;
        case GESTURE_PROGRAM_EVENT_HAPTIC:
            PUSH(&self->pending_haptics, ev->haptic);
            break;
        case GESTURE_PROGRAM_EVENT_COMMIT:
            PUSH(&self->pending_commits, gesture_commit_clone(&ev->commit));
            break;
        case GESTURE_PROGRAM_EVENT_PRESENT:
            break;
        }
    }
    self->last_events = evs;
    return state;
}

// gestures.rs:238-240
void *exact_gesture_session_create(void) {
    HOST_CALL;
    return hold(BOX(apple_gesture_session_new()));
}

// gestures.rs:247-251
void exact_gesture_session_free(void *raw) {
    HOST_CALL;
    if (raw)
        let_go(raw);
}

// gestures.rs:276-278
void exact_gesture_set_still(void *raw, bool still) {
    HOST_CALL;
    if (!raw)
        return;
    struct apple_gesture_session *session = raw;
    engine_set_still(&session->engine, still);
}

// gestures.rs:296-316
struct gesture_registration exact_gesture_register_dsl(void *raw, uint64_t node, const uint8_t *dsl_ptr,
                                                       size_t dsl_len) {
    HOST_CALL;
    if (!raw)
        return (struct gesture_registration){};
    struct apple_gesture_session *session = raw;
    struct slice dsl = {}, read_error = {};
    if (!apple_read(dsl_ptr, dsl_len, &dsl, &read_error))
        return (struct gesture_registration){};
    struct program_id_list_gesture_dsl_pair registered = {};
    if (!apple_gesture_session_register_with_clauses(session, node, dsl, &registered, &read_error))
        return (struct gesture_registration){};
    struct f64_f64_pair_option bounds = gesture_runtime_handoff_detent_bounds(&session->runtime, node);
    uint32_t primary = 0;
    const struct program_id *first = FIRST(registered.first);
    if (first) {
        struct gesture_id_option id = gesture_runtime_primary_gesture_id(&session->runtime, *first);
        if (id.some)
            primary = id.value.value;
    }
    return (struct gesture_registration){
        .primary = primary,
        .photo = gesture_dsl_has_photo_transform(&registered.second),
        .press_only = gesture_dsl_press_only(&registered.second),
        .handoff = bounds.some,
        .minimum = bounds.some ? bounds.value.first : 0.0,
    };
}

// gestures.rs:323-336
uint32_t exact_gesture_scroll_arbitration(void *raw, uint32_t gesture_id, uint32_t scroller_axes) {
    HOST_CALL;
    if (!raw)
        return 0;
    enum scroll_axes axes = SCROLL_AXES_NONE;
    switch (scroller_axes) {
    case 1:
        axes = SCROLL_AXES_HORIZONTAL;
        break;
    case 2:
        axes = SCROLL_AXES_VERTICAL;
        break;
    case 3:
        axes = SCROLL_AXES_BOTH;
        break;
    default:
        break;
    }
    return apple_gesture_session_scroll_arbitration(raw, (struct gesture_id){gesture_id}, axes);
}

// gestures.rs:343-346
bool exact_gesture_node_failed(void *raw, uint64_t node) {
    HOST_CALL;
    if (!raw)
        return false;
    struct apple_gesture_session *session = raw;
    return gesture_arena_node_failed(gesture_runtime_arena(&session->runtime), node);
}

// gestures.rs:350-358
// UIKit may pass null for an empty hit chain or DSL. A non-null pointer
// must be readable for len elements for the duration of the call.
static struct u64_list_option gestures_borrowed_slice(const uint64_t *ptr, size_t len) {
    if (len == 0)
        return (struct u64_list_option){true, {}};
    if (!ptr || len > UINT32_MAX)
        return (struct u64_list_option){};
    return (struct u64_list_option){true, {.at = (uint64_t *)ptr, .count = (uint32_t)len}};
}

// gestures.rs:360-374
struct pointer_phase_u64_list_pair_option gestures_pointer_input(uint32_t phase, const uint64_t *hit,
                                                                 size_t len) {
    enum pointer_phase kind = POINTER_PHASE_DOWN;
    switch (phase) {
    case 0:
        kind = POINTER_PHASE_DOWN;
        break;
    case 1:
        kind = POINTER_PHASE_MOVE;
        break;
    case 2:
        kind = POINTER_PHASE_UP;
        break;
    case 3:
        kind = POINTER_PHASE_CANCEL;
        break;
    case 4:
        kind = POINTER_PHASE_LOST_CAPTURE;
        break;
    default:
        return (struct pointer_phase_u64_list_pair_option){};
    }
    struct u64_list_option chain = gestures_borrowed_slice(hit, len);
    if (!chain.some)
        return (struct pointer_phase_u64_list_pair_option){};
    return (struct pointer_phase_u64_list_pair_option){true, {kind, chain.value}};
}

// gestures.rs:383-410
uint32_t exact_gesture_step_pointer(void *raw, uint32_t pointer_id, uint32_t phase, double x, double y,
                                    double time_s, double edge_leading, double edge_trailing,
                                    const uint64_t *hit_ptr, size_t hit_len) {
    HOST_CALL;
    if (!raw)
        return BRIDGE_STATE_POSSIBLE;
    struct apple_gesture_session *session = raw;
    struct pointer_phase_u64_list_pair_option input = gestures_pointer_input(phase, hit_ptr, hit_len);
    if (!input.some)
        return BRIDGE_STATE_POSSIBLE;
    struct pointer_sample sample = pointer_sample_new(pointer_id, input.value.first, x, y, time_s);
    sample.edge = (struct edge_distances){edge_leading, edge_trailing};
    uint32_t state = BRIDGE_STATE_POSSIBLE;
    struct slice error = {};
    bool stepped = apple_gesture_session_step_pointer(session, sample, input.value.second, &state, &error);
    struct gesture_program_event_list events =
        stepped ? session->last_events : (struct gesture_program_event_list){};
    bool taken = press_claim_step(&session->press, &sample, events, &session->runtime);
    return state | (taken ? BRIDGE_TAKES_PRESS : 0);
}

// gestures.rs:417-420
uint32_t exact_gesture_advance(void *raw, double now_s) {
    HOST_CALL;
    if (!raw)
        return BRIDGE_STATE_POSSIBLE;
    uint32_t state = BRIDGE_STATE_POSSIBLE;
    struct slice error = {};
    apple_gesture_session_advance(raw, now_s, &state, &error);
    return state;
}

// gestures.rs:427-432
double exact_gesture_next_deadline(void *raw) {
    HOST_CALL;
    if (!raw)
        return -1.0;
    struct f64_option deadline = apple_gesture_session_next_deadline(raw);
    return deadline.some ? deadline.value : -1.0;
}

// gestures.rs:439-441
void exact_gesture_measure(void *raw, uint64_t node, double width) {
    HOST_CALL;
    if (!raw)
        return;
    struct apple_gesture_session *session = raw;
    gesture_runtime_measure(&session->runtime, node, width);
}

// gestures.rs:448-450
void exact_gesture_detach_node(void *raw, uint64_t node) {
    HOST_CALL;
    if (!raw)
        return;
    apple_gesture_session_detach_node(raw, node);
}

// gestures.rs:458-468
bool exact_gesture_sample_transform(void *raw, uint64_t node, double now_s, double *out6) {
    HOST_CALL;
    if (!raw || !out6)
        return false;
    struct f64_x6_bool_pair sampled = apple_gesture_session_sample_transform(raw, node, now_s);
    memcpy(out6, sampled.first.at, sizeof sampled.first.at);
    return sampled.second;
}
#endif

// gestures.rs:475-496
static uint32_t gestures_haptic_wire_kind(enum haptic_kind kind) {
    switch (kind) {
    case HAPTIC_KIND_SELECTION:
        return 0;
    case HAPTIC_KIND_IMPACT_LIGHT:
        return 1;
    case HAPTIC_KIND_IMPACT_MEDIUM:
        return 2;
    case HAPTIC_KIND_COMMIT:
        return 3;
    }
    UNREACHABLE("haptic kind");
}

#if APPLE_SESSION_GESTURES
size_t exact_gesture_take_haptics(void *raw, uint32_t *out_kinds, size_t cap) {
    HOST_CALL;
    if (!raw || !out_kinds)
        return 0;
    struct apple_gesture_session *session = raw;
    if (cap == 0)
        return 0;
    struct haptic_cue_list *haptics = &session->pending_haptics;
    size_t n = haptics->count < cap ? haptics->count : cap;
    for (size_t i = 0; i < n; i++)
        out_kinds[i] = gestures_haptic_wire_kind(haptics->at[i].kind);
    REMOVE(haptics, 0, n);
    return n;
}

// gestures.rs:514-530
bool gestures_with_commit_payload(const struct gesture_commit_kind *kind,
                                  void (*emit)(void *context, struct u8_list), void *context) {
    size_t limit =
        kind->kind == GESTURE_COMMIT_KIND_REORDER_DROP ? COMMIT_REORDER_DROP_MAX_PAYLOAD_BYTES : 256;
    struct slice payload = gesture_commit_kind_payload(kind);
    if (payload.length > limit)
        return false;
    // Rust passes a pointer into its buffer even for an empty payload, so the callback never gets null.
    uint8_t none[1] = {};
    uint8_t *at = payload.length ? (uint8_t *)payload.at : none;
    emit(context, (struct u8_list){.at = at, .count = payload.length});
    return true;
}
#endif

// The host's callback and the node and wire kind of the commit it receives (`LLP 1215.004` D6).
struct gestures_commit_sink {
    void (*emit)(void *, uint64_t, uint32_t, const uint8_t *, size_t);
    void *context;
    uint64_t node;
    uint32_t wire;
};

static void gestures_emit_commit(void *context, struct u8_list payload) {
    struct gestures_commit_sink *sink = context;
    sink->emit(sink->context, sink->node, sink->wire, payload.at, payload.count);
}

#if APPLE_SESSION_GESTURES
// gestures.rs:537-555
size_t exact_gesture_take_commits(void *raw, void *ctx,
                                  void (*emit)(void *, uint64_t, uint32_t, const uint8_t *, size_t)) {
    HOST_CALL;
    if (!raw)
        return 0;
    struct apple_gesture_session *session = raw;
    struct gesture_commit_list commits = apple_gesture_session_take_commits(session);
    if (!emit)
        return commits.count;
    size_t emitted = 0;
    EACH (c, commits) {
        struct gestures_commit_sink sink = {emit, ctx, c->node, gesture_commit_wire_id(c)};
        if (gestures_with_commit_payload(&c->kind, gestures_emit_commit, &sink))
            emitted++;
    }
    return emitted;
}
#endif
