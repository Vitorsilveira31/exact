// engine/core-engine/src/input/back_guard.rs
#include "../core-engine.h"

#if EXACT_NATIVE && EXACT_INVOKERS
static struct back_guard_option core_engine_core_engine_back_invocation(struct core_engine_core_engine *self,
                                                                        struct slot_id slot, bool dispatch);
#endif
#if EXACT_NATIVE || !EXACT_CORE_PRODUCT
static struct slot_id_slot_id_pair_option back_guard_resolve_active_back_slots(
    const struct reader_projection *reader, uint64_t top);
#endif

#if EXACT_NATIVE || !EXACT_CORE_PRODUCT
// back_guard.rs:17-27
bool back_guard_enabled(bool back_guards, const struct plan *plan) {
#if EXACT_NATIVE
    (void)plan;
    return back_guards;
#else
    return back_guards || queries_back_guards_required(plan);
#endif
}

// back_guard.rs:32-45
enum verdict core_engine_core_engine_dispatch_back_guard(struct core_engine_core_engine *self,
                                                         struct api_write_list *writes) {
    struct back_guard_option found = core_engine_core_engine_find_active_back_guard(self);
    if (!found.some)
        return core_engine_core_engine_back(self, writes);
    struct back_guard guard = found.value;
    switch (guard.kind) {
    case BACK_GUARD_DISABLED:
        return VERDICT_DROPPED;
    case BACK_GUARD_PRESS:
        return core_engine_core_engine_deliver_action(self, guard.press, EVENT_KIND_PRESS,
                                                      (struct plan_value_option){}, writes);
#if EXACT_NATIVE && EXACT_INVOKERS
    case BACK_GUARD_MODAL:
        dialog_state_queue_back(&self->view.dialogs, guard.modal.source, guard.modal.target);
        return VERDICT_ACCEPTED;
#endif
    }
    UNREACHABLE("back guard kind");
}
#endif

#if EXACT_NATIVE && EXACT_INVOKERS
// back_guard.rs:53-59, the scene closure of back_invocation. The context is the node number.
static struct u32_u32_pair_u32_u32_pair_pair_option back_invocation_targets(
    void *context, const struct snapshot_snapshot *scene) {
    uint32_t node = *(const uint32_t *)context;
    struct u32_option target = native_modal_target(scene->sides.invocations, node);
    if (!target.some)
        return (struct u32_u32_pair_u32_u32_pair_pair_option){};
    const struct scene_item *source = snapshot_snapshot_item(scene, node);
    const struct scene_item *destination = snapshot_snapshot_item(scene, target.value);
    if (!source || !destination)
        return (struct u32_u32_pair_u32_u32_pair_pair_option){};
    return (struct u32_u32_pair_u32_u32_pair_pair_option){
        true, {{node, source->node.generation}, {target.value, destination->node.generation}}};
}
#endif

#if EXACT_NATIVE && EXACT_INVOKERS
// back_guard.rs:48-77
static struct back_guard_option core_engine_core_engine_back_invocation(struct core_engine_core_engine *self,
                                                                        struct slot_id slot, bool dispatch) {
    if (!self->view.sites.modal_back || !self->session.some)
        return (struct back_guard_option){};
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct u32_option node = reader_projection_number(&reader, slot);
    if (!node.some)
        return (struct back_guard_option){};
    const struct snapshot_snapshot *shown = producer_snapshot(&self->view.scene);
    struct u32_u32_pair_u32_u32_pair_pair_option current = {};
    struct u32_u32_pair_u32_u32_pair_pair_option_option with =
        core_engine_core_engine_with_input_scene_u32_u32_pair_u32_u32_pair_pair_option(
            self, back_invocation_targets, &node.value);
    if (with.some)
        current = with.value;
    struct u32_u32_pair_u32_u32_pair_pair_option now = back_invocation_targets(&node.value, shown);
    if (dispatch && !u32_u32_pair_u32_u32_pair_pair_option_equal(now, current))
        return (struct back_guard_option){true, {.kind = BACK_GUARD_DISABLED}};
    if (!current.some)
        return (struct back_guard_option){};
    struct u32_u32_pair source = current.value.first;
    struct u32_u32_pair target = current.value.second;
    struct state_session_ref_slot_id_pair_option source_node =
        core_engine_core_engine_shown_node(self, node.value, source.second);
    bool moved = !source_node.some || !slot_id_equal(source_node.value.second, slot);
    if (!self->view.dialogs.selected || host_publication_in_flight(&self->view.status)
        || (dispatch && shown->header.revision != producer_acknowledged_revision(&self->view.scene)) || moved
        || !core_engine_core_engine_shown_node(self, target.first, target.second).some)
        return (struct back_guard_option){true, {.kind = BACK_GUARD_DISABLED}};
    return (struct back_guard_option){
        true, {.kind = BACK_GUARD_MODAL, .modal = {.source = source, .target = target}}};
}
#endif

