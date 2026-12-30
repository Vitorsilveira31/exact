// engine/core-plan/src/state/list/feedback.rs
#include "../../core-plan.h"

// feedback.rs:307-318
// Return the mounted wrapper, materializing a distant list window when needed. An explicit
// offset counts from its top. One that ends far outside the row counts from the row there.
bool state_session_reveal_row(struct state_session *self, struct slice list_id, const struct plan_value *key,
                              struct slice block, const struct plan_value *outer, struct f64_option offset,
                              bool smooth, struct slot_id_f64_option_pair_option *out,
                              struct action_fault_u32_event_error_trap *error) {
    enum seek how = smooth ? SEEK_SMOOTH : SEEK_INSTANT;
    return state_session_seek_row(self, list_id, key, block, outer, offset, how, out, error);
}

// feedback.rs:783-806
// An earlier refill for slow UIKit samples inside the ordinary quiet interval.
// Edge retention can keep the same mounted rows through the next refill.
struct f64_f64_pair_option state_session_window_coast_interval(struct state_session *self,
                                                               struct slot_id id) {
    struct list_list *list = state_session_list(self, id);
    if (!list || !list->port.some)
        return (struct f64_f64_pair_option){};
    double height = list->port.value.first;
    double above = list->lead_mult.at[0], below = list->lead_mult.at[1];
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (above == below || fmin(above, below) != 1. || list->retain_rows
        || list->options.estimate > height - height * QUIET_MARGIN || !state || !state->region.some
        || !state->region.value.uikit)
        return (struct f64_f64_pair_option){};
    struct size_index *index = list->index;
    double at =
        (list->quiet_origin.some ? list->quiet_origin.value : list->offset) + size_index_leading(index);
    double travel = height * lists_quiet_fling_travel(fmax(above, below));
    struct size_list rows = list_list_mounted_row_indices(list);
    if (above > below) {
        if (!rows.count)
            return (struct f64_f64_pair_option){};
        if (rows.at[0] > 0)
            return (struct f64_f64_pair_option){true, {at - travel, INFINITY}};
    } else if (below > above) {
        if (!rows.count)
            return (struct f64_f64_pair_option){};
        if (rows.at[rows.count - 1] + 1 < size_index_len(index))
            return (struct f64_f64_pair_option){true, {-INFINITY, at + travel}};
    }
    return (struct f64_f64_pair_option){};
}
