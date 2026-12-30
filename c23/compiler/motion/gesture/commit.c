// motion/src/gesture/commit.rs
#include "../motion.h"
#include <float.h>

void commit_write_reorder_drop_payload(struct builder *out, struct slice item_key,
                                              struct slice_option before_key, struct slice from_list_id,
                                              struct slice to_list_id);
static size_t commit_json_string_len(struct slice s);
static size_t commit_reorder_drop_payload_len(struct slice item_key, struct slice_option before_key,
                                              struct slice from_list_id, struct slice to_list_id);
static void commit_write_json_string(struct builder *out, struct slice s);

// commit.rs:116-118
uint32_t gesture_commit_wire_id(const struct gesture_commit *self) {
    return gesture_commit_kind_wire_id(&self->kind);
}

// commit.rs:126-128
bool gesture_commit_is_valid(const struct gesture_commit *self) {
    return gesture_commit_kind_is_valid(&self->kind);
}

// commit.rs:133-145
uint32_t gesture_commit_kind_wire_id(const struct gesture_commit_kind *self) {
    switch (self->kind) {
    case GESTURE_COMMIT_KIND_SWIPE_RIGHT:
        return COMMIT_WIRE_SWIPE_RIGHT;
    case GESTURE_COMMIT_KIND_SWIPE_LEFT:
        return COMMIT_WIRE_SWIPE_LEFT;
    case GESTURE_COMMIT_KIND_DETENT_RELEASE:
        return COMMIT_WIRE_DETENT_RELEASE;
    case GESTURE_COMMIT_KIND_HEIGHT_RELEASE:
        return COMMIT_WIRE_HEIGHT_RELEASE;
    case GESTURE_COMMIT_KIND_TRANSFORM_RELEASE:
        return COMMIT_WIRE_TRANSFORM_RELEASE;
    case GESTURE_COMMIT_KIND_DOUBLE_TAP:
        return COMMIT_WIRE_DOUBLE_TAP;
    case GESTURE_COMMIT_KIND_LONG_PRESS:
        return COMMIT_WIRE_LONG_PRESS;
    case GESTURE_COMMIT_KIND_PAN_RELEASE:
        return COMMIT_WIRE_PAN_RELEASE;
    case GESTURE_COMMIT_KIND_REORDER_DROP:
        return COMMIT_WIRE_REORDER_DROP;
    }
    UNREACHABLE("commit.rs: unknown gesture commit kind");
}

// commit.rs:161-190
struct slice gesture_commit_kind_payload(const struct gesture_commit_kind *self) {
    struct builder b = {};
    switch (self->kind) {
    case GESTURE_COMMIT_KIND_SWIPE_RIGHT:
    case GESTURE_COMMIT_KIND_SWIPE_LEFT:
    case GESTURE_COMMIT_KIND_LONG_PRESS:
        break;
    case GESTURE_COMMIT_KIND_DOUBLE_TAP:
        put_format(&b, "{},{}", self->double_tap.x, self->double_tap.y);
        break;
    case GESTURE_COMMIT_KIND_DETENT_RELEASE:
        put_format(&b, "{},{}", self->detent_release.target, self->detent_release.velocity);
        break;
    case GESTURE_COMMIT_KIND_HEIGHT_RELEASE:
        put_format(&b, "{},{}", self->height_release.height, self->height_release.velocity);
        break;
    case GESTURE_COMMIT_KIND_PAN_RELEASE:
        put_format(&b, "{},{},{},{},{}", self->pan_release.vx, self->pan_release.vy, self->pan_release.dx,
                   self->pan_release.dy, self->pan_release.clause);
        break;
    case GESTURE_COMMIT_KIND_TRANSFORM_RELEASE:
        put_format(&b, "{},{},{},{},{},{}", self->transform_release.x, self->transform_release.y,
                   self->transform_release.scale, self->transform_release.vx, self->transform_release.vy,
                   self->transform_release.vscale);
        break;
    case GESTURE_COMMIT_KIND_REORDER_DROP: {
        const struct reorder_drop_commit *drop = self->reorder_drop;
        commit_write_reorder_drop_payload(&b, drop->item_key, drop->before_key, drop->from_list_id,
                                          drop->to_list_id);
        break;
    }
    }
    return built(&b);
}

