// motion/src/gesture/reorder/mod.rs
#include "../motion.h"

const struct spring_config SIBLING_SPRING = {.stiffness = 300.0, .damping = 30.0, .mass = 1.0};
const struct spring_config OVERLAY_SETTLE_SPRING = {.stiffness = 380.0, .damping = 39.0, .mass = 1.0};

// mod.rs:399. A drop on the web, Android, Linux and Windows moves one row.
static const bool lifts_selection = !EXACT_WASM && !EXACT_ANDROID;

// mod.rs:49-64
double reorder_edge_velocity(double probe, double start, double size) {
    double band = fmin(REORDER_AUTOSCROLL_BAND, size * 0.4);
    if (!isfinite(size) || band <= 0.0)
        return 0.0;
    double end = start + size;
    double distance, sign;
    if (probe < start + band) {
        distance = probe - start;
        sign = -1.0;
    } else if (probe > end - band) {
        distance = end - probe;
        sign = 1.0;
    } else {
        return 0.0;
    }
    // f64::clamp keeps a NaN as it is, and so does this comparison chain.
    double t = (band - distance) / band;
    t = t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t);
    return sign * REORDER_AUTOSCROLL_SPEED * (0.25 + 0.75 * t * t);
}

// mod.rs:142-144
double reorder_list_desc_document_y(const struct reorder_list_desc *self) {
    return self->viewport_origin.at[1] - self->top_clip - self->scroll_y;
}

// mod.rs:148-156
struct f64_x4 reorder_list_desc_slot_rect(const struct reorder_list_desc *self, size_t pos) {
    const struct reorder_slot *slot = &self->slots.at[pos];
    struct f64_x2_option tile = reorder_list_desc_tile(self, pos);
    double x = self->document_x;
    double width = self->viewport_size.at[0];
    if (tile.some) {
        x = self->document_x + tile.value.at[0];
        width = tile.value.at[1];
    }
    return (struct f64_x4){{x, reorder_list_desc_document_y(self) + slot->y, width, slot->height}};
}

// mod.rs:159-180: the nearest row before or after `pos` that no drag lifts, as `neighbors` reports it.
static struct neighbor reorder_walk(const struct reorder_list_desc *self, size_t pos, int step,
                                    const struct active_drag *drag) {
    size_t at = pos;
    for (;;) {
        size_t logical = self->slots.at[at].logical_index;
        if (step < 0 && logical == 0)
            return (struct neighbor){NEIGHBOR_EDGE};
        size_t index = step < 0 ? logical - 1 : logical + 1;
        if (index >= self->total_count)
            return (struct neighbor){NEIGHBOR_EDGE};
        at = at + (size_t)step;
        if (at >= self->slots.count || self->slots.at[at].logical_index != index)
            return (struct neighbor){NEIGHBOR_UNMOUNTED};
        const struct reorder_slot *slot = &self->slots.at[at];
        if (!(drag && active_drag_lifts(drag, slot)))
            return (struct neighbor){NEIGHBOR_KEY, .key = slot->key};
    }
}

// mod.rs:159-180
struct neighbor_x2 reorder_list_desc_neighbors(const struct reorder_list_desc *self, struct slice key,
                                               const struct active_drag *drag) {
    size_t pos = 0;
    while (pos < self->slots.count && !slice_equal(self->slots.at[pos].key, key))
        pos++;
    if (pos == self->slots.count)
        return (struct neighbor_x2){{{NEIGHBOR_UNMOUNTED}, {NEIGHBOR_UNMOUNTED}}};
    return (struct neighbor_x2){{reorder_walk(self, pos, -1, drag), reorder_walk(self, pos, 1, drag)}};
}

// mod.rs:183-187
struct slice_option reorder_list_desc_next_key(const struct reorder_list_desc *self, size_t pos) {
    const struct reorder_slot *held = &self->slots.at[pos];
    for (size_t i = pos + 1; i < self->slots.count; i++) {
        if (!reorder_slot_moves_with(held, &self->slots.at[i]))
            return (struct slice_option){true, self->slots.at[i].key};
    }
    return (struct slice_option){};
}

