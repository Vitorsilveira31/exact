// engine/core-link/src/bin/exact-core-link.rs and paint_values.rs
#include "queries.h"
#include "active.h"

bool select_exit_motion(const struct plan *plan) {
    return has_active_style(plan, GENERATED_STYLE_ID_EXIT_ANIMATION);
}

bool select_keyframes(const struct plan *plan) {
    return has_active_style(plan, GENERATED_STYLE_ID_ANIMATION);
}

struct timeline_names {
    struct slice_set scrolled;
    bool named;
};

static void scroll_name(void *context, struct slice name) {
    struct timeline_names *timelines = context;
    slice_set_add(&timelines->scrolled, slice_trim(name));
}

static void follows_drag(void *context, struct slice name) {
    struct timeline_names *timelines = context;
    name = slice_trim(name);
    if (slice_starts(name, TEXT("--")) && !slice_set_has(timelines->scrolled, name))
        timelines->named = true;
}

bool select_drag_timelines(const struct plan *plan) {
    if (!select_keyframes(plan))
        return false;
    struct timeline_names timelines = {};
    EACH (binding, plan->bindings)
        if (bindings_row_is_style(*binding, GENERATED_STYLE_ID_SCROLL_TIMELINE_NAME))
            code_closed_string_words(plan, *binding, scroll_name, &timelines);
    // Even an undeclared name needs the drag reader to hold the animation still.
    EACH (binding, plan->bindings) {
        if (!active_binding(plan, *binding, GENERATED_STYLE_ID_ANIMATION_TIMELINE))
            continue;
        if (!code_closed_string_words(plan, *binding, follows_drag, &timelines) || timelines.named)
            return true;
    }
    return false;
}

bool select_shared_elements(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_SHARED_ELEMENT);
}

bool select_layout_motion(const struct plan *plan) {
    EACH (binding, plan->bindings) {
        if (!bindings_row_is_style(*binding, GENERATED_STYLE_ID_LAYOUT_TRANSITION))
            continue;
        struct presentation_presentation policy = {};
        if (presentation_presentation_style(&policy, plan, *binding, nullptr) && (policy.transitions & 16))
            return true;
    }
    return select_shared_elements(plan);
}

static bool motion(void *, struct slice name, uint64_t) {
    return slice_is(name, "motion");
}

bool select_motion_transaction(const struct plan *plan) {
    return queries_any_command(plan, motion, nullptr);
}

bool select_reduced_motion(const struct plan *plan) {
    EACH (resource, plan->resources)
        if (slice_is(plan_str(plan, resource->source), "exactViewport")
            && plan_field_index(plan, resource->ty, TEXT("prefersReducedMotion")).some)
            return true;
    return false;
}

bool select_pan(const struct plan *plan) {
    return presentation_hears_pan(plan);
}

bool select_pull_refresh(const struct plan *plan) {
    return predicates_plan_uses_refresh(plan);
}

bool select_list_placement(const struct plan *plan) {
    return lists_uses_window(plan);
}

static bool element_scroll(void *, struct slice name, uint64_t arity) {
    return (slice_is(name, "scrollIntoView") && (arity == 4 || arity == 7))
           || (slice_is(name, "scrollBy") && arity == 3);
}

bool select_list_reveals(const struct plan *plan) {
    return queries_any_command(plan, element_scroll, nullptr);
}

bool select_scroll_clip(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_SCROLL_CLIP_MARGIN);
}

bool select_scroll_drags(const struct plan *plan) {
    EACH (handler, plan->handlers)
        if (handler->event == EVENT_KIND_SCROLLDRAGSTART || handler->event == EVENT_KIND_SCROLLDRAGEND)
            return true;
    return false;
}

bool select_scroll_snap(const struct plan *plan) {
    // These are the three bindings that select SNAP in native_tables::binding_for.
    return predicates_binds_style(plan, LIST_OF(struct generated_style_id_list,
                                                GENERATED_STYLE_ID_SCROLL_SNAP_TYPE,
                                                GENERATED_STYLE_ID_SCROLL_SNAP_ALIGN,
                                                GENERATED_STYLE_ID_SCROLL_SNAP_STOP));
}

bool select_snap_changes(const struct plan *plan) {
    EACH (handler, plan->handlers)
        if (handler->event == EVENT_KIND_SCROLLSNAPCHANGE)
            return select_scroll_snap(plan);
    return false;
}

bool select_scroll_zoom(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_MAX_ZOOM);
}

bool select_tile_reorder(const struct plan *plan) {
    for (uint32_t i = 0; i < plan->nodes.count; i++)
        if (lists_is_tile_grid(plan, i))
            return true;
    return false;
}
