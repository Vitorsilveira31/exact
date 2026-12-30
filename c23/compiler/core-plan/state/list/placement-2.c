// engine/core-plan/src/state/list/placement.rs
#include "../../core-plan.h"

static struct f64_option state_session_placement_height(struct state_session *self, struct slot_id id);
struct list_list *state_session_placing_mut(struct state_session *self, struct slot_id id);

#if EXACT_ANDROID_CANVAS && EXACT_ANDROID_PLACEMENT
// placement.rs:116-118 Placement::writes_top, which the header does not declare.
static bool placement_writes_top(const struct core_plan_placement_placement *self, struct u32_option top) {
    if (!top.some || !self->requested_top.some)
        return false;
    struct u32_option last = self->requested_top.value;
    return last.some != top.some || (last.some && last.value != top.value);
}

// self.list_top(id).map(f32::to_bits)
static struct u32_option state_session_list_top_bits(struct state_session *self, struct slot_id id) {
    struct f32_option top = state_session_list_top(self, id);
    if (!top.some)
        return (struct u32_option){};
    return (struct u32_option){true, float_bits(top.value)};
}
#endif

// Whether every row a port of `viewport` shows at the end has a measured extent.
// placement.rs:325-329
bool placement_end_measured(struct list_list *list, const struct size_index *index, double viewport) {
    struct size_option first = {};
    enum index_error error;
    if (!size_index_row_at(index, fmax(size_index_max_offset(index, viewport), 0.), &first, &error))
        return false;
    return !first.some
           || list_list_rows_measured(list, index, (struct size_range){first.value, size_index_len(index)});
}

// placement.rs:355-358
static struct f64_option state_session_placement_height(struct state_session *self, struct slot_id id) {
    struct scroll_port_option port = core_session_scroll_port(&self->core, id);
    if (!port.some)
        return (struct f64_option){};
    if (port.value.width > 0. && port.value.height > 0.)
        return (struct f64_option){true, port.value.height};
    return (struct f64_option){};
}

// Which offset to measure before publication and how to follow its movement.
// Settling the destination measures the deferred host band in the same pass.
// placement.rs:362-388
struct f64_window_target_pair_option state_session_list_preparation(struct state_session *self,
                                                                    struct slot_id id) {
    struct list_list *list = state_session_list(self, id);
    if (!list)
        return (struct f64_window_target_pair_option){};
    struct core_plan_placement_placement *placement = &list->placement;
    if (placement->revealed || list_list_len(list) == 0
        || (!PLACEMENT_PLACES && !state_session_hostless_lists(self)))
        return (struct f64_window_target_pair_option){};
#if EXACT_ANDROID_CANVAS && EXACT_ANDROID_PLACEMENT
    if (placement_writes_top(placement, state_session_list_top_bits(self, id)))
        return (struct f64_window_target_pair_option){};
#endif
    struct f64_option height = state_session_placement_height(self, id);
    if (!height.some)
        return (struct f64_window_target_pair_option){};
    const struct size_index *index = list->index;
    if (planner_from_end(&placement->planner)) {
        double end = size_index_max_offset(index, height.value);
        bool settled =
            list->port.some && list->offset == end && placement_end_measured(list, index, height.value);
        if (!settled) {
            struct f64_window_target_pair target = {
                fmax(end + size_index_leading(index), 0.),
                {.kind = WINDOW_TARGET_PREPARE_END},
            };
            return (struct f64_window_target_pair_option){true, target};
        }
    }
    // New rows can be shorter than estimated in any visible window.
    if (!list_list_deferred_offset(list).some)
        return (struct f64_window_target_pair_option){};
    struct size_range_x3 bands = {};
    enum index_error error;
    if (!list_list_deferred_bands(list, index, height.value, &bands, &error))
        return (struct f64_window_target_pair_option){};
    struct size_range landing;
    if (!size_index_window_band(index, list->offset, height.value, (struct f64_x2){}, &landing, &error))
        return (struct f64_window_target_pair_option){};
    struct size_range_x4 all = {.at = {bands.at[0], landing, bands.at[1], bands.at[2]}};
    bool measured = size_index_bands_measured(index, all);
    if (!measured || !list_list_sections_measured(list)) {
        struct f64_window_target_pair target = list_list_prepare_current(list, index);
        return (struct f64_window_target_pair_option){true, target};
    }
    return (struct f64_window_target_pair_option){};
}

