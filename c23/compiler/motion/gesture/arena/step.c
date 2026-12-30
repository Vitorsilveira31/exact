// motion/src/gesture/arena/step.rs
#include "../../motion.h"

static void gesture_arena_lock_sequences_to(struct gesture_arena *self, struct gesture_id id);
static bool gesture_arena_can_coexist(const struct gesture_arena *self, struct gesture_id a,
                                      struct gesture_id b);
static bool gesture_arena_is_contact_live(const struct gesture_arena *self, struct contact_key key);
static bool step_is_contact_live(struct u32_active_contact_map contacts, struct contact_key key);
static void step_retire_live_bound(struct u32_active_contact_map contacts, struct recognizer *rec);

// step.rs:829-955
void gesture_arena_begin_recognizer(struct gesture_arena *self, struct gesture_id id, double now_s,
                                           struct gesture_event_list *out) {
    // 1. Check competing recognizers on overlapping contacts.
    struct contact_set bound =
        contact_set_clone(&gesture_id_recognizer_map_get(self->recognizers, id)->bound);
    struct gesture_id_list competitors = {};
    EACH (entry, self->recognizers) {
        struct recognizer *other = &entry->value;
        if (gesture_id_equal(other->id, id))
            continue;
        bool shares = false;
        EACH (k, contact_set_iter(&other->bound)) {
            if (contact_set_contains(&bound, *k)) {
                shares = true;
                break;
            }
        }
        if ((!rec_state_is_terminal(other->state) && shares)
            || gesture_id_gesture_id_pair_set_has(self->exclusive,
                                                  (struct gesture_id_gesture_id_pair){id, other->id}))
            PUSH(&competitors, other->id);
    }

    // Check if an already-active non-simultaneous recognizer blocks us (unless we explicitly have
    // Exclusive(id, other)).
    EACH (candidate, competitors) {
        struct gesture_id other = *candidate;
        bool other_active =
            rec_state_is_active(gesture_id_recognizer_map_get(self->recognizers, other)->state);
        if (other_active && !gesture_arena_can_coexist(self, id, other)
            && !gesture_id_gesture_id_pair_set_has(self->exclusive,
                                                   (struct gesture_id_gesture_id_pair){id, other})) {
            struct gesture_id_list failed = {};
            gesture_arena_fail_recognizer(self, id, &failed);
            gesture_arena_flush_waiters_for_failed(self, failed, now_s, out);
            return;
        }
    }

    // Preempt losers BEFORE emitting winner::Began.
    struct gesture_id_list newly_failed = {};
    struct gesture_spec pinch = {.kind = GESTURE_SPEC_PINCH, .pinch = {0.}};
    bool guard = gesture_spec_equal(&gesture_id_recognizer_map_get(self->recognizers, id)->spec, &pinch);
    EACH (candidate, competitors) {
        struct gesture_id other = *candidate;
        if (gesture_arena_can_coexist(self, id, other))
            continue;
        enum rec_state other_state = gesture_id_recognizer_map_get(self->recognizers, other)->state;
        bool preempts = gesture_id_gesture_id_pair_set_has(self->exclusive,
                                                           (struct gesture_id_gesture_id_pair){id, other});
        if (rec_state_is_active(other_state) && preempts) {
            gesture_arena_cancel_or_fail_recognizer(self, other, now_s, out);
            PUSH(&newly_failed, other);
        } else if ((other_state == REC_STATE_POSSIBLE || other_state == REC_STATE_PENDING_RECOGNITION)
                   && !gesture_id_gesture_id_pair_set_has(self->exclusive,
                                                          (struct gesture_id_gesture_id_pair){other, id})) {
            gesture_arena_fail_recognizer(self, other, &newly_failed);
        }
        if (guard && preempts) {
            uint64_t node = gesture_id_recognizer_map_get(self->recognizers, id)->node;
            struct recognizer *pan = gesture_id_recognizer_map_get(self->recognizers, other);
            if (pan->node == node && pan->spec.kind == GESTURE_SPEC_PAN) {
                // A pan may have failed its axis check before the second contact arrived. Even then it must wait
                // for both fingers.
                pan->retire_replacements = true;
                EACH (k, contact_set_as_slice(&bound))
                    contact_set_insert(&pan->retired, *k);
            }
        }
    }

    // 2. Also fail any RequireFailure waiter whose dependency just Began!
    struct gesture_id_list waiters = {};
    EACH (pair, self->require_failure) {
        if (gesture_id_equal(pair->second, id))
            PUSH(&waiters, pair->first);
    }
    EACH (w, waiters) {
        struct recognizer *waiting = gesture_id_recognizer_map_get(self->recognizers, *w);
        if (waiting
            && (waiting->state == REC_STATE_POSSIBLE || waiting->state == REC_STATE_PENDING_RECOGNITION))
            gesture_arena_fail_recognizer(self, *w, &newly_failed);
    }

    // 3. Emit Began (and Ended immediately for discrete Tap).
    struct recognizer *rec = gesture_id_recognizer_map_get(self->recognizers, id);
    rec->state = REC_STATE_BEGAN;
    struct gesture_payload payload = recognizer_current_payload(rec, now_s);
    rec->last_payload = (struct gesture_payload_option){true, payload};
    uint64_t node = rec->node;
    bool is_tap = rec->spec.kind == GESTURE_SPEC_TAP;
    gesture_arena_untrack_timed(self, id);
    if (self->require_failure.count)
        self->needs_reset_check = true;
    PUSH(out, {.gesture_id = id,
               .node = node,
               .kind = GESTURE_EVENT_KIND_BEGAN,
               .time_s = now_s,
               .payload = payload});

    // 4. Unlock Sequence(id, second, OnFirstBegan) and re-anchor `second` at current contact position.
    struct gesture_id_list to_unlock = {};
    EACH (s, self->sequences) {
        if (gesture_id_equal(s->first, id) && s->mode.kind == SEQUENCE_MODE_ON_FIRST_BEGAN) {
            s->unlocked = true;
            PUSH(&to_unlock, s->second);
        }
    }
    EACH (second, to_unlock)
        gesture_arena_reanchor_pan(self, *second, now_s);

    if (is_tap)
        gesture_arena_end_recognizer(self, id, now_s, out);

    gesture_arena_flush_waiters_for_failed(self, newly_failed, now_s, out);
}

