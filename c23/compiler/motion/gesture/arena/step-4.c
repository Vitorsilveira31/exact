// motion/src/gesture/arena/step.rs
#include "../../motion.h"

static void gesture_arena_try_activate_one(struct gesture_arena *self, struct gesture_id id, double now_s,
                                           struct gesture_event_list *out);
static size_t gesture_arena_hit_depth_of(const struct gesture_arena *self, struct gesture_id id);
static struct active_contact_ref_active_contact_ref_pair_option step_pair_contacts(
    struct u32_active_contact_map contacts, struct contact_key_x2 pair);

// step.rs:606-777
void gesture_arena_handle_end(struct gesture_arena *self, struct contact_key key,
                              struct pointer_sample sample, struct gesture_id_list candidates,
                              struct f64_x2_option (*local)(void *context, uint64_t), void *context,
                              struct gesture_event_list *out) {
    struct gesture_id_list newly_failed = {};
    struct gesture_id_list newly_qualified = {};
    EACH (candidate, candidates) {
        struct gesture_id id = *candidate;
        struct recognizer *rec = gesture_id_recognizer_map_get(self->recognizers, id);
        if (!rec)
            continue;
        if (rec_state_is_terminal(rec->state) || contact_set_contains(&rec->retired, key)
            || !contact_set_contains(&rec->bound, key))
            continue;
        if (sample.phase != POINTER_PHASE_UP) {
            gesture_arena_cancel_or_fail_recognizer(self, id, sample.time_s, out);
            PUSH(&newly_failed, id);
            continue;
        }
        bool fail = false;
        bool end = false;
        bool reanchor = false;
        struct bool_option survivor = {};
        switch (rec->spec.kind) {
        case GESTURE_SPEC_TAP: {
            contact_set_remove(&rec->bound, key);
            bool ok = false;
            bool reached = false;
            if (rec->spec_state.kind == SPEC_STATE_TAP) {
                struct f64_x2_option down_pos = TAKE(&rec->spec_state.tap.down_pos);
                struct f64_option down_time_s = TAKE(&rec->spec_state.tap.down_time_s);
                struct f64_x2 down = down_pos.some ? down_pos.value : (struct f64_x2){{sample.x, sample.y}};
                double down_time = down_time_s.some ? down_time_s.value : sample.time_s;
                if (arena_hypot(sample.x - down.at[0], sample.y - down.at[1]) <= rec->spec.tap.max_slop
                    && sample.time_s - down_time <= rec->spec.tap.max_duration_s) {
                    rec->spec_state.tap.taps_completed++;
                    rec->spec_state.tap.last_up_pos = (struct f64_x2_option){true, {{sample.x, sample.y}}};
                    rec->spec_state.tap.last_up_time_s = (struct f64_option){true, sample.time_s};
                    if (rec->spec_state.tap.taps_completed >= rec->spec.tap.required_taps) {
                        // Slop stays in contact space. A waiter must keep the local
                        // point even if the box moves before its rival fails.
                        struct f64_x2_option point = local(context, rec->node);
                        rec->spec_state.tap.pending_payload = (struct gesture_payload_option){};
                        if (point.some && isfinite((float)point.value.at[0])
                            && isfinite((float)point.value.at[1]))
                            rec->spec_state.tap.pending_payload = (struct gesture_payload_option){
                                true,
                                {.kind = GESTURE_PAYLOAD_TAP,
                                 .tap = {point.value.at[0], point.value.at[1],
                                         rec->spec_state.tap.taps_completed}}};
                        ok = rec->spec_state.tap.pending_payload.some;
                        reached = true;
                    } else {
                        ok = true;
                    }
                }
            }
            if (!ok)
                fail = true;
            else if (reached && step_sequence_allows_in(self->sequences, id))
                PUSH(&newly_qualified, id);
            break;
        }
        case GESTURE_SPEC_LONG_PRESS:
            if (rec_state_is_active(rec->state))
                end = true;
            else
                fail = true;
            break;
        case GESTURE_SPEC_PAN: {
            struct f64_x2_option old_centroid = step_centroid_of(self->contacts, &rec->bound);
            bool was_active = rec_state_is_active(rec->state);
            contact_set_remove(&rec->bound, key);
            size_t remaining_len = contact_set_len(&rec->bound);
            if (was_active) {
                if (remaining_len < rec->spec.pan.min_pointers) {
                    // Update velocity estimate with final position before ending.
                    if (old_centroid.some && rec->spec_state.kind == SPEC_STATE_PAN) {
                        struct f64_x2 c = old_centroid.value;
                        struct velocity_tracker *tracker = &rec->spec_state.pan.tracker;
                        struct f64_x2 *accumulated = &rec->spec_state.pan.accumulated;
                        struct f64_x2 *anchor_centroid = &rec->spec_state.pan.anchor_centroid;
                        double tr_x = accumulated->at[0] + (c.at[0] - anchor_centroid->at[0]);
                        double tr_y = accumulated->at[1] + (c.at[1] - anchor_centroid->at[1]);
                        velocity_tracker_push(tracker, sample.time_s, motion_property_value_new(tr_x, tr_y));
                        struct motion_property_value v = velocity_tracker_estimate(tracker, sample.time_s);
                        rec->spec_state.pan.last_velocity = (struct f64_x2){{v.x, v.y}};
                    }
                    end = true;
                } else {
                    // Re-anchor smoothly on surviving pointers (zero jump, zero spike).
                    struct f64_x2_option new_centroid = step_centroid_of(self->contacts, &rec->bound);
                    if (old_centroid.some && new_centroid.some && rec->spec_state.kind == SPEC_STATE_PAN) {
                        struct f64_x2 prev = old_centroid.value;
                        struct f64_x2 next = new_centroid.value;
                        struct f64_x2 *accumulated = &rec->spec_state.pan.accumulated;
                        struct f64_x2 *anchor_centroid = &rec->spec_state.pan.anchor_centroid;
                        accumulated->at[0] += prev.at[0] - anchor_centroid->at[0];
                        accumulated->at[1] += prev.at[1] - anchor_centroid->at[1];
                        *anchor_centroid = next;
                        rec->spec_state.pan.cur_centroid = next;
                        velocity_tracker_push(
                            &rec->spec_state.pan.tracker, sample.time_s,
                            motion_property_value_new(accumulated->at[0], accumulated->at[1]));
                    }
                }
            } else if (remaining_len == 0) {
                fail = true;
            } else {
                reanchor = true;
            }
            break;
        }
        case GESTURE_SPEC_PINCH:
        case GESTURE_SPEC_ROTATE: {
            bool was_active = rec_state_is_active(rec->state);
            contact_set_remove(&rec->bound, key);
            bool has_survivor = !contact_set_is_empty(&rec->bound);
            if (was_active) {
                end = true;
                survivor = (struct bool_option){true, has_survivor};
            } else if (!has_survivor) {
                fail = true;
            }
            break;
        }
        }
        if (end) {
            gesture_arena_end_recognizer(self, id, sample.time_s, out);
            struct recognizer *ended = gesture_id_recognizer_map_get(self->recognizers, id);
            if (survivor.some && ended)
                ended->ended_with_survivor = survivor.value;
        } else if (fail) {
            gesture_arena_fail_recognizer(self, id, &newly_failed);
        } else if (reanchor) {
            gesture_arena_reanchor_pan(self, id, sample.time_s);
        }
    }
    gesture_arena_flush_waiters_for_failed(self, newly_failed, sample.time_s, out);
    gesture_arena_activate_qualified(self, newly_qualified, sample.time_s, out);
}