// placement.rs:390-395
struct list_list *state_session_placing_mut(struct state_session *self, struct slot_id id) {
    struct list_list_mut_instances_instances_plan_value_mut_pair_option window =
        state_session_window_mut(self, id);
    if (!window.some)
        return nullptr;
    return window.value.first;
}

// Run the planner and record the request this projection carries.
// Return whether it changed since the previous projection.
// placement.rs:412-467
bool state_session_publish_list(struct state_session *self, struct slot_id id, double pixel, bool offer_end) {
#if !PLACEMENT_PLACES
    return false;
#endif
    struct f64_option height = state_session_placement_height(self, id);
#if EXACT_ANDROID_CANVAS && EXACT_ANDROID_PLACEMENT
    // Compare at wire precision so an unchanged top does not override the reader.
    struct u32_option top = state_session_list_top_bits(self, id);
#endif
    struct list_list *list = state_session_placing_mut(self, id);
    if (!list)
        return false;
    if (height.some) {
#if EXACT_ANDROID_CANVAS && EXACT_ANDROID_PLACEMENT
        struct core_plan_placement_placement *placement = &list->placement;
        if (placement_writes_top(placement, top)) {
            placement->echo = (struct f64_option){};
            core_plan_placement_placement_reveal(placement, false);
        }
        placement->requested_top = (struct u32_option_option){true, top};
#endif
        const struct size_index *index = list->index;
        struct scroll_placement_geometry geometry = {
            .count = list_list_len(list),
            .extent = size_index_scroll_extent(index) + size_index_leading(index),
            .viewport = height.value,
            .insets = {.at = {size_index_leading(index), size_index_trailing(index)}},
            // The first fill can precede a report of the empty viewport.
            .end_measured = list_list_len(list) == 0
                            || (list->port.some && placement_end_measured(list, index, height.value)),
        };
        // The reader can see other rows at delivery than Core knows now.
        // Every edit that moves a row near them needs the host's vote.
        list->placement.shown = (struct slice_f64_bool_triple_list_option){};
        bool vote = TAKE(&list->placement.moves);
        planner_set_pixel(&list->placement.planner, pixel);
        double displacement = core_plan_placement_placement_staged(&list->placement);
        bool reveal = TAKE(&list->placement.revealed);
        planner_turn_with_vote(&list->placement.planner,
                               (struct scroll_placement_turn){
                                   .geometry = geometry,
                                   .displacement = displacement,
                                   .reveal = reveal,
                               },
                               vote);
        if (offer_end)
            planner_publish_end(&list->placement.planner, true);
    }
    // An acknowledgement can clear the request even without a measured port.
    struct scroll_placement_request_option pending = planner_pending(&list->placement.planner);
    if (!pending.some) {
        list->placement.other = 0.;
        list->placement.inside = false;
    }
    struct scroll_placement_request_option published = REPLACE(&list->placement.published, pending);
    return !scroll_placement_request_option_equal(published, pending);
}

// Whether a request changed or AppKit needs one to resolve an element reveal.
// placement.rs:470-482
bool state_session_placements_moved(struct state_session *self, bool offer_end) {
    struct slot_id_list_list_ref_pair_list lists = state_session_mounted_lists(self);
    EACH (entry, lists) {
        struct core_plan_placement_placement *p = &entry->second->placement;
        if (!scroll_placement_request_option_equal(planner_pending(&p->planner), p->published))
            return true;
        bool wanted = p->revealed
                      || (planner_staged(&p->planner)
                          && (!planner_from_end(&p->planner) || planner_moving(&p->planner)))
                      || (offer_end && planner_measured_end_wanted(&p->planner));
        if (wanted && state_session_placement_height(self, entry->first).some)
            return true;
    }
    return false;
}

// placement.rs:484-486
struct scroll_placement_request_option state_session_list_request(struct state_session *self,
                                                                  struct slot_id id) {
    struct window_reader_option reader = state_session_window_reader(self);
    if (!reader.some)
        return (struct scroll_placement_request_option){};
    return window_reader_request(reader.value, id);
}

