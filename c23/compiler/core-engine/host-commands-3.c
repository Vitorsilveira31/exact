// engine/core-engine/src/host_commands.rs
#include "core-engine.h"

static bool same_slot(struct slot_id a, struct slot_id b) {
    return a.slot == b.slot && a.generation == b.generation;
}

// The block of an aligned reveal, by the index that `alignment` gives it.
static struct slice reveal_block_name(uint8_t block) {
    switch (block) {
    case 0:
        return TEXT("start");
    case 1:
        return TEXT("center");
    case 2:
        return TEXT("end");
    case 3:
        return TEXT("nearest");
    default:
        UNREACHABLE("reveal block");
    }
}

#if EXACT_NATIVE && EXACT_IOS
// placement.rs:397-409. A visible target leaves the clip of its lists still: they withdraw their
// published requests at the next projection.
static void reveal_list_ancestors(struct state_session *self, struct slot_id target) {
    for (;;) {
        struct layout_output_option output = core_session_layout_output(&self->core, target);
        if (!output.some || !output.value.parent.some)
            return;
        struct slot_id id = output.value.parent.value;
        if (PLACEMENT_PLACES) {
            struct list_list_mut_instances_instances_plan_value_mut_pair_option window =
                state_session_window_mut(self, id);
            if (window.some) {
                struct core_plan_placement_placement *placement = &window.value.first->placement;
                placement->resume_at_clip =
                    placement->resume_at_clip || planner_gesture_epoch(&placement->planner).some;
                core_plan_placement_placement_reveal(placement, false);
            }
        }
        target = id;
    }
}
#endif

// The scroller that contains a node, its child around the node, and the node's top in that child
// (reveal.rs:179-189).
static bool reveal_scroller_around(struct state_session *self, struct slot_id id, struct slot_id *scroller,
                                   struct slot_id *child, double *within) {
    double top = 0;
    for (;;) {
        struct layout_output_option output = core_session_layout_output(&self->core, id);
        if (!output.some || !output.value.parent.some)
            return false;
        struct slot_id parent = output.value.parent.value;
        if (core_session_is_scroller(&self->core, parent)) {
            *scroller = parent;
            *child = id;
            *within = top;
            return true;
        }
        struct f32_x4_option frame = core_session_reader_frame(&self->core, id);
        if (!frame.some)
            return false;
        top += (double)frame.value.at[1];
        id = parent;
    }
}

// What a reveal of one element needs to find its landing: the list that scrolls it, the element's row
// in that list, and the margins of the target.
struct reveal_landing {
    struct slot_id id;
    struct slot_id child;
    struct slice block;
    struct f64_option start;
    double within;
    double height;
    struct f64_x2 margins;
    bool has_row;
    size_t row;
};

// The offset of the clip at which the target shows, given where its own top is in the list.
static struct f64_option reveal_place(struct state_session *session, const struct reveal_landing *r,
                                      double top) {
    top += r->within;
    return state_session_landing(session, r->id, r->block, r->start,
                                 (struct f64_x2){.at = {top, top + r->height}}, r->margins);
}

// The target's top in its scroller's clip, when its row is not mounted.
static struct f64_option reveal_laid_out(struct state_session *session, const struct reveal_landing *r) {
    struct scroll_port_option port = core_session_scroll_port(&session->core, r->id);
    if (!port.some)
        return (struct f64_option){};
    struct f32_x4_option frame = core_session_reader_frame(&session->core, r->child);
    if (!frame.some)
        return (struct f64_option){};
    return (struct f64_option){true, (double)(frame.value.at[1] - port.value.top)};
}

// The offset at which the target shows (reveal.rs `landing`).
static struct f64_option reveal_landing_at(struct state_session *session, const struct reveal_landing *r) {
    if (!r->has_row) {
        struct f64_option laid = reveal_laid_out(session, r);
        if (!laid.some)
            return (struct f64_option){};
        return reveal_place(session, r, laid.value);
    }
    struct list_list *list = state_session_list(session, r->id);
    if (!list)
        return (struct f64_option){};
    struct scroll_port_option port = core_session_scroll_port(&session->core, r->id);
    if (!port.some)
        return (struct f64_option){};
    struct f64_option prefix = size_index_prefix(list->index, r->row);
    if (!prefix.some)
        return (struct f64_option){};
    double top = (double)port.value.padding.at[0] + prefix.value;
    if (size_index_range_measured(list->index, (struct size_range){r->row, r->row + 1}))
        return reveal_place(session, r, top);
    // The target can stand below the height that is estimated for its row.
    return state_session_reach(session, r->id, top);
}

static struct f64_option reveal_landing_target(void *context, struct state_session *session) {
    return reveal_landing_at(session, context);
}