// commit.rs:193-237
bool gesture_commit_kind_is_valid(const struct gesture_commit_kind *self) {
    switch (self->kind) {
    case GESTURE_COMMIT_KIND_SWIPE_RIGHT:
    case GESTURE_COMMIT_KIND_SWIPE_LEFT:
    case GESTURE_COMMIT_KIND_LONG_PRESS:
        return true;
    case GESTURE_COMMIT_KIND_DOUBLE_TAP:
        return isfinite((float)self->double_tap.x) && isfinite((float)self->double_tap.y);
    case GESTURE_COMMIT_KIND_DETENT_RELEASE:
        return isfinite(self->detent_release.target) && isfinite(self->detent_release.velocity);
    case GESTURE_COMMIT_KIND_HEIGHT_RELEASE: {
        double height = self->height_release.height;
        return isfinite(height) && height >= 0.0 && height <= FLT_MAX
               && isfinite(self->height_release.velocity);
    }
    case GESTURE_COMMIT_KIND_TRANSFORM_RELEASE: {
        double scale = self->transform_release.scale;
        return isfinite(self->transform_release.x) && isfinite(self->transform_release.y) && isfinite(scale)
               && scale > 0.0 && isfinite((float)scale) && (float)scale > 0.0
               && isfinite(self->transform_release.vx) && isfinite(self->transform_release.vy)
               && isfinite(self->transform_release.vscale);
    }
    case GESTURE_COMMIT_KIND_PAN_RELEASE:
        return isfinite(self->pan_release.vx) && isfinite(self->pan_release.vy)
               && isfinite(self->pan_release.dx) && isfinite(self->pan_release.dy);
    case GESTURE_COMMIT_KIND_REORDER_DROP: {
        const struct reorder_drop_commit *drop = self->reorder_drop;
        bool same_key = drop->before_key.some && slice_equal(drop->before_key.value, drop->item_key);
        return drop->from_list_id.length > 0 && drop->to_list_id.length > 0 && !same_key
               && commit_reorder_drop_payload_len(drop->item_key, drop->before_key, drop->from_list_id,
                                                  drop->to_list_id)
                      <= COMMIT_REORDER_DROP_MAX_PAYLOAD_BYTES;
    }
    }
    UNREACHABLE("commit.rs: unknown gesture commit kind");
}

// commit.rs:260-279
void commit_write_reorder_drop_payload(struct builder *out, struct slice item_key,
                                              struct slice_option before_key, struct slice from_list_id,
                                              struct slice to_list_id) {
    put_byte(out, '[');
    commit_write_json_string(out, item_key);
    put_byte(out, ',');
    if (before_key.some)
        commit_write_json_string(out, before_key.value);
    else
        put(out, TEXT("null"));
    put_byte(out, ',');
    commit_write_json_string(out, from_list_id);
    put_byte(out, ',');
    commit_write_json_string(out, to_list_id);
    put_byte(out, ']');
}

// commit.rs:281-291
static size_t commit_json_string_len(struct slice s) {
    size_t len = 2;
    for (uint32_t i = 0; i < s.length;) {
        uint32_t c = next_code_point(s, &i);
        if (c == '"' || c == '\\' || c == 8 || c == 12 || c == '\n' || c == '\r' || c == '\t')
            len += 2;
        else if (c < 0x20)
            len += 6;
        else
            len += c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
    }
    return len;
}

