// motion/src/gesture/arena/step.rs
#include "../../motion.h"

static void gesture_arena_handle_move(struct gesture_arena *self, struct contact_key key,
                                      struct pointer_sample sample, struct gesture_id_list candidates,
                                      struct gesture_event_list *out);

// The centroid of the live contacts among `keys`.
// step.rs:1267-1277
static struct f64_x2_option handle_move_centroid_of(struct u32_active_contact_map contacts,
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

// step.rs:323-340
bool gesture_arena_step_at(struct gesture_arena *self, struct pointer_sample sample,
                           struct f64_x2_option (*local)(void *context, uint64_t), void *context,
                           struct gesture_event_list *out, struct gesture_error *error) {
    if (sample.phase == POINTER_PHASE_DOWN) {
        *error = (struct gesture_error){
            .kind = GESTURE_ERROR_INVALID_SAMPLE,
            .invalid_sample = TEXT("use step_down(sample, hit_chain) for PointerPhase::Down"),
        };
        return false;
    }
    if (!arena_validate_sample(&sample, self->last_time_s, error))
        return false;
    if (!u32_active_contact_map_has(self->contacts, sample.pointer_id)) {
        // Unknown or already-retired pointer (hover or DOM Cancel+LostCapture): ignore cleanly.
        self->last_time_s = sample.time_s;
        *out = (struct gesture_event_list){};
        return true;
    }
    return gesture_arena_step_existing(self, sample, local, context, out, error);
}

// step.rs:342-382
bool gesture_arena_step_existing(struct gesture_arena *self, struct pointer_sample sample,
                                 struct f64_x2_option (*local)(void *context, uint64_t), void *context,
                                 struct gesture_event_list *out, struct gesture_error *error) {
    *out = (struct gesture_event_list){};
    struct f64_option deadline = gesture_arena_next_deadline(self);
    if (deadline.some && sample.time_s >= deadline.value) {
        struct gesture_event_list advanced = {};
        if (!gesture_arena_advance(self, sample.time_s, &advanced, error))
            return false;
        EXTEND(out, advanced);
    } else {
        self->last_time_s = sample.time_s;
    }
    struct active_contact *contact = u32_active_contact_map_get(self->contacts, sample.pointer_id);
    if (!contact)
        return true;
    struct contact_key key = contact->key;
    bool moved = contact->x != sample.x || contact->y != sample.y;
    contact->x = sample.x;
    contact->y = sample.y;
    struct gesture_id_list candidates = TAKE(&contact->candidates);

    switch (sample.phase) {
    case POINTER_PHASE_MOVE:
        gesture_arena_handle_move(self, key, sample, candidates, out);
        contact = u32_active_contact_map_get(self->contacts, sample.pointer_id);
        if (contact)
            contact->candidates = candidates;
        break;
    case POINTER_PHASE_UP:
    case POINTER_PHASE_CANCEL:
    case POINTER_PHASE_LOST_CAPTURE:
        if (sample.phase == POINTER_PHASE_UP && moved)
            gesture_arena_handle_move(self, key, sample, candidates, out);
        gesture_arena_handle_end(self, key, sample, candidates, local, context, out);
        u32_active_contact_map_remove(&self->contacts, sample.pointer_id, nullptr);
        gesture_arena_prune_retired_contact(self, key, candidates);
        break;
    case POINTER_PHASE_DOWN:
        UNREACHABLE("internal error: entered unreachable code");
    }

    gesture_arena_reset_ready_recognizers(self);
    return true;
}

// step.rs:384-604
static void gesture_arena_handle_move(struct gesture_arena *self, struct contact_key key,
                                      struct pointer_sample sample, struct gesture_id_list candidates,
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
        // A lift may carry the last movement of an active gesture.
        // Recognition must start while the contact is still down.
        if (sample.phase == POINTER_PHASE_UP && !rec_state_is_active(rec->state))
            continue;
        struct spec_state *st = &rec->spec_state;
        bool fail = false;
        switch (rec->spec.kind) {
        case GESTURE_SPEC_TAP:
            if (st->kind == SPEC_STATE_TAP && st->tap.down_pos.some && st->tap.down_time_s.some) {
                struct f64_x2 dp = st->tap.down_pos.value;
                double dt = st->tap.down_time_s.value;
                fail = hypot(sample.x - dp.at[0], sample.y - dp.at[1]) > rec->spec.tap.max_slop
                       || sample.time_s - dt > rec->spec.tap.max_duration_s;
            }
            break;
        case GESTURE_SPEC_LONG_PRESS: {
            if (st->kind != SPEC_STATE_LONG_PRESS)
                break;
            struct f64_x2_option *down_pos = &st->long_press.down_pos;
            struct f64_option *down_time_s = &st->long_press.down_time_s;
            st->long_press.cur_pos = (struct f64_x2){{sample.x, sample.y}};
            if (rec->state == REC_STATE_POSSIBLE) {
                double drift = down_pos->some
                                   ? hypot(sample.x - down_pos->value.at[0], sample.y - down_pos->value.at[1])
                                   : 0.0;
                double elapsed = down_time_s->some ? sample.time_s - down_time_s->value : 0.0;
                if (drift > rec->spec.long_press.max_slop)
                    fail = true;
                else if (elapsed >= rec->spec.long_press.min_duration_s
                         && step_sequence_allows_in(self->sequences, id))
                    PUSH(&newly_qualified, id);
            } else if (rec_state_is_active(rec->state)) {
                step_emit_changed(rec, sample.time_s, out);
            }
            break;
        }
        case GESTURE_SPEC_PAN: {
            if (contact_set_len(&rec->bound) < rec->spec.pan.min_pointers)
                continue;
            struct f64_x2_option centroid_option = handle_move_centroid_of(self->contacts, &rec->bound);
            if (!centroid_option.some)
                continue;
            struct f64_x2 centroid = centroid_option.value;
            enum rec_state state = rec->state;
            if (st->kind != SPEC_STATE_PAN)
                break;
            enum pan_axes axes = rec->spec.pan.axes;
            double min_distance = rec->spec.pan.min_distance;
            double lock_angle_rad = rec->spec.pan.lock_angle_rad;
            struct f64_option cross_slop = rec->spec.pan.cross_slop;
            struct f64_x2_option *down_centroid = &st->pan.down_centroid;
            struct f64_x2 *anchor_centroid = &st->pan.anchor_centroid;
            struct f64_x2 *accumulated = &st->pan.accumulated;
            struct f64_x2 *cur_centroid = &st->pan.cur_centroid;
            struct velocity_tracker *tracker = &st->pan.tracker;
            struct f64_x2 *last_velocity = &st->pan.last_velocity;

            struct f64_x2 previous = *cur_centroid;
            *cur_centroid = centroid;
            double tr_x = accumulated->at[0] + (centroid.at[0] - anchor_centroid->at[0]);
            double tr_y = accumulated->at[1] + (centroid.at[1] - anchor_centroid->at[1]);
            velocity_tracker_push(tracker, sample.time_s, motion_property_value_new(tr_x, tr_y));
            struct motion_property_value v = velocity_tracker_estimate(tracker, sample.time_s);
            *last_velocity = (struct f64_x2){{v.x, v.y}};
            if (rec_state_is_active(state)) {
                step_emit_changed(rec, sample.time_s, out);
            } else if (state == REC_STATE_POSSIBLE) {
                struct f64_x2 origin = down_centroid->some ? down_centroid->value : centroid;
                double dx = centroid.at[0] - origin.at[0];
                double dy = centroid.at[1] - origin.at[1];
                struct bool_option recognized = {};
                if (cross_slop.some) {
                    struct f64_x2 from = {{previous.at[0] - origin.at[0], previous.at[1] - origin.at[1]}};
                    recognized = step_stays_in_band(axes, from, (struct f64_x2){{dx, dy}}, min_distance,
                                                    cross_slop.value);
                } else if (hypot(dx, dy) >= min_distance) {
                    double tan_cone = tan(lock_angle_rad);
                    bool ok = true;
                    switch (axes) {
                    case PAN_AXES_ANY:
                        break;
                    case PAN_AXES_HORIZONTAL:
                        ok = fabs(dy) <= fabs(dx) * tan_cone + 1e-9;
                        break;
                    case PAN_AXES_VERTICAL:
                        ok = fabs(dx) <= fabs(dy) * tan_cone + 1e-9;
                        break;
                    }
                    recognized = (struct bool_option){true, ok};
                }
                if (recognized.some && recognized.value && step_sequence_allows_in(self->sequences, id)) {
                    // Absorb the slop so Began emits translation = [0, 0].
                    *accumulated = (struct f64_x2){{0.0, 0.0}};
                    *anchor_centroid = centroid;
                    velocity_tracker_shift(tracker, motion_property_value_new(-tr_x, -tr_y));
                    PUSH(&newly_qualified, id);
                } else if (recognized.some && !recognized.value) {
                    fail = true;
                }
            }
            break;
        }
        case GESTURE_SPEC_PINCH: {
            if (st->kind != SPEC_STATE_PINCH || !st->pinch.pair.some)
                continue;
            struct contact_key_x2 *pair = &st->pinch.pair.value;
            if (!contact_key_equal(pair->at[0], key) && !contact_key_equal(pair->at[1], key))
                continue;
            struct f64_x2_f64_pair_option focal_span = step_pair_focal_span(self->contacts, *pair);
            if (!focal_span.some)
                continue;
            struct f64_x2 f = focal_span.value.first;
            double span = focal_span.value.second;
            st->pinch.focal = f;
            struct f64_f64_x2_pair_option *anchor = &st->pinch.anchor;
            if (!anchor->some) {
                if (span >= MIN_PINCH_SPAN)
                    *anchor = (struct f64_f64_x2_pair_option){true, {span, f}};
                continue;
            }
            double next_scale = fmax(span / anchor->value.first, 1e-6);
            st->pinch.scale = next_scale;
            velocity_tracker_push(&st->pinch.tracker, sample.time_s,
                                  motion_property_value_scalar(next_scale));
            st->pinch.last_velocity = velocity_tracker_estimate(&st->pinch.tracker, sample.time_s).x;
            if (rec_state_is_active(rec->state)) {
                step_emit_changed(rec, sample.time_s, out);
            } else if (rec->state == REC_STATE_POSSIBLE
                       && fabs(next_scale - 1.0) >= rec->spec.pinch.min_scale_delta
                       && step_sequence_allows_in(self->sequences, id)) {
                PUSH(&newly_qualified, id);
            }
            break;
        }
        case GESTURE_SPEC_ROTATE: {
            if (st->kind != SPEC_STATE_ROTATE || !st->rotate.pair.some)
                continue;
            struct contact_key_x2 *pair = &st->rotate.pair.value;
            if (!contact_key_equal(pair->at[0], key) && !contact_key_equal(pair->at[1], key))
                continue;
            struct f64_x2_f64_f64_triple_option geometry = step_pair_geometry(self->contacts, *pair);
            if (!geometry.some)
                continue;
            struct f64_x2 f = geometry.value.first;
            double span = geometry.value.second;
            double raw_angle = geometry.value.third;
            if (span < MIN_PINCH_SPAN)
                continue;
            st->rotate.focal = f;
            if (!st->rotate.prev_angle.some) {
                st->rotate.prev_angle = (struct f64_option){true, raw_angle};
                continue;
            }
            double delta = arena_wrap_pi(raw_angle - st->rotate.prev_angle.value);
            st->rotate.prev_angle = (struct f64_option){true, raw_angle};
            st->rotate.unwrapped_total += delta;
            velocity_tracker_push(&st->rotate.tracker, sample.time_s,
                                  motion_property_value_scalar(st->rotate.unwrapped_total));
            st->rotate.last_velocity = velocity_tracker_estimate(&st->rotate.tracker, sample.time_s).x;
            if (rec_state_is_active(rec->state)) {
                step_emit_changed(rec, sample.time_s, out);
            } else if (rec->state == REC_STATE_POSSIBLE
                       && fabs(st->rotate.unwrapped_total) >= rec->spec.rotate.min_angle_rad
                       && step_sequence_allows_in(self->sequences, id)) {
                st->rotate.began_offset = 0.0;
                PUSH(&newly_qualified, id);
            }
            break;
        }
        }
        if (fail)
            gesture_arena_fail_recognizer(self, id, &newly_failed);
    }

    gesture_arena_flush_waiters_for_failed(self, newly_failed, sample.time_s, out);
    gesture_arena_activate_qualified(self, newly_qualified, sample.time_s, out);
}
