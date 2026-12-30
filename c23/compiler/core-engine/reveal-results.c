// engine/core-engine/src/reveal_results.rs
#include "core-engine.h"

static const struct slice REVEALS_1[] = {
    TEXT("arrived"), TEXT("unchanged"), TEXT("interrupted"), TEXT("superseded"), TEXT("removed"),
};
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
static const struct slice_list REVEALS = {(void *)REVEALS_1, 5, 0};
#endif
static const struct slice SELECTIONS_1[] = {TEXT("selected"), TEXT("composing"), TEXT("unavailable")};
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
static const struct slice_list SELECTIONS = {(void *)SELECTIONS_1, 3, 0};
#endif

static struct u32_option reveal_results_ticket_after(struct slice then, struct slice command,
                                                     struct plan_value_list args);

// `f64 as u32`: negative and NaN give 0, a value too large gives the largest u32.
static uint32_t reveal_results_saturating_u32(double value) {
    if (!(value > 0))
        return 0;
    if (value >= 4294967295.0)
        return UINT32_MAX;
    return (uint32_t)value;
}

#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
// reveal_results.rs:19-21
struct u32_option reveal_results_ticket(struct slice command, struct plan_value_list args) {
    return reveal_results_ticket_after(REVEAL_THEN, command, args);
}

// reveal_results.rs:24-26
struct u32_option reveal_results_selection_ticket(struct slice command, struct plan_value_list args) {
    return reveal_results_ticket_after(SELECTION_THEN, command, args);
}

// reveal_results.rs:28-31
static struct u32_option reveal_results_ticket_after(struct slice then, struct slice command,
                                                     struct plan_value_list args) {
    if (!args.count)
        return (struct u32_option){};
    struct f64_option ticket = plan_value_as_number(args.at);
    if (!ticket.some || !slice_starts(command, then))
        return (struct u32_option){};
    return (struct u32_option){true, reveal_results_saturating_u32(ticket.value)};
}

// reveal_results.rs:37-48
enum verdict core_engine_core_engine_finish_reveal(struct core_engine_core_engine *self, uint64_t ticket,
                                                   struct slice outcome, struct api_write_list *writes) {
    struct slice before = {}, after = {};
    struct slice word = slice_split_once(outcome, TEXT(" "), &before, &after) ? before : outcome;
    if (!slice_list_has(REVEALS, outcome) && !slice_list_has(SELECTIONS, word))
        return VERDICT_APP_REFUSED;
    return core_engine_core_engine_run_result(self, ticket, outcome, writes);
}

// reveal_results.rs:50-65
enum verdict core_engine_core_engine_run_result(struct core_engine_core_engine *self, uint64_t ticket,
                                                struct slice outcome, struct api_write_list *writes) {
    struct slot_id *first = FIRST(self->view.sites.roots);
    if (!first)
        return VERDICT_DROPPED;
    struct slot_id root = *first;
    struct f64_option now = core_engine_core_engine_prepare_input(self);
    if (!self->session.some)
        UNREACHABLE("open session");
    struct u32_u32_list_action_fault_u32_event_error_trap_result_pair_option found =
        state_session_finish_reveal(&self->session.value, ticket, outcome, now);
    if (!found.some)
        return VERDICT_DROPPED;
    struct u32_option action = {true, found.value.first};
    return core_engine_core_engine_finish_input(self, root, EVENT_KIND_SCROLLEND, action, found.value.second,
                                                writes);
}
#endif
