// motion/src/gesture/reorder/mod.rs
#include "../host-style.h"

// Rust's `f64::clamp` for finite bounds with `low <= high`.
static double reorder_clamp_scroll(double x, double low, double high) {
    return x < low ? low : x > high ? high : x;
}

// mod.rs:1121-1139
struct gesture_program_event_list reorder_session_step_scroll(struct reorder_session *self,
                                                              uint64_t list_node, double new_scroll_y,
                                                              double now_s, struct engine *engine) {
    struct gesture_program_event_list out = {};
    if (!isfinite(new_scroll_y))
        return out;
    struct reorder_list_desc *list = u64_reorder_list_desc_map_get(self->lists, list_node);
    if (list)
        list->scroll_y = reorder_clamp_scroll(new_scroll_y, 0.0, fmax(list->max_scroll_y, 0.0));
    if (reorder_session_phase(self) == REORDER_PHASE_DRAGGING)
        reorder_session_update_target_and_siblings(self, engine, now_s, &out);
    return out;
}

// mod.rs:1242-1245
// Samples how far `row_node` has moved on each axis to make room. Only a tile moves sideways.
struct f64_x2 reorder_session_sibling_shift(const struct reorder_session *self, uint64_t row_node,
                                            const struct engine *engine) {
    struct motion_property_value_option v = reorder_session_sibling_translation(self, row_node, engine);
    if (!v.some)
        return (struct f64_x2){};
    return (struct f64_x2){{v.value.x, v.value.y}};
}

// mod.rs:1255-1257
// Whether an item can move sideways to make room.
bool reorder_session_has_grid(const struct reorder_session *self) {
    EACH (entry, self->lists) {
        if (reorder_list_desc_is_grid(&entry->value))
            return true;
    }
    return false;
}