// step.rs:957-996
void gesture_arena_end_recognizer(struct gesture_arena *self, struct gesture_id id, double now_s,
                                         struct gesture_event_list *out) {
    struct recognizer *rec = gesture_id_recognizer_map_get(self->recognizers, id);
    if (!rec || !rec_state_is_active(rec->state))
        return;
    uint64_t node = rec->node;
    struct gesture_payload payload = recognizer_current_payload(rec, now_s);
    rec->state = REC_STATE_ENDED;
    rec->last_payload = (struct gesture_payload_option){true, payload};
    step_retire_live_bound(self->contacts, rec);
    gesture_arena_untrack_timed(self, id);
    self->needs_reset_check = true;
    PUSH(out, {.gesture_id = id,
               .node = node,
               .kind = GESTURE_EVENT_KIND_ENDED,
               .time_s = now_s,
               .payload = payload});

    // Handle Sequence transitions on Ended.
    EACH (seq, self->sequences) {
        if (gesture_id_equal(seq->first, id)) {
            if (seq->mode.kind == SEQUENCE_MODE_ON_FIRST_BEGAN) {
                seq->unlocked = false;
            } else {
                seq->unlocked = true;
                seq->awaiting_deadline =
                    (struct f64_option){true, now_s + seq->mode.on_first_ended.max_gap_s};
            }
        } else if (gesture_id_equal(seq->second, id)) {
            seq->unlocked = false;
            seq->awaiting_deadline = (struct f64_option){};
        }
    }
}