// mod.rs:189-195
bool reorder_list_desc_end_mounted(const struct reorder_list_desc *self) {
    if (self->total_count == 0)
        return true;
    return self->slots.count && self->slots.at[self->slots.count - 1].logical_index + 1 == self->total_count;
}

// mod.rs:224-226
bool reorder_slot_moves_with(const struct reorder_slot *self, const struct reorder_slot *other) {
    return lifts_selection && self->selected && other->selected;
}

// mod.rs:403-405
bool active_drag_lifts(const struct active_drag *self, const struct reorder_slot *slot) {
    return slice_equal(slot->key, self->origin_key) || (lifts_selection && self->whole && slot->selected);
}

// mod.rs:407-413
struct companion_list active_drag_companions(const struct active_drag *self) {
    return lifts_selection ? self->companions : (struct companion_list){};
}

// mod.rs:415-417
bool active_drag_joined(const struct active_drag *self, struct slice key) {
    if (slice_equal(key, self->origin_key))
        return true;
    struct companion_list companions = active_drag_companions(self);
    EACH (c, companions) {
        if (slice_equal(c->key, key))
            return true;
    }
    return false;
}

// mod.rs:420-425. The sum starts at -0.0, as Rust's float `Sum` does.
double active_drag_lifted_above(const struct active_drag *self, size_t index) {
    double sum = -0.0;
    struct companion_list companions = active_drag_companions(self);
    EACH (c, companions) {
        if (c->index < index)
            sum += c->height;
    }
    if (self->origin_index < index)
        sum += self->origin_height;
    return sum;
}

// mod.rs:427-429
double active_drag_lift_height(const struct active_drag *self) {
    return active_drag_lifted_above(self, SIZE_MAX);
}

// mod.rs:432-434
double active_drag_held_offset(const struct active_drag *self) {
    return active_drag_lifted_above(self, self->origin_index);
}

// mod.rs:436-443
double active_drag_landing_x(const struct active_drag *self, const struct reorder_list_desc *list) {
    return list->document_x + (list->list_node == self->origin_list_node ? self->row_x : 0.0);
}

// mod.rs:445-451
bool active_drag_accepts(const struct active_drag *self, const struct reorder_list_desc *list) {
    if (!slice_option_equal(self->group, list->group))
        return false;
    if (list->list_node == self->origin_list_node)
        return true;
    if (!self->group.some || (self->whole && !list->several))
        return false;
    EACH (s, list->slots) {
        if (active_drag_joined(self, s->key))
            return false;
    }
    return true;
}

// mod.rs:475-491
enum reorder_phase reorder_session_phase(const struct reorder_session *self) {
    if (self->active.some) {
        const struct active_drag *a = &self->active.value;
        if (a->key_mode)
            return REORDER_PHASE_KEY_ACTIVE;
        if (a->hold_deadline_s.some)
            return REORDER_PHASE_HOLDING;
        if (a->settling)
            return REORDER_PHASE_SETTLING;
        return REORDER_PHASE_DRAGGING;
    }
    if (self->armed.some)
        return REORDER_PHASE_ARMED;
    return REORDER_PHASE_IDLE;
}

// mod.rs:494-501. A new lift can finish a settling animation, but cannot interrupt an active drag.
bool reorder_session_ready_to_lift(struct reorder_session *self, struct engine *engine) {
    switch (reorder_session_phase(self)) {
    case REORDER_PHASE_SETTLING:
        reorder_session_finish_to_idle(self, engine);
        break;
    case REORDER_PHASE_IDLE:
        break;
    default:
        return false;
    }
    return true;
}

// mod.rs:504-506
bool reorder_session_is_active(const struct reorder_session *self) {
    return reorder_session_phase(self) != REORDER_PHASE_IDLE;
}

// mod.rs:509-511
bool reorder_session_has_lists(const struct reorder_session *self) {
    return self->lists.count != 0;
}

// mod.rs:514-516
struct f64_option reorder_session_next_deadline(const struct reorder_session *self) {
    if (!self->active.some)
        return (struct f64_option){};
    return self->active.value.hold_deadline_s;
}