#if EXACT_NATIVE || !EXACT_CORE_PRODUCT
// back_guard.rs:79-81
struct back_guard_option core_engine_core_engine_find_active_back_guard(
    struct core_engine_core_engine *self) {
    return core_engine_core_engine_resolve_back_guard(self, true);
}
#endif

#if EXACT_NATIVE || !EXACT_CORE_PRODUCT
// back_guard.rs:151-157, the `has_back` closure of resolve_active_back_slots.
static bool back_guard_has_back(void *context, struct slot_id slot) {
    const struct reader_projection *reader = context;
    struct text_node_option row = reader_projection_get(reader, slot);
    if (!row.some)
        return false;
    struct scene_delta_text_option back =
        properties_properties_string(&row.value.properties, STRING_PROPERTY_NAVIGATION_BACK);
    return back.some && back.value.value.length > 0;
}

// back_guard.rs:116-140, the back control search of resolve_back_guard.
struct back_control_read {
    struct core_engine_core_engine *self;
    struct state_session *session;
    bool dispatch;
};

static struct back_guard_option back_control_resolve(void *context, struct slot_id slot, bool disabled) {
    const struct back_control_read *read = context;
    struct back_guard_option guard = {};
    if (state_session_handler(read->session, slot, EVENT_KIND_PRESS).some)
        guard = (struct back_guard_option){true, {.kind = BACK_GUARD_PRESS, .press = slot}};
#if EXACT_NATIVE && EXACT_INVOKERS
    if (!guard.some)
        guard = core_engine_core_engine_back_invocation(read->self, slot, read->dispatch);
#endif
    if (guard.some && disabled)
        guard.value = (struct back_guard){.kind = BACK_GUARD_DISABLED};
    return guard;
}