// step.rs:998-1056
void gesture_arena_cancel_or_fail_recognizer(struct gesture_arena *self, struct gesture_id id, double now_s,
                                             struct gesture_event_list *out) {
    struct recognizer *rec = gesture_id_recognizer_map_get(self->recognizers, id);
    if (!rec || rec_state_is_terminal(rec->state))
        return;
    bool was_active = rec_state_is_active(rec->state);
    uint64_t node = rec->node;
    struct gesture_payload payload =
        rec->last_payload.some ? rec->last_payload.value : recognizer_current_payload(rec, now_s);
    rec->state = was_active ? REC_STATE_CANCELLED : REC_STATE_FAILED;
    step_retire_live_bound(self->contacts, rec);
    gesture_arena_untrack_timed(self, id);
    self->needs_reset_check = true;
    if (was_active)
        PUSH(out, {.gesture_id = id,
                   .node = node,
                   .kind = GESTURE_EVENT_KIND_CANCELLED,
                   .time_s = now_s,
                   .payload = payload});

    // Cascade cancellation along active Sequence(id, second, OnFirstBegan).
    struct gesture_id_list cascade = {};
    EACH (s, self->sequences) {
        if (gesture_id_equal(s->first, id)) {
            s->unlocked = false;
            s->awaiting_deadline = (struct f64_option){};
            PUSH(&cascade, s->second);
        }
    }
    EACH (second, cascade) {
        struct recognizer *waiting = gesture_id_recognizer_map_get(self->recognizers, *second);
        if (waiting && rec_state_is_active(waiting->state))
            gesture_arena_cancel_or_fail_recognizer(self, *second, now_s, out);
    }
    gesture_arena_lock_sequences_to(self, id);
}

// step.rs:1058-1071
void gesture_arena_fail_recognizer(struct gesture_arena *self, struct gesture_id id,
                                   struct gesture_id_list *newly_failed) {
    struct recognizer *rec = gesture_id_recognizer_map_get(self->recognizers, id);
    if (!rec || rec_state_is_terminal(rec->state) || rec_state_is_active(rec->state))
        return;
    rec->state = REC_STATE_FAILED;
    step_retire_live_bound(self->contacts, rec);
    gesture_arena_untrack_timed(self, id);
    self->needs_reset_check = true;
    PUSH(newly_failed, id);
    gesture_arena_lock_sequences_to(self, id);
}

// step.rs:1073-1080
static void gesture_arena_lock_sequences_to(struct gesture_arena *self, struct gesture_id id) {
    EACH (seq, self->sequences) {
        if (gesture_id_equal(seq->second, id)) {
            seq->unlocked = false;
            seq->awaiting_deadline = (struct f64_option){};
        }
    }
}

// step.rs:1082-1100
void gesture_arena_flush_waiters_for_failed(struct gesture_arena *self, struct gesture_id_list failed,
                                            double now_s, struct gesture_event_list *out) {
    if (failed.count == 0 || self->require_failure.count == 0)
        return;
    struct gesture_id_list waiters = {};
    EACH (pair, self->require_failure) {
        EACH (f, failed) {
            if (gesture_id_equal(*f, pair->second)) {
                PUSH(&waiters, pair->first);
                break;
            }
        }
    }
    EACH (w, waiters)
        gesture_arena_try_flush_pending(self, *w, now_s, out);
}

// step.rs:1102-1130
void gesture_arena_try_flush_pending(struct gesture_arena *self, struct gesture_id waiter, double now_s,
                                     struct gesture_event_list *out) {
    struct recognizer *rec = gesture_id_recognizer_map_get(self->recognizers, waiter);
    if (!rec || rec->state != REC_STATE_PENDING_RECOGNITION)
        return;
    if (gesture_arena_has_unfailed_dependency(self, waiter))
        return;
    bool is_tap = rec->spec.kind == GESTURE_SPEC_TAP;
    bool has_live_bound = false;
    EACH (k, contact_set_iter(&rec->bound)) {
        if (gesture_arena_is_contact_live(self, *k)) {
            has_live_bound = true;
            break;
        }
    }
    if (is_tap || has_live_bound) {
        gesture_arena_begin_recognizer(self, waiter, now_s, out);
    } else {
        struct gesture_id_list failed = {};
        gesture_arena_fail_recognizer(self, waiter, &failed);
        gesture_arena_flush_waiters_for_failed(self, failed, now_s, out);
    }
}

