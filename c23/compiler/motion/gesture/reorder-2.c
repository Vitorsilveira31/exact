// motion/src/gesture/reorder/mod.rs
#include "../motion.h"

// mod.rs:786-832
static void reorder_pointer_down(struct reorder_session *self, uint32_t pointer_id, double root_x,
                                 double root_y, struct u64_list hit_chain, struct engine *engine) {
    if (!reorder_session_ready_to_lift(self, engine))
        return;
    struct reorder_handle_desc *handle = nullptr;
    EACH (nid, hit_chain) {
        handle = u64_reorder_handle_desc_map_get(self->handles, *nid);
        if (handle)
            break;
    }
    if (!handle || handle->disabled)
        return;
    struct reorder_list_desc *list = u64_reorder_list_desc_map_get(self->lists, handle->list_node);
    if (!list)
        return;
    if (list->viewport_size.at[0] == 0. || list->viewport_size.at[1] == 0.)
        return;
    size_t pos = 0;
    while (pos < list->slots.count && list->slots.at[pos].row_node != handle->row_node)
        pos++;
    if (pos == list->slots.count)
        return;
    const struct reorder_slot *slot = &list->slots.at[pos];
    if (!isfinite(slot->height) || slot->height <= 0.0)
        return;
    struct armed_state armed = {
        .row_x = 0.,
        .handle_node = handle->handle_node,
        .pointer_id = pointer_id,
        .grab = {{root_x, root_y}},
        .origin_list_node = list->list_node,
        .origin_list_id = list->list_id,
        .origin_row_node = slot->row_node,
        .origin_key = slot->key,
        .origin_index = slot->logical_index,
        .origin_height = slot->height,
        .origin_rect = reorder_list_desc_slot_rect(list, pos),
        .group = list->group,
        .next_key = reorder_list_desc_next_key(list, pos),
    };
    self->armed = (struct armed_state_option){true, armed};
}

