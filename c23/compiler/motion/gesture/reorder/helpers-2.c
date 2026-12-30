// motion/src/gesture/reorder/helpers.rs
#include "../../motion.h"

// The row of `list` with this key, or null when it is not mounted.
static const struct reorder_slot *slot_with_key(const struct reorder_list_desc *list, struct slice key) {
    EACH (slot, list->slots) {
        if (slice_equal(slot->key, key))
            return slot;
    }
    return nullptr;
}

// The logical index of the mounted row `before`; the list's length when there is none.
static size_t before_index(const struct reorder_list_desc *list, struct slice_option before) {
    const struct reorder_slot *slot = before.some ? slot_with_key(list, before.value) : nullptr;
    return slot ? slot->logical_index : list->total_count;
}

// The height the lifted rows of the same list leave above `index`; nothing when the list differs.
static double hole(const struct active_drag *drag, bool same_list, size_t index) {
    return same_list ? active_drag_lifted_above(drag, index) : 0.0;
}

// A gap is only resolved past rows that the drag does not lift.
static bool gap_other(const struct active_drag *source, const struct reorder_slot *slot) {
    return !source || !active_drag_joined(source, slot->key);
}

// Sets one property of the overlay to `value` when the overlay has no value for it yet.
static void seed_overlay_property(struct engine *engine, enum property_property property,
                                  struct motion_property_value value) {
    if (!engine_value(engine, REORDER_OVERLAY_NODE, property).some) {
        struct engine_error error = {};
        engine_observe(engine,
                       (struct change){.node = REORDER_OVERLAY_NODE, .property = property, .value = value},
                       &error);
    }
}

// Like `f64::clamp`: a NaN stays NaN.
static double clamp_velocity(double v) {
    return v < -4000.0 ? -4000.0 : v > 4000.0 ? 4000.0 : v;
}

// helpers.rs:378-392
void reorder_session_spring_all_siblings_zero(struct reorder_session *self, struct engine *engine,
                                              double now_s) {
    double t = fmax(now_s, engine_now(engine));
    struct engine_error error = {};
    engine_advance(engine, t, &error);
    EACH (e, self->displaced_targets) {
        engine_observe(engine,
                       (struct change){.node = REORDER_OFFSET_NODE_BIT | e->key,
                                       .property = PROPERTY_PROPERTY_TRANSLATE,
                                       .value = motion_property_value_new(0.0, 0.0)},
                       &error);
    }
    self->displaced_targets.count = 0;
    engine_frame(engine);
}

// helpers.rs:394-406
void reorder_session_finish_to_idle(struct reorder_session *self, struct engine *engine) {
    self->armed = (struct armed_state_option){};
    struct active_drag_option drag = TAKE(&self->active);
    if (drag.some) {
        EACH (c, active_drag_companions(&drag.value)) {
            engine_remove(engine, REORDER_OVERLAY_NODE | c->id);
        }
    }
    self->displaced_targets.count = 0;
    struct u64_set seeded = TAKE(&self->seeded_siblings);
    EACH (row, seeded) {
        engine_remove(engine, REORDER_OFFSET_NODE_BIT | *row);
    }
    engine_remove(engine, REORDER_OVERLAY_NODE);
}

// helpers.rs:414-430
bool helpers_has_duplicate_keys(struct reorder_slot_list slots) {
    if (slots.count <= 1)
        return false;
    if (slots.count <= 16) {
        for (uint32_t i = 0; i < slots.count; i++) {
            for (uint32_t j = i + 1; j < slots.count; j++) {
                if (slice_equal(slots.at[i].key, slots.at[j].key))
                    return true;
            }
        }
        return false;
    }
    struct slice_list keys = {};
    for (uint32_t i = 0; i < slots.count; i++)
        PUSH(&keys, slots.at[i].key);
    SORT(&keys, slice_order);
    for (uint32_t i = 1; i < keys.count; i++) {
        if (slice_equal(keys.at[i - 1], keys.at[i]))
            return true;
    }
    return false;
}

// helpers.rs:432-439
bool helpers_point_in_rect(double x, double y, struct f64_x2 origin, struct f64_x2 size) {
    return size.at[0] > 0.0 && size.at[1] > 0.0 && x >= origin.at[0] && x < origin.at[0] + size.at[0]
           && y >= origin.at[1] && y < origin.at[1] + size.at[1];
}

