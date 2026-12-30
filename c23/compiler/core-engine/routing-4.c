// engine/core-engine/src/routing.rs
#include "dialogs.h"

#if EXACT_BACK_FENCE_ACTIVE
static void core_engine_core_engine_push_queue_fence(struct core_engine_core_engine *self,
                                                     struct u64_option expected_visit);
#endif

#if EXACT_HOST_APPKIT
// routing.rs:655-657
struct column_rect_option core_engine_core_engine_inspector_column(struct core_engine_core_engine *self) {
    return self->view.entries.inspector_column;
}
#endif

// routing.rs:906-911
enum verdict core_engine_core_engine_dismiss_modal(struct core_engine_core_engine *self,
                                                   uint64_t modal_root_visit) {
    struct api_write_list writes = {};
    enum verdict verdict = core_engine_core_engine_dismiss_modal_writes(self, modal_root_visit, &writes);
    core_engine_core_engine_record(self, (struct api_cause){.kind = API_CAUSE_OPEN, .open = self->url},
                                   verdict, writes);
    return verdict;
}

// routing.rs:1041-1043
// Select the Android system Back policy before opening the window.
void core_engine_core_engine_set_back_to_first_tab(struct core_engine_core_engine *self, bool enabled) {
    self->window.back_to_first_tab = enabled;
}

// routing.rs:1048-1050
void core_engine_core_engine_set_drawn_bars(struct core_engine_core_engine *self, bool enabled) {
    self->view.sites.drawn_bars = enabled;
}

// routing.rs:1061-1065
struct u64_option core_engine_core_engine_back_top_visit(struct core_engine_core_engine *self) {
    if (!self->session.some)
        return (struct u64_option){};
    struct core_route_routes_ref_plan_value_ref_pair_option route = state_session_route(&self->session.value);
    if (!route.some)
        return (struct u64_option){};
    struct u64_option visit = core_route_routes_back_top_visit(route.value.first, route.value.second);
    if (visit.some)
        return visit;
    struct u64_slice_pair_option tab = core_engine_core_engine_tab_return(self);
    return tab.some ? (struct u64_option){true, tab.value.first} : (struct u64_option){};
}

// routing.rs:1071-1079
// Visit ids removed if `Event::Back` fires right now, including live inspector `dismiss_group`
// truncation (`LLP 1212.003` D3). A `--back-to-first-tab` root switch has no predecessor on the
// selected stack and pops no visits.
struct u64_list core_engine_core_engine_back_popped_visits(struct core_engine_core_engine *self) {
    if (!self->session.some)
        return (struct u64_list){};
    struct core_route_routes_ref_plan_value_ref_pair_option route = state_session_route(&self->session.value);
    if (!route.some)
        return (struct u64_list){};
    struct u64_option top = core_route_routes_back_top_visit(route.value.first, route.value.second);
    struct u64_option dismiss_root =
        top.some ? core_engine_core_engine_inspected_detail(self, top.value) : (struct u64_option){};
    return core_route_routes_back_popped_visits(route.value.first, route.value.second, dismiss_root);
}

#if EXACT_BACK_FENCE_ACTIVE
// routing.rs:1086-1095
enum verdict core_engine_core_engine_post_back_fenced(struct core_engine_core_engine *self,
                                                      struct u64_option expected_visit) {
    self->receiver.dispatched = VERDICT_IDLE;
    enum verdict v = core_engine_core_engine_post(self, (struct api_event){.kind = API_EVENT_BACK});
    if (v == VERDICT_QUEUED)
        core_engine_core_engine_push_queue_fence(self, expected_visit);
    return v;
}
#endif

#if !EXACT_BACK_FENCE_ACTIVE
// routing.rs:1101-1119
enum verdict core_engine_core_engine_post_back_fenced(struct core_engine_core_engine *self,
                                                      struct u64_option expected_visit) {
    core_engine_core_engine_sync_auth_fence(self);
#if EXACT_NATIVE
    if (core_engine_core_engine_has_pending_dialog_show(self))
        return VERDICT_DROPPED;
#endif
    if (self->queue.count || core_engine_core_engine_deadline(self).some)
        return VERDICT_DROPPED;
    if (expected_visit.some
        && !u64_option_equal(core_engine_core_engine_back_top_visit(self), expected_visit))
        return VERDICT_DROPPED;
    return core_engine_core_engine_post(self, (struct api_event){.kind = API_EVENT_BACK});
}
#endif

#if EXACT_DISPATCH_RECEIPT
// routing.rs:1124-1126
// Dispatch verdict of the most recent input processed by `run()`, independent of any unrelated
// due-timer refusal returned in the same turn.
enum verdict core_engine_core_engine_last_dispatch_verdict(struct core_engine_core_engine *self) {
    return self->receiver.dispatched;
}
#endif

#if EXACT_NATIVE && EXACT_BACK_FENCE_ACTIVE
// routing.rs:1132-1134
// Fence the most recently queued input against pending `showModal` commands at dispatch time
// (used by Android light-dismiss `RequestClose` so a due timer opening a stacked dialog drops the
// dismissal before invoking `cancel`).
void core_engine_core_engine_fence_last_queued_for_dialog(struct core_engine_core_engine *self) {
    core_engine_core_engine_push_queue_fence(self, (struct u64_option){});
}
#endif

#if EXACT_BACK_FENCE_ACTIVE
// routing.rs:1137-1142
static void core_engine_core_engine_push_queue_fence(struct core_engine_core_engine *self,
                                                     struct u64_option expected_visit) {
    if (self->queue.count) {
        uint64_t seq = self->back_fences.first + (uint64_t)(self->queue.count - 1);
        struct u64_u64_option_pair fence = {seq, expected_visit};
        PUSH(&self->back_fences.second, fence);
    }
}
#endif

#if EXACT_BACK_FENCE_ACTIVE
// routing.rs:1145-1160
struct u64_option_option core_engine_core_engine_advance_back_fence_on_pop(
    struct core_engine_core_engine *self) {
    if (!self->back_fences.second.count)
        return (struct u64_option_option){};
    uint64_t seq = self->back_fences.first;
    self->back_fences.first = seq + 1;
    while (self->back_fences.second.count && self->back_fences.second.at[0].first < seq)
        REMOVE(&self->back_fences.second, 0, 1);
    if (!self->back_fences.second.count || self->back_fences.second.at[0].first != seq)
        return (struct u64_option_option){};
    struct u64_option expected = self->back_fences.second.at[0].second;
    REMOVE(&self->back_fences.second, 0, 1);
    return (struct u64_option_option){true, expected};
}
#endif