static bool step_ids_contain(struct gesture_id_list list, struct gesture_id id) {
    EACH (x, list)
        if (gesture_id_equal(*x, id))
            return true;
    return false;
}

// Sort order of `activate_qualified`: innermost hit depth, then the exclusive winner, then the id.
static int activate_order(void *context, const void *a, const void *b) {
    const struct gesture_arena *self = context;
    struct gesture_id x = *(const struct gesture_id *)a, y = *(const struct gesture_id *)b;
    size_t dx = gesture_arena_hit_depth_of(self, x), dy = gesture_arena_hit_depth_of(self, y);
    if (dx != dy)
        return (dx > dy) - (dx < dy);
    bool xy = gesture_id_gesture_id_pair_set_has(self->exclusive, (struct gesture_id_gesture_id_pair){x, y});
    bool yx = gesture_id_gesture_id_pair_set_has(self->exclusive, (struct gesture_id_gesture_id_pair){y, x});
    if (yx != xy)
        return (yx > xy) - (yx < xy);
    return gesture_id_compare(x, y);
}

// step.rs:779-808
void gesture_arena_activate_qualified(struct gesture_arena *self, struct gesture_id_list qualified,
                                      double now_s, struct gesture_event_list *out) {
    if (qualified.count == 0)
        return;
    if (qualified.count == 1) {
        gesture_arena_try_activate_one(self, qualified.at[0], now_s, out);
        return;
    }
    // Sort by deterministic tie-breaker: innermost hit_chain index, then Exclusive winner, then ascending GestureId.
    struct gesture_id_list sorted = COPY(qualified);
    SORT_WITH(&sorted, activate_order, self);
    EACH (id, sorted)
        gesture_arena_try_activate_one(self, *id, now_s, out);
}

