// engine/core-plan/src/state/list/feedback.rs
#include "../../core-plan.h"

// placement.rs:350, the list's ScrollTop. Defined with the placement functions.
struct f32_option state_session_list_top(struct state_session *self, struct slot_id id);

// tall::ROWS: off where the host is AppKit or the Android canvas.
static const bool tall_rows = !EXACT_HOST_APPKIT && !EXACT_ANDROID_CANVAS;

static double clamp_between(double x, double low, double high) {
    if (x < low)
        return low;
    if (x > high)
        return high;
    return x;
}

// The UIKit flag of the mounted region, or none when no region is mounted.
static struct bool_option state_uikit(struct state_session *self) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state || !state->region.some)
        return (struct bool_option){};
    return (struct bool_option){true, state->region.value.uikit};
}

// Whether the row's top lies above the offset.
static bool row_above(const struct size_index *index, double offset, size_t row) {
    struct f64_option top = size_index_prefix(index, row);
    return top.some && top.value < offset;
}

struct rows_stale_context {
    const struct size_index *index;
    size_t row;
};

static struct f64_option rows_stale_height(void *context) {
    struct rows_stale_context *c = context;
    return size_index_stale_height(c->index, c->row);
}

// feedback.rs:545-553
bool state_session_hostless_lists(struct state_session *self) {
#if EXACT_CORE_PRODUCT
    (void)self;
    return false;
#else
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state || !state->region.some)
        return false;
    return state->region.value.hostless_lists;
#endif
}

// feedback.rs:557-585
bool state_session_settle_window(struct state_session *self, struct slot_id id,
                                 struct f64_option (*target)(void *context, struct state_session *),
                                 void *context, struct action_fault_u32_event_error_trap *error) {
    struct f64_option last = {};
    for (int i = 0; i < 10000; i++) {
        struct f64_option at = target(context, self);
        if (!at.some)
            return true;
        struct window_feedback frame = {};
        TRY(state_session_measure_window(
            self, id, at.value, (struct window_target){.kind = WINDOW_TARGET_PREPARE}, &frame, error));
        if (frame.measured && !state_session_hostless_lists(self)) {
            // The heights measured on the way can move the target off these rows.
            struct f64_option landing = target(context, self);
            struct list_list *list = state_session_list(self, id);
            if (last.some && last.value == at.value)
                return true;
            if (!(landing.some && list) || list_list_fills_port_at(list, list->index, landing.value))
                return true;
            last = at;
        }
        if (frame.measured) {
            struct f64_option now = target(context, self);
            if (now.some && now.value == frame.offset) {
                state_session_observe_native_offset(self, id, frame.offset);
                return true;
            }
        }
    }
    *error = (struct action_fault_u32_event_error_trap){
        .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP,
        .trap = {.kind = TRAP_CONSTRAINT, .constraint = TEXT("list.window-settlement")}};
    return false;
}

// feedback.rs:619-629
struct list_list_mut_instances_instances_plan_value_mut_pair_option state_session_window_mut(
    struct state_session *self, struct slot_id id) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (!state || !state->region.some)
        return (struct list_list_mut_instances_instances_plan_value_mut_pair_option){};
    struct mounted_region *region = &state->region.value;
    if (region->program.at && region->program.kind == ANY_FOREST_PAYLOAD) {
        struct forest_payload *payload = region->program.at;
        struct forest_window *window = windows_get_mut(&payload->windows, id);
        if (!window)
            return (struct list_list_mut_instances_instances_plan_value_mut_pair_option){};
        return (struct list_list_mut_instances_instances_plan_value_mut_pair_option){
            true, {&window->list, &window->live}};
    }
    if (!slot_id_equal(region->position.parent, id))
        return (struct list_list_mut_instances_instances_plan_value_mut_pair_option){};
    if (!region->rows.some || !region->rows.value.second.at
        || region->rows.value.second.kind != ANY_LIST_LIST)
        return (struct list_list_mut_instances_instances_plan_value_mut_pair_option){};
    return (struct list_list_mut_instances_instances_plan_value_mut_pair_option){
        true, {(struct list_list *)region->rows.value.second.at, &region->live}};
}

// feedback.rs:643-653
bool state_session_rows_resized(struct state_session *self, struct list_list *list,
                                const struct size_index *index) {
    EACH (m, *list->mounted) {
        if (m->child.kind != CORE_PLAN_LIST_CHILD_ROW || !m->slot.some)
            continue;
        struct rows_stale_context stale = {index, m->child.row};
        if (core_session_pending_height_change(&self->core, m->slot.value, rows_stale_height, &stale)
            && (list->remeasure || (PLACEMENT_PLACES && row_above(index, list->offset, m->child.row))))
            return true;
    }
    return false;
}