// mod.rs:587-604. The armed grip's row, found again in its list, with the key that follows it.
struct armed_row {
    size_t index;
    uint64_t row_node;
    struct slice_option next;
};

// A list with no width or height cannot take a drag.
static bool viewport_empty(const struct reorder_list_desc *list) {
    return list->viewport_size.at[0] == 0.0 || list->viewport_size.at[1] == 0.0;
}

// mod.rs:587-604
static bool armed_row_find(const struct reorder_session *self, const struct armed_state *armed,
                           struct armed_row *out) {
    const struct reorder_handle_desc *h = u64_reorder_handle_desc_map_get(self->handles, armed->handle_node);
    if (!h || h->disabled || h->list_node != armed->origin_list_node)
        return false;
    const struct reorder_list_desc *list = u64_reorder_list_desc_map_get(self->lists, h->list_node);
    if (!list)
        return false;
    size_t pos = 0;
    while (pos < list->slots.count
           && !(list->slots.at[pos].row_node == h->row_node
                && slice_equal(list->slots.at[pos].key, armed->origin_key)))
        pos++;
    if (pos == list->slots.count)
        return false;
    const struct reorder_slot *slot = &list->slots.at[pos];
    if (!slice_option_equal(list->group, armed->group) || !slice_equal(list->list_id, armed->origin_list_id)
        || viewport_empty(list) || !(fabs(slot->height - armed->origin_height) <= REORDER_HEIGHT_NOISE))
        return false;
    *out = (struct armed_row){slot->logical_index, slot->row_node, reorder_list_desc_next_key(list, pos)};
    return true;
}

// mod.rs:619-625. A list that has gone, has no viewport, or refuses the drag ends the drag.
static bool list_refuses(struct u64_reorder_list_desc_map lists, uint64_t id,
                         const struct active_drag *drag) {
    const struct reorder_list_desc *list = u64_reorder_list_desc_map_get(lists, id);
    return !list || viewport_empty(list) || !active_drag_accepts(drag, list);
}

// mod.rs:557-583. A seeded sibling row stays while it is mounted; otherwise its displacement and its
// Engine entry are dropped.
static bool keep_seeded_sibling(struct reorder_session *self, struct engine *engine, struct u64_set mounted,
                                uint64_t row) {
    if (u64_set_has(mounted, row))
        return true;
    u64_shift_map_remove(&self->displaced_targets, row, nullptr);
    engine_remove(engine, REORDER_OFFSET_NODE_BIT | row);
    return false;
}

// mod.rs:554-583. The rows mounted now, minus those the previous lists held during an active drag.
static struct u64_set sync_mounted_rows(struct reorder_session *self, struct engine *engine,
                                        struct u64_reorder_list_desc_map previous) {
    struct u64_set mounted = {};
    if (self->seeded_siblings.count || self->active.some) {
        EACH (e, self->lists) {
            EACH (slot, e->value.slots) {
                u64_set_add(&mounted, slot->row_node);
            }
        }
        if (self->seeded_siblings.count) {
            struct u64_set kept = {};
            EACH (row, self->seeded_siblings) {
                if (keep_seeded_sibling(self, engine, mounted, *row))
                    u64_set_add(&kept, *row);
            }
            self->seeded_siblings = kept;
        }
        if (self->active.some) {
            EACH (e, previous) {
                EACH (slot, e->value.slots) {
                    u64_set_remove(&mounted, slot->row_node);
                }
            }
        }
    }
    return mounted;
}

// mod.rs:586-612
static void sync_armed(struct reorder_session *self) {
    if (!self->armed.some)
        return;
    struct armed_row row;
    if (armed_row_find(self, &self->armed.value, &row)) {
        self->armed.value.origin_index = row.index;
        self->armed.value.origin_row_node = row.row_node;
        self->armed.value.next_key = row.next;
    } else {
        self->armed = (struct armed_state_option){};
    }
}

// The row of `list` with `key`, the first one in order, or null.
static const struct reorder_slot *find_slot(const struct reorder_list_desc *list, struct slice key) {
    EACH (s, list->slots) {
        if (slice_equal(s->key, key))
            return s;
    }
    return nullptr;
}

