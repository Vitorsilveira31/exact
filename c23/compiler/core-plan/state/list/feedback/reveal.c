// engine/core-plan/src/state/list/feedback/reveal.rs
#include "../../../core-plan.h"

static double clamp_f64(double v, double low, double high) {
    return v < low ? low : v > high ? high : v;
}

// reveal.rs:8-31
double reveal_align(struct slice block, double from, double port, struct f64_x2 arg3, struct f64_x2 arg4) {
    // Negative margins can leave nothing of the target.
    double top = arg3.at[0];
    double bottom = fmax(arg3.at[1], top);
    double above = arg4.at[0];
    double below = arg4.at[1];
    double spare = fmax(port - (bottom - top), 0.0);
    double scale = above + below > spare ? spare / (above + below) : 1.0;
    double start = top - above * scale;
    double end = bottom + below * scale - port;
    if (slice_is(block, "center"))
        return (start + end) / 2.0;
    if (slice_is(block, "end"))
        return end;
    // A target that is in view or spans the port leaves the clip alone.
    if (slice_is(block, "nearest"))
        return clamp_f64(from, fmin(start, end), fmax(start, end));
    return start;
}

// reveal.rs:35-38
// A scroller's scroll padding, or a target's scroll margin, above and below.
struct f64_x2 state_session_clearance(struct state_session *self, struct slot_id id, bool margin) {
    struct i32_x4 edges = native_tables_scroll_edges(&self->core, id, margin);
    return (struct f64_x2){{(double)edges.at[0] / 64.0, (double)edges.at[2] / 64.0}};
}

// reveal.rs:42-45
// Where a list's clip stands. AppKit can move between reports. Use the prepared row
// position there, excluding the pending anchor movement that a reveal cancels.
struct f64_option state_session_clip_start(struct state_session *self, struct list_list *list) {
    if (EXACT_HOST_APPKIT && !state_session_hostless_lists(self))
        return (struct f64_option){true,
                                   list->offset - core_plan_placement_placement_unapplied(&list->placement)};
    return (struct f64_option){};
}

// reveal.rs:48-72
// The offset at which a list shows a target of its content with that target's margins.
struct f64_option state_session_landing(struct state_session *self, struct slot_id id, struct slice block,
                                        struct f64_option start, struct f64_x2 arg4, struct f64_x2 margins) {
    struct list_list *list = state_session_list(self, id);
    if (!list)
        return (struct f64_option){};
    struct scroll_port_option port = core_session_scroll_port(&self->core, id);
    if (!port.some)
        return (struct f64_option){};
    double from;
    if (start.some)
        from = start.value + size_index_leading(list->index);
    else if (EXACT_ANDROID_CANVAS || state_session_hostless_lists(self))
        from = list->observed_offset;
    else
        from = list->offset + size_index_leading(list->index);
    double height = (double)port.value.height;
    // The host needs the target in the window that a longer margin would take it out of.
    double top = arg4.at[0];
    double bottom = arg4.at[1];
    double above = fmax(fmin(margins.at[0], height), top - bottom);
    double below = fmax(fmin(margins.at[1], height), top - bottom);
    struct f64_x2 span = {{top - above, bottom + below}};
    return state_session_reach(
        self, id, reveal_align(block, from, height, span, state_session_clearance(self, id, false)));
}

// reveal.rs:75-79
// An offset within a list's range.
struct f64_option state_session_reach(struct state_session *self, struct slot_id id, double at) {
    struct scroll_port_option port = core_session_scroll_port(&self->core, id);
    if (!port.some)
        return (struct f64_option){};
    struct list_list *list = state_session_list(self, id);
    if (!list)
        return (struct f64_option){};
    double max = feedback_physical_max(list->index, &port.value);
    if (!isfinite(at) || !isfinite(max))
        return (struct f64_option){};
    return (struct f64_option){true, clamp_f64(at, 0.0, max)};
}

// reveal.rs:83-94
// The mounted row at an offset of the clip, and that offset from the row's top. The list's
// own padding belongs to the row beside it.
struct slot_id_f64_option_pair_option state_session_row_at(struct state_session *self, struct slot_id id,
                                                           double at) {
    struct list_list *list = state_session_list(self, id);
    if (!list)
        return (struct slot_id_f64_option_pair_option){};
    double clip = at - size_index_leading(list->index);
    // The rows whose offset is at or below the clip's start form a run from the first row;
    // `above` is the last row of that run, and `first` the first row when the run is empty.
    bool any = false;
    bool in_run = true;
    bool above_found = false;
    struct slot_id first = {};
    struct slot_id above = {};
    double first_from = 0.0;
    double above_from = 0.0;
    EACH (m, *list->mounted) {
        if (m->child.kind != CORE_PLAN_LIST_CHILD_ROW || !m->slot.some)
            continue;
        struct f64_option prefix = size_index_prefix(list->index, m->child.row);
        if (!prefix.some)
            continue;
        double from = clip - prefix.value;
        if (!any) {
            any = true;
            first = m->slot.value;
            first_from = from;
        }
        if (!in_run || !(from >= 0.0)) {
            in_run = false;
            continue;
        }
        above = m->slot.value;
        above_from = from;
        above_found = true;
    }
    if (above_found)
        return (struct slot_id_f64_option_pair_option){true, {above, {true, above_from}}};
    if (any)
        return (struct slot_id_f64_option_pair_option){true, {first, {true, first_from}}};
    return (struct slot_id_f64_option_pair_option){};
}

// reveal.rs:193-195
struct size_option list_list_goal(struct list_list *self, const struct size_index *index) {
    if (!self->placement.goal.some)
        return (struct size_option){};
    return size_index_position(index, self->placement.goal.value);
}

// reveal.rs:198-203
// The window keeps a row that is on screen by itself.
void list_list_reach_goal(struct list_list *self, const struct size_index *index, double height) {
    struct size_range shown = size_index_band(index, self->offset, self->offset + height);
    struct size_option goal = list_list_goal(self, index);
    if (goal.some && goal.value >= shown.start && goal.value < shown.end)
        self->placement.goal = (struct slice_option){};
}

// reveal.rs:206-209
// Whether a smooth reveal reports on its way. AppKit jumps a viewport or more at once.
bool list_list_glides_to(struct list_list *self, struct f64_option start, double offset, float port) {
    double from = (start.some ? start.value : self->offset) + size_index_leading(self->index);
    return !EXACT_HOST_APPKIT || fabs(offset - from) < (double)port;
}
