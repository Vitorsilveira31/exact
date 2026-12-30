// motion/src/gesture/reorder/helpers.rs
#include "../../motion.h"

static const struct reorder_slot *slot_for_key(struct reorder_slot_list slots, struct slice key) {
    EACH (slot, slots)
        if (slice_equal(slot->key, key))
            return slot;
    return nullptr;
}

static bool shift_near(double a, double b) {
    return fabs(a - b) < 1e-6;
}

// helpers.rs:5-26
bool reorder_session_update_target_and_siblings(struct reorder_session *self, struct engine *engine,
                                                double now_s, struct gesture_program_event_list *out) {
    bool gathered = reorder_session_gather(self, engine);
    for (;;) {
        struct bool_option changed = reorder_session_resolve_target(self, out);
        if (!changed.some)
            return false;
        if (changed.value || gathered)
            reorder_session_apply_preview_displacements(self, engine, now_s, (struct u64_set_option){});
        // A row that moves up can bring another selected one into view.
        gathered = (changed.value || gathered) && reorder_session_gather(self, engine);
        if (!gathered)
            break;
    }
    return self->active.some && self->active.value.gap_resolved;
}

// helpers.rs:31-91
// Bring the lift in line with the selection. A selected row joins the held one when it
// comes into view: until then no row in view makes room for it. Returns whether the
// lift changed.
bool reorder_session_gather(struct reorder_session *self, struct engine *engine) {
    if (!self->active.some || !LIFTS_SELECTION)
        return false;
    struct active_drag *drag = &self->active.value;
    const struct reorder_list_desc *list = u64_reorder_list_desc_map_get(self->lists, drag->origin_list_node);
    if (!list)
        return false;
    const struct reorder_slot *held = slot_for_key(list->slots, drag->origin_key);
    if (held)
        drag->whole = held->selected;
    bool whole = drag->whole;
    bool changed = false;
    uint32_t kept = 0;
    for (uint32_t i = 0; i < drag->companions.count; i++) {
        struct companion c = drag->companions.at[i];
        const struct reorder_slot *slot = slot_for_key(list->slots, c.key);
        // A row that is only out of the window is still there.
        bool gone =
            !slot && (c.index >= list->total_count || helpers_index_in_mounted_span(c.index, list->slots));
        if (!whole || gone || (slot && !slot->selected)) {
            engine_remove(engine, REORDER_OVERLAY_NODE | c.id);
            changed = true;
            continue;
        }
        if (slot) {
            changed |= (c.index != slot->logical_index || c.height != slot->height);
            c.index = slot->logical_index;
            c.height = slot->height;
        }
        drag->companions.at[kept++] = c;
    }
    drag->companions.count = kept;
    if (!whole)
        return changed;
    double top = list->viewport_origin.at[1];
    double bottom = top + list->viewport_size.at[1];
    EACH (slot, list->slots) {
        if (!slot->selected)
            continue;
        const struct shift *moved = u64_shift_map_get(self->displaced_targets, slot->row_node);
        double y = reorder_list_desc_document_y(list) + slot->y + (moved ? moved->y : 0.0);
        if (active_drag_joined(drag, slot->key) || y >= bottom || y + slot->height <= top)
            continue;
        drag->joined += 1;
        uint64_t node = REORDER_OVERLAY_NODE | drag->joined;
        double place = y - drag->origin_rect.at[1] - drag->dy;
        helpers_set_sibling_spring(engine, node);
        struct engine_error error = {};
        engine_observe(engine,
                       (struct change){.node = node,
                                       .property = PROPERTY_PROPERTY_TRANSLATE,
                                       .value = motion_property_value_new(0.0, place),
                                       .velocity = {}},
                       &error);
        engine_frame(engine);
        PUSH(&drag->companions, ((struct companion){.id = drag->joined,
                                                    .key = slot->key,
                                                    .index = slot->logical_index,
                                                    .height = slot->height,
                                                    .place = place}));
        changed = true;
    }
    return changed;
}

// helpers.rs:95-124
// Show the lifted rows one below the other while they are held, and in their own places
// when the overlay goes back or lands.
static struct f64_option slot_y(const struct reorder_list_desc *list, struct slice key) {
    const struct reorder_slot *slot = list ? slot_for_key(list->slots, key) : nullptr;
    if (!slot)
        return (struct f64_option){};
    return (struct f64_option){true, slot->y};
}