// helpers.rs:441-446
bool helpers_index_in_mounted_span(size_t idx, struct reorder_slot_list slots) {
    const struct reorder_slot *first = FIRST(slots), *last = LAST(slots);
    if (!first)
        return false;
    return idx >= first->logical_index && idx <= last->logical_index;
}

// helpers.rs:448-459
struct u64_option helpers_find_mounted_row_node(struct u64_reorder_list_desc_map lists, uint64_t list_node,
                                                struct slice key) {
    const struct reorder_list_desc *list = u64_reorder_list_desc_map_get(lists, list_node);
    const struct reorder_slot *slot = list ? slot_with_key(list, key) : nullptr;
    return slot ? (struct u64_option){true, slot->row_node} : (struct u64_option){};
}

// helpers.rs:461-483
struct f64_x4_option helpers_find_row_root_rect(struct u64_reorder_list_desc_map lists,
                                                const struct active_drag *drag) {
    const struct reorder_list_desc *list = u64_reorder_list_desc_map_get(lists, drag->target_list_node);
    if (!list || list->viewport_size.at[0] == 0.0 || list->viewport_size.at[1] == 0.0)
        return (struct f64_x4_option){};
    for (size_t pos = 0; pos < list->slots.count; pos++) {
        const struct reorder_slot *slot = &list->slots.at[pos];
        if (!slice_equal(slot->key, drag->origin_key))
            continue;
        if (reorder_list_desc_is_grid(list))
            return (struct f64_x4_option){true, reorder_list_desc_slot_rect(list, pos)};
        struct f64_x4 rect = {{active_drag_landing_x(drag, list),
                               reorder_list_desc_document_y(list) + slot->y, list->viewport_size.at[0],
                               slot->height}};
        return (struct f64_x4_option){true, rect};
    }
    return (struct f64_x4_option){};
}

// helpers.rs:487-550
struct slice_option_option helpers_resolve_gap(const struct reorder_list_desc *target, double content_y,
                                               const struct active_drag *source,
                                               struct slice_option current_before) {
    if (target->viewport_size.at[0] <= 0.0 || target->viewport_size.at[1] <= 0.0)
        return (struct slice_option_option){};
    // Only certify gap 0 (`None`) when the list is genuinely empty (`total_count == 0`).
    if (!target->slots.count)
        return (struct slice_option_option){target->total_count == 0, {}};

    size_t others_len = 0, cur_pos = 0;
    bool has_cur = false;
    struct slice_option last_key = {};
    EACH (slot, target->slots) {
        if (!gap_other(source, slot))
            continue;
        if (current_before.some && slice_equal(current_before.value, slot->key) && !has_cur) {
            has_cur = true;
            cur_pos = others_len;
        }
        last_key = (struct slice_option){true, slot->key};
        others_len++;
    }
    if (!others_len)
        return (struct slice_option_option){target->total_count == target->slots.count, {}};
    if (!current_before.some) {
        has_cur = true;
        cur_pos = others_len;
    }

    size_t i = 0;
    EACH (slot, target->slots) {
        if (!gap_other(source, slot))
            continue;
        size_t index = i++;
        if (!isfinite(slot->height) || slot->height <= 0.0)
            return (struct slice_option_option){};
        // In the source list the lifted rows leave holes. Compare the centre of the held row
        // with the midpoint between its landing places on either side of this slot.
        double holes = source ? active_drag_held_offset(source) + source->origin_height * 0.5
                                    - active_drag_lifted_above(source, slot->logical_index)
                              : 0.0;
        double mid = slot->y + slot->height * 0.5 + holes;
        double hyst = fmin(slot->height * 0.12, 5.0);
        double threshold = mid;
        if (has_cur)
            // Crossing downward past slot `index` requires exceeding mid + hyst; upward, dropping below mid - hyst.
            threshold = cur_pos <= index ? mid + hyst : mid - hyst;
        if (content_y < threshold)
            return (struct slice_option_option){true, {true, slot->key}};
    }

    if (reorder_list_desc_end_mounted(target))
        return (struct slice_option_option){true, {}};
    // Partial-window guard: never teleport to logical end when trailing rows are unmounted!
    return (struct slice_option_option){true, last_key};
}

