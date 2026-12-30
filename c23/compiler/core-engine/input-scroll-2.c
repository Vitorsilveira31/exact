// engine/core-engine/src/input_scroll.rs
#include "core-engine.h"
#include "publisher.h"

// The plan value of a number, `Value::Number`.
static struct plan_value number_value(double n) {
    return (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = n};
}

// The name of a refusal that the engine records by its text.
static struct refusal_reason named_refusal(struct slice name) {
    return (struct refusal_reason){.kind = REFUSAL_REASON_NAMED, .named = name};
}

// Rust's `f64::clamp`: NaN stays NaN.
static double scroll_clamp(double x, double low, double high) {
    return x < low ? low : x > high ? high : x;
}

// input_scroll.rs:684-704
double core_engine_core_engine_children_end(struct state_session *session, struct slot_id id,
                                            const struct scroll_port *port, bool horizontal) {
    const struct core_session *core = state_session_core(session);
    double origin = horizontal ? port->left : port->top;
    struct reader_projection reader = state_session_reader(session);
    struct child_order order = reader_projection_child_order(&reader, id);
    double extent = 0.;
    for (uint32_t i = 0; i < child_order_len(&order); i++) {
        struct slot_id_option child_id = child_order_get(&order, i);
        if (!child_id.some)
            continue;
        struct layout_output_option child = core_session_layout_output(core, child_id.value);
        if (!child.some)
            continue;
        struct layout_seam_rect r = child.value.rect;
        int32_t edge = horizontal ? r.x + r.width : r.y + r.height;
        extent = fmax(extent, (double)edge / 64. - origin);
    }
    return extent;
}

// input_scroll.rs:706-765
bool core_engine_core_engine_scroll_action(struct core_engine_core_engine *self, struct slot_id id,
                                           double previous, struct api_scroll_position position, double drawn,
                                           struct along axis, struct api_write_list *writes, bool *out,
                                           enum verdict *error) {
    if (previous == position.offset) {
        *out = false;
        return true;
    }
    if (!self->session.some) {
        *error = VERDICT_ENDED;
        return false;
    }
    struct state_session *session = &self->session.value;
    struct handlers_row_option handler = state_session_handler_row(session, id, EVENT_KIND_SCROLL);
    if (!handler.some) {
        *out = false;
        return true;
    }
    bool horizontal = axis.kind != ALONG_COLUMN;
    double left = 0., top = position.offset;
    if (axis.kind == ALONG_ROW) {
        // CSSOM View counts down from 0 where the content continues to the left.
        left = axis.row.left ? 0. - position.offset : position.offset;
        top = 0.;
    }
    struct plan_value x = number_value(left);
    struct plan_value y = number_value(top);
    uint32_t params = plan_action(self->plan, handler.value.action)->params.len;
    uint32_t args = handler.value.args.len;
    // Contract accepts the two offsets and an optional trailing ScrollEvent.
    bool has_record = params >= args && params - args == 3;
    struct plan_value record = {};
    if (has_record) {
        struct scroll_port_option port = core_session_scroll_port(state_session_core(session), id);
        if (!port.some) {
            *error = VERDICT_DROPPED;
            return false;
        }
        double w = port.value.width, h = port.value.height;
        // The displacement a translating host draws beyond its offset is part of what is shown.
        double shown = EXACT_NATIVE ? fmax(top + drawn, 0.) : top;
        struct plan_value_f64_pair_option visible = state_session_first_visible_row(session, id, shown, h);
        struct plan_value key = visible.some ? visible.value.first : PLAN_VALUE_NONE;
        double within = visible.some ? visible.value.second : 0.;
        record = plan_value_record(LIST_OF(struct plan_value_list, number_value(left), number_value(top),
                                           number_value(horizontal ? w + position.maximum : w),
                                           number_value(horizontal ? h : h + position.maximum),
                                           number_value(w), number_value(h), key, number_value(within)));
    }
    enum verdict verdict =
        has_record ? core_engine_core_engine_deliver_action_args(
                         self, id, EVENT_KIND_SCROLL, LIST_OF(struct plan_value_list, x, y, record), writes)
                   : core_engine_core_engine_deliver_action_args(
                         self, id, EVENT_KIND_SCROLL, LIST_OF(struct plan_value_list, x, y), writes);
    if (verdict == VERDICT_ACCEPTED) {
        *out = true;
        return true;
    }
    *error = verdict;
    return false;
}

