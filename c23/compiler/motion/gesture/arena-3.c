// motion/src/gesture/arena/mod.rs
#include "../motion.h"

// mod.rs:225-267
static struct spec_state spec_state_for_spec(const struct gesture_spec *spec) {
    switch (spec->kind) {
    case GESTURE_SPEC_TAP:
        return (struct spec_state){.kind = SPEC_STATE_TAP};
    case GESTURE_SPEC_LONG_PRESS:
        return (struct spec_state){.kind = SPEC_STATE_LONG_PRESS};
    case GESTURE_SPEC_PAN:
        return (struct spec_state){.kind = SPEC_STATE_PAN, .pan = {.tracker = velocity_tracker_new()}};
    case GESTURE_SPEC_PINCH:
        return (struct spec_state){.kind = SPEC_STATE_PINCH,
                                   .pinch = {.scale = 1.0, .tracker = velocity_tracker_new()}};
    case GESTURE_SPEC_ROTATE:
        return (struct spec_state){.kind = SPEC_STATE_ROTATE, .rotate = {.tracker = velocity_tracker_new()}};
    }
    UNREACHABLE("spec kind");
}

// Position of `key` in the sorted `keys`, or where it would go (`binary_search`).
static bool contact_key_search(struct contact_key_list keys, struct contact_key key, uint32_t *index) {
    uint32_t lo = 0, hi = keys.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (contact_key_compare(keys.at[mid], key) < 0)
            lo = mid + 1;
        else
            hi = mid;
    }
    *index = lo;
    return lo < keys.count && contact_key_equal(keys.at[lo], key);
}

// mod.rs:30-32
bool contact_set_is_empty(const struct contact_set *self) {
    return self->kind == CONTACT_SET_EMPTY;
}

// mod.rs:65-71
struct contact_key_x2_option contact_set_pair(const struct contact_set *self) {
    switch (self->kind) {
    case CONTACT_SET_TWO:
        return (struct contact_key_x2_option){true, self->two};
    case CONTACT_SET_MANY:
        if (self->many.count >= 2)
            return (struct contact_key_x2_option){true, {.at = {self->many.at[0], self->many.at[1]}}};
        return (struct contact_key_x2_option){};
    default:
        return (struct contact_key_x2_option){};
    }
}

// mod.rs:73-75
void contact_set_clear(struct contact_set *self) {
    *self = (struct contact_set){};
}

// mod.rs:113-149
bool contact_set_remove(struct contact_set *self, struct contact_key key) {
    switch (self->kind) {
    case CONTACT_SET_EMPTY:
        return false;
    case CONTACT_SET_ONE:
        if (!contact_key_equal(self->one, key))
            return false;
        *self = (struct contact_set){};
        return true;
    case CONTACT_SET_TWO: {
        struct contact_key a = self->two.at[0], b = self->two.at[1];
        if (contact_key_equal(a, key))
            *self = (struct contact_set){.kind = CONTACT_SET_ONE, .one = b};
        else if (contact_key_equal(b, key))
            *self = (struct contact_set){.kind = CONTACT_SET_ONE, .one = a};
        else
            return false;
        return true;
    }
    case CONTACT_SET_MANY: {
        uint32_t index = 0;
        if (!contact_key_search(self->many, key, &index))
            return false;
        REMOVE(&self->many, index, 1);
        struct contact_key_list rest = self->many;
        if (rest.count == 2) {
            struct contact_key a = rest.at[0], b = rest.at[1];
            *self = (struct contact_set){.kind = CONTACT_SET_TWO, .two = {.at = {a, b}}};
        } else if (rest.count == 1) {
            struct contact_key a = rest.at[0];
            *self = (struct contact_set){.kind = CONTACT_SET_ONE, .one = a};
        } else if (rest.count == 0) {
            *self = (struct contact_set){};
        }
        return true;
    }
    }
    UNREACHABLE("contact set kind");
}