// Mount the rows that the windowed list around an element will show when a host reveals it
// (reveal.rs:97-177). The result is not reported: a list that refuses the rows asks for them again.
static void reveal_prepare(struct state_session *self, struct slot_id target, struct slice block,
                           bool smooth) {
    struct f32_x4_option frame = core_session_reader_frame(&self->core, target);
    if (!frame.some)
        return;
    struct f64_x2 margins = state_session_clearance(self, target, true);
    struct slot_id inner = target;
    double height = (double)frame.value.at[3];
    struct slot_id id = {};
    struct slot_id child = {};
    double within = 0;
    struct list_list *list = nullptr;
    for (;;) {
        if (!reveal_scroller_around(self, inner, &id, &child, &within))
            return;
        list = state_session_list(self, id);
        if (list)
            break;
        // The offset of a plain scroller is unknown here. It shows the target in its box.
        struct f32_x4_option box = core_session_reader_frame(&self->core, id);
        height = box.some ? (double)box.value.at[3] : 0.0;
        inner = id;
        margins = (struct f64_x2){};
    }
    // The answer to a request in flight moves AppKit's clip and mounts the rows there. During a gesture
    // AppKit puts off following the end, and the reveal's frame has to cancel that.
    bool holds_end = list->options.follow_end && planner_gesture_epoch(&list->placement.planner).some;
    if (EXACT_HOST_APPKIT && (holds_end || state_session_list_request(self, id).some))
        return;
    struct reveal_landing r = {.id = id,
                               .child = child,
                               .block = block,
                               .start = state_session_clip_start(self, list),
                               .within = within,
                               .height = height,
                               .margins = margins};
    if (smooth) {
        struct f64_option laid = reveal_laid_out(self, &r);
        struct f64_option at = laid.some ? reveal_place(self, &r, laid.value) : (struct f64_option){};
        struct scroll_port_option port = core_session_scroll_port(&self->core, id);
        if (!at.some || !port.some || list_list_glides_to(list, r.start, at.value, port.value.height))
            return;
    }
    // The heights of the rows above can change while the window settles.
    struct list_mounted *row_entry = nullptr;
    EACH (m, *list->mounted) {
        if (m->slot.some && same_slot(m->slot.value, child)) {
            row_entry = m;
            break;
        }
    }
    if (row_entry && row_entry->child.kind == CORE_PLAN_LIST_CHILD_ROW) {
        r.has_row = true;
        r.row = row_entry->child.row;
    }
    // The host's next report would count the heights of unmeasured rows above it again.
    struct size_list mounted_rows = list_list_mounted_row_indices(list);
    bool settled = !list->remeasure && !state_session_window_preparation(self, id).some;
    if (settled && mounted_rows.count != 0 && r.has_row)
        settled = size_index_range_measured(list->index, (struct size_range){mounted_rows.at[0], r.row + 1});
    struct f64_option landing = reveal_landing_at(self, &r);
    if (!landing.some || (settled && list_list_fills_port_at(list, list->index, landing.value)))
        return;
    struct list_list_mut_instances_instances_plan_value_mut_pair_option window =
        state_session_window_mut(self, id);
    if (!window.some)
        UNREACHABLE("mounted list");
    core_plan_placement_placement_reveal(&window.value.first->placement, slice_is(block, "nearest"));
    struct action_fault_u32_event_error_trap error = {};
    state_session_settle_window(self, id, reveal_landing_target, &r, &error);
}

// host_commands.rs:731-774
void core_engine_core_engine_prepare_host_commands(bool data, bool edits, bool routes, uint32_t select,
                                                   struct core_engine_core_engine *self) {
    (void)data;
    (void)edits;
    (void)routes;
    core_engine_core_engine_collect_host_commands(self, (struct slot_id_option){});
    if (!CORE_ENGINE_CORE_ENGINE_HOST_REVEALS || (select & LINKS_WINDOWS) == 0 || EXACT_ANDROID_CANVAS)
        return;
    // The last reveal decides where the clips rest.
    bool targets_built = false;
    struct slice_command_target_map targets = {};
    bool has_last = false;
    struct slot_id last_slot = {};
    struct reveal_position last_position = {};
    EACH (command, self->window.pending_host_commands) {
        if (command->kind != HOST_COMMAND_SLICE_REVEAL_TARGET_REVEAL)
            continue;
        const struct reveal_target *target = &command->reveal.first;
        if (target->kind != REVEAL_TARGET_ELEMENT) {
            has_last = false;
            continue;
        }
        if (!targets_built) {
            targets_built = true;
            bool any =
                self->session.some && state_session_virtualized_list_slots(&self->session.value).count != 0;
            if (any)
                targets = core_engine_core_engine_command_targets(self);
        }
        const struct command_target *found = slice_command_target_map_get(targets, target->element);
        if (!found)
            continue;
        struct slot_id slot = found->slot;
#if EXACT_NATIVE && EXACT_IOS
        if (PLACEMENT_PLACES && self->view.places_lists.some && self->session.some)
            reveal_list_ancestors(&self->session.value, slot);
#endif
        has_last = true;
        last_slot = slot;
        last_position = command->reveal.second;
    }
    if (has_last && last_position.kind == REVEAL_POSITION_ALIGN && self->session.some) {
        // If the list refuses the rows it needs there, the clip still moves and its report asks for them again.
        reveal_prepare(&self->session.value, last_slot, reveal_block_name(last_position.align.block),
                       last_position.align.smooth);
    }
}