// step.rs:1133-1158
// Measures a pan that has not begun from where its contacts are now.
void gesture_arena_reanchor_pan(struct gesture_arena *self, struct gesture_id id, double now_s) {
    struct recognizer *rec = gesture_id_recognizer_map_get(self->recognizers, id);
    if (!rec)
        return;
    struct f64_x2_option centroid = step_centroid_of(self->contacts, &rec->bound);
    if (centroid.some && rec->spec_state.kind == SPEC_STATE_PAN) {
        struct f64_x2 c = centroid.value;
        rec->spec_state.pan.down_centroid = (struct f64_x2_option){true, c};
        rec->spec_state.pan.anchor_centroid = c;
        rec->spec_state.pan.accumulated = (struct f64_x2){};
        rec->spec_state.pan.cur_centroid = c;
        velocity_tracker_reset(&rec->spec_state.pan.tracker);
        velocity_tracker_push(&rec->spec_state.pan.tracker, now_s, MOTION_PROPERTY_VALUE_ZERO);
        rec->spec_state.pan.last_velocity = (struct f64_x2){};
    }
}

// step.rs:1170-1179
bool gesture_arena_has_unfailed_dependency(const struct gesture_arena *self,
                                                  struct gesture_id waiter) {
    EACH (pair, self->require_failure) {
        if (!gesture_id_equal(pair->first, waiter))
            continue;
        struct recognizer *dep = gesture_id_recognizer_map_get(self->recognizers, pair->second);
        if (dep && dep->state != REC_STATE_FAILED && dep->state != REC_STATE_CANCELLED)
            return true;
    }
    return false;
}

// step.rs:1181-1189
static bool gesture_arena_can_coexist(const struct gesture_arena *self, struct gesture_id a,
                                      struct gesture_id b) {
    if (gesture_id_gesture_id_pair_set_has(self->simultaneous, arena_ordered_pair(a, b)))
        return true;
    EACH (s, self->sequences) {
        if (s->mode.kind == SEQUENCE_MODE_ON_FIRST_BEGAN
            && ((gesture_id_equal(s->first, a) && gesture_id_equal(s->second, b))
                || (gesture_id_equal(s->first, b) && gesture_id_equal(s->second, a))))
            return true;
    }
    return false;
}

// step.rs:1205-1207
static bool gesture_arena_is_contact_live(const struct gesture_arena *self, struct contact_key key) {
    return step_is_contact_live(self->contacts, key);
}

// step.rs:1254-1256
static bool step_is_contact_live(struct u32_active_contact_map contacts, struct contact_key key) {
    struct active_contact *c = u32_active_contact_map_get(contacts, key.pointer_id);
    return c && contact_key_equal(c->key, key);
}

// step.rs:1258-1265
static void step_retire_live_bound(struct u32_active_contact_map contacts, struct recognizer *rec) {
    struct contact_set prev = TAKE(&rec->bound);
    EACH (k, contact_set_as_slice(&prev)) {
        if (step_is_contact_live(contacts, *k))
            contact_set_insert(&rec->retired, *k);
    }
}

// step.rs:1267-1277
struct f64_x2_option step_centroid_of(struct u32_active_contact_map contacts,
                                             const struct contact_set *keys) {
    double sx = 0, sy = 0;
    size_t n = 0;
    EACH (k, contact_set_as_slice(keys)) {
        struct active_contact *c = u32_active_contact_map_get(contacts, k->pointer_id);
        if (c && contact_key_equal(c->key, *k)) {
            sx += c->x;
            sy += c->y;
            n++;
        }
    }
    if (n == 0)
        return (struct f64_x2_option){};
    return (struct f64_x2_option){true, {{sx / n, sy / n}}};
}