static struct f64_option companion_place(const struct active_drag *drag,
                                         const struct reorder_list_desc *target, bool settled,
                                         const struct companion *c) {
    if (!settled)
        return (struct f64_option){true,
                                   active_drag_lifted_above(drag, c->index) - active_drag_held_offset(drag)};
    struct f64_option companion_y = slot_y(target, c->key);
    if (!companion_y.some)
        return (struct f64_option){};
    struct f64_option origin_y = slot_y(target, drag->origin_key);
    if (!origin_y.some)
        return (struct f64_option){};
    return (struct f64_option){true, companion_y.value - origin_y.value};
}

void reorder_session_place_companions(struct reorder_session *self, struct engine *engine, double now_s) {
    if (!self->active.some || !LIFTS_SELECTION || !self->active.value.companions.count)
        return;
    struct active_drag *drag = &self->active.value;
    bool settled = drag->settling && !drag->hold_deadline_s.some;
    const struct reorder_list_desc *target =
        u64_reorder_list_desc_map_get(self->lists, drag->target_list_node);
    struct engine_error error = {};
    engine_advance(engine, fmax(now_s, engine_now(engine)), &error);
    for (uint32_t i = 0; i < drag->companions.count; i++) {
        struct companion *c = &drag->companions.at[i];
        struct f64_option place = companion_place(drag, target, settled, c);
        if (!place.some || !(fabs(place.value - c->place) > 1e-6))
            continue;
        c->place = place.value;
        engine_observe(engine,
                       (struct change){.node = REORDER_OVERLAY_NODE | c->id,
                                       .property = PROPERTY_PROPERTY_TRANSLATE,
                                       .value = motion_property_value_new(0.0, place.value),
                                       .velocity = {}},
                       &error);
    }
    engine_frame(engine);
}

// helpers.rs:127-189
// A missing gap cannot authorize a drop, even if a previous gap was valid.
struct bool_option reorder_session_resolve_target(struct reorder_session *self,
                                                  struct gesture_program_event_list *out) {
    if (!self->active.some)
        return (struct bool_option){};
    struct active_drag *drag = &self->active.value;
    double center_x = drag->origin_rect.at[0] + drag->dx + drag->origin_rect.at[2] * 0.5;
    double center_y = drag->origin_rect.at[1] + drag->dy + drag->origin_rect.at[3] * 0.5;

    // 1. Target list selection.
    const struct reorder_list_desc *target = nullptr;
    if (drag->group.some) {
        EACH (id, self->list_order) {
            const struct reorder_list_desc *list = u64_reorder_list_desc_map_get(self->lists, *id);
            if (list && helpers_point_in_rect(center_x, center_y, list->viewport_origin, list->viewport_size)
                && active_drag_accepts(drag, list)) {
                target = list;
                break;
            }
        }
        // Between lists, keep the last destination only while it remains eligible.
        if (!target) {
            target = u64_reorder_list_desc_map_get(self->lists, drag->target_list_node);
            if (target && !active_drag_accepts(drag, target))
                target = nullptr;
        }
        if (!target)
            return (struct bool_option){};
    } else {
        target = u64_reorder_list_desc_map_get(self->lists, drag->origin_list_node);
        if (!target)
            return (struct bool_option){};
    }
    uint64_t target_list_node = target->list_node;

    // 2. Gap resolution in target list with hysteresis and partial-window guard.
    double content_y = center_y - reorder_list_desc_document_y(target);
    bool same_list = target_list_node == drag->origin_list_node;
    struct slice_option cur_before = {};
    if (target_list_node == drag->target_list_node)
        cur_before = drag->target_before_key;
    struct slice_option_option gap;
    if (reorder_list_desc_is_grid(target)) {
        double left = drag->origin_rect.at[0] + drag->dx - target->document_x;
        double top = content_y - drag->origin_rect.at[3] * 0.5;
        gap =
            reorder_list_desc_nearest_gap(target, drag->origin_key, cur_before, (struct f64_x2){{left, top}});
    } else {
        gap = helpers_resolve_gap(target, content_y, same_list ? drag : nullptr, cur_before);
    }
    bool resolved = gap.some;
    struct slice_option new_before = gap.some ? gap.value : (struct slice_option){};
    bool before_changed = !slice_option_equal(drag->target_before_key, new_before);
    bool changed =
        drag->gap_resolved != resolved || drag->target_list_node != target_list_node || before_changed;
    if (changed) {
        struct active_drag *next = &self->active.value;
        next->gap_resolved = resolved;
        next->target_list_node = target_list_node;
        if (before_changed)
            next->target_before_key = new_before;
        if (resolved)
            PUSH(out, ((struct gesture_program_event){.kind = GESTURE_PROGRAM_EVENT_HAPTIC,
                                                      .haptic = {target_list_node, HAPTIC_KIND_SELECTION}}));
    }
    return (struct bool_option){true, changed};
}