// commit.rs:293-303
static size_t commit_reorder_drop_payload_len(struct slice item_key, struct slice_option before_key,
                                              struct slice from_list_id, struct slice to_list_id) {
    return 5 + commit_json_string_len(item_key)
           + (before_key.some ? commit_json_string_len(before_key.value) : 4)
           + commit_json_string_len(from_list_id) + commit_json_string_len(to_list_id);
}

// commit.rs:305-327
static void commit_write_json_string(struct builder *out, struct slice s) {
    put_byte(out, '"');
    uint32_t start = 0;
    for (uint32_t i = 0; i < s.length; i++) {
        uint8_t byte = (uint8_t)s.at[i];
        if (byte >= ' ' && byte != '"' && byte != '\\')
            continue;
        put(out, slice_range(s, start, i));
        switch (byte) {
        case '"':
            put(out, TEXT("\\\""));
            break;
        case '\\':
            put(out, TEXT("\\\\"));
            break;
        case 8:
            put(out, TEXT("\\b"));
            break;
        case 12:
            put(out, TEXT("\\f"));
            break;
        case '\n':
            put(out, TEXT("\\n"));
            break;
        case '\r':
            put(out, TEXT("\\r"));
            break;
        case '\t':
            put(out, TEXT("\\t"));
            break;
        default:
            put_format(out, "\\u{:04x}", byte);
            break;
        }
        start = i + 1;
    }
    put(out, slice_from(s, start));
    put_byte(out, '"');
}

// Pushes a lifecycle transition of the translate property of `node`.
static void commit_push_lifecycle(struct gesture_program_event_list *out, struct program_id pid,
                                  uint64_t node, enum gesture_event_kind kind,
                                  struct motion_property_value_option committed_target,
                                  struct f64_x2 velocity) {
    struct gesture_program_event event = {GESTURE_PROGRAM_EVENT_LIFECYCLE,
                                          .lifecycle = {pid, node, PROPERTY_PROPERTY_TRANSLATE, kind,
                                                        committed_target, committed_target.some, velocity}};
    PUSH(out, event);
}

static void commit_push_present(struct gesture_program_event_list *out, struct program_id pid, uint64_t node,
                                struct motion_property_value value) {
    struct gesture_program_event event = {GESTURE_PROGRAM_EVENT_PRESENT,
                                          .present = {pid, node, PROPERTY_PROPERTY_TRANSLATE, value}};
    PUSH(out, event);
}

static void commit_push_haptic(struct gesture_program_event_list *out, uint64_t node, enum haptic_kind kind) {
    struct gesture_program_event event = {GESTURE_PROGRAM_EVENT_HAPTIC, .haptic = {node, kind}};
    PUSH(out, event);
}

static void commit_push_commit(struct gesture_program_event_list *out, uint64_t node,
                               struct gesture_commit_kind kind) {
    struct gesture_program_event event = {GESTURE_PROGRAM_EVENT_COMMIT, .commit = {node, kind}};
    PUSH(out, event);
}

// The presentation `caught` moved by `by`; the other components stay.
static struct motion_property_value commit_moved(struct motion_property_value caught, struct f64_x2 by) {
    caught.x = caught.x + by.at[0];
    caught.y = caught.y + by.at[1];
    return caught;
}

static double commit_clamp_velocity(double v) {
    if (!isfinite(v))
        return 0.0;
    return v < -12000.0 ? -12000.0 : v > 12000.0 ? 12000.0 : v;
}