// Record a host's report of a list's position and return that offset in
// core's frame, including edits before the next publication.
// placement.rs:495-545
double state_session_report_list(struct state_session *self, struct slot_id id, double offset, double maximum,
                                 bool live, double pixel) {
    struct list_list *list = state_session_placing_mut(self, id);
    if (!list)
        return offset;
    struct core_plan_placement_placement *placement = &list->placement;
    planner_set_pixel(&placement->planner, pixel);
    enum origin origin;
    if (live)
        origin = ORIGIN_USER;
    else if (placement->echo.some && placement->echo.value == offset) {
        placement->echo = (struct f64_option){};
        origin = ORIGIN_PLACEMENT;
    } else if (placement->directed)
        origin = ORIGIN_DIRECTED;
    else
        origin = ORIGIN_LAYOUT;
    placement->nearest = placement->nearest && origin == ORIGIN_DIRECTED;
    if (EXACT_HOST_APPKIT && live)
        placement->goal = (struct slice_option){};
    // A reveal moves the list outside any gesture. Once the list rests, reached or not, the row
    // can leave. A fling that the reveal stopped comes to rest before the first step.
    if (live)
        placement->gliding = placement->gliding || !planner_gesture_epoch(&placement->planner).some;
    else if (placement->gliding)
        placement->goal = (struct slice_option){};
    placement->directed = false;
    placement->resume_at_clip = false;
    double before = core_plan_placement_placement_unapplied(placement);
    struct f64_option previous = planner_host_offset(&placement->planner);
    planner_report(&placement->planner, (struct report){
                                            .epoch = 0,
                                            .offset = offset,
                                            .maximum = maximum,
                                            .live = live,
                                            .origin = origin,
                                        });
    // When the reader leaves an anchor, compare host positions in the same frame.
    if (previous.some && before != 0. && core_plan_placement_placement_unapplied(placement) == 0.)
        list->offset = previous.value - size_index_leading(list->index);
    return offset + core_plan_placement_placement_unapplied(placement);
}

// Record a host's answer to a request, or with sequence 0 the input epoch
// a gesture began or ended in. Return whether the request changed and
// the window offset to prepare when the reveal left the clip still.
// placement.rs:550-585
struct bool_f64_option_pair state_session_acknowledge_list(struct state_session *self, struct slot_id id,
                                                           struct ack ack) {
    struct list_list *list = state_session_placing_mut(self, id);
    if (!list)
        return (struct bool_f64_option_pair){};
    struct core_plan_placement_placement *placement = &list->placement;
    struct scroll_placement_request_option before = planner_pending(&placement->planner);
    if (!planner_accepts(&placement->planner, ack))
        return (struct bool_f64_option_pair){};
    bool resumes = ack_supersedes_end(ack, before)
                   || (ack.sequence == 0 && planner_gesture_epoch(&placement->planner).some
                       && planner_gesture_epoch(&placement->planner).value == ack.epoch
                       && TAKE(&placement->resume_at_clip));
    struct f64_option resume = {};
    if (resumes)
        resume = (struct f64_option){true, ack.offset + core_plan_placement_placement_unapplied(placement)};
    if (ack.sequence != 0)
        placement->echo = (struct f64_option){true, ack.offset};
    planner_acknowledge(&placement->planner, ack);
    // A person takes the list elsewhere. The end of a gesture from before the reveal
    // does not.
    if (ack.sequence == 0 && !EXACT_HOST_APPKIT && planner_gesture_epoch(&placement->planner).some)
        placement->goal = (struct slice_option){};
    // A host that chose another shift may not move or report again.
    // Prepare the rows it shows once they leave the quiet travel.
    double shown = ack.offset + core_plan_placement_placement_unapplied(placement);
    if (!resume.some && ack.sequence != 0 && !ack.cancelled && list->port.some) {
        double at = fmax(list->offset + size_index_leading(list->index), 0.);
        if (fabs(shown - at) > list->port.value.first * (1. - QUIET_MARGIN))
            resume = (struct f64_option){true, shown};
    }
    bool changed = !scroll_placement_request_option_equal(planner_pending(&placement->planner), before);
    return (struct bool_f64_option_pair){changed, resume};
}