// helpers.rs:553-616
struct u64_shift_map helpers_compute_sibling_offsets(struct u64_reorder_list_desc_map lists,
                                                     const struct active_drag *drag) {
    struct u64_shift_map out = {};
    if (!drag->gap_resolved)
        return out;
    const struct reorder_list_desc *grid = tiles_grid(lists, drag->origin_list_node);
    if (grid)
        return reorder_list_desc_make_room(grid, drag->origin_key, drag->target_before_key);
    double h = active_drag_lift_height(drag);
    if (drag->target_list_node == drag->origin_list_node) {
        const struct reorder_list_desc *list = u64_reorder_list_desc_map_get(lists, drag->origin_list_node);
        if (!list)
            return out;
        size_t before_idx = before_index(list, drag->target_before_key);
        EACH (slot, list->slots) {
            if (active_drag_joined(drag, slot->key))
                continue;
            // The rows close up over the lifted ones and make room for all of them at the gap.
            size_t r = slot->logical_index;
            double room = r >= before_idx ? h : 0.0;
            double offset = room - active_drag_lifted_above(drag, r);
            if (offset != 0.0)
                u64_shift_map_put(&out, slot->row_node, shift_new(0.0, offset));
        }
        return out;
    }
    // Cross-list: origin rows close up over the lifted ones; target rows at/after before open gap (+h).
    const struct reorder_list_desc *origin = u64_reorder_list_desc_map_get(lists, drag->origin_list_node);
    if (origin) {
        EACH (slot, origin->slots) {
            double above = active_drag_lifted_above(drag, slot->logical_index);
            if (!active_drag_joined(drag, slot->key) && above != 0.0)
                u64_shift_map_put(&out, slot->row_node, shift_new(0.0, -above));
        }
    }
    const struct reorder_list_desc *target = u64_reorder_list_desc_map_get(lists, drag->target_list_node);
    if (target) {
        size_t before_idx = before_index(target, drag->target_before_key);
        EACH (slot, target->slots) {
            if (slot->logical_index >= before_idx)
                u64_shift_map_put(&out, slot->row_node, shift_new(0.0, h));
        }
    }
    return out;
}

// helpers.rs:618-650
struct f64_x2 helpers_compute_destination_delta(struct u64_reorder_list_desc_map lists,
                                                const struct active_drag *drag) {
    const struct reorder_list_desc *target = u64_reorder_list_desc_map_get(lists, drag->target_list_node);
    if (!target)
        return (struct f64_x2){{0.0, 0.0}};
    if (reorder_list_desc_is_grid(target)) {
        struct size_size_pair_option place =
            reorder_list_desc_place(target, drag->origin_key, drag->target_before_key);
        struct f64_x4 to =
            place.some ? reorder_list_desc_slot_rect(target, place.value.second) : drag->origin_rect;
        return (struct f64_x2){{to.at[0] - drag->origin_rect.at[0], to.at[1] - drag->origin_rect.at[1]}};
    }
    double dest_x = active_drag_landing_x(drag, target);
    bool same_list = drag->target_list_node == drag->origin_list_node;
    double gap;
    if (!target->slots.count) {
        gap = target->first_y;
    } else if (drag->target_before_key.some) {
        const struct reorder_slot *slot = slot_with_key(target, drag->target_before_key.value);
        gap = slot ? slot->y - hole(drag, same_list, slot->logical_index) : 0.0;
    } else {
        const struct reorder_slot *last = LAST(target->slots);
        gap = last->y + last->height - hole(drag, same_list, SIZE_MAX);
    }
    double dest_y = reorder_list_desc_document_y(target) + gap + active_drag_held_offset(drag);
    return (struct f64_x2){{dest_x - drag->origin_rect.at[0], dest_y - drag->origin_rect.at[1]}};
}

// helpers.rs:652-659
void helpers_set_sibling_spring(struct engine *engine, uint64_t node) {
    struct transition spring =
        transition_new((struct transition_property){TRANSITION_PROPERTY_ALL}, 0.0,
                       (struct timing_function){.kind = TIMING_FUNCTION_SPRING, .spring = SIBLING_SPRING});
    struct engine_error error = {};
    engine_set_transitions(engine, node,
                           (struct transitions){.value = LIST_OF(struct transition_list, spring)}, &error);
}