// helpers.rs:191-261
void reorder_session_apply_preview_displacements(struct reorder_session *self, struct engine *engine,
                                                 double now_s, struct u64_set_option newly_mounted) {
    if (!self->active.some)
        return;
    const struct active_drag *drag = &self->active.value;
    struct u64_shift_map desired = helpers_compute_sibling_offsets(self->lists, drag);
    struct engine_error error = {};
    engine_advance(engine, fmax(now_s, engine_now(engine)), &error);

    // First return any previously displaced row no longer displaced to 0.
    struct u64_shift_map *displaced = &self->displaced_targets;
    uint32_t kept = 0;
    for (uint32_t i = 0; i < displaced->count; i++) {
        struct u64_shift_map_entry entry = displaced->at[i];
        if (u64_shift_map_has(desired, entry.key)) {
            displaced->at[kept++] = entry;
            continue;
        }
        engine_observe(engine,
                       (struct change){.node = REORDER_OFFSET_NODE_BIT | entry.key,
                                       .property = PROPERTY_PROPERTY_TRANSLATE,
                                       .value = motion_property_value_new(0.0, 0.0),
                                       .velocity = {}},
                       &error);
    }
    displaced->count = kept;

    // Apply non-zero targets.
    EACH (entry, desired) {
        uint64_t row = entry->key;
        struct shift shift = entry->value;
        const struct shift *previous = u64_shift_map_get(self->displaced_targets, row);
        struct shift prev = previous ? *previous : (struct shift){};
        if (shift_near(shift_x(prev), shift_x(shift)) && shift_near(prev.y, shift.y)
            && u64_set_has(self->seeded_siblings, row))
            continue;
        uint64_t key = REORDER_OFFSET_NODE_BIT | row;
        bool newly_seen = u64_set_add(&self->seeded_siblings, row);
        if (newly_seen)
            helpers_set_sibling_spring(engine, key);
        if (newly_seen && !(newly_mounted.some && u64_set_has(newly_mounted.value, row))
            && !engine_value(engine, key, PROPERTY_PROPERTY_TRANSLATE).some) {
            // Seed at 0 first so the first observation springs smoothly 0 -> ±h.
            engine_observe(engine,
                           (struct change){.node = key,
                                           .property = PROPERTY_PROPERTY_TRANSLATE,
                                           .value = motion_property_value_new(0.0, 0.0),
                                           .velocity = {}},
                           &error);
            engine_frame(engine);
        }
        engine_observe(engine,
                       (struct change){.node = key,
                                       .property = PROPERTY_PROPERTY_TRANSLATE,
                                       .value = motion_property_value_new(shift_x(shift), shift.y),
                                       .velocity = {}},
                       &error);
        u64_shift_map_put(&self->displaced_targets, row, shift);
    }
    engine_frame(engine);
    reorder_session_place_companions(self, engine, now_s);
}

// helpers.rs:263-322
// A list may have changed above an unmounted source since its index was recorded.
// The rows that move with this one can still be out of view, so Core decides for them.
struct gesture_program_event_list reorder_session_commit_or_settle_drop(struct reorder_session *self,
                                                                        double now_s, struct engine *engine) {
    struct gesture_program_event_list out = {};
    if (!self->active.some)
        return out;
    struct active_drag *drag = &self->active.value;
    uint64_t target_list_node = drag->target_list_node;
    bool same_list = target_list_node == drag->origin_list_node;
    const struct neighbor *next = &drag->before_drop.at[1];
    bool is_noop = same_list && !drag->whole
                   && ((next->kind == NEIGHBOR_EDGE && !drag->target_before_key.some)
                       || (next->kind == NEIGHBOR_KEY && drag->target_before_key.some
                           && slice_equal(next->key, drag->target_before_key.value)));
    struct slice to_list_id = {};
    const struct reorder_list_desc *target = u64_reorder_list_desc_map_get(self->lists, target_list_node);
    if (target)
        to_list_id = target->list_id;
    struct f64_f64_f64_triple_list samples = {.at = drag->samples.at, .count = drag->samples_len};
    struct f64_x2 release_vel = helpers_measure_velocity(samples);

    if (is_noop || !to_list_id.length)
        return reorder_session_return_to_source(self, now_s, engine, release_vel);

    struct reorder_drop_commit drop = {
        .item_key = drag->origin_key,
        .before_key = drag->target_before_key,
        .from_list_id = drag->origin_list_id,
        .to_list_id = to_list_id,
    };
    struct gesture_commit commit = {
        .node = target_list_node,
        .kind = {.kind = GESTURE_COMMIT_KIND_REORDER_DROP, .reorder_drop = BOX(drop)},
    };
    if (!gesture_commit_is_valid(&commit))
        return reorder_session_cancel(self, now_s, engine);

    struct f64_x2 dest_delta = helpers_compute_destination_delta(self->lists, drag);
    if (self->active.some) {
        struct active_drag *d = &self->active.value;
        const struct reorder_list_desc *source =
            u64_reorder_list_desc_map_get(self->lists, d->origin_list_node);
        if (source)
            d->before_drop = reorder_list_desc_neighbors(source, d->origin_key, d);
        d->hold_deadline_s = (struct f64_option){true, now_s + REORDER_HOLD_TIMEOUT_S};
        d->settling = true;
        helpers_start_overlay_settle(engine, d, dest_delta, 1.0, now_s, release_vel);
    }
    PUSH(&out, ((struct gesture_program_event){.kind = GESTURE_PROGRAM_EVENT_HAPTIC,
                                               .haptic = {target_list_node, HAPTIC_KIND_COMMIT}}));
    PUSH(&out, ((struct gesture_program_event){.kind = GESTURE_PROGRAM_EVENT_COMMIT, .commit = commit}));
    return out;
}