// commit.rs:331-463
bool commit_apply_recognizer_event(struct program_id pid, uint32_t clause, struct hold_start_option *active,
                                   struct gesture_event ev, double now_s, struct engine *engine,
                                   struct gesture_program_event_list *out, struct gesture_error *error) {
    (void)error;
    struct engine_error ignored = {};
    uint64_t node = ev.node;
    switch (ev.payload.kind) {
    case GESTURE_PAYLOAD_TAP:
        if (ev.kind == GESTURE_EVENT_KIND_ENDED && ev.payload.tap.taps >= 2) {
            struct gesture_commit_kind kind = {GESTURE_COMMIT_KIND_DOUBLE_TAP,
                                               .double_tap = {ev.payload.tap.x, ev.payload.tap.y}};
            commit_push_commit(out, node, kind);
        }
        break;
    case GESTURE_PAYLOAD_LONG_PRESS:
        if (ev.kind == GESTURE_EVENT_KIND_BEGAN) {
            commit_push_lifecycle(out, pid, node, GESTURE_EVENT_KIND_BEGAN,
                                  (struct motion_property_value_option){}, (struct f64_x2){});
            commit_push_haptic(out, node, HAPTIC_KIND_IMPACT_MEDIUM);
            commit_push_commit(out, node, (struct gesture_commit_kind){GESTURE_COMMIT_KIND_LONG_PRESS});
        }
        break;
    case GESTURE_PAYLOAD_PAN: {
        struct f64_x2 translation = ev.payload.pan.translation;
        struct f64_x2 velocity = ev.payload.pan.velocity;
        switch (ev.kind) {
        case GESTURE_EVENT_KIND_BEGAN:
        case GESTURE_EVENT_KIND_CHANGED: {
            struct hold_start_option start = *active;
            if (ev.kind == GESTURE_EVENT_KIND_BEGAN) {
                if (!engine_value(engine, node, PROPERTY_PROPERTY_TRANSLATE).some) {
                    engine_advance(engine, now_s, &ignored);
                    struct change seed = {
                        node, PROPERTY_PROPERTY_TRANSLATE, motion_property_value_new(0.0, 0.0), {}};
                    engine_observe(engine, seed, &ignored);
                }
                struct hold_start_option began = {};
                start = (struct hold_start_option){};
                if (engine_begin_hold(engine, node, PROPERTY_PROPERTY_TRANSLATE, now_s,
                                      (struct motion_property_value_option){}, &began, &ignored)
                    && began.some) {
                    *active = began;
                    start = began;
                }
            }
            if (start.some) {
                struct motion_property_value val = commit_moved(start.value.value, translation);
                bool updated = false;
                engine_update_hold(engine, start.value.token, now_s, val, &updated, &ignored);
                commit_push_lifecycle(out, pid, node, ev.kind, (struct motion_property_value_option){},
                                      velocity);
                commit_push_present(out, pid, node, val);
            }
            break;
        }
        case GESTURE_EVENT_KIND_ENDED: {
            double vx = commit_clamp_velocity(velocity.at[0]);
            double vy = commit_clamp_velocity(velocity.at[1]);
            struct hold_start_option start = TAKE(active);
            if (start.some) {
                bool ended = false;
                struct hold_end release = {HOLD_END_RELEASE, .release = {motion_property_value_new(vx, vy)}};
                engine_end_hold_with_fallback(engine, start.value.token, now_s, release,
                                              (struct spring_config_option){true, spring_config_default()},
                                              &ended, &ignored);
                commit_push_lifecycle(out, pid, node, GESTURE_EVENT_KIND_ENDED,
                                      engine_target(engine, node, PROPERTY_PROPERTY_TRANSLATE),
                                      (struct f64_x2){{vx, vy}});
            }
            commit_push_commit(out, node,
                               (struct gesture_commit_kind){
                                   GESTURE_COMMIT_KIND_PAN_RELEASE,
                                   .pan_release = {vx, vy, translation.at[0], translation.at[1], clause}});
            break;
        }
        case GESTURE_EVENT_KIND_CANCELLED: {
            struct hold_start_option start = TAKE(active);
            if (start.some) {
                bool ended = false;
                engine_end_hold(engine, start.value.token, now_s, (struct hold_end){HOLD_END_CANCEL}, &ended,
                                &ignored);
            }
            commit_push_lifecycle(out, pid, node, GESTURE_EVENT_KIND_CANCELLED,
                                  (struct motion_property_value_option){}, (struct f64_x2){});
            break;
        }
        }
        break;
    }
    default:
        break;
    }
    return true;
}
