// motion/src/gesture/reorder/mod.rs
#include "../motion.h"

struct motion_property_value_option reorder_session_sibling_translation(
    const struct reorder_session *self, uint64_t row_node, const struct engine *engine);
static struct u64_option reorder_session_hidden_row(const struct reorder_session *self,
                                                    const struct active_drag *drag);
static struct u64_option reorder_session_mounted_row(const struct reorder_session *self,
                                                     const struct active_drag *drag, struct slice key);

// How close to its target each property rests, in its own unit.
static bool reorder_overlay_moves(const struct engine *engine, uint64_t node, enum property_property property,
                                  double rest) {
    struct motion_property_value_option value = engine_value(engine, node, property);
    struct motion_property_value_option target = engine_target(engine, node, property);
    return value.some && target.some
           && (fabs(value.value.x - target.value.x) > rest || fabs(value.value.y - target.value.y) > rest);
}

// `f64::clamp` to `0..=1`, which keeps a NaN.
static double clamp_unit(double x) {
    return x < 0.0 ? 0.0 : x > 1.0 ? 1.0 : x;
}

// mod.rs:966-1002
// Advances active deadlines (`Holding` timeout) and retires finished `Settling` overlays.
struct gesture_program_event_list reorder_session_advance(struct reorder_session *self, double now_s,
                                                          struct engine *engine) {
    struct engine_error error = {};
    (void)engine_advance(engine, fmax(now_s, engine_now(engine)), &error);
    (void)engine_frame(engine);

    if (self->active.some && self->active.value.hold_deadline_s.some
        && now_s >= self->active.value.hold_deadline_s.value)
        return reorder_session_reject_hold(self, now_s, engine);

    if (reorder_session_phase(self) == REORDER_PHASE_SETTLING) {
        struct companion_list companions =
            self->active.some ? active_drag_companions(&self->active.value) : (struct companion_list){};
        bool overlay_busy = false;
        if (engine_settle_time(engine).some) {
            overlay_busy =
                reorder_overlay_moves(engine, REORDER_OVERLAY_NODE, PROPERTY_PROPERTY_TRANSLATE, 0.25)
                || reorder_overlay_moves(engine, REORDER_OVERLAY_NODE, PROPERTY_PROPERTY_SCALE, 0.001)
                || reorder_overlay_moves(engine, REORDER_OVERLAY_NODE, PROPERTY_PROPERTY_OPACITY, 0.01);
            for (uint32_t i = 0; !overlay_busy && i < companions.count; i++)
                overlay_busy = reorder_overlay_moves(engine, REORDER_OVERLAY_NODE | companions.at[i].id,
                                                     PROPERTY_PROPERTY_TRANSLATE, 0.25);
        }
        if (!overlay_busy)
            reorder_session_finish_to_idle(self, engine);
    }
    return (struct gesture_program_event_list){};
}

// mod.rs:1005-1024
// Computes clamped edge auto-scroll velocity while actively dragging.
struct auto_scroll_hint_option reorder_session_autoscroll_hint(const struct reorder_session *self) {
    if (!self->active.some)
        return (struct auto_scroll_hint_option){};
    const struct active_drag *drag = &self->active.value;
    if (drag->settling || drag->hold_deadline_s.some || drag->key_mode)
        return (struct auto_scroll_hint_option){};
    const struct reorder_list_desc *target =
        u64_reorder_list_desc_map_get(self->lists, drag->target_list_node);
    if (!target)
        return (struct auto_scroll_hint_option){};
    double velocity = reorder_edge_velocity(drag->pointer.at[1], target->viewport_origin.at[1],
                                            target->viewport_size.at[1]);
    if (target->max_scroll_y > 0.0
        && ((velocity < 0.0 && target->scroll_y > 0.0)
            || (velocity > 0.0 && target->scroll_y < target->max_scroll_y)))
        return (struct auto_scroll_hint_option){
            true, {.list_node = target->list_node, .axis = 1, .velocity_dp_s = velocity}};
    return (struct auto_scroll_hint_option){};
}