// The refusal that a failed window measurement records.
static struct refusal_reason scroll_window_refusal(struct action_fault_u32_event_error_trap error) {
    if (error.kind != ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE)
        return refusal_reason_delivery((struct u32_option){}, error).first;
    struct core_verdict verdict = error.core;
    if (verdict.kind == CORE_VERDICT_REFUSED && verdict.refused.kind == REFUSAL_CAUSE_FAULT) {
        struct core_fault fault = verdict.refused.fault;
        if (fault.kind == CORE_FAULT_INTEGER_OVERFLOW)
            return named_refusal(TEXT("list.extent-range"));
        if (fault.kind == CORE_FAULT_LAYOUT_REFUSED)
            return named_refusal(layout_refusal_key_key(fault.layout_refused));
    }
    return named_refusal(TEXT("list.window-layout"));
}

// input_scroll.rs:768-888
bool core_engine_core_engine_scroll_window(struct core_engine_core_engine *self, struct slot_id id,
                                           struct window_target target, double offset,
                                           struct api_write_list *writes,
                                           struct api_scroll_position_option *out, enum verdict *error) {
    uint32_t first_write = writes->count;
    // The values of the edge's action's writes before it ran, kept for the repeats of the measure.
    bool has_initial = false;
    struct u32_plan_value_map initial = {};
    struct f64_option sample = {};
    if (self->plan->component_def_timers.count != 0)
        sample = core_engine_core_engine_sample_turn_clock(self);
    for (uint32_t attempt = 0; attempt < 10000; attempt++) {
        if (!self->session.some)
            UNREACHABLE("mounted target");
        struct state_session *session = &self->session.value;
        struct window_feedback frame = {};
        struct action_fault_u32_event_error_trap fault = {};
        if (!state_session_measure_window_at(session, id, offset, target, sample, &frame, &fault)) {
            PUSH(&self->log.refused, ((struct u64_refusal_reason_pair){core_engine_core_engine_recorded(self),
                                                                       scroll_window_refusal(fault)}));
            *error = VERDICT_COMMIT_REFUSED;
            return false;
        }
        // A window can move within the mounted rows without a scene edit.
        publication_state_forget_frames(&self->view);
        state_session_forget_quiet_rows(session, id);
        host_publication_scrolled(&self->view.status, state_session_core(session));
        if (frame.edge.some) {
            enum event_kind kind = frame.edge.value;
            if (target.kind == WINDOW_TARGET_NATIVE_CLIP)
                target.kind = WINDOW_TARGET_ANCHOR;
            bool repeated = has_initial;
            if (!has_initial) {
                has_initial = true;
                struct u32_option action = state_session_handler(session, id, kind);
                if (!action.some)
                    UNREACHABLE("edge receiver");
                struct u32_list rows = writes_range_iter(plan_action(self->plan, action.value)->writes);
                EACH (write, rows) {
                    uint32_t slot = plan_write(self->plan, *write)->slot;
                    const struct plan_value *value = state_session_slot(session, slot);
                    if (value)
                        u32_plan_value_map_put(&initial, slot, plan_value_clone(value));
                }
            }
            enum verdict verdict =
                core_engine_core_engine_deliver_action(self, id, kind, (struct plan_value_option){}, writes);
            if (repeated) {
                if (writes->count > first_write)
                    writes->count = first_write;
                session = &self->session.value;
                EACH (entry, initial) {
                    const struct plan_value *current = state_session_slot(session, entry->key);
                    if (!current)
                        UNREACHABLE("live root slot");
                    if (plan_value_equal(&entry->value, current))
                        continue;
                    struct api_write after = journal_write(self->plan, entry->key, current);
                    struct api_write previous = journal_write(self->plan, entry->key, &entry->value);
                    if (!slice_equal(after.value, previous.value))
                        PUSH(writes, after);
                }
            }
            if (verdict != VERDICT_ACCEPTED) {
                state_session_rearm_window(&self->session.value, id, kind);
                *error = verdict;
                return false;
            }
        }
        session = &self->session.value;
        struct f64_f64_pair_option window = state_session_window_position(session, id);
        if (!window.some) {
            *out = (struct api_scroll_position_option){};
            return true;
        }
        double corrected = window.value.first, maximum = window.value.second;
        bool native_end = target.kind == WINDOW_TARGET_NATIVE_END;
        double next = 0.;
        if (target.kind == WINDOW_TARGET_END || target.kind == WINDOW_TARGET_PREPARE_END
            || (native_end && target.native_end.completed)) {
            next = maximum;
        } else if ((target.kind == WINDOW_TARGET_NATIVE_CLIP || native_end) && !frame.measured) {
            // Once measured, accept the anchor's subpixel end adjustment.
            next = fmin(offset, maximum);
        } else if (target.kind == WINDOW_TARGET_PREPARE && target.prepare.some) {
            // Re-clamp the absolute request until the measured end covers it
            // within the list's own follow tolerance.
            double requested = scroll_clamp(target.prepare.value, 0., maximum);
            struct list_rows_option rows = state_session_list_rows(session, id);
            double slack = rows.some ? rows.value.end_slack : 0.;
            bool follows = frame.measured && corrected == maximum && maximum - requested < slack;
            next = follows ? maximum : requested;
        } else {
            next = scroll_clamp(corrected, 0., maximum);
        }
        if (!frame.edge.some && frame.measured && next == frame.offset && maximum == frame.maximum) {
            *out = (struct api_scroll_position_option){true, {next, maximum}};
            return true;
        }
        offset = next;
    }
    PUSH(&self->log.refused,
         ((struct u64_refusal_reason_pair){core_engine_core_engine_recorded(self),
                                           named_refusal(TEXT("list.window-settlement"))}));
    *error = VERDICT_APP_REFUSED;
    return false;
}

