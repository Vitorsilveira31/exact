// engine/core-plan/src/state/list/feedback/reveal.rs
#include "../../../core-plan.h"

static struct slot_id_slot_id_f64_triple_option state_session_scroller_around(struct state_session *self,
                                                                              struct slot_id id);

// What the closures of `prepare_reveal` capture.
struct reveal_plan {
    struct slot_id id;
    struct slot_id child;
    double within;
    double height;
    struct slice block;
    struct f64_option start;
    struct f64_x2 margins;
    struct size_option row;
};

// The closure `laid_out`: the child's top in the scroll port of the list.
static struct f64_option reveal_laid_out(struct state_session *session, const struct reveal_plan *plan) {
    struct scroll_port_option port = core_session_scroll_port(&session->core, plan->id);
    if (!port.some)
        return (struct f64_option){};
    struct f32_x4_option frame = core_session_reader_frame(&session->core, plan->child);
    if (!frame.some)
        return (struct f64_option){};
    return (struct f64_option){true, frame.value.at[1] - port.value.top};
}

// The closure `place`: where the list stands for a target whose top is `top` in the list.
static struct f64_option reveal_place(struct state_session *session, const struct reveal_plan *plan,
                                      double top) {
    top = top + plan->within;
    return state_session_landing(session, plan->id, plan->block, plan->start,
                                 (struct f64_x2){top, top + plan->height}, plan->margins);
}

// The closure `landing`: where the list stands once the target's row is measured or estimated.
static struct f64_option reveal_landing(struct state_session *session, const struct reveal_plan *plan) {
    if (!plan->row.some) {
        struct f64_option laid = reveal_laid_out(session, plan);
        if (!laid.some)
            return (struct f64_option){};
        return reveal_place(session, plan, laid.value);
    }
    struct list_list *list = state_session_list(session, plan->id);
    if (!list)
        return (struct f64_option){};
    struct scroll_port_option port = core_session_scroll_port(&session->core, plan->id);
    if (!port.some)
        return (struct f64_option){};
    struct f64_option prefix = size_index_prefix(list->index, plan->row.value);
    if (!prefix.some)
        return (struct f64_option){};
    double top = port.value.padding.at[0] + prefix.value;
    if (size_index_range_measured(list->index, (struct size_range){plan->row.value, plan->row.value + 1}))
        return reveal_place(session, plan, top);
    // The target can stand below the height that is estimated for its row.
    return state_session_reach(session, plan->id, top);
}

// The callback that `settle_window` calls with the closure's context.
static struct f64_option reveal_landing_target(void *context, struct state_session *session) {
    return reveal_landing(session, context);
}

// reveal.rs:97-175
bool state_session_prepare_reveal(struct state_session *self, struct slot_id target, struct slice block,
                                  bool smooth, struct action_fault_u32_event_error_trap *error) {
    struct f32_x4_option frame = core_session_reader_frame(&self->core, target);
    if (!frame.some)
        return true;
    struct f64_x2 margins = state_session_clearance(self, target, true);
    struct slot_id inner = target;
    double height = frame.value.at[3];
    struct slot_id id = {};
    struct slot_id child = {};
    double within = 0.;
    struct list_list *list = nullptr;
    for (;;) {
        struct slot_id_slot_id_f64_triple_option around = state_session_scroller_around(self, inner);
        if (!around.some)
            return true;
        id = around.value.first;
        child = around.value.second;
        within = around.value.third;
        list = state_session_list(self, id);
        if (list)
            break;
        // The offset of a plain scroller is unknown here. It shows the target in its box.
        struct f32_x4_option box_frame = core_session_reader_frame(&self->core, id);
        double box_height = box_frame.some ? box_frame.value.at[3] : 0.;
        inner = id;
        height = box_height;
        margins = (struct f64_x2){};
    }
    // The answer to a request in flight moves AppKit's clip and mounts the rows there. During
    // a gesture AppKit puts off following the end, and the reveal's frame has to cancel that.
    bool holds_end = list->options.follow_end && planner_gesture_epoch(&list->placement.planner).some;
    if (EXACT_HOST_APPKIT && (holds_end || state_session_list_request(self, id).some))
        return true;
    struct f64_option start = state_session_clip_start(self, list);
    struct reveal_plan plan = {
        .id = id,
        .child = child,
        .within = within,
        .height = height,
        .block = block,
        .start = start,
        .margins = margins,
    };
    // The host measures the way in the layout. A new list's index holds estimates.
    bool glides = false;
    if (smooth) {
        struct f64_option laid = reveal_laid_out(self, &plan);
        struct f64_option at = laid.some ? reveal_place(self, &plan, laid.value) : (struct f64_option){};
        struct scroll_port_option port = core_session_scroll_port(&self->core, id);
        glides = !(at.some && port.some) || list_list_glides_to(list, start, at.value, port.value.height);
    }
    if (glides)
        return true;
    // The heights of the rows above can change while the window settles.
    struct size_option row = {};
    for (uint32_t i = 0; i < list->mounted->count; i++) {
        struct list_mounted *m = &list->mounted->at[i];
        if (!m->slot.some || !slot_id_equal(m->slot.value, child))
            continue;
        if (m->child.kind == CORE_PLAN_LIST_CHILD_ROW)
            row = (struct size_option){true, m->child.row};
        break;
    }
    plan.row = row;
    // The host's next report would count the heights of unmeasured rows above it again.
    struct size_list indices = list_list_mounted_row_indices(list);
    struct size_option first = {};
    if (indices.count)
        first = (struct size_option){true, indices.at[0]};
    bool settled =
        !list->remeasure && !state_session_window_preparation(self, id).some
        && (!first.some || !row.some
            || size_index_range_measured(list->index, (struct size_range){first.value, row.value + 1}));
    struct f64_option landed = reveal_landing(self, &plan);
    if (!landed.some || (settled && list_list_fills_port_at(list, list->index, landed.value)))
        return true;
    struct list_list_mut_instances_instances_plan_value_mut_pair_option window =
        state_session_window_mut(self, id);
    if (!window.some)
        UNREACHABLE("mounted list");
    struct list_list *window_list = window.value.first;
    core_plan_placement_placement_reveal(&window_list->placement, slice_is(block, "nearest"));
    return state_session_settle_window(self, id, reveal_landing_target, &plan, error);
}

// reveal.rs:179-189
// The scroller that contains a node, its child around the node, and the node's top in that child.
static struct slot_id_slot_id_f64_triple_option state_session_scroller_around(struct state_session *self,
                                                                              struct slot_id id) {
    double top = 0.;
    for (;;) {
        struct layout_output_option output = core_session_layout_output(&self->core, id);
        if (!output.some || !output.value.parent.some)
            return (struct slot_id_slot_id_f64_triple_option){};
        struct slot_id parent = output.value.parent.value;
        if (core_session_is_scroller(&self->core, parent))
            return (struct slot_id_slot_id_f64_triple_option){true, {parent, id, top}};
        struct f32_x4_option frame = core_session_reader_frame(&self->core, id);
        if (!frame.some)
            return (struct slot_id_slot_id_f64_triple_option){};
        top += frame.value.at[1];
        id = parent;
    }
}
