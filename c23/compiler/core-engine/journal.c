// engine/core-engine/src/journal.rs
#include "core-engine.h"
#include "development-turn.h"
#include "development-viewport.h"

// journal.rs:3-20
struct api_write_list journal_initial_writes(const struct plan *plan, struct state_session *session) {
    struct api_write_list out = {};
    for (uint32_t index = 0; index < plan->slots.count; index++) {
        if (plan->slots.at[index].owner.some)
            continue;
        const struct plan_value *value = state_session_slot(session, index);
        if (!value)
            UNREACHABLE("settled root slot");
        PUSH(&out, journal_write(plan, index, value));
    }
    return out;
}

// journal.rs:22-30
struct api_write journal_write(const struct plan *plan, uint32_t slot, const struct plan_value *value) {
    struct builder text = {};
    value_untyped_json(value, &text);
    return (struct api_write){.slot = plan_str(plan, plan_slot(plan, slot)->name), .value = built(&text)};
}

// journal.rs:36-51
void core_engine_core_engine_append_writes(struct core_engine_core_engine *self, struct u32_list slots,
                                           struct api_write_list *writes) {
    if (!self->session.some)
        UNREACHABLE("committed session");
    struct state_session *session = &self->session.value;
    EACH (slot, slots) {
        const struct plan_value *value = state_session_slot(session, *slot);
        if (!value)
            UNREACHABLE("committed slot");
        struct api_write row = journal_write(self->plan, *slot, value);
#if EXACT_ENGINE_DEVELOPMENT
        dev_locate_write(&self->inspect, &row, state_session_last_write_pc(session, *slot));
#endif
        PUSH(writes, row);
    }
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
    // The next handler can move or clear a password this one just set.
    core_engine_core_engine_sample_passwords(self);
#endif
}

// journal.rs:56-71
bool core_engine_core_engine_hold_writes(struct core_engine_core_engine *self, struct u32_list slots) {
    // Keep the values that the next recorded turn wrote, if nothing needs their text now: hiding a
    // password searches it, and a development build shows it.
#if EXACT_ENGINE_DEVELOPMENT
    // A development build keeps every value: it shows the text of a password.
    return false;
#elif EXACT_NATIVE
    if (self->log.passwords)
        return false;
#endif
    if (slots.count == 0)
        return true;
    if (!self->session.some)
        UNREACHABLE("committed session");
    struct state_session *session = &self->session.value;
    struct u32_plan_value_pair_list held = {};
    EACH (slot, slots) {
        const struct plan_value *value = state_session_slot(session, *slot);
        if (!value)
            UNREACHABLE("committed slot");
        PUSH(&held, {*slot, plan_value_clone(value)});
    }
    uint64_t index = turn_log_next_index(&self->log);
    if (!self->log.frames)
        self->log.frames = BOX((struct state_frames){});
    PUSH(&self->log.frames->held, {index, held});
    return true;
}

// journal.rs:73-87
enum verdict core_engine_core_engine_record_with_arrival(struct core_engine_core_engine *self,
                                                         struct api_cause cause, enum verdict verdict,
                                                         struct api_write_list writes,
                                                         struct arrival_option arrival) {
    verdict = core_engine_core_engine_record_turn(self, cause, verdict, writes, arrival);
    if (verdict == VERDICT_ACCEPTED || verdict == VERDICT_COMMIT_REFUSED) {
        clock_arm_commit_arrival(&self->timing.arm, arrival);
        core_engine_core_engine_retire_clock_arm(self);
    }
    return verdict;
}

// journal.rs:89-138
enum verdict core_engine_core_engine_record_turn(struct core_engine_core_engine *self, struct api_cause cause,
                                                 enum verdict verdict, struct api_write_list writes,
                                                 struct arrival_option arrival) {
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
    core_engine_core_engine_start_password_turn(self);
#endif
#if EXACT_MAC_FOCUS
    verdict = core_engine_core_engine_flush_removed_focus(self, verdict, &writes);
#endif
#if !EXACT_CORE_PRODUCT || EXACT_SWIPE_TOGGLES
    verdict = core_engine_core_engine_close_gone_swipes(self, verdict, &writes);
#endif
#if EXACT_DYNAMIC_HOST
    if (verdict == VERDICT_ACCEPTED)
        core_engine_core_engine_settle_closed_dialogs(self, &writes);
#endif
#if EXACT_ENGINE_DEVELOPMENT
    verdict = dev_present_authored(self, verdict, &writes);
#endif
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
    core_engine_core_engine_mask_passwords(self, &writes);
#endif
    // Observe every committed interval, even if a later turn undoes it before the host reads.
#if EXACT_ORIENTATIONLOCK || CORE_ENGINE_DEVELOPMENT
    if (verdict == VERDICT_ACCEPTED)
        core_engine_core_engine_refresh_orientation(self);
#endif
    struct events effects = core_engine_core_engine_work_events(self);
    uint64_t index = core_engine_core_engine_recorded(self);
    PUSH(&self->log.turns, ((struct api_turn){.index = index,
                                              .cause = cause,
                                              .writes = writes,
                                              .verdict = verdict,
                                              .released = effects.released,
                                              .cancelled = effects.cancelled,
                                              .url = self->url,
                                              .arrival = arrival}));
#if EXACT_ENGINE_DEVELOPMENT
    dev_record_detail(self);
#endif
    return verdict;
}