// mod.rs:1030-1100
// Sample the source and its group before resolving the gap. A parent may have
// moved several of them together without a new list or pointer event.
// If a pointer sample follows, resolve once at its new location so that
// the old contact cannot move the gap or trigger intermediate feedback.
struct gesture_program_event_list_option reorder_session_refresh_viewports(
    struct reorder_session *self, struct reorder_viewport_option (*measure)(void *context, uint64_t),
    void *context, struct u64_option input_handle, double now_s, struct engine *engine) {
    uint64_t source;
    struct slice_option group = {};
    enum reorder_phase phase = reorder_session_phase(self);
    if (phase == REORDER_PHASE_DRAGGING) {
        if (!self->active.some)
            return (struct gesture_program_event_list_option){};
        source = self->active.value.origin_list_node;
        group = self->active.value.group;
    } else if (phase == REORDER_PHASE_ARMED) {
        if (!self->armed.some)
            return (struct gesture_program_event_list_option){};
        source = self->armed.value.origin_list_node;
        group = self->armed.value.group;
    } else {
        if (!input_handle.some)
            return (struct gesture_program_event_list_option){true, {}};
        const struct reorder_handle_desc *handle =
            u64_reorder_handle_desc_map_get(self->handles, input_handle.value);
        if (!handle)
            return (struct gesture_program_event_list_option){};
        source = handle->list_node;
        const struct reorder_list_desc *initial = u64_reorder_list_desc_map_get(self->lists, source);
        if (!initial)
            return (struct gesture_program_event_list_option){};
        group = initial->group;
    }
    bool has_target = self->active.some && !self->active.value.settling;
    uint64_t target = self->active.value.target_list_node;
    bool changed = false, valid = true;
    EACH (entry, self->lists) {
        struct reorder_list_desc *list = &entry->value;
        if (list->list_node != source && (!group.some || !slice_option_equal(list->group, group)))
            continue;
        // Cancellation needs the latest source geometry even when the target failed first.
        struct reorder_viewport_option measured = measure(context, list->list_node);
        struct reorder_viewport port = measured.some ? measured.value : (struct reorder_viewport){};
        if ((list->list_node == source || (has_target && list->list_node == target))
            && (port.size.at[0] == 0. || port.size.at[1] == 0.))
            valid = false;
        if (list->document_x != port.document_x || list->top_clip != port.top_clip
            || !f64_x2_equal(&list->viewport_origin, &port.origin)
            || !f64_x2_equal(&list->viewport_size, &port.size) || list->scroll_y != port.offset
            || list->max_scroll_y != port.maximum || list->content_extent != port.extent) {
            list->document_x = port.document_x;
            list->top_clip = port.top_clip;
            list->viewport_origin = port.origin;
            list->viewport_size = port.size;
            list->scroll_y = port.offset;
            list->max_scroll_y = port.maximum;
            list->content_extent = port.extent;
            changed = true;
        }
    }
    if (!valid)
        return (struct gesture_program_event_list_option){};
    struct gesture_program_event_list out = {};
    if (changed && !input_handle.some && reorder_session_phase(self) == REORDER_PHASE_DRAGGING)
        reorder_session_update_target_and_siblings(self, engine, now_s, &out);
    return (struct gesture_program_event_list_option){true, out};
}

// mod.rs:1103-1117
// Use the native row bounds for the lift, independently of the list hit interval.
bool reorder_session_measure_armed_row(struct reorder_session *self,
                                       struct reorder_viewport_option (*measure)(void *context, uint64_t),
                                       void *context) {
    if (!self->armed.some)
        return true;
    struct armed_state *armed = &self->armed.value;
    struct reorder_viewport_option row = measure(context, armed->origin_row_node);
    if (!row.some) {
        self->armed = (struct armed_state_option){};
        return false;
    }
    const struct reorder_list_desc *list =
        u64_reorder_list_desc_map_get(self->lists, armed->origin_list_node);
    if (!list)
        UNREACHABLE("no entry found for key");
    armed->row_x = row.value.origin.at[0] - list->document_x;
    armed->origin_rect = (struct f64_x4){
        {row.value.origin.at[0], row.value.origin.at[1], row.value.size.at[0], row.value.size.at[1]}};
    return true;
}

