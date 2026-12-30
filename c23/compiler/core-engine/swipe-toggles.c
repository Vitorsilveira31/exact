// engine/core-engine/src/swipe_toggles.rs
#include "core-engine.h"

static struct f64_x2_option core_engine_core_engine_closed_offsets(struct core_engine_core_engine *self,
                                                                   struct slot_id row);

#if !EXACT_CORE_PRODUCT || EXACT_SWIPE_TOGGLES
// swipe_toggles.rs:6-13
struct plan_value swipe_toggles_states(bool open) {
    struct plan_value_list states =
        open ? LIST_OF(struct plan_value_list, plan_value_str(TEXT("closed")), plan_value_str(TEXT("open")))
             : LIST_OF(struct plan_value_list, plan_value_str(TEXT("open")), plan_value_str(TEXT("closed")));
    return plan_value_record(states);
}
#endif

static bool swipe_open_is(const struct open_swipe *s, struct slot_id row, uint32_t generation) {
    return slot_id_equal(s->row, row) && s->generation == generation;
}

// Whether a row with these actions is among the open swipes.
static bool swipe_open_any(struct open_swipe_list open, struct slot_id row, uint32_t generation) {
    EACH (s, open)
        if (swipe_open_is(s, row, generation))
            return true;
    return false;
}

#if !EXACT_CORE_PRODUCT || EXACT_SWIPE_TOGGLES
// swipe_toggles.rs:19-59
enum verdict core_engine_core_engine_swipe_rested(struct core_engine_core_engine *self, uint32_t node,
                                                  uint32_t generation, double offset, bool hostless,
                                                  struct api_write_list *writes) {
    if (!self->session.some)
        return VERDICT_ENDED;
    struct slot_id_option row = core_engine_core_engine_rested_target(self, node, generation, hostless);
    if (!row.some || !state_session_handler(&self->session.value, row.value, EVENT_KIND_TOGGLE).some)
        return VERDICT_ACCEPTED;
    struct f64_x2_option offsets = core_engine_core_engine_closed_offsets(self, row.value);
    if (!offsets.some)
        return VERDICT_ACCEPTED;
    double low = offsets.value.at[0], high = offsets.value.at[1];
    bool open = offset <= low - 1. || offset >= high + 1.;
    struct state_session *session = &self->session.value;
    if (open == swipe_open_any(state_session_open_swipes(session), row.value, generation))
        return VERDICT_ACCEPTED;
    // The action can take the row away, so its closing call is read first.
    struct held_call_option closed =
        state_session_hold(session, row.value, EVENT_KIND_TOGGLE, swipe_toggles_states(false));
    if (!open)
        closed = (struct held_call_option){};
    enum verdict verdict = core_engine_core_engine_deliver_action(
        self, row.value, EVENT_KIND_TOGGLE, (struct plan_value_option){true, swipe_toggles_states(open)},
        writes);
    // After a refusal the row's next rest at this end tries again.
    if (self->session.some && verdict == VERDICT_ACCEPTED) {
        struct open_swipe_list *swipes = state_session_open_swipes_mut(&self->session.value);
        if (swipes) {
            RETAIN(s, swipes, !swipe_open_is(s, row.value, generation));
            if (closed.some)
                PUSH(swipes, ((struct open_swipe){row.value, generation, closed.value}));
        }
    }
    return verdict;
}

// swipe_toggles.rs:64-82
// The range of offsets at which the row shows its content and none of its actions. A drag back
// ends at the content. A row without leading actions starts before any inset. Offsets count from
// the left edge, and a right-to-left row starts at its right end.
static struct f64_x2_option core_engine_core_engine_closed_offsets(struct core_engine_core_engine *self,
                                                                   struct slot_id row) {
    if (!self->session.some)
        return (struct f64_x2_option){};
    struct state_session *session = &self->session.value;
    const struct core_session *core = state_session_core(session);
    struct u32_option site = state_session_node_site(session, row);
    if (!site.some)
        return (struct f64_x2_option){};
    struct size_option before = swipes_swipe_content(self->plan, site.value);
    if (!before.some)
        return (struct f64_x2_option){};
    // An authored test publishes no scene, so read the box that layout settled.
    struct reader_projection reader = state_session_reader(session);
    struct child_order order = reader_projection_child_order(&reader, row);
    struct slot_id_option content = child_order_get(&order, (uint32_t)before.value);
    if (!content.some)
        return (struct f64_x2_option){};
    struct layout_output_option output = core_session_layout_output(core, content.value);
    if (!output.some)
        return (struct f64_x2_option){};
    struct layout_seam_rect rect = output.value.rect;
    double content_end = (double)rect.x / 64., start = 0.;
    const struct computed_style *style = core_session_computed_style(core, row);
    if (!style)
        return (struct f64_x2_option){};
    if (computed_style_scrolls_left(style)) {
        struct scroll_port_option port = core_session_scroll_port(core, row);
        if (!port.some)
            return (struct f64_x2_option){};
        content_end += (double)rect.width / 64. - (double)port.value.width;
        start = port.value.horizontal_maximum;
    }
    if (before.value != 0)
        start = content_end;
    return (struct f64_x2_option){true, {{fmin(start, content_end), fmax(start, content_end)}}};
}

// swipe_toggles.rs:85-104
enum verdict core_engine_core_engine_close_gone_swipes(struct core_engine_core_engine *self,
                                                       enum verdict verdict, struct api_write_list *writes) {
    while (verdict == VERDICT_ACCEPTED) {
        if (!self->session.some)
            break;
        struct open_swipe_list open = state_session_open_swipes(&self->session.value);
        uint32_t at = 0;
        bool found = false;
        for (uint32_t i = 0; i < open.count && !found; i++) {
            struct u32_option generation = core_engine_core_engine_slot_generation(self, open.at[i].row);
            if (!(generation.some && generation.value == open.at[i].generation)) {
                at = i;
                found = true;
            }
        }
        if (!found)
            break;
        struct open_swipe_list *swipes = state_session_open_swipes_mut(&self->session.value);
        if (!swipes)
            UNREACHABLE("the open swipe's state");
        struct open_swipe swipe = swipes->at[at];
        swipes->at[at] = swipes->at[swipes->count - 1];
        swipes->count--;
        struct f64_option now = core_engine_core_engine_prepare_input(self);
        if (!self->session.some)
            UNREACHABLE("committed session");
        struct u32_u32_list_action_fault_u32_event_error_trap_result_pair run =
            state_session_run_held(&self->session.value, swipe.closed, now);
        verdict = core_engine_core_engine_finish_input(
            self, swipe.row, EVENT_KIND_TOGGLE, (struct u32_option){true, run.first}, run.second, writes);
    }
    return verdict;
}
#endif