// mod.rs:290-297
void recognizer_reset_cycle(struct recognizer *self) {
    self->state = REC_STATE_POSSIBLE;
    self->spec_state = spec_state_for_spec(&self->spec);
    contact_set_clear(&self->bound);
    self->last_payload = (struct gesture_payload_option){};
    self->ended_with_survivor = false;
    self->retire_replacements = false;
}

// mod.rs:299-335
struct f64_option recognizer_deadline(const struct recognizer *self) {
    if (self->state != REC_STATE_POSSIBLE)
        return (struct f64_option){};
    const struct gesture_spec *spec = &self->spec;
    const struct spec_state *state = &self->spec_state;
    if (spec->kind == GESTURE_SPEC_LONG_PRESS && state->kind == SPEC_STATE_LONG_PRESS) {
        if (state->long_press.down_time_s.some)
            return (struct f64_option){true,
                                       state->long_press.down_time_s.value + spec->long_press.min_duration_s};
        return (struct f64_option){};
    }
    if (spec->kind == GESTURE_SPEC_TAP && state->kind == SPEC_STATE_TAP) {
        if (state->tap.down_time_s.some)
            return (struct f64_option){true, state->tap.down_time_s.value + spec->tap.max_duration_s};
        if (state->tap.taps_completed > 0 && state->tap.taps_completed < spec->tap.required_taps) {
            if (state->tap.last_up_time_s.some)
                return (struct f64_option){true, state->tap.last_up_time_s.value + spec->tap.max_tap_gap_s};
            return (struct f64_option){};
        }
        return (struct f64_option){};
    }
    return (struct f64_option){};
}

// mod.rs:439-443
void gesture_arena_track_timed(struct gesture_arena *self, struct gesture_id id) {
    uint32_t lo = 0, hi = self->timed.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (gesture_id_compare(self->timed.at[mid], id) < 0)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo < self->timed.count && gesture_id_compare(self->timed.at[lo], id) == 0)
        return;
    INSERT(&self->timed, lo, id);
}

// mod.rs:490-495
struct f64_x2_option gesture_arena_pinch_anchor(const struct gesture_arena *self, struct gesture_id id) {
    const struct recognizer *rec = gesture_id_recognizer_map_get(self->recognizers, id);
    if (!rec || rec->spec_state.kind != SPEC_STATE_PINCH || !rec->spec_state.pinch.anchor.some)
        return (struct f64_x2_option){};
    return (struct f64_x2_option){true, rec->spec_state.pinch.anchor.value.second};
}

// mod.rs:735-740
bool gesture_arena_holds_contact(const struct gesture_arena *self, struct gesture_id id) {
    const struct recognizer *rec = gesture_id_recognizer_map_get(self->recognizers, id);
    if (!rec)
        return false;
    struct contact_key_list bound = contact_set_iter(&rec->bound);
    EACH (key, bound) {
        EACH (c, self->contacts)
            if (contact_key_equal(c->value.key, *key))
                return true;
    }
    return false;
}

// mod.rs:743-749
bool gesture_arena_node_failed(const struct gesture_arena *self, uint64_t node) {
    const struct gesture_id_list *ids = u64_gesture_id_list_map_get(self->by_node, node);
    if (!ids)
        return false;
    EACH (id, *ids) {
        const struct recognizer *rec = gesture_id_recognizer_map_get(self->recognizers, *id);
        if (rec && rec->state != REC_STATE_FAILED)
            return false;
    }
    return true;
}

// Keeps the smaller of the pending deadlines (`f64::min` ignores NaN, as `fmin` does).
static void consider_deadline(struct f64_option *best, double t) {
    *best = best->some ? (struct f64_option){true, fmin(best->value, t)} : (struct f64_option){true, t};
}

