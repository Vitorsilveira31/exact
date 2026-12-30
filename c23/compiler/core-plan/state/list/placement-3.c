// engine/core-plan/src/state/list/placement.rs
#include "../../core-plan.h"

#if EXACT_ANDROID_CANVAS && EXACT_ANDROID_PLACEMENT
// placement.rs:116-118
bool core_plan_placement_placement_writes_top(struct core_plan_placement_placement *self,
                                              struct u32_option top) {
    return top.some && self->requested_top.some && !u32_option_equal(self->requested_top.value, top);
}
#endif

#if EXACT_HOST_APPKIT
// placement.rs:334-348
void state_session_note_list_top(struct state_session *self, struct slot_id id) {
    struct f32_option top = state_session_list_top(self, id);
    // AppKit clamps this write to the end, where a pinned list already rests.
    bool to_end = false;
    if (top.some) {
        struct f64_f64_pair_option position = state_session_observed_window_position(self, id);
        to_end = position.some && (double)top.value >= position.value.second;
    }
    struct list_list *list = state_session_placing_mut(self, id);
    if (!list)
        return;
    struct core_plan_placement_placement *p = &list->placement;
    struct f32_option previous = p->top;
    p->top = top;
    bool changed = !f32_option_equal(previous, top);
    if (changed && top.some && !p->revealed && !(to_end && planner_pinned(&p->planner)))
        core_plan_placement_placement_reveal(p, false);
}
#endif

// placement.rs:350-353
struct f32_option state_session_list_top(struct state_session *self, struct slot_id id) {
    struct reader_projection reader = state_session_reader(self);
    struct text_node_option row = reader_projection_get(&reader, id);
    if (!row.some)
        return (struct f32_option){};
    return lists_scroll_offset(&row.value.properties, GENERATED_PROP_ID_SCROLL_TOP);
}

// placement.rs:399-408
void state_session_reveal_list_ancestors(struct state_session *self, struct slot_id target) {
    for (;;) {
        struct layout_output_option row = core_session_layout_output(&self->core, target);
        if (!row.some || !row.value.parent.some)
            return;
        struct slot_id id = row.value.parent.value;
        struct list_list *list = state_session_placing_mut(self, id);
        if (list) {
            struct core_plan_placement_placement *placement = &list->placement;
            placement->resume_at_clip |= planner_gesture_epoch(&placement->planner).some;
            core_plan_placement_placement_reveal(placement, false);
        }
        target = id;
    }
}