// feedback.rs:657-688
struct f64_window_target_pair_option state_session_window_preparation(struct state_session *self,
                                                                      struct slot_id id) {
    struct list_list *list = state_session_list(self, id);
    if (!list)
        return (struct f64_window_target_pair_option){};
    struct scroll_port_option port_option = core_session_scroll_port(&self->core, id);
    if (!port_option.some)
        return (struct f64_window_target_pair_option){};
    const struct scroll_port *port = &port_option.value;
    const struct size_index *index = list->index;
    // Android has no separate measurement callback. UIKit can keep its offset unchanged when a
    // shorter row exposes more rows.
    bool remeasure = false;
    if (EXACT_ANDROID_CANVAS) {
        remeasure = PLACEMENT_PLACES && (list->remeasure || state_session_rows_resized(self, list, index));
    } else {
        bool placed = EXACT_HOST_APPKIT && PLACEMENT_PLACES;
        if (!placed) {
            struct bool_option uikit = state_uikit(self);
            if (!uikit.some)
                return (struct f64_window_target_pair_option){};
            placed = uikit.value;
        }
        remeasure = placed && state_session_rows_resized(self, list, index);
    }
    double height = port->height;
    if (list_list_len(list) == 0 || port->width <= 0. || height <= 0.
        || (!remeasure && list->port.some && list->port.value.first == height
            && list->port.value.second == feedback_row_width(port)
            && body_font_equal(list->port.value.third, core_session_body_font(&self->core))
            && size_index_leading(index) == (double)port->padding.at[0]
            && size_index_trailing(index) == (double)port->padding.at[2]))
        return (struct f64_window_target_pair_option){};
    if (EXACT_HOST_APPKIT && !list->port.some && !list->placement.revealed) {
        struct f32_option top = state_session_list_top(self, id);
        if (top.some) {
            double top_value = top.value;
            double offset = clamp_between(top_value, 0., feedback_physical_max(index, port));
            return (struct f64_window_target_pair_option){
                true, {offset, {.kind = WINDOW_TARGET_PREPARE, .prepare = {true, top_value}}}};
        }
    }
    return (struct f64_window_target_pair_option){true, list_list_prepare_current(list, index)};
}

// feedback.rs:702-726
struct plan_value_f64_pair_option state_session_first_visible_row(struct state_session *self,
                                                                  struct slot_id id, double offset,
                                                                  double height) {
    struct list_list *list = state_session_list(self, id);
    if (!list)
        return (struct plan_value_f64_pair_option){};
    const struct size_index *index = list->index;
    if (height <= 0.)
        return (struct plan_value_f64_pair_option){};
    // The signed distance is kept while the viewport still includes part of the top padding.
    offset = offset - size_index_leading(index);
    struct size_option row = {};
    enum index_error error = {};
    if (!size_index_row_at(index, fmax(offset, 0.), &row, &error) || !row.some)
        return (struct plan_value_f64_pair_option){};
    struct f64_option top = size_index_prefix(index, row.value);
    if (!top.some || top.value >= offset + height)
        return (struct plan_value_f64_pair_option){};
    const struct plan_value *key = &list_list_row(list, row.value)->key;
    struct plan_value text = {};
    if (key->kind == PLAN_VALUE_STR) {
        text = plan_value_clone(key);
    } else {
        if (key->kind != PLAN_VALUE_NUMBER)
            return (struct plan_value_f64_pair_option){};
        struct builder number = {};
        value_push_json_number(key->number, &number);
        text = plan_value_str(built(&number));
    }
    return (struct plan_value_f64_pair_option){true, {plan_value_some(text), offset - top.value}};
}

// feedback.rs:728-733
struct f64_f64_pair_option state_session_window_position(struct state_session *self, struct slot_id id) {
    struct list_list *l = state_session_list(self, id);
    if (!l)
        return (struct f64_f64_pair_option){};
    const struct size_index *index = l->index;
    double offset = fmax(l->offset + size_index_leading(index), 0.0);
    struct scroll_port_option port = core_session_scroll_port(&self->core, id);
    if (!port.some)
        return (struct f64_f64_pair_option){};
    return (struct f64_f64_pair_option){true, {offset, feedback_physical_max(index, &port.value)}};
}