// mod.rs:757-782
struct f64_option gesture_arena_next_deadline(const struct gesture_arena *self) {
    if (self->timed.count == 0 && self->sequences.count == 0)
        return (struct f64_option){};
    struct f64_option best = {};
    EACH (id, self->timed) {
        const struct recognizer *rec = gesture_id_recognizer_map_get(self->recognizers, *id);
        if (!rec || u64_set_has(self->disabled_nodes, rec->node))
            continue;
        struct f64_option dl = recognizer_deadline(rec);
        if (dl.some)
            consider_deadline(&best, dl.value);
    }
    EACH (seq, self->sequences) {
        if (seq->awaiting_deadline.some)
            consider_deadline(&best, seq->awaiting_deadline.value);
    }
    return best;
}

// Rust `ScrollDecision { .. }` in the order of its fields.
static struct scroll_decision scroll_decision_of(bool allow_simultaneous, bool require_scroll_failure,
                                                 bool block_scroll_intercept) {
    return (struct scroll_decision){allow_simultaneous, require_scroll_failure, block_scroll_intercept};
}

// mod.rs:785-818
struct scroll_decision_option gesture_arena_scroll_arbitration(const struct gesture_arena *self,
                                                               struct gesture_id gesture_id,
                                                               enum scroll_axes scroller_axes) {
    const struct recognizer *rec = gesture_id_recognizer_map_get(self->recognizers, gesture_id);
    if (!rec)
        return (struct scroll_decision_option){};
    if (scroller_axes == SCROLL_AXES_NONE)
        return (struct scroll_decision_option){true, scroll_decision_of(false, false, false)};
    bool overlaps = false;
    if (rec->spec.kind == GESTURE_SPEC_PAN) {
        enum pan_axes axes = rec->spec.pan.axes;
        if (scroller_axes == SCROLL_AXES_HORIZONTAL)
            overlaps = axes == PAN_AXES_HORIZONTAL || axes == PAN_AXES_ANY;
        else if (scroller_axes == SCROLL_AXES_VERTICAL)
            overlaps = axes == PAN_AXES_VERTICAL || axes == PAN_AXES_ANY;
        else
            overlaps = true;
    } else if (rec->spec.kind == GESTURE_SPEC_PINCH || rec->spec.kind == GESTURE_SPEC_ROTATE) {
        overlaps = true;
    }
    struct scroll_decision dec;
    switch (rec->scroll) {
    case SCROLL_POLICY_YIELD_TO_SCROLL:
        dec = scroll_decision_of(false, overlaps, false);
        break;
    case SCROLL_POLICY_BLOCK_SCROLL:
        dec = scroll_decision_of(false, false, true);
        break;
    case SCROLL_POLICY_SIMULTANEOUS_WITH_SCROLL:
        dec = scroll_decision_of(true, false, false);
        break;
    case SCROLL_POLICY_DIRECTIONAL_LOCK:
        dec = scroll_decision_of(false, false, overlaps);
        break;
    case SCROLL_POLICY_HANDOFF_SCROLL:
        dec = scroll_decision_of(overlaps, false, false);
        break;
    }
    return (struct scroll_decision_option){true, dec};
}

// mod.rs:855-866
struct gesture_event_list gesture_arena_detach_node(struct gesture_arena *self, uint64_t node) {
    u64_set_remove(&self->disabled_nodes, node);
    struct gesture_id_list ids = {};
    if (!u64_gesture_id_list_map_remove(&self->by_node, node, &ids))
        return (struct gesture_event_list){};
    double now_s = self->last_time_s;
    struct gesture_event_list out = {};
    EACH (id, ids)
        EXTEND(&out, gesture_arena_unregister(self, *id, now_s));
    return out;
}