// step.rs:810-827
static void gesture_arena_try_activate_one(struct gesture_arena *self, struct gesture_id id, double now_s,
                                           struct gesture_event_list *out) {
    struct recognizer *rec = gesture_id_recognizer_map_get(self->recognizers, id);
    if (!rec || rec->state != REC_STATE_POSSIBLE || !gesture_arena_sequence_allows(self, id))
        return;
    if (gesture_arena_has_unfailed_dependency(self, id)) {
        rec->state = REC_STATE_PENDING_RECOGNITION;
        gesture_arena_untrack_timed(self, id);
        return;
    }
    gesture_arena_begin_recognizer(self, id, now_s, out);
}

// step.rs:1160-1162
bool gesture_arena_sequence_allows(const struct gesture_arena *self, struct gesture_id id) {
    return step_sequence_allows_in(self->sequences, id);
}

// step.rs:1164-1168
bool gesture_arena_first_latched_by_sequence(const struct gesture_arena *self, struct gesture_id id) {
    EACH (s, self->sequences)
        if (gesture_id_equal(s->first, id) && s->awaiting_deadline.some)
            return true;
    return false;
}

// step.rs:1191-1203
static size_t gesture_arena_hit_depth_of(const struct gesture_arena *self, struct gesture_id id) {
    struct recognizer *rec = gesture_id_recognizer_map_get(self->recognizers, id);
    if (!rec)
        return SIZE_MAX;
    EACH (k, contact_set_as_slice(&rec->bound)) {
        struct active_contact *c = u32_active_contact_map_get(self->contacts, k->pointer_id);
        if (!c || !contact_key_equal(c->key, *k))
            continue;
        EACH (n, c->hit_chain)
            if (*n == rec->node)
                return (size_t)(n - c->hit_chain.at);
    }
    return SIZE_MAX;
}

// step.rs:1209-1219
void gesture_arena_prune_retired_contact(struct gesture_arena *self, struct contact_key key,
                                         struct gesture_id_list candidates) {
    EACH (id, candidates) {
        struct recognizer *rec = gesture_id_recognizer_map_get(self->recognizers, *id);
        if (!rec)
            continue;
        bool removed = contact_set_remove(&rec->retired, key);
        contact_set_remove(&rec->bound, key);
        if (removed && rec_state_is_terminal(rec->state) && contact_set_is_empty(&rec->retired))
            self->needs_reset_check = true;
    }
}

// step.rs:1221-1244
void gesture_arena_reset_ready_recognizers(struct gesture_arena *self) {
    if (!self->needs_reset_check)
        return;
    self->needs_reset_check = false;
    struct gesture_id_list blocked = {};
    EACH (pair, self->require_failure) {
        struct recognizer *waiting = gesture_id_recognizer_map_get(self->recognizers, pair->first);
        if (waiting && waiting->state == REC_STATE_PENDING_RECOGNITION
            && !step_ids_contain(blocked, pair->second))
            PUSH(&blocked, pair->second);
    }
    EACH (entry, self->recognizers) {
        struct recognizer *rec = &entry->value;
        if (rec_state_is_terminal(rec->state) && contact_set_is_empty(&rec->retired)
            && !step_ids_contain(blocked, rec->id))
            recognizer_reset_cycle(rec);
    }
}

// step.rs:1247-1252
bool step_sequence_allows_in(struct sequence_edge_list sequences, struct gesture_id id) {
    EACH (s, sequences)
        if (gesture_id_equal(s->second, id) && !s->unlocked)
            return false;
    return true;
}