// feedback.rs:737-741
void state_session_observe_native_offset(struct state_session *self, struct slot_id id, double offset) {
    struct list_list_mut_instances_instances_plan_value_mut_pair_option window =
        state_session_window_mut(self, id);
    if (window.some)
        window.value.first->observed_offset = offset;
}

// feedback.rs:763-767
struct f64_f64_pair_option state_session_observed_window_position(struct state_session *self,
                                                                  struct slot_id id) {
    struct list_list *l = state_session_list(self, id);
    if (!l)
        return (struct f64_f64_pair_option){};
    struct scroll_port_option port = core_session_scroll_port(&self->core, id);
    if (!port.some)
        return (struct f64_f64_pair_option){};
    double maximum = feedback_physical_max(l->index, &port.value);
    return (struct f64_f64_pair_option){true, {l->observed_offset, maximum}};
}

// feedback.rs:770-773
struct f64_option state_session_window_extent(struct state_session *self, struct slot_id id) {
    struct list_list *l = state_session_list(self, id);
    if (!l)
        return (struct f64_option){};
    struct scroll_port_option port = core_session_scroll_port(&self->core, id);
    if (!port.some)
        return (struct f64_option){};
    return (struct f64_option){true, feedback_extent(l->index, &port.value)};
}

// feedback.rs:777-779
bool state_session_window_remeasures(struct state_session *self, struct slot_id id) {
    struct list_list *l = state_session_list(self, id);
    return l && l->remeasure;
}