// mod.rs:1142-1147
// Immediately ends `Holding` when the host's `native_event` call refused/dropped the commit.
struct gesture_program_event_list reorder_session_reject_hold(struct reorder_session *self, double now_s,
                                                              struct engine *engine) {
    if (reorder_session_phase(self) != REORDER_PHASE_HOLDING)
        return (struct gesture_program_event_list){};
    return reorder_session_cancel(self, now_s, engine);
}

// mod.rs:1150-1152
// Cancels any active drag, resetting all sibling offsets with zero `ReorderDrop` commit.
struct gesture_program_event_list reorder_session_cancel(struct reorder_session *self, double now_s,
                                                         struct engine *engine) {
    return reorder_session_return_to_source(self, now_s, engine, (struct f64_x2){});
}

// mod.rs:1154-1187
struct gesture_program_event_list reorder_session_return_to_source(struct reorder_session *self, double now_s,
                                                                   struct engine *engine,
                                                                   struct f64_x2 velocity) {
    self->armed = (struct armed_state_option){};
    struct active_drag_option taken = TAKE(&self->active);
    if (!taken.some)
        return (struct gesture_program_event_list){};
    struct active_drag drag = taken.value;
    if (drag.key_mode) {
        reorder_session_spring_all_siblings_zero(self, engine, now_s);
        reorder_session_finish_to_idle(self, engine);
        return (struct gesture_program_event_list){};
    }
    reorder_session_spring_all_siblings_zero(self, engine, now_s);
    drag.hold_deadline_s = (struct f64_option){};
    drag.settling = true;
    drag.target_list_node = drag.origin_list_node;
    drag.target_before_key = (struct slice_option){};
    struct f64_x4_option row = helpers_find_row_root_rect(self->lists, &drag);
    if (row.some) {
        struct f64_x2 delta = {
            {row.value.at[0] - drag.origin_rect.at[0], row.value.at[1] - drag.origin_rect.at[1]}};
        helpers_start_overlay_settle(engine, &drag, delta, 1.0, now_s, velocity);
    } else {
        drag.fading_out = true;
        helpers_start_overlay_fade(engine, &drag, now_s);
    }
    self->active = (struct active_drag_option){true, drag};
    reorder_session_place_companions(self, engine, now_s);
    if (engine_is_still(engine))
        reorder_session_finish_to_idle(self, engine);
    return (struct gesture_program_event_list){};
}

