// engine/core-plan/src/state/splits.rs
#include "../core-plan.h"

#define SPLITS_DESKTOP false

// The `(visit, bounds)` pairs of a column layout: a `Vec<(u64, Option<PaneBounds>)>`.
struct visit_bounds {
    uint64_t visit;
    struct pane_bounds_option bounds;
};
LIST(visit_bounds_list, struct visit_bounds);

// The outlet-placeholder pairs of a column layout: a `Vec<(SlotId, SlotId)>`.
LIST(splits_placeholder_list, struct slot_id_slot_id_pair);

// The compact pane's outlet and its width: an `Option<(SlotId, i32)>`.
struct compact_outlet {
    bool some;
    struct slot_id outlet;
    int32_t width;
};

static bool splits_set_placeholder_bounds(struct core_turn *turn, struct slot_id_saved_pane_map *saved,
                                          struct slot_id slot, struct pane_bounds_option bounds,
                                          struct core_fault *error);

// splits.rs:759-776
static bool splits_set_placeholder_bounds(struct core_turn *turn, struct slot_id_saved_pane_map *saved,
                                          struct slot_id slot, struct pane_bounds_option bounds,
                                          struct core_fault *error) {
    enum value_display display = bounds.some ? VALUE_DISPLAY_FLEX : VALUE_DISPLAY_NONE;
    struct style_operand_option value = {
        true,
        {.kind = STYLE_OPERAND_VALUE, .value = {.kind = VALUE_STYLE_VALUE_DISPLAY, .display = display}},
    };
    TRY(core_turn_set_style_value(turn, slot, STYLE_PROP_ID_DISPLAY, value, error));
    return splits_set_pane_bounds(turn, saved, slot, bounds, (struct i32_option){}, false, error);
}

// A modal group's id as the wire carries it: the group plus one, saturated to `u32`.
static uint32_t route_columns_wire_group(uint64_t group) {
    uint64_t next = group < UINT64_MAX ? group + 1 : group;
    return next > UINT32_MAX ? UINT32_MAX : (uint32_t)next;
}

// Whether some projected visit is in the modal group `group` (by wire id).
static bool route_columns_group_active(struct projected_visit_list projected, uint32_t group) {
    EACH (item, projected) {
        if (item->modal_group.some && route_columns_wire_group(item->modal_group.value) == group)
            return true;
    }
    return false;
}

// The presentation that a mounted page requests for its visit, read by the projection.
static struct stack_presentation_option route_columns_requested(void *context, uint64_t visit) {
    struct requests *requests = *(struct requests **)context;
    if (!requests)
        return (struct stack_presentation_option){};
    struct pane_request *request = u64_pane_request_map_get(requests->by_visit, visit);
    return request ? request->presentation : (struct stack_presentation_option){};
}

// The presentation that a split site names in its `navigationPresentation` property.
static struct stack_presentation_option route_columns_presentation(
    struct slot_id_scene_delta_text_map presentations, struct slot_id slot) {
    const struct scene_delta_text *text = slot_id_scene_delta_text_map_get(presentations, slot);
    if (!text)
        return (struct stack_presentation_option){};
    if (slice_is(text->value, "modal"))
        return (struct stack_presentation_option){true, STACK_PRESENTATION_SHEET};
    if (slice_is(text->value, "push"))
        return (struct stack_presentation_option){true, STACK_PRESENTATION_PUSH};
    if (slice_is(text->value, "fullscreen"))
        return (struct stack_presentation_option){true, STACK_PRESENTATION_FULL_SCREEN};
    return (struct stack_presentation_option){};
}

// Whether the outlet's width is automatic, or was never set.
static bool route_columns_is_auto(struct style_operand_option width) {
    if (!width.some)
        return true;
    if (width.value.kind == STYLE_OPERAND_VALUE)
        return width.value.value.kind == VALUE_STYLE_VALUE_AUTO;
    if (width.value.kind == STYLE_OPERAND_IMPLIED)
        return width.value.implied.kind == VALUE_STYLE_VALUE_AUTO;
    return false;
}

// Whether the outlet's width is the full 100 percent (`Percent(10_000)` in hundredths).
static bool route_columns_is_full_width(struct style_operand_option width) {
    return width.some && width.value.kind == STYLE_OPERAND_VALUE
           && width.value.value.kind == VALUE_STYLE_VALUE_PERCENT && width.value.value.percent == 10000;
}