// feedback.rs:810-930
struct f64_f64_pair_option state_session_window_quiet_interval(struct state_session *self,
                                                               struct slot_id id) {
    struct list_list *list = state_session_list(self, id);
    if (!list)
        return (struct f64_f64_pair_option){};
    double margin = 0.;
    if (!list->jump_buffer.some)
        margin = QUIET_MARGIN;
    else if (list->jump_buffer.value.kind == JUMP_BUFFER_REVEAL)
        margin = 0.25;
    else
        return (struct f64_f64_pair_option){};
    // A report inside the usual buffer can still retire a deferred anchor.
    if (state_session_handler(self, id, EVENT_KIND_SCROLL).some || list_list_deferred_offset(list).some)
        return (struct f64_f64_pair_option){};
    struct scroll_port_option port_option = core_session_scroll_port(&self->core, id);
    if (!port_option.some)
        return (struct f64_f64_pair_option){};
    const struct scroll_port *port = &port_option.value;
    double height = port->height;
    if (!list->port.some)
        return (struct f64_f64_pair_option){};
    double last_h = list->port.value.first;
    double last_w = list->port.value.second;
    struct body_font last_body = list->port.value.third;
    const struct size_index *index = list->index;
    if (height <= 0. || fabs(last_h - height) > 0.5 || last_w != feedback_row_width(port)
        || !body_font_equal(last_body, core_session_body_font(&self->core))
        || size_index_leading(index) != (double)port->padding.at[0]
        || size_index_trailing(index) != (double)port->padding.at[2])
        return (struct f64_f64_pair_option){};
    struct size_size_pair_option rows = list_list_contiguous_rows(list);
    if (!rows.some)
        return (struct f64_f64_pair_option){};
    size_t first = rows.value.first;
    size_t last = rows.value.second;
    if (list->remeasure) {
        // A paint change invalidates the height tokens too. Only skip reports if every live wrapper
        // still matches its indexed extent.
        EACH (m, *list->mounted) {
            if (m->child.kind != CORE_PLAN_LIST_CHILD_ROW)
                continue;
            if (!m->slot.some)
                return (struct f64_f64_pair_option){};
            struct f32_x4_option frame = core_session_reader_frame(&self->core, m->slot.value);
            if (!frame.some)
                return (struct f64_f64_pair_option){};
            struct f64_option height_at = size_index_height(index, m->child.row);
            if (!height_at.some || (double)frame.value.at[3] != height_at.value)
                return (struct f64_f64_pair_option){};
        }
    } else if (!list_list_rows_measured(list, index, (struct size_range){first, last + 1})) {
        return (struct f64_f64_pair_option){};
    }
    // A change of the rows takes a waiting row away. It lends no quiet distance.
    if (tall_rows && list->passed.some) {
        size_t row = list->passed.value;
        if (row == first)
            first++;
        else if (row == last)
            last--;
    }
    // Keep the normal refill threshold. Counting a retained row as extra lead can delay the refill
    // and enlarge the next batch.
    if (list->retain_rows && !EXACT_HOST_APPKIT) {
        double above = list->lead_mult.at[0] * height;
        double below = list->lead_mult.at[1] * height;
        double start = fmax(list->quiet_origin.some ? list->quiet_origin.value : list->offset, 0.);
        struct size_range band = size_index_band(index, fmax(start - above, 0.), start + height + below);
        if (band.end == 0)
            return (struct f64_f64_pair_option){};
        if (band.start > first)
            first = band.start;
        if (band.end - 1 < last)
            last = band.end - 1;
    }
    // Keep the opening reserve available for a large first movement. Counting it as quiet space
    // delays the refill during acceleration.
    double guard = height * margin;
    if (EXACT_HOST_APPKIT) {
        struct size_option side = list_list_opening_side(list, index, height);
        if (side.some) {
            double extra = list->lead_mult.at[side.value] - 1.;
            guard += height * clamp_between(extra, 0., APPKIT_OPENING_RESERVE);
        }
    }
    double lo = -INFINITY;
    if (first != 0) {
        struct f64_option before = size_index_prefix(index, first);
        if (!before.some)
            return (struct f64_f64_pair_option){};
        lo = before.value + guard;
    }
    double hi = INFINITY;
    if (last + 1 < size_index_len(index)) {
        struct f64_option after = size_index_prefix(index, last + 1);
        if (!after.some)
            return (struct f64_f64_pair_option){};
        hi = after.value - height - guard;
    }
    EACH (u, list_list_unbuilt(list, index)) {
        double top = u->at[0];
        double bottom = u->at[1];
        if (bottom <= list->offset)
            lo = fmax(lo, bottom + guard);
        else if (top >= list->offset + height)
            hi = fmin(hi, top - height - guard);
        else
            return (struct f64_f64_pair_option){};
    }
    if (tall_rows) {
        // Past a tall outer row a slow scroll could stay quiet for a viewport, and its next report
        // would look like a fling. Count only the ordinary lead.
        struct bool_option uikit = state_uikit(self);
        if (!uikit.some)
            return (struct f64_f64_pair_option){};
        if (uikit.value) {
            double at = list->quiet_origin.some ? list->quiet_origin.value : list->offset;
            if (first > 0 && tall_row(index, first, height))
                lo = fmax(lo, at - height * SHARE);
            if (last + 1 < size_index_len(index) && tall_row(index, last, height))
                hi = fmin(hi, at + height * SHARE);
        }
    }
    if (list->options.follow_end)
        hi = fmin(hi, size_index_max_offset(index, height) - 2.0);
    if (state_session_handler(self, id, EVENT_KIND_REACHSTART).some) {
        if (!list->start_armed)
            return (struct f64_f64_pair_option){};
        double band = margin_resolve(list->options.margin, height).at[0] + height * 2.0;
        struct f64_option first_bottom = size_index_prefix(index, 1);
        double first_bottom_value = first_bottom.some ? first_bottom.value : 0.0;
        lo = fmax(lo, first_bottom_value + band + 1.0);
    }
    if (state_session_handler(self, id, EVENT_KIND_REACHEND).some) {
        if (!list->edge_armed)
            return (struct f64_f64_pair_option){};
        double band = margin_resolve(list->options.margin, height).at[1] + height * 2.0;
        size_t len = size_index_len(index);
        struct f64_option last_top_option = size_index_prefix(index, len ? len - 1 : 0);
        double last_top = last_top_option.some ? last_top_option.value : 0.0;
        hi = fmin(hi, last_top - height - band - 1.0);
    }
    if (!(lo < hi))
        return (struct f64_f64_pair_option){};
    double leading = size_index_leading(index);
    return state_session_visible_quiet(self, id, (struct f64_f64_pair){lo + leading, hi + leading});
}

// feedback.rs:932-937
void state_session_rearm_window(struct state_session *self, struct slot_id id, enum event_kind kind) {
    struct list_list_mut_instances_instances_plan_value_mut_pair_option window =
        state_session_window_mut(self, id);
    if (window.some) {
        window.value.first->start_armed = window.value.first->start_armed || kind == EVENT_KIND_REACHSTART;
        window.value.first->edge_armed = window.value.first->edge_armed || kind == EVENT_KIND_REACHEND;
    }
}

// feedback.rs:939-945
bool state_session_report_window(struct state_session *self, struct slot_id id, double offset,
                                 struct window_feedback *out,
                                 struct action_fault_u32_event_error_trap *error) {
    return state_session_measure_window(self, id, offset,
                                        (struct window_target){.kind = WINDOW_TARGET_ANCHOR}, out, error);
}