// mod.rs:659-679. The drag's remembered edge or predecessor is disproved by the mounted rows.
static bool origin_contradicted(const struct reorder_list_desc *list, const struct active_drag *drag) {
    const struct neighbor *after = &drag->before_drop.at[1];
    switch (after->kind) {
    case NEIGHBOR_EDGE:
        return reorder_list_desc_end_mounted(list) && list->slots.count
               && !slice_equal(list->slots.at[list->slots.count - 1].key, drag->origin_key);
    case NEIGHBOR_KEY: {
        struct neighbor_x2 around = reorder_list_desc_neighbors(list, after->key, nullptr);
        if (around.at[0].kind == NEIGHBOR_KEY)
            return !slice_equal(around.at[0].key, drag->origin_key);
        return around.at[0].kind == NEIGHBOR_EDGE;
    }
    case NEIGHBOR_UNMOUNTED:
    default:
        return false;
    }
}

// mod.rs:617-696. Returns true when the drag was cancelled, which ends the sync at once.
static bool sync_active_drag(struct reorder_session *self, struct engine *engine, double now_s,
                             enum reorder_phase phase, struct u64_set mounted,
                             struct gesture_program_event_list *out) {
    if (!self->active.some)
        return false;
    struct active_drag drag = self->active.value;
    self->active = (struct active_drag_option){};
    if (list_refuses(self->lists, drag.target_list_node, &drag)
        || list_refuses(self->lists, drag.origin_list_node, &drag)) {
        self->active = (struct active_drag_option){true, drag};
        EXTEND(out, reorder_session_cancel(self, now_s, engine));
        return true;
    }
    // Check origin list: update origin_index if mounted; detect genuine height change
    // or in-window external deletion (distinguishing virtualization unmount!).
    const struct reorder_list_desc *origin_list =
        u64_reorder_list_desc_map_get(self->lists, drag.origin_list_node);
    if (origin_list) {
        const struct reorder_slot *slot = find_slot(origin_list, drag.origin_key);
        if (slot) {
            if (fabs(slot->height - drag.origin_height) > REORDER_HEIGHT_NOISE) {
                self->active = (struct active_drag_option){true, drag};
                EXTEND(out, reorder_session_cancel(self, now_s, engine));
                return true;
            }
            drag.origin_index = slot->logical_index;
            drag.origin_row_node = slot->row_node;
            // Offscreen indices can shift. Retain the last observed adjacency.
            struct neighbor_x2 current = reorder_list_desc_neighbors(origin_list, drag.origin_key, nullptr);
            for (int i = 0; i < 2; i++) {
                // An unmounted neighbor still proves this is no longer an edge.
                if (current.at[i].kind != NEIGHBOR_UNMOUNTED || drag.before_drop.at[i].kind == NEIGHBOR_EDGE)
                    drag.before_drop.at[i] = current.at[i];
            }
        } else if (origin_list->slots.count == origin_list->total_count
                   || helpers_index_in_mounted_span(drag.origin_index, origin_list->slots)) {
            // A complete list or a mounted span covering the missing key proves deletion.
            self->active = (struct active_drag_option){true, drag};
            EXTEND(out, reorder_session_cancel(self, now_s, engine));
            return true;
        }
        // Even when the source is offscreen, a mounted end or an
        // observed predecessor can disprove its old insertion point.
        if (origin_contradicted(origin_list, &drag))
            drag.before_drop.at[1].kind = NEIGHBOR_UNMOUNTED;
    }
    self->active = (struct active_drag_option){true, drag};
    reorder_session_gather(self, engine);
    if (phase == REORDER_PHASE_DRAGGING)
        reorder_session_resolve_target(self, out);
    // Apply preview displacements (newly mounted rows enter settled without pop-in).
    reorder_session_apply_preview_displacements(self, engine, now_s, (struct u64_set_option){true, mounted});
    if (reorder_session_gather(self, engine)) {
        if (phase == REORDER_PHASE_DRAGGING)
            reorder_session_update_target_and_siblings(self, engine, now_s, out);
        else
            reorder_session_apply_preview_displacements(self, engine, now_s, (struct u64_set_option){});
    }
    return false;
}