// back_guard.rs:83-142
struct back_guard_option core_engine_core_engine_resolve_back_guard(struct core_engine_core_engine *self,
                                                                    bool _dispatch) {
    if (!self->session.some)
        return (struct back_guard_option){};
    struct state_session *session = &self->session.value;
    struct core_route_routes_ref_plan_value_ref_pair_option route = state_session_route(session);
    if (!route.some)
        return (struct back_guard_option){};
    struct router_option router = core_route_routes_router(route.value.first, route.value.second);
    if (!router.some)
        return (struct back_guard_option){};
    const struct route_entry *top_entry = router_top(&router.value);
    if (!top_entry)
        return (struct back_guard_option){};
    uint64_t top = top_entry->id;
    struct reader_projection reader = state_session_reader(session);

    struct slot_id_slot_id_pair_option slots = {};
    if (!host_publication_dirty(&self->view.status) && self->view.last.some) {
        const struct scene_entry_slice_pair *found =
            u64_scene_entry_slice_pair_map_get(self->view.last.value.tables.sides.entries, top);
        if (found) {
            struct slot_id_option entry = node_numbers_id(&self->view.numbers, found->first.node);
            struct slot_id_option outlet = node_numbers_id(&self->view.numbers, found->first.outlet);
            if (entry.some && outlet.some)
                slots = (struct slot_id_slot_id_pair_option){true, {entry.value, outlet.value}};
        }
    }
    if (!slots.some)
        slots = back_guard_resolve_active_back_slots(&reader, top);
    if (!slots.some)
        return (struct back_guard_option){};
    struct slot_id entry_slot = slots.value.first;
    struct slot_id outlet_slot = slots.value.second;

    struct text_node_option outlet_node = reader_projection_get(&reader, outlet_slot);
    if (!outlet_node.some)
        return (struct back_guard_option){};
    struct scene_delta_text_option back_id =
        properties_properties_string(&outlet_node.value.properties, STRING_PROPERTY_NAVIGATION_BACK);
    if (!back_id.some || scene_delta_text_equal_slice(&back_id.value, TEXT("")))
        return (struct back_guard_option){};

    // Back removes the attached pair. Give the front pane first refusal, then the detail whose edits
    // would also be lost.
    bool entry_is_modal = publication_state_is_active_modal_slot(&self->view, &reader, entry_slot);
    bool entry_inert = false;
    if (!entry_is_modal) {
        struct text_node_option entry_node = reader_projection_get(&reader, entry_slot);
        if (entry_node.some && entry_node.value.layout.some && entry_node.value.layout.value.parent.some)
            entry_inert =
                core_engine_core_engine_slot_inert(self, &reader, entry_node.value.layout.value.parent.value);
    }
    struct slot_id_option detail = {};
    struct u64_option visit = core_engine_core_engine_inspected_detail(self, top);
    if (visit.some && self->view.last.some) {
        const struct scene_entry_slice_pair *inspected =
            u64_scene_entry_slice_pair_map_get(self->view.last.value.tables.sides.entries, visit.value);
        if (inspected)
            detail = node_numbers_id(&self->view.numbers, inspected->first.node);
    }
    struct slot_id_list roots = {};
    if (!entry_inert)
        PUSH(&roots, entry_slot);
    if (detail.some && !core_engine_core_engine_slot_inert(self, &reader, detail.value))
        PUSH(&roots, detail.value);
    if (!slot_id_equal(outlet_slot, entry_slot)
        && !core_engine_core_engine_slot_inert(self, &reader, outlet_slot))
        PUSH(&roots, outlet_slot);

    struct back_control_read read = {self, session, _dispatch};
    EACH (root, roots) {
        struct back_guard_option guard =
            state_back_control_back_guard(&reader, *root, &back_id.value, back_control_resolve, &read);
        if (guard.some)
            return guard;
    }
    return (struct back_guard_option){};
}

// back_guard.rs:147-184
// Prefer a nested `navigationKey` entry under a `navigationBack` ancestor over an outer outlet
// that also carries `navigationKey` itself.
static struct slot_id_slot_id_pair_option back_guard_resolve_active_back_slots(
    const struct reader_projection *reader, uint64_t top) {
    struct slice top_key = format("{}", top);
    struct slot_id_slot_id_pair_option self_match = {};
    for (uint32_t i = 0; i < reader_projection_len(reader); i++) {
        struct text_node_option node = reader_projection_node_at(reader, i);
        if (!node.some)
            continue;
        if (!properties_properties_string_eq(&node.value.properties, STRING_PROPERTY_NAVIGATION_KEY, top_key))
            continue;
        if (node.value.layout.some && node.value.layout.value.parent.some) {
            struct slot_id_option outlet = reader_projection_ancestor(
                reader, node.value.layout.value.parent.value, back_guard_has_back, (void *)reader);
            if (outlet.some) {
                struct slot_id outlet_id =
                    back_guard_has_back((void *)reader, node.value.id) ? node.value.id : outlet.value;
                return (struct slot_id_slot_id_pair_option){true, {node.value.id, outlet_id}};
            }
        }
        if (!self_match.some && back_guard_has_back((void *)reader, node.value.id))
            self_match = (struct slot_id_slot_id_pair_option){true, {node.value.id, node.value.id}};
    }
    return self_match;
}
#endif