// helpers.rs:661-717
void helpers_start_overlay_settle(struct engine *engine, const struct active_drag *drag,
                                  struct f64_x2 target_delta, double target_opacity, double now_s,
                                  struct f64_x2 release_vel) {
    double t = fmax(now_s, engine_now(engine));
    struct engine_error error = {};
    engine_advance(engine, t, &error);
    struct transition spring = transition_new(
        (struct transition_property){TRANSITION_PROPERTY_ALL}, 0.0,
        (struct timing_function){.kind = TIMING_FUNCTION_SPRING, .spring = OVERLAY_SETTLE_SPRING});
    engine_set_transitions(engine, REORDER_OVERLAY_NODE,
                           (struct transitions){.value = LIST_OF(struct transition_list, spring)}, &error);
    double start_scale = engine_is_still(engine) ? 1.0 : REORDER_LIFT_SCALE;
    // Seed current lifted pose before observing destination target.
    seed_overlay_property(engine, PROPERTY_PROPERTY_TRANSLATE, motion_property_value_new(drag->dx, drag->dy));
    seed_overlay_property(engine, PROPERTY_PROPERTY_SCALE, motion_property_value_new(start_scale, 0.0));
    seed_overlay_property(engine, PROPERTY_PROPERTY_OPACITY, motion_property_value_new(1.0, 0.0));
    engine_frame(engine);
    engine_observe(
        engine,
        (struct change){.node = REORDER_OVERLAY_NODE,
                        .property = PROPERTY_PROPERTY_TRANSLATE,
                        .value = motion_property_value_new(target_delta.at[0], target_delta.at[1]),
                        .velocity = {true, motion_property_value_new(release_vel.at[0], release_vel.at[1])}},
        &error);
    engine_observe(engine,
                   (struct change){.node = REORDER_OVERLAY_NODE,
                                   .property = PROPERTY_PROPERTY_SCALE,
                                   .value = motion_property_value_new(1.0, 0.0)},
                   &error);
    engine_observe(engine,
                   (struct change){.node = REORDER_OVERLAY_NODE,
                                   .property = PROPERTY_PROPERTY_OPACITY,
                                   .value = motion_property_value_new(target_opacity, 0.0)},
                   &error);
    engine_frame(engine);
}

// helpers.rs:719-734
void helpers_retarget_overlay_settle(struct engine *engine, const struct active_drag *_drag,
                                     struct f64_x2 target_delta, double now_s) {
    (void)_drag;
    double t = fmax(now_s, engine_now(engine));
    struct engine_error error = {};
    engine_advance(engine, t, &error);
    engine_observe(
        engine,
        (struct change){.node = REORDER_OVERLAY_NODE,
                        .property = PROPERTY_PROPERTY_TRANSLATE,
                        .value = motion_property_value_new(target_delta.at[0], target_delta.at[1])},
        &error);
    engine_frame(engine);
}

// helpers.rs:736-738
void helpers_start_overlay_fade(struct engine *engine, const struct active_drag *drag, double now_s) {
    helpers_start_overlay_settle(engine, drag, (struct f64_x2){{drag->dx, drag->dy}}, 0.0, now_s,
                                 (struct f64_x2){{0.0, 0.0}});
}

// helpers.rs:740-759
void helpers_push_velocity_sample(struct f64_f64_f64_triple_x7 *samples, uint8_t *len, double t, double x,
                                  double y) {
    size_t n = *len;
    samples->at[n] = (struct f64_f64_f64_triple){t, x, y};
    n++;
    size_t drop = 0;
    while (n - drop > 6 || (n - drop > 2 && t - samples->at[drop].first > 0.08))
        drop++;
    if (drop > 0) {
        memmove(samples->at, samples->at + drop, (n - drop) * sizeof samples->at[0]);
        n -= drop;
    }
    *len = (uint8_t)n;
}

// helpers.rs:761-775
struct f64_x2 helpers_measure_velocity(struct f64_f64_f64_triple_list samples) {
    if (samples.count < 2)
        return (struct f64_x2){{0.0, 0.0}};
    struct f64_f64_f64_triple first = samples.at[0], last = samples.at[samples.count - 1];
    double dt = last.first - first.first;
    if (dt < 1e-4)
        return (struct f64_x2){{0.0, 0.0}};
    return (struct f64_x2){
        {clamp_velocity((last.second - first.second) / dt), clamp_velocity((last.third - first.third) / dt)}};
}
