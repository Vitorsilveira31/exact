// engine/core-plan/src/state/list/visible.rs
#include "../../core-plan.h"

static const double UNIT = 0.015625;

static struct f64_x4_option state_session_list_clip(
    struct state_session *self, struct slot_id list, struct owner_block_option document,
    struct f64_x2 (*travel)(void *context, struct state_session *, struct slot_id), void *context);

// The axis clips when its own box scrolls or hides, or when the other axis does (it computes to `auto`).
static bool list_clips_axis(bool scroller, struct u16_x2 overflow, size_t axis) {
    uint16_t other = overflow.at[1 - axis];
    return scroller || overflow.at[axis] != 0 || (other >= 1 && other <= 3);
}

// The bottom edge of a row of height `height` at offset `at`, as the share of it inside [top, bottom].
static double shown_down(double top, double bottom, double y, double height, double at) {
    return fmax(fmin(bottom, y - at + height) - fmax(top, y - at), 0.) / height;
}

// The box that `id` sits in, which is the parent of `id`.
static struct slot_id_option list_parent(struct state_session *self, struct slot_id id) {
    struct layout_seam_rect_slot_id_option_pair_option box = core_session_geometry_box(&self->core, id);
    if (!box.some)
        return (struct slot_id_option){};
    return box.value.second;
}

// visible.rs:23-30
void visible_cut(struct f64_x4 *clip, struct f64_x2 arg1, struct f64_x4 arg2) {
    double x = arg1.at[0], y = arg1.at[1];
    double left = arg2.at[0], top = arg2.at[1], right = arg2.at[2], bottom = arg2.at[3];
    clip->at[0] = fmax(clip->at[0], left - x);
    clip->at[1] = fmax(clip->at[1], top - y);
    clip->at[2] = fmin(clip->at[2], right - x);
    clip->at[3] = fmin(clip->at[3], bottom - y);
}

// visible.rs:34-36
bool state_session_rows_unsettled(struct state_session *self, struct slot_id id) {
    return state_session_window_preparation(self, id).some;
}

// visible.rs:39-91
// The part of the list's own box that no ancestor cuts away, in the coordinates of that box.
static struct f64_x4_option state_session_list_clip(
    struct state_session *self, struct slot_id list, struct owner_block_option document,
    struct f64_x2 (*travel)(void *context, struct state_session *, struct slot_id), void *context) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state)
        return (struct f64_x4_option){};
    struct pane_style_state *panes = &state->split_saved_styles;
    struct f64_x4 clip = {{-INFINITY, -INFINITY, INFINITY, INFINITY}};
    // Where the list's box starts in the box of `id`, after `id` has scrolled.
    struct slot_id id = list;
    struct f64_x2 at = {};
    for (;;) {
        const struct computed_style *style = core_session_computed_style(&self->core, id);
        if (!style)
            return (struct f64_x4_option){};
        struct u16_x2 overflow = style->overflow;
        bool scroller = core_session_is_scroller(&self->core, id);
        if (list_clips_axis(scroller, overflow, 0) || list_clips_axis(scroller, overflow, 1)) {
            struct scroll_port_option scroll = core_session_scroll_port(&self->core, id);
            if (!scroll.some)
                return (struct f64_x4_option){};
            double left = scroll.value.left, top = scroll.value.top;
            double width = scroll.value.width, height = scroll.value.height;
            struct f64_x4 port = {{left, top, left + width, top + height}};
            for (size_t axis = 0; axis < 2; axis++) {
                if (!list_clips_axis(scroller, overflow, axis)) {
                    port.at[axis] = -INFINITY;
                    port.at[axis + 2] = INFINITY;
                }
            }
            visible_cut(&clip, at, port);
        }
        struct layout_seam_rect_slot_id_option_pair_option box = core_session_geometry_box(&self->core, id);
        if (!box.some)
            return (struct f64_x4_option){};
        struct layout_seam_rect bounds = box.value.first;
        struct slot_id_option parent = box.value.second;
        at.at[0] += (double)bounds.x * UNIT;
        at.at[1] += (double)bounds.y * UNIT;
        struct owner_block_option_bool_pair pane = pane_style_state_pane(panes, id);
        if (pane.second)
            return (struct f64_x4_option){true};
        struct owner_block_option owner = pane.first;
        if (!parent.some || owner.some) {
            struct owner_block_option sized = owner.some ? owner : document;
            if (!sized.some)
                return (struct f64_x4_option){};
            struct constraints size = sized.value.size;
            double width = (double)size.width * UNIT, height = (double)size.height * UNIT;
            visible_cut(&clip, at, (struct f64_x4){{0., 0., width, height}});
            return (struct f64_x4_option){true, clip};
        }
        id = parent.value;
        struct f64_x2 xy = travel(context, self, id);
        at = (struct f64_x2){{at.at[0] - xy.at[0], at.at[1] - xy.at[1]}};
    }
}