// input_scroll.rs:892-930
// Both the image companion and the normal scene validate the displayed target
// before arriving here. The final scroll action can itself retire that target.
enum verdict core_engine_core_engine_report_scroll(struct core_engine_core_engine *self,
                                                   struct scene_observation record, struct slice text,
                                                   struct api_write_list *writes) {
    struct slice value = text;
    struct f64_option maximum = {};
    struct slice before = {}, after = {};
    if (slice_split_once(text, TEXT("/"), &before, &after)) {
        value = before;
        struct f64_option range = input_scroll_finite(after);
        if (!range.some || !(range.value >= 0.))
            return VERDICT_DROPPED;
        maximum = range;
    }
    struct f64_option parsed = input_scroll_finite(value);
    if (!parsed.some)
        return VERDICT_DROPPED;
    double offset = parsed.value;
    bool completed = record.phase == SCENE_PHASE_COMPLETED;
    struct f64_bool_pair_option range = {maximum.some, {maximum.value, completed}};
    struct scroll_motion motion = {.kind = SCROLL_MOTION_OFFSET, .offset = offset};
    struct scroll_outcome_option outcome = {};
    enum verdict scroll_error = VERDICT_ACCEPTED;
    if (!core_engine_core_engine_scroll(self, record.node, motion, range, writes, &outcome, &scroll_error))
        return scroll_error == VERDICT_COMMIT_REFUSED ? VERDICT_COMMIT_REFUSED : VERDICT_DROPPED;
    if (!outcome.some)
        return VERDICT_ACCEPTED;
    if (completed) {
        uint32_t node = record.node, generation = record.node_generation;
        struct slot_id_option end = core_engine_core_engine_scrollend_target(self, node, generation, false);
        if (end.some) {
            enum verdict verdict = core_engine_core_engine_deliver_action(
                self, end.value, EVENT_KIND_SCROLLEND, (struct plan_value_option){}, writes);
            if (verdict != VERDICT_ACCEPTED)
                return verdict;
        }
#if !EXACT_CORE_PRODUCT || EXACT_SWIPE_TOGGLES
        return core_engine_core_engine_swipe_rested(self, node, generation, offset, false, writes);
#endif
    }
    return VERDICT_ACCEPTED;
}

