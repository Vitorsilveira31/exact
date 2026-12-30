// motion/src/gesture/arena/step.rs
#include "../../motion.h"

// The closure `&|_| None`: no position is known for any node.
static struct f64_x2_option step_no_position(void *context, uint64_t node) {
    (void)context;
    (void)node;
    return (struct f64_x2_option){};
}

// step.rs:7-316
bool gesture_arena_step_down(struct gesture_arena *self, struct pointer_sample sample,
                             struct u64_list hit_chain, struct gesture_event_list *out,
                             struct gesture_error *error) {
    if (sample.phase != POINTER_PHASE_DOWN) {
        *error = (struct gesture_error){.kind = GESTURE_ERROR_INVALID_SAMPLE,
                                        .invalid_sample = TEXT("step_down requires PointerPhase::Down")};
        return false;
    }
    TRY(arena_validate_sample(&sample, self->last_time_s, error));
    struct gesture_event_list events = {};
    struct f64_x2 point = {{sample.x, sample.y}};

    // Advance any due deadlines up to sample.time_s BEFORE processing the new Down
    // (so e.g. a PendingRecognition Tap flushes before the next Down).
    struct f64_option deadline = gesture_arena_next_deadline(self);
    if (deadline.some && sample.time_s >= deadline.value) {
        struct gesture_event_list advanced = {};
        TRY(gesture_arena_advance(self, sample.time_s, &advanced, error));
        EXTEND(&events, advanced);
    } else {
        self->last_time_s = sample.time_s;
    }

    // Duplicate Down for a live pointer_id: synthesize Cancel for old generation first.
    if (u32_active_contact_map_has(self->contacts, sample.pointer_id)) {
        struct pointer_sample cancel = sample;
        cancel.phase = POINTER_PHASE_CANCEL;
        struct gesture_event_list cancelled = {};
        TRY(gesture_arena_step_existing(self, cancel, step_no_position, nullptr, &cancelled, error));
        EXTEND(&events, cancelled);
    }

    if (self->contacts.count >= MAX_CONTACTS) {
        *error = (struct gesture_error){.kind = GESTURE_ERROR_CONTACT_LIMIT_EXCEEDED};
        return false;
    }

    self->next_generation += 1;
    struct contact_key key = {sample.pointer_id, self->next_generation};

    // Collect candidate recognizers in hit_chain order (innermost to outermost, then ascending GestureId).
    struct gesture_id_list candidates = {};
    EACH (node, hit_chain) {
        if (u64_set_has(self->disabled_nodes, *node))
            continue;
        struct gesture_id_list *ids = u64_gesture_id_list_map_get(self->by_node, *node);
        if (!ids)
            continue;
        EACH (candidate, *ids) {
            struct recognizer *rec = gesture_id_recognizer_map_get(self->recognizers, *candidate);
            if (!rec)
                continue;
            // Allow 2-finger Pinch/Rotate re-entry if pointer 2 lifted while pointer 1 survived on this node.
            if (rec->ended_with_survivor
                && (rec->spec.kind == GESTURE_SPEC_PINCH || rec->spec.kind == GESTURE_SPEC_ROTATE)) {
                struct contact_set surviving = TAKE(&rec->retired);
                recognizer_reset_cycle(rec);
                rec->bound = surviving;
            }
            PUSH(&candidates, *candidate);
        }
    }

    u32_active_contact_map_put(
        &self->contacts, sample.pointer_id,
        (struct active_contact){
            .key = key, .x = sample.x, .y = sample.y, .hit_chain = u64_list_clone(hit_chain)});

    struct gesture_id_list newly_failed = {};
    struct gesture_id_list newly_qualified = {};

    EACH (candidate, candidates) {
        struct gesture_id id = *candidate;
        if (gesture_arena_first_latched_by_sequence(self, id))
            continue;
        struct recognizer *rec = gesture_id_recognizer_map_get(self->recognizers, id);
        if (!rec)
            continue;
        if (rec_state_is_terminal(rec->state) || contact_set_contains(&rec->retired, key)) {
            if (rec->retire_replacements && !contact_set_is_empty(&rec->retired))
                contact_set_insert(&rec->retired, key);
            continue;
        }
        bool fail = false;
        bool track = false;
        bool check_lp_seq = false;
        if (rec->spec.kind == GESTURE_SPEC_TAP) {
            if (rec->state == REC_STATE_PENDING_RECOGNITION)
                continue;
            if (contact_set_is_empty(&rec->bound)) {
                bool too_far = false;
                if (rec->spec_state.kind == SPEC_STATE_TAP && rec->spec_state.tap.taps_completed > 0
                    && rec->spec_state.tap.last_up_pos.some) {
                    const struct f64_x2 *up = &rec->spec_state.tap.last_up_pos.value;
                    too_far =
                        hypot(sample.x - up->at[0], sample.y - up->at[1]) > rec->spec.tap.max_tap_distance;
                }
                contact_set_insert(&rec->bound, key);
                if (too_far) {
                    fail = true;
                } else if (rec->spec_state.kind == SPEC_STATE_TAP) {
                    if (!rec->spec_state.tap.first_down_pos.some)
                        rec->spec_state.tap.first_down_pos = (struct f64_x2_option){true, point};
                    rec->spec_state.tap.down_pos = (struct f64_x2_option){true, point};
                    rec->spec_state.tap.down_time_s = (struct f64_option){true, sample.time_s};
                    track = true;
                }
            } else {
                // Second pointer on same node fails Tap.
                contact_set_insert(&rec->bound, key);
                fail = true;
            }
        } else if (rec->spec.kind == GESTURE_SPEC_LONG_PRESS) {
            if (contact_set_is_empty(&rec->bound)) {
                double min_d = rec->spec.long_press.min_duration_s;
                contact_set_insert(&rec->bound, key);
                if (rec->spec_state.kind == SPEC_STATE_LONG_PRESS) {
                    rec->spec_state.long_press.down_pos = (struct f64_x2_option){true, point};
                    rec->spec_state.long_press.down_time_s = (struct f64_option){true, sample.time_s};
                    rec->spec_state.long_press.cur_pos = point;
                    track = true;
                }
                if (min_d == 0.0)
                    check_lp_seq = true;
            } else if (rec->state == REC_STATE_POSSIBLE) {
                contact_set_insert(&rec->bound, key);
                fail = true;
            }
        } else if (rec->spec.kind == GESTURE_SPEC_PAN) {
            bool edge_blocked = false;
            if (rec->spec.pan.axes == PAN_AXES_HORIZONTAL) {
                struct edge_yield rule = rec->spec.pan.edge_yield;
                switch (rule.kind) {
                case EDGE_YIELD_NONE:
                    break;
                case EDGE_YIELD_LEADING:
                    edge_blocked = sample.edge.leading <= rule.leading.inset;
                    break;
                case EDGE_YIELD_BOTH_EDGES:
                    edge_blocked = sample.edge.leading <= rule.both_edges.leading_inset
                                   || sample.edge.trailing <= rule.both_edges.trailing_inset;
                    break;
                }
            }
            if (edge_blocked && rec->state == REC_STATE_POSSIBLE && contact_set_is_empty(&rec->bound)) {
                contact_set_insert(&rec->bound, key);
                fail = true;
            } else if (contact_set_len(&rec->bound) < rec->spec.pan.max_pointers) {
                struct f64_x2_option old_centroid = step_centroid_of(self->contacts, &rec->bound);
                contact_set_insert(&rec->bound, key);
                if (rec->photo_handle && contact_set_len(&rec->bound) == 2
                    && rec->state == REC_STATE_POSSIBLE)
                    PUSH(&newly_qualified, id);
                struct f64_x2_option centroid = step_centroid_of(self->contacts, &rec->bound);
                struct f64_x2 new_centroid = centroid.some ? centroid.value : point;
                if (rec->spec_state.kind == SPEC_STATE_PAN) {
                    struct f64_x2 *accumulated = &rec->spec_state.pan.accumulated;
                    struct f64_x2 *anchor_centroid = &rec->spec_state.pan.anchor_centroid;
                    struct f64_x2 *cur_centroid = &rec->spec_state.pan.cur_centroid;
                    struct velocity_tracker *tracker = &rec->spec_state.pan.tracker;
                    if (rec_state_is_active(rec->state)) {
                        if (old_centroid.some) {
                            accumulated->at[0] += old_centroid.value.at[0] - anchor_centroid->at[0];
                            accumulated->at[1] += old_centroid.value.at[1] - anchor_centroid->at[1];
                        }
                        *anchor_centroid = new_centroid;
                        *cur_centroid = new_centroid;
                        velocity_tracker_push(
                            tracker, sample.time_s,
                            motion_property_value_new(accumulated->at[0], accumulated->at[1]));
                    } else {
                        rec->spec_state.pan.down_centroid = (struct f64_x2_option){true, new_centroid};
                        *anchor_centroid = new_centroid;
                        *cur_centroid = new_centroid;
                        velocity_tracker_reset(tracker);
                        velocity_tracker_push(tracker, sample.time_s, MOTION_PROPERTY_VALUE_ZERO);
                    }
                }
            }
        } else if (rec->spec.kind == GESTURE_SPEC_PINCH) {
            if (contact_set_len(&rec->bound) < 2) {
                contact_set_insert(&rec->bound, key);
                struct contact_key_x2_option pair = {};
                if (contact_set_len(&rec->bound) == 2)
                    pair = contact_set_pair(&rec->bound);
                if (pair.some) {
                    struct f64_x2_f64_pair_option geom = step_pair_focal_span(self->contacts, pair.value);
                    if (rec->spec_state.kind == SPEC_STATE_PINCH) {
                        rec->spec_state.pinch.pair = (struct contact_key_x2_option){true, pair.value};
                        rec->spec_state.pinch.scale = 1.0;
                        if (geom.some) {
                            rec->spec_state.pinch.focal = geom.value.first;
                            if (geom.value.second >= MIN_PINCH_SPAN)
                                rec->spec_state.pinch.anchor = (struct f64_f64_x2_pair_option){
                                    true, {geom.value.second, geom.value.first}};
                        }
                        if (rec->spec.pinch.min_scale_delta == 0.
                            || (rec->photo_handle && rec->spec_state.pinch.anchor.some))
                            PUSH(&newly_qualified, id);
                        velocity_tracker_reset(&rec->spec_state.pinch.tracker);
                        velocity_tracker_push(&rec->spec_state.pinch.tracker, sample.time_s,
                                              motion_property_value_scalar(1.0));
                    }
                }
            }
        } else if (rec->spec.kind == GESTURE_SPEC_ROTATE) {
            if (contact_set_len(&rec->bound) < 2) {
                contact_set_insert(&rec->bound, key);
                struct contact_key_x2_option pair = {};
                if (contact_set_len(&rec->bound) == 2)
                    pair = contact_set_pair(&rec->bound);
                if (pair.some) {
                    struct f64_x2_f64_f64_triple_option geom = step_pair_geometry(self->contacts, pair.value);
                    if (rec->spec_state.kind == SPEC_STATE_ROTATE) {
                        rec->spec_state.rotate.pair = (struct contact_key_x2_option){true, pair.value};
                        rec->spec_state.rotate.unwrapped_total = 0.0;
                        rec->spec_state.rotate.began_offset = 0.0;
                        if (geom.some) {
                            rec->spec_state.rotate.focal = geom.value.first;
                            if (geom.value.second >= MIN_PINCH_SPAN)
                                rec->spec_state.rotate.prev_angle =
                                    (struct f64_option){true, geom.value.third};
                        }
                        velocity_tracker_reset(&rec->spec_state.rotate.tracker);
                        velocity_tracker_push(&rec->spec_state.rotate.tracker, sample.time_s,
                                              MOTION_PROPERTY_VALUE_ZERO);
                    }
                }
            }
        }
        if (fail) {
            gesture_arena_fail_recognizer(self, id, &newly_failed);
        } else {
            if (track)
                gesture_arena_track_timed(self, id);
            if (check_lp_seq && gesture_arena_sequence_allows(self, id))
                PUSH(&newly_qualified, id);
        }
    }

    struct active_contact *contact = u32_active_contact_map_get(self->contacts, sample.pointer_id);
    if (contact)
        contact->candidates = candidates;

    gesture_arena_flush_waiters_for_failed(self, newly_failed, sample.time_s, &events);
    gesture_arena_activate_qualified(self, newly_qualified, sample.time_s, &events);
    gesture_arena_reset_ready_recognizers(self);
    *out = events;
    return true;
}