// step.rs:1279-1290
void step_emit_changed(struct recognizer *rec, double time_s, struct gesture_event_list *out) {
    rec->state = REC_STATE_CHANGED;
    struct gesture_payload payload = recognizer_current_payload(rec, time_s);
    rec->last_payload = (struct gesture_payload_option){true, payload};
    PUSH(out, {.gesture_id = rec->id,
               .node = rec->node,
               .kind = GESTURE_EVENT_KIND_CHANGED,
               .time_s = time_s,
               .payload = payload});
}

// step.rs:1292-1303
static struct active_contact_ref_active_contact_ref_pair_option step_pair_contacts(
    struct u32_active_contact_map contacts, struct contact_key_x2 pair) {
    const struct active_contact *a = u32_active_contact_map_get(contacts, pair.at[0].pointer_id);
    if (!a || !contact_key_equal(a->key, pair.at[0]))
        return (struct active_contact_ref_active_contact_ref_pair_option){};
    const struct active_contact *b = u32_active_contact_map_get(contacts, pair.at[1].pointer_id);
    if (!b || !contact_key_equal(b->key, pair.at[1]))
        return (struct active_contact_ref_active_contact_ref_pair_option){};
    return (struct active_contact_ref_active_contact_ref_pair_option){true, {a, b}};
}

// step.rs:1305-1314
struct f64_x2_f64_pair_option step_pair_focal_span(struct u32_active_contact_map contacts,
                                                   struct contact_key_x2 pair) {
    struct active_contact_ref_active_contact_ref_pair_option ends = step_pair_contacts(contacts, pair);
    if (!ends.some)
        return (struct f64_x2_f64_pair_option){};
    const struct active_contact *a = ends.value.first, *b = ends.value.second;
    struct f64_x2 focal = {{(a->x + b->x) * 0.5, (a->y + b->y) * 0.5}};
    return (struct f64_x2_f64_pair_option){true, {focal, arena_hypot(b->x - a->x, b->y - a->y)}};
}

// step.rs:1316-1328
struct f64_x2_f64_f64_triple_option step_pair_geometry(struct u32_active_contact_map contacts,
                                                       struct contact_key_x2 pair) {
    struct active_contact_ref_active_contact_ref_pair_option ends = step_pair_contacts(contacts, pair);
    if (!ends.some)
        return (struct f64_x2_f64_f64_triple_option){};
    const struct active_contact *a = ends.value.first, *b = ends.value.second;
    double dx = b->x - a->x;
    double dy = b->y - a->y;
    struct f64_x2 focal = {{(a->x + b->x) * 0.5, (a->y + b->y) * 0.5}};
    return (struct f64_x2_f64_f64_triple_option){true, {focal, arena_hypot(dx, dy), atan2(dy, dx)}};
}

// Rust's `f64::signum`: NaN stays NaN, and a zero keeps its sign as 1.0 or -1.0.
static double step_signum(double x) {
    return isnan(x) ? x : copysign(1.0, x);
}

// Travel needed along one axis for `limit`, as a fraction of this sample's step, or infinity when not reached.
static double step_reached(struct f64_x2 from, struct f64_x2 to, size_t axis, double limit) {
    double start = from.at[axis] * step_signum(to.at[axis]);
    double end = fabs(to.at[axis]);
    if (end < limit)
        return INFINITY;
    if (start >= limit)
        return 0.0;
    return (limit - start) / (end - start);
}

// step.rs:1330-1353
// Whether a pan travels `slop` along its axis before `cross` across it, or `None` while it has
// reached neither. `from` and `to` are the previous and current travel from touch-down. One sample
// can pass both limits, so the line between the two decides which came first at any sampling rate.
struct bool_option step_stays_in_band(enum pan_axes axes, struct f64_x2 from, struct f64_x2 to, double slop,
                                      double cross) {
    size_t along = axes == PAN_AXES_VERTICAL;
    double slop_reach = step_reached(from, to, along, slop);
    double cross_reach = step_reached(from, to, 1 - along, cross);
    if (!isfinite(slop_reach) && !isfinite(cross_reach))
        return (struct bool_option){};
    return (struct bool_option){true, slop_reach <= cross_reach};
}