// mod.rs:1190-1233
// Returns the lifted overlay visual state for host rendering (`None` when `Idle`, `Armed`, or `KeyActive`).
struct lifted_visual_option reorder_session_lifted_visual(const struct reorder_session *self,
                                                          const struct engine *engine) {
    if (!self->active.some)
        return (struct lifted_visual_option){};
    const struct active_drag *drag = &self->active.value;
    if (drag->key_mode)
        return (struct lifted_visual_option){};
    bool still = engine_is_still(engine);
    double dx, dy, scale, opacity, elevation;
    if (drag->settling || drag->hold_deadline_s.some) {
        struct motion_property_value_option tr =
            engine_value(engine, REORDER_OVERLAY_NODE, PROPERTY_PROPERTY_TRANSLATE);
        struct motion_property_value_option sc =
            engine_value(engine, REORDER_OVERLAY_NODE, PROPERTY_PROPERTY_SCALE);
        struct motion_property_value_option op =
            engine_value(engine, REORDER_OVERLAY_NODE, PROPERTY_PROPERTY_OPACITY);
        struct motion_property_value translate =
            tr.some ? tr.value : motion_property_value_new(drag->dx, drag->dy);
        scale = sc.some ? sc.value.x : 1.0;
        opacity = op.some ? op.value.x : 1.0;
        elevation = clamp_unit((scale - 1.0) / (REORDER_LIFT_SCALE - 1.0));
        dx = translate.x;
        dy = translate.y;
    } else {
        dx = drag->dx;
        dy = drag->dy;
        scale = still ? 1.0 : REORDER_LIFT_SCALE;
        opacity = 1.0;
        elevation = 1.0;
    }
    struct lifted_visual visual = {
        .origin_row_node = drag->origin_row_node,
        .origin_list_node = drag->origin_list_node,
        .item_key = drag->origin_key,
        .origin_rect = drag->origin_rect,
        .dx = dx,
        .dy = dy,
        .scale = scale,
        .elevation = elevation,
        .opacity = opacity,
        .hidden_row_node = reorder_session_hidden_row(self, drag),
        .target_list_node = drag->target_list_node,
        .target_before_key = drag->target_before_key,
        .settling = drag->settling || drag->hold_deadline_s.some,
    };
    return (struct lifted_visual_option){true, visual};
}

// mod.rs:1236-1239
// Samples the additive Y displacement offset for `row_node` (`0.0` when idle).
double reorder_session_sibling_offset(const struct reorder_session *self, uint64_t row_node,
                                      const struct engine *engine) {
    struct motion_property_value_option translation =
        reorder_session_sibling_translation(self, row_node, engine);
    return translation.some ? translation.value.y : 0.;
}

// mod.rs:1247-1252
struct motion_property_value_option reorder_session_sibling_translation(
    const struct reorder_session *self, uint64_t row_node, const struct engine *engine) {
    if (!u64_set_has(self->seeded_siblings, row_node))
        return (struct motion_property_value_option){};
    return engine_value(engine, REORDER_OFFSET_NODE_BIT | row_node, PROPERTY_PROPERTY_TRANSLATE);
}

// mod.rs:1260-1262
// Returns all row node IDs currently tracked for sibling reorder displacement.
struct u64_list reorder_session_active_sibling_nodes(const struct reorder_session *self) {
    struct u64_list out = {};
    EACH (row, self->seeded_siblings)
        PUSH(&out, *row);
    return out;
}

// mod.rs:1276-1288
// The rows that move with the held one: a number that a row keeps for the whole lift, the
// mounted row to hide beneath the overlay, and its distance from the top of the held row.
struct u64_u64_option_f64_triple_list reorder_session_companions(const struct reorder_session *self,
                                                                 const struct engine *engine) {
    struct u64_u64_option_f64_triple_list out = {};
    if (!self->active.some || self->active.value.key_mode)
        return out;
    const struct active_drag *drag = &self->active.value;
    struct companion_list companions = active_drag_companions(drag);
    EACH (c, companions) {
        struct motion_property_value_option place =
            engine_value(engine, REORDER_OVERLAY_NODE | c->id, PROPERTY_PROPERTY_TRANSLATE);
        PUSH(&out,
             {c->id, reorder_session_mounted_row(self, drag, c->key), place.some ? place.value.y : c->place});
    }
    return out;
}

// mod.rs:1290-1292
static struct u64_option reorder_session_hidden_row(const struct reorder_session *self,
                                                    const struct active_drag *drag) {
    return reorder_session_mounted_row(self, drag, drag->origin_key);
}

// mod.rs:1294-1302
static struct u64_option reorder_session_mounted_row(const struct reorder_session *self,
                                                     const struct active_drag *drag, struct slice key) {
    bool settled = drag->settling && !drag->hold_deadline_s.some;
    uint64_t list = settled ? drag->target_list_node : drag->origin_list_node;
    return helpers_find_mounted_row_node(self->lists, list, key);
}