// Whether no saved pane is covered by another page.
static bool route_columns_none_covered(struct slot_id_saved_pane_map saved) {
    for (uint32_t i = 0; i < saved.count; i++) {
        if (saved.at[i].value.covered)
            return false;
    }
    return true;
}

// The bounds of one column of an active split, or none when the column does not exist.
static struct pane_bounds_option route_columns_column_bounds(const struct active_split_layout *active,
                                                             uint8_t column) {
    if (column >= active->columns.count)
        return (struct pane_bounds_option){};
    return splits_projected_bounds(active->columns.at[column]);
}

// splits.rs:778-803
bool splits_stage_columns(const struct plan *plan, struct state_state *state,
                          struct size_plan_value_map changes, bool has_demands, struct core_turn *turn,
                          struct pane_style_state_option *before, struct core_fault *error) {
    const struct plan_value *staged_router =
        plan->router.some ? size_plan_value_map_get(changes, plan->router.value) : nullptr;
    bool needs_pane_styles =
        plan->route_splits.count != 0 || staged_router
        || pane_style_state_stack_changed(&state->split_saved_styles, turn, state->split_geometry)
        || (state->split_saved_styles.requests
            && core_turn_pane_requests_changed(turn, GENERATED_PROP_ID_NAVIGATION_PRESENTATION))
        || ((has_demands || pane_style_state_any_saved_pane_overwritten(&state->split_saved_styles, turn))
            && (state->split_saved_styles.modal_bounds.count != 0
                || state->split_saved_styles.saved.count != 0));
    if (needs_pane_styles && state->split_geometry.some) {
        before->some = true;
        before->value = pane_style_state_clone(&state->split_saved_styles);
        struct viewport_geometry geom =
            state_state_hide_panes(state, plan, state->split_geometry.value, changes);
        TRY(splits_route_columns(plan, state, staged_router, turn, geom, error));
    }
    return true;
}