// input_scroll.rs:932-1011
enum verdict core_engine_core_engine_observed(struct core_engine_core_engine *self,
                                              struct scene_observation record, struct u8_list value,
                                              struct api_write_list *writes) {
    struct scene_observed_option observed_kind = scene_observed_of(record.kind);
    struct scene_phase_option phase = scene_phase_of(record.phase);
    bool is_scroll = observed_kind.some && observed_kind.value == SCENE_OBSERVED_SCROLL;
    // A placement answer can follow the publication the host still shows.
#if EXACT_NATIVE
    is_scroll = is_scroll || (observed_kind.some && observed_kind.value == SCENE_OBSERVED_PLACEMENT);
#endif
    bool shown = false;
    {
#if EXACT_NATIVE
        const struct snapshot_snapshot *scene = producer_snapshot(&self->view.scene);
#else
        const struct snapshot_snapshot *scene = publisher_snapshot(&self->view.scene);
#endif
        // While the worker prepares a new publication the host can still
        // scroll the acknowledged one. Earlier revisions have been retired.
        bool rev_ok = record.revision == scene->header.revision
                      || (is_scroll && record.revision != 0
                          && record.revision == host_publication_acknowledged_revision(&self->view.status));
        const struct scene_item *item = snapshot_snapshot_item(scene, record.node);
        shown = rev_ok && item && item->node.generation == record.node_generation;
    }
    if (!shown || host_publication_recovering(&self->view.status))
        return VERDICT_DROPPED;
    struct slice text = {};
    enum verdict text_error = VERDICT_ACCEPTED;
    if (!api_observation_text(record, value, &text, &text_error))
        return VERDICT_DROPPED;
    if (!observed_kind.some || !phase.some)
        return VERDICT_DROPPED;
    enum scene_observed kind = observed_kind.value;
    enum scene_phase p = phase.value;
    if (kind == SCENE_OBSERVED_COMPOSITION || kind == SCENE_OBSERVED_VALUE) {
#if EXACT_NATIVE
        if (self->receiver.captured || self->view.sites.field_policy)
            return core_engine_core_engine_field_observation(self, record, p, text, value, writes);
#endif
#if EXACT_NATIVE
        const struct snapshot_snapshot *scene = producer_snapshot(&self->view.scene);
#else
        const struct snapshot_snapshot *scene = publisher_snapshot(&self->view.scene);
#endif
        const struct scene_item *item = snapshot_snapshot_item(scene, record.node);
        if (!item || !(item->node.flags & EDITABLE))
            return VERDICT_DROPPED;
        if ((kind == SCENE_OBSERVED_COMPOSITION && (p == SCENE_PHASE_BEGAN || p == SCENE_PHASE_CHANGED))
            || p == SCENE_PHASE_CANCELLED)
            return VERDICT_ACCEPTED;
        struct api_event event = {.kind = API_EVENT_TEXT, .text = {record.node, text}};
        return core_engine_core_engine_dispatch(self, &event, writes);
    }
    if (kind == SCENE_OBSERVED_FOCUS)
        return VERDICT_ACCEPTED;
    if ((kind == SCENE_OBSERVED_NAVIGATION || kind == SCENE_OBSERVED_SCROLL) && p == SCENE_PHASE_CANCELLED)
        return VERDICT_ACCEPTED;
    if (kind == SCENE_OBSERVED_NAVIGATION) {
        if (p == SCENE_PHASE_COMPLETED && self->plan->router.some)
            return core_engine_core_engine_back(self, writes);
        return VERDICT_ACCEPTED;
    }
    if (kind == SCENE_OBSERVED_SCROLL)
        return core_engine_core_engine_report_scroll(self, record, text, writes);
#if EXACT_NATIVE
    if (kind == SCENE_OBSERVED_PLACEMENT)
        return core_engine_core_engine_placed(self, record, text);
#endif
    return VERDICT_DROPPED;
}

#if EXACT_NATIVE
// The side of the `ScrollPlacement` table, which `publication_side` takes with the row.
static const struct side *scroll_placement_side(void) {
    EACH_SIDE(side)
    if (side->table == SCENE_TABLE_SCROLL_PLACEMENT)
        return side;
    UNREACHABLE("scene table without a side");
}
#endif

#if EXACT_NATIVE
// input_scroll.rs:1016-1042
void input_scroll_placement_row(struct scene_sides *sides, uint32_t node, enum scene_kind kind,
                                const struct core_plan_paint_reader *core, struct slot_id id) {
    if (kind != SCENE_KIND_SCROLL)
        return;
    struct scroll_placement_request_option request = core_plan_paint_reader_list_request(core, id);
    if (!request.some)
        return;
    struct scroll_placement_request row = request.value;
    uint32_t request_kind = 0, run = 0;
    float total = 0.f;
    switch (row.payload.kind) {
    case SCROLL_PLACEMENT_PAYLOAD_END:
        break;
    case SCROLL_PLACEMENT_PAYLOAD_FOLLOW:
        run = row.payload.follow.run;
        total = (float)row.payload.follow.total;
        break;
    case SCROLL_PLACEMENT_PAYLOAD_DELTA:
        request_kind = 1 + (uint32_t)core_plan_paint_reader_list_counts(core, id);
        run = row.payload.delta.run;
        total = (float)row.payload.delta.total;
        break;
    }
    struct scroll_placement placement =
        scroll_placement_new(node, row.sequence, row.input_epoch, request_kind, run, total);
    publication_side(scroll_placement_side(), sides, &placement);
}
#endif