// visible.rs:94-149
struct visible_shown_option state_session_shown_rows(
    struct state_session *self, struct slot_id id, double threshold, struct owner_block_option document,
    struct f64_x2 (*travel)(void *context, struct state_session *, struct slot_id), void *context) {
    struct list_list *list = state_session_list(self, id);
    if (!list)
        return (struct visible_shown_option){};
    // A list without rows is never measured. It shows none of them once it is laid out.
    if (list_list_len(list) != 0 && !list->port.some)
        return (struct visible_shown_option){};
    struct f64_f64_pair_option position = state_session_window_position(self, id);
    if (!position.some)
        return (struct visible_shown_option){};
    double offset = floor(position.value.first / UNIT + 0.5) * UNIT;
    struct f64_x4_option clip_box = state_session_list_clip(self, id, document, travel, context);
    if (!clip_box.some)
        return (struct visible_shown_option){};
    double left = clip_box.value.at[0], top = clip_box.value.at[1];
    double right = clip_box.value.at[2], bottom = clip_box.value.at[3];
    struct plan_value_list keys = {};
    double lo = -INFINITY, hi = INFINITY;
    EACH (mounted, *list->mounted) {
        if (mounted->child.kind != CORE_PLAN_LIST_CHILD_ROW || !mounted->slot.some)
            continue;
        struct layout_seam_rect_slot_id_option_pair_option box =
            core_session_geometry_box(&self->core, mounted->slot.value);
        if (!box.some)
            return (struct visible_shown_option){};
        struct layout_seam_rect bounds = box.value.first;
        if (bounds.width <= 0 || bounds.height <= 0)
            continue;
        double x = (double)bounds.x * UNIT, y = (double)bounds.y * UNIT;
        double width = (double)bounds.width * UNIT, height = (double)bounds.height * UNIT;
        double across = fmax(fmin(right, x + width) - fmax(left, x), 0.) / width;
        double share = across * shown_down(top, bottom, y, height, offset);
        if (share > 0. && share >= threshold) {
            const struct template_keyed *row = list_list_row(list, mounted->child.row);
            PUSH(&keys, plan_value_clone(&row->key));
        }
        // The row enters or leaves where it shows just enough of its height.
        double need = across > 0. ? threshold / across * height : INFINITY;
        if (need > fmin(height, bottom - top))
            continue;
        double edges[2] = {y + need - bottom, y + height - need - top};
        for (size_t i = 0; i < 2; i++) {
            if (edges[i] > offset)
                hi = fmin(hi, edges[i] - UNIT);
            else
                lo = fmax(lo, edges[i] + UNIT);
        }
    }
    // A list that rests on an edge has it on one side, so the next offset can differ.
    struct f64_f64_pair_option quiet = {};
    if (lo < hi && offset >= lo && offset <= hi)
        quiet = (struct f64_f64_pair_option){true, {lo, hi}};
    return (struct visible_shown_option){true, {keys, quiet}};
}

// visible.rs:152-155
bool state_session_holds(struct state_session *self, struct slot_id ancestor, struct slot_id list) {
    for (struct slot_id_option id = list_parent(self, list); id.some; id = list_parent(self, id.value))
        if (slot_id_equal(id.value, ancestor))
            return true;
    return false;
}