// splits.rs:805-1054
bool splits_route_columns(const struct plan *plan, struct state_state *state,
                          const struct plan_value *router_override, struct core_turn *turn,
                          struct viewport_geometry geom, struct core_fault *error) {
    bool has_splits = plan->route_splits.count != 0;
    bool plain = pane_style_state_plain(&state->split_saved_styles, plan);
    bool changed = pane_style_state_stack_changed(&state->split_saved_styles, turn,
                                                  (struct viewport_geometry_option){true, geom});
    struct slot_id_saved_pane_map *saved = &state->split_saved_styles.saved;
    RETAIN(e, saved, core_turn_layout_parent(turn, e->key).some);
    for (uint32_t i = 0; i < saved->count; i++) {
        struct slot_id slot = saved->at[i].key;
        struct saved_pane *pane = &saved->at[i].value;
        struct value_style_value_option_x9 previous = saved_pane_overrides(pane);
        struct owner_policy_option policy = saved_pane_changed_policy(pane, turn, slot);
        if (policy.some && saved_pane_set_owner(pane, pane->owner, policy.value)) {
            TRY(saved_pane_apply(pane, turn, slot, previous, error));
            TRY(core_turn_set_owner(turn, slot, pane->owner, saved_pane_container(pane), error));
        } else if (pane->owner.some && saved_pane_overwritten(pane, turn, slot)) {
            TRY(saved_pane_apply(pane, turn, slot, previous, error));
        }
    }
    if (plain && router_override == nullptr && !changed)
        return true;
    struct requests **requests = &state->split_saved_styles.requests;
    if (!state->routes.some)
        return true;
    struct core_route_routes *routes = state->routes.value.first;
    const struct plan_value *router_value = router_override;
    if (!router_value && plan->router.some && plan->router.value < state->graph.slots.count)
        router_value = &state->graph.slots.at[plan->router.value].value;
    if (!router_value)
        return true;
    struct router_option found = core_route_routes_router(routes, router_value);
    if (!found.some)
        return true;
    struct router router = found.value;
    size_t depth = 0;
    EACH (tab, router.tabs)
        depth += tab->stack.count;
    state->split_saved_styles.deep = depth > 1;
    state->split_saved_styles.width = viewport_geometry_width_class(geom);
    state->split_saved_styles.tops.count = 0;
    if (plain && depth < 2 && route_columns_none_covered(*saved))
        return true;

    // Read the staged key and presentation together. Layout and publication
    // must agree on which visit owns each set of modal bounds.
    struct split_sites sites = core_turn_split_sites(turn, GENERATED_PROP_ID_NAVIGATION_SPLIT,
                                                     GENERATED_PROP_ID_NAVIGATION_PRESENTATION);
    if (*requests) {
        struct u64_pane_request_map next = {};
        for (uint32_t i = 0; i < sites.keyed.count; i++) {
            struct slot_id slot = sites.keyed.at[i].first;
            uint64_t visit = sites.keyed.at[i].second;
            struct u32_option width = {};
            const uint32_t *asked = slot_id_u32_map_get(sites.widths, slot);
            if (asked && has_splits)
                width = (struct u32_option){true, *asked};
            struct pane_request request = {route_columns_presentation(sites.presentations, slot), width};
            // No host presents a page that stands outside a navigation root. The root has a
            // visit's key too, but only the panes in it are columns.
            bool is_default = !request.presentation.some && !request.width.some;
            if (!is_default && splits_enclosing_outlet(turn, slot, sites.outlets).some)
                u64_pane_request_map_put(&next, visit, request);
        }
        if (!u64_pane_request_map_equal((*requests)->by_visit, next)) {
            (*requests)->by_visit = next;
            (*requests)->changed = true;
        }
    }
    struct u64_pane_request_map_option by_visit = {};
    if (*requests)
        by_visit = (struct u64_pane_request_map_option){true, (*requests)->by_visit};
    struct split_panes splits = {core_route_routes_splits(routes), by_visit};
    struct projected_visit_list projected = project_stacks_with_presentation_requests(
        &core_route_routes_deref(routes)->table.table, &router, core_route_routes_presentations(routes),
        splits, geom, route_columns_requested, requests);

    // An outlet can unmount while its modal group is still on the stack.
    struct u32_i32_i32_pair_map *modal_bounds = &state->split_saved_styles.modal_bounds;
    RETAIN(e, modal_bounds, route_columns_group_active(projected, e->key));

    if (sites.outlets.count == 0 || (sites.keyed.count == 0 && sites.placeholders.count == 0))
        return true;
    // Only panes strictly nested inside an outlet (`NavigationBack`) participate in column/modal bounds layout.
    struct slot_id_u64_slot_id_triple_list outlet_keyed = {};
    EACH (k, sites.keyed) {
        struct slot_id_option outlet = splits_enclosing_outlet(turn, k->first, sites.outlets);
        if (outlet.some)
            PUSH(&outlet_keyed, ((struct slot_id_u64_slot_id_triple){k->first, k->second, outlet.value}));
    }
    struct splits_placeholder_list outlet_placeholders = {};
    EACH (p, sites.placeholders) {
        struct slot_id_option outlet = splits_enclosing_outlet(turn, *p, sites.outlets);
        if (outlet.some)
            PUSH(&outlet_placeholders, ((struct slot_id_slot_id_pair){*p, outlet.value}));
    }
    if (outlet_keyed.count == 0 && outlet_placeholders.count == 0)
        return true;

    struct bool_list covered = splits_covered_pages(plan, &router, projected, outlet_keyed, !SPLITS_DESKTOP);
    for (uint32_t i = 0; i < outlet_keyed.count && i < covered.count; i++) {
        struct slot_id page = outlet_keyed.at[i].first;
        if (!covered.at[i]) {
            PUSH(&state->split_saved_styles.tops, page);
        } else {
            // Before a split reads its outlet below, which settles this turn's layout: the page
            // keeps the box it had until then.
            struct saved_pane *existing = slot_id_saved_pane_map_get(*saved, page);
            struct saved_pane pane = existing ? saved_pane_clone(existing) : (struct saved_pane){};
            pane.covered = true;
            TRY(saved_pane_stand(&pane, turn, page, error));
        }
    }

    struct visit_bounds_list visit_bounds = {};
    EACH (item, projected) {
        if (!item->modal_group.some)
            continue;
        bool fit_content = item->presentation == STACK_PRESENTATION_SHEET
                           && splits_route_uses_fit_content_detent(plan, item->route);
        struct pane_bounds_option modal_size = {};
        const struct i32_i32_pair *size = u32_i32_i32_pair_map_get(
            state->split_saved_styles.modal_bounds, route_columns_wire_group(item->modal_group.value));
        if (size) {
            modal_size = (struct pane_bounds_option){
                true,
                {
                    .left = 0,
                    .width = size->first,
                    .height = fit_content ? (struct i32_option){} : (struct i32_option){true, size->second},
                    // UIKit reports the insets of each controller instead.
                    .clear = EXACT_ANDROID_CANVAS,
                }};
        }
        PUSH(&visit_bounds, ((struct visit_bounds){item->visit_id, modal_size}));
    }

    struct pane_bounds_option placeholder_bounds = {};
    struct compact_outlet compact = {};
    if (has_splits) {
        struct slot_id primary_outlet = sites.outlets.at[0];
        if (outlet_keyed.count)
            primary_outlet = outlet_keyed.at[0].third;
        else if (outlet_placeholders.count)
            primary_outlet = outlet_placeholders.at[0].second;
        uint32_t outlet_x = 0, outlet_w = geom.width_px;
        struct i32_option outlet_units = {};
        struct style_operand_option width =
            core_turn_inline_style_value(turn, primary_outlet, STYLE_PROP_ID_WIDTH);
        bool auto_width = route_columns_is_auto(width);
        bool fills = core_turn_layout_fills_root(turn, primary_outlet)
                     && (auto_width || route_columns_is_full_width(width))
                     && !core_turn_inline_style_value(turn, primary_outlet, STYLE_PROP_ID_MAX_WIDTH).some
                     && !core_turn_inline_style_value(turn, primary_outlet, STYLE_PROP_ID_MIN_WIDTH).some;
        if (!fills) {
            struct layout_seam_rect rect = {};
            struct core_fault ignored = {};
            if (core_turn_layout_rect(turn, primary_outlet, &rect, &ignored)) {
                // A fitted outlet can depend on its own readers. Only an
                // independently sized outlet supplies a compact query axis.
                // Keep subpixels and zero even though projection rounds.
                outlet_units = (struct i32_option){!auto_width, rect.width > 0 ? rect.width : 0};
                uint32_t w = rect.width / 64 > 0 ? (uint32_t)(rect.width / 64) : 0;
                uint32_t x = rect.x / 64 > 0 ? (uint32_t)(rect.x / 64) : 0;
                if (w > 0) {
                    outlet_x = x;
                    outlet_w = w;
                }
            }
        }
        bool rtl = core_turn_is_rtl(turn, primary_outlet);
        struct active_split_layout active = project_active_split_layout(
            &router, projected, splits, geom, outlet_x, outlet_w, rtl, outlet_placeholders.count != 0);
        if (active.columns.count == 1) {
            // A compact pane keeps its authored layout. Only its container
            // units need the width of a constrained navigation outlet.
            if (outlet_units.some)
                compact = (struct compact_outlet){true, primary_outlet, outlet_units.value};
        } else if (active.columns.count > 1) {
            for (size_t i = active.active_start; i < active.active_end; i++) {
                const struct projected_visit *item = &projected.at[i];
                if (!item->modal_group.some)
                    PUSH(&visit_bounds, ((struct visit_bounds){item->visit_id, route_columns_column_bounds(
                                                                                   &active, item->column)}));
            }
            if (active.placeholder.some)
                placeholder_bounds = route_columns_column_bounds(&active, active.placeholder.value.second);
        }
    }

    for (uint32_t i = 0; i < outlet_keyed.count && i < covered.count; i++) {
        struct slot_id_u64_slot_id_triple *k = &outlet_keyed.at[i];
        struct pane_bounds_option bounds = {};
        bool found = false;
        for (uint32_t j = 0; j < visit_bounds.count && !found; j++) {
            if (visit_bounds.at[j].visit == k->second) {
                bounds = visit_bounds.at[j].bounds;
                found = true;
            }
        }
        struct i32_option compact_width = {};
        if (compact.some && slot_id_equal(compact.outlet, k->third) && !found)
            compact_width = (struct i32_option){true, compact.width};
        TRY(splits_set_pane_bounds(turn, saved, k->first, bounds, compact_width, covered.at[i], error));
    }
    EACH (p, outlet_placeholders)
        TRY(splits_set_placeholder_bounds(turn, saved, p->first, placeholder_bounds, error));
    return true;
}

// splits.rs:1059-1075
bool splits_apply_column_styles(const struct plan *plan, struct state_state *state,
                                const struct plan_value *router_override, struct core_turn *turn,
                                struct viewport_geometry geom, struct core_fault *error) {
    struct core_route_routes_ref_route_links_pair_option routing = state_state_routing(state);
    if (!routing.some)
        return true;
    const struct route_ops *operations = routing.value.second.operations;
    struct viewport_geometry hidden =
        state_state_hide_panes(state, plan, geom, (struct size_plan_value_map){});
    return operations->columns(plan, state, router_override, turn, hidden, error);
}