// helpers.rs:324-367
static bool hold_regrouped(const struct reorder_list_desc *target, const struct active_drag *drag) {
    // A selection that came together can leave the held row before the same row.
    if (!LIFTS_SELECTION)
        return false;
    const struct reorder_slot *held = slot_for_key(target->slots, drag->origin_key);
    EACH (c, drag->companions) {
        const struct reorder_slot *slot = slot_for_key(target->slots, c->key);
        if (slot && held && slot->logical_index - held->logical_index != c->index - drag->origin_index)
            return true;
    }
    return false;
}

struct hold_outcome_option reorder_session_check_hold_outcome(const struct reorder_session *self) {
    if (!self->active.some)
        return (struct hold_outcome_option){};
    const struct active_drag *drag = &self->active.value;
    const struct reorder_list_desc *target =
        u64_reorder_list_desc_map_get(self->lists, drag->target_list_node);
    if (!target)
        return (struct hold_outcome_option){};
    // 1. Check if item is mounted in target list and either at target_before_key
    //    or moved to different neighbors than pre-drop (handles app normalization).
    if (slot_for_key(target->slots, drag->origin_key)) {
        struct neighbor_x2 current = reorder_list_desc_neighbors(target, drag->origin_key, drag);
        const struct neighbor *next = &current.at[1];
        bool at_target;
        if (drag->whole && neighbor_equal(next, &drag->before_drop.at[1]) && !hold_regrouped(target, drag))
            at_target = false;
        else if (next->kind == NEIGHBOR_UNMOUNTED)
            at_target = false;
        else if (next->kind == NEIGHBOR_EDGE)
            at_target = !drag->target_before_key.some;
        else
            at_target = drag->target_before_key.some && slice_equal(drag->target_before_key.value, next->key);
        bool changed = false;
        for (int i = 0; i < 2; i++) {
            const struct neighbor *before = &drag->before_drop.at[i];
            const struct neighbor *now = &current.at[i];
            if (before->kind != NEIGHBOR_UNMOUNTED && now->kind != NEIGHBOR_UNMOUNTED
                && !neighbor_equal(before, now))
                changed = true;
        }
        if (target->list_node != drag->origin_list_node || at_target || changed)
            return (struct hold_outcome_option){
                true, {.kind = HOLD_OUTCOME_LANDED, .landed = helpers_find_row_root_rect(self->lists, drag)}};
    }
    // 2. Check if item was removed within the mounted span of origin_list
    //    (never fire on virtualization unmount outside mounted span!).
    const struct reorder_list_desc *origin =
        u64_reorder_list_desc_map_get(self->lists, drag->origin_list_node);
    if (origin) {
        bool missing = !slot_for_key(origin->slots, drag->origin_key);
        if (missing && helpers_index_in_mounted_span(drag->origin_index, origin->slots))
            return (struct hold_outcome_option){true, {.kind = HOLD_OUTCOME_GONE}};
    }
    return (struct hold_outcome_option){};
}

// helpers.rs:369-376
void reorder_session_snap_all_siblings_zero(struct reorder_session *self, struct engine *engine) {
    struct engine_error error = {};
    EACH (row, self->seeded_siblings)
        engine_snap(engine, REORDER_OFFSET_NODE_BIT | *row, PROPERTY_PROPERTY_TRANSLATE,
                    motion_property_value_new(0.0, 0.0), &error);
    self->displaced_targets.count = 0;
    engine_frame(engine);
}