// mod.rs:892-944
bool gesture_arena_advance(struct gesture_arena *self, double now_s, struct gesture_event_list *out,
                           struct gesture_error *error) {
    TRY(arena_validate_time(now_s, self->last_time_s, error));
    self->last_time_s = now_s;
    struct gesture_event_list events = {};
    struct f64_option next = gesture_arena_next_deadline(self);
    if (!next.some || now_s < next.value) {
        *out = events;
        return true;
    }

    // 1. Expire Sequence OnFirstEnded windows.
    EACH (seq, self->sequences) {
        if (seq->awaiting_deadline.some && now_s >= seq->awaiting_deadline.value) {
            seq->unlocked = false;
            seq->awaiting_deadline = (struct f64_option){};
        }
    }

    // 2. Expire Tap down-durations and inter-tap gaps -> Failed (unblocking RequireFailure waiters).
    struct gesture_id_list expired_taps = {};
    EACH (id, self->timed) {
        const struct recognizer *rec = gesture_id_recognizer_map_get(self->recognizers, *id);
        if (!rec || rec->spec.kind != GESTURE_SPEC_TAP)
            continue;
        struct f64_option dl = recognizer_deadline(rec);
        if (dl.some && now_s >= dl.value)
            PUSH(&expired_taps, *id);
    }
    struct gesture_id_list newly_failed = {};
    EACH (id, expired_taps)
        gesture_arena_fail_recognizer(self, *id, &newly_failed);
    gesture_arena_flush_waiters_for_failed(self, newly_failed, now_s, &events);

    // 3. Activate qualifying LongPress recognizers.
    struct gesture_id_list qualified = {};
    EACH (id, self->timed) {
        const struct recognizer *rec = gesture_id_recognizer_map_get(self->recognizers, *id);
        if (!rec || u64_set_has(self->disabled_nodes, rec->node) || rec->spec.kind != GESTURE_SPEC_LONG_PRESS)
            continue;
        struct f64_option dl = recognizer_deadline(rec);
        if (dl.some && now_s >= dl.value && gesture_arena_sequence_allows(self, *id))
            PUSH(&qualified, *id);
    }
    gesture_arena_activate_qualified(self, qualified, now_s, &events);
    gesture_arena_reset_ready_recognizers(self);
    *out = events;
    return true;
}

// mod.rs:1005-1015
bool arena_validate_time(double time_s, double last_time_s, struct gesture_error *error) {
    if (!isfinite(time_s) || time_s < 0.0) {
        *error = (struct gesture_error){.kind = GESTURE_ERROR_INVALID_SAMPLE,
                                        .invalid_sample = TEXT("time_s must be finite >= 0")};
        return false;
    }
    if (time_s < last_time_s) {
        *error =
            (struct gesture_error){.kind = GESTURE_ERROR_INVALID_SAMPLE,
                                   .invalid_sample = TEXT("time_s went backwards relative to arena clock")};
        return false;
    }
    return true;
}

// mod.rs:1017-1034
bool arena_validate_sample(const struct pointer_sample *sample, double last_time_s,
                           struct gesture_error *error) {
    TRY(arena_validate_time(sample->time_s, last_time_s, error));
    if (!isfinite(sample->x) || !isfinite(sample->y)) {
        *error = (struct gesture_error){.kind = GESTURE_ERROR_INVALID_SAMPLE,
                                        .invalid_sample = TEXT("pointer x/y must be finite coordinates")};
        return false;
    }
    if (isnan(sample->edge.leading) || isnan(sample->edge.trailing) || sample->edge.leading < 0.0
        || sample->edge.trailing < 0.0) {
        *error = (struct gesture_error){.kind = GESTURE_ERROR_INVALID_SAMPLE,
                                        .invalid_sample = TEXT("edge distances must be non-NaN >= 0")};
        return false;
    }
    return true;
}

// mod.rs:1036-1038
double arena_hypot(double dx, double dy) {
    return hypot(dx, dy);
}

// mod.rs:1041-1048
double arena_wrap_pi(double delta) {
    // `f64::rem_euclid`: the remainder of `%`, moved up by the divisor when negative.
    double d = fmod(delta + M_PI, 2.0 * M_PI);
    if (d < 0.0)
        d += fabs(2.0 * M_PI);
    d -= M_PI;
    if (d <= -M_PI)
        d += 2.0 * M_PI;
    return d;
}