// mod.rs:834-943
static bool reorder_pointer_move(struct reorder_session *self, uint32_t pointer_id, enum pointer_phase phase,
                                 double root_x, double root_y, double time_s, double slop,
                                 struct gesture_program_event_list *out, struct engine *engine) {
    if (self->armed.some) {
        struct armed_state *armed = &self->armed.value;
        if (armed->pointer_id != pointer_id)
            return false;
        if (phase == POINTER_PHASE_UP) {
            self->armed = (struct armed_state_option){};
            return false;
        }
        double dx = root_x - armed->grab.at[0];
        double dy = root_y - armed->grab.at[1];
        bool tiles = tiles_grid(self->lists, armed->origin_list_node) != nullptr;
        bool activate;
        if (armed->group.some || tiles) {
            activate = hypot(dx, dy) >= slop;
        } else {
            // Single-list vertical dominance so horizontal swipe-to-delete wins cleanly.
            if (fabs(dx) >= slop && fabs(dx) > fabs(dy)) {
                self->armed = (struct armed_state_option){};
                return false;
            }
            activate = fabs(dy) >= slop && fabs(dy) >= fabs(dx);
        }
        if (!activate)
            return false;

        struct armed_state taken = TAKE(&self->armed).value;
        double init_dx = 0.0;
        if (taken.group.some || tiles)
            init_dx = dx;
        struct reorder_list_desc *origin = u64_reorder_list_desc_map_get(self->lists, taken.origin_list_node);
        if (!origin)
            UNREACHABLE("no entry found for key");
        struct neighbor_x2 before_drop = reorder_list_desc_neighbors(origin, taken.origin_key, nullptr);
        struct f64_f64_f64_triple_x7 samples = {};
        samples.at[0] = (struct f64_f64_f64_triple){time_s, root_x, root_y};
        struct active_drag drag = {
            .pointer_id = {true, pointer_id},
            .grab = taken.grab,
            .pointer = {{root_x, root_y}},
            .origin_list_node = taken.origin_list_node,
            .origin_list_id = taken.origin_list_id,
            .origin_row_node = taken.origin_row_node,
            .origin_key = taken.origin_key,
            .origin_index = taken.origin_index,
            .origin_height = taken.origin_height,
            .origin_rect = taken.origin_rect,
            .group = taken.group,
            .before_drop = before_drop,
            .row_x = taken.row_x,
            .target_list_node = taken.origin_list_node,
            .gap_resolved = true,
            .target_before_key = taken.next_key,
            .dx = init_dx,
            .dy = dy,
            .samples = samples,
            .samples_len = 1,
        };
        uint64_t origin_row = drag.origin_row_node;
        self->active = (struct active_drag_option){true, drag};
        PUSH(out, ((struct gesture_program_event){
                      .kind = GESTURE_PROGRAM_EVENT_HAPTIC,
                      .haptic = {origin_row, HAPTIC_KIND_IMPACT_MEDIUM},
                  }));
        reorder_session_update_target_and_siblings(self, engine, time_s, out);
        return true;
    }

    if (self->active.some) {
        struct active_drag *drag = &self->active.value;
        if (!drag->pointer_id.some || drag->pointer_id.value != pointer_id || drag->settling
            || drag->hold_deadline_s.some)
            return false;
        drag->pointer = (struct f64_x2){{root_x, root_y}};
        bool tiles = tiles_grid(self->lists, drag->origin_list_node) != nullptr;
        if (drag->group.some || tiles)
            drag->dx = root_x - drag->grab.at[0];
        else
            drag->dx = 0.0;
        drag->dy = root_y - drag->grab.at[1];
        if (phase == POINTER_PHASE_MOVE)
            helpers_push_velocity_sample(&drag->samples, &drag->samples_len, time_s, root_x, root_y);
        bool resolved = reorder_session_update_target_and_siblings(self, engine, time_s, out);
        if (phase == POINTER_PHASE_UP) {
            if (resolved)
                EXTEND(out, reorder_session_commit_or_settle_drop(self, time_s, engine));
            else
                EXTEND(out, reorder_session_cancel(self, time_s, engine));
        }
        return true;
    }
    return false;
}

// mod.rs:768-963
struct bool_gesture_program_event_list_pair reorder_session_step_pointer_root(
    struct reorder_session *self, uint32_t pointer_id, enum pointer_phase phase, double root_x, double root_y,
    double time_s, struct u64_list hit_chain, double platform_slop, struct engine *engine) {
    if (!isfinite(root_x) || !isfinite(root_y) || !isfinite(time_s))
        return (struct bool_gesture_program_event_list_pair){};
    double slop = fmax(platform_slop, REORDER_SLOP_MIN);
    struct gesture_program_event_list out = {};

    switch (phase) {
    case POINTER_PHASE_DOWN:
        reorder_pointer_down(self, pointer_id, root_x, root_y, hit_chain, engine);
        return (struct bool_gesture_program_event_list_pair){false, out};
    case POINTER_PHASE_MOVE:
    case POINTER_PHASE_UP: {
        bool claimed =
            reorder_pointer_move(self, pointer_id, phase, root_x, root_y, time_s, slop, &out, engine);
        return (struct bool_gesture_program_event_list_pair){claimed, out};
    }
    case POINTER_PHASE_CANCEL:
    case POINTER_PHASE_LOST_CAPTURE:
        if (self->armed.some && self->armed.value.pointer_id == pointer_id) {
            self->armed = (struct armed_state_option){};
            return (struct bool_gesture_program_event_list_pair){false, out};
        }
        if (self->active.some && self->active.value.pointer_id.some
            && self->active.value.pointer_id.value == pointer_id && !self->active.value.settling
            && !self->active.value.hold_deadline_s.some) {
            EXTEND(&out, reorder_session_cancel(self, time_s, engine));
            return (struct bool_gesture_program_event_list_pair){true, out};
        }
        return (struct bool_gesture_program_event_list_pair){false, out};
    }
    UNREACHABLE("pointer phase");
}