// mod.rs:697-742
static void sync_holding(struct reorder_session *self, struct engine *engine, double now_s,
                         struct u64_set mounted) {
    struct hold_outcome_option found = reorder_session_check_hold_outcome(self);
    if (!found.some) {
        // Still holding — ensure newly mounted rows respect frozen preview offsets.
        reorder_session_apply_preview_displacements(self, engine, now_s,
                                                    (struct u64_set_option){true, mounted});
        return;
    }
    const struct hold_outcome *outcome = &found.value;
    reorder_session_snap_all_siblings_zero(self, engine);
    if (self->active.some) {
        struct active_drag *drag = &self->active.value;
        drag->hold_deadline_s = (struct f64_option){};
        drag->settling = true;
        if (outcome->kind == HOLD_OUTCOME_LANDED && outcome->landed.some) {
            const struct f64_x4 *rect = &outcome->landed.value;
            double dx = rect->at[0] - drag->origin_rect.at[0];
            double dy = rect->at[1] - drag->origin_rect.at[1];
            helpers_start_overlay_settle(engine, drag, (struct f64_x2){{dx, dy}}, 1.0, now_s,
                                         (struct f64_x2){{0.0, 0.0}});
        } else {
            drag->fading_out = true;
            helpers_start_overlay_fade(engine, drag, now_s);
        }
    }
    if (engine_is_still(engine))
        reorder_session_finish_to_idle(self, engine);
}

// mod.rs:744-759
static void sync_settling(struct reorder_session *self, struct engine *engine, double now_s) {
    if (!self->active.some)
        return;
    struct active_drag *drag = &self->active.value;
    struct f64_x4_option slot_rect = helpers_find_row_root_rect(self->lists, drag);
    if (!slot_rect.some)
        return;
    drag->fading_out = false;
    const struct f64_x4 *rect = &slot_rect.value;
    double dx = rect->at[0] - drag->origin_rect.at[0];
    double dy = rect->at[1] - drag->origin_rect.at[1];
    helpers_retarget_overlay_settle(engine, drag, (struct f64_x2){{dx, dy}}, now_s);
}

// mod.rs:519-764
struct gesture_program_event_list reorder_session_sync_lists(struct reorder_session *self,
                                                             struct reorder_list_desc_list lists,
                                                             struct reorder_handle_desc_list handles,
                                                             struct engine *engine, double now_s) {
    struct gesture_program_event_list out = {};
    // The lists before this update. Without an active drag Rust drops them, and only an active drag reads them.
    struct u64_reorder_list_desc_map previous = TAKE(&self->lists);
    self->list_order = (struct u64_list){};
    EACH (list, lists) {
        if (helpers_has_duplicate_keys(list->slots))
            continue;
        PUSH(&self->list_order, list->list_node);
        u64_reorder_list_desc_map_put(&self->lists, list->list_node, *list);
    }
    self->handles = (struct u64_reorder_handle_desc_map){};
    EACH (h, handles) {
        if (u64_reorder_list_desc_map_has(self->lists, h->list_node))
            u64_reorder_handle_desc_map_put(&self->handles, h->handle_node, *h);
    }

    // Clean synthetic Engine entries for rows that are no longer mounted anywhere,
    // and identify rows first mounted during an active drag.
    struct u64_set mounted = sync_mounted_rows(self, engine, previous);

    // Until activation the original grip must still point to the same item.
    sync_armed(self);

    // Reconcile active drag / hold / settle against updated mounted lists.
    enum reorder_phase phase = reorder_session_phase(self);
    switch (phase) {
    case REORDER_PHASE_DRAGGING:
    case REORDER_PHASE_KEY_ACTIVE:
        if (sync_active_drag(self, engine, now_s, phase, mounted, &out))
            return out;
        break;
    case REORDER_PHASE_HOLDING:
        sync_holding(self, engine, now_s, mounted);
        break;
    case REORDER_PHASE_SETTLING:
        sync_settling(self, engine, now_s);
        break;
    case REORDER_PHASE_IDLE:
    case REORDER_PHASE_ARMED:
        break;
    }
    reorder_session_place_companions(self, engine, now_s);
    return out;
}
