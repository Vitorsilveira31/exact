// engine/core-engine/src/shared_settings.rs
#include "app-shared.h"

#if !EXACT_CORE_PRODUCT || EXACT_SHARED_SETTINGS
static enum verdict core_engine_core_engine_record_root_state(
    struct core_engine_core_engine *self, struct u32_list_action_fault_u32_event_error_trap_result settled);

// Whether the session holds `value` in slot `id`; an empty slot holds nothing.
static bool shared_settings_holds(struct state_session *session, uint32_t id,
                                  const struct plan_value *value) {
    const struct plan_value *current = state_session_slot(session, id);
    return current && plan_value_equal(current, value);
}

// Write `writes` in one turn and give the result the record takes.
static struct u32_list_action_fault_u32_event_error_trap_result shared_settings_write(
    struct state_session *session, struct u32_plan_value_pair_list writes) {
    struct u32_list changed = {};
    struct action_fault_u32_event_error_trap error = {};
    if (state_session_write_slots(session, writes, (struct slice_list){}, &changed, &error))
        return (struct u32_list_action_fault_u32_event_error_trap_result){.ok = true, .value = changed};
    return (struct u32_list_action_fault_u32_event_error_trap_result){.ok = false, .error = error};
}

// shared_settings.rs:93-139
void core_engine_core_engine_adopt_saved_settings(struct core_engine_core_engine *self) {
    struct shared_settings_shared *shared = self->shared_settings;
    if (!shared)
        return;
    struct saves *saves = &shared->app->saves;
    uint64_t seen = __atomic_load_n(&shared->seen, __ATOMIC_RELAXED);
    if (__atomic_load_n(&saves->epoch, __ATOMIC_ACQUIRE) == seen)
        return;
    struct u32_list slots = {};
    struct mutex *lock = session_app_for(shared->app)->saves_lock;
    mutex_lock(lock);
    // A refused turn is not tried again: the same values would be
    // refused before every input. The slot's next save offers it again.
    uint64_t epoch = __atomic_load_n(&saves->epoch, __ATOMIC_RELAXED);
    __atomic_store_n(&shared->seen, epoch, __ATOMIC_RELAXED);
    EACH (e, saves->last)
        if (e->value.first > seen && e->value.second != shared->session)
            PUSH(&slots, e->key);
    mutex_unlock(lock);
    // A session that has not opened reads the store when it boots.
    if (!self->session.some)
        return;
    struct state_session *session = &self->session.value;
    const struct plan *plan = self->plan;
    struct u32_plan_value_pair_list writes = {};
    EACH (id, slots) {
        struct plan_value_option loaded = shared->store->load(shared->store->self, plan, *id);
        if (!loaded.some)
            continue;
        // A chosen language holds when the system's changes, even if both name one table.
        bool differs = !shared_settings_holds(session, *id, &loaded.value)
                       || (plan->locale.some && plan->locale.value == *id);
        if (plan_value_conforms(&loaded.value, plan, plan_slot(plan, *id)->ty) && differs) {
            struct u32_plan_value_pair write = {*id, loaded.value};
            PUSH(&writes, write);
        }
    }
    if (!writes.count)
        return;
    (void)SHARE(shared);
    struct u32_list adopting = {};
    EACH (w, writes)
        PUSH(&adopting, w->first);
    mutex_lock(lock);
    shared->adopting = adopting;
    mutex_unlock(lock);
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
    core_engine_core_engine_start_password_turn(self);
#endif
    session = &self->session.value;
    struct u32_list_action_fault_u32_event_error_trap_result settled = shared_settings_write(session, writes);
    mutex_lock(lock);
    shared->adopting.count = 0;
    mutex_unlock(lock);
    if (core_engine_core_engine_record_root_state(self, settled) == VERDICT_ACCEPTED)
        __atomic_store_n(&shared->adopted, true, __ATOMIC_RELAXED);
}

// shared_settings.rs:142-160
enum verdict core_engine_core_engine_settle_root_state(struct core_engine_core_engine *self,
                                                       struct u32_plan_value_pair_list writes) {
    if (!self->session.some)
        return VERDICT_DROPPED;
    struct state_session *session = &self->session.value;
    RETAIN(w, &writes, !shared_settings_holds(session, w->first, &w->second));
    if (!writes.count)
        return VERDICT_IDLE;
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
    core_engine_core_engine_start_password_turn(self);
#endif
    struct f64_option now = core_engine_core_engine_read_live_now(self);
    session = &self->session.value;
    // A timer that this turn starts counts from the live time.
    if (now.some)
        clock_arm_advance_to(session, now.value);
    return core_engine_core_engine_record_root_state(self, shared_settings_write(session, writes));
}

// shared_settings.rs:162-186
static enum verdict core_engine_core_engine_record_root_state(
    struct core_engine_core_engine *self, struct u32_list_action_fault_u32_event_error_trap_result settled) {
    struct api_cause cause = {API_CAUSE_OPEN, .open = self->url};
    if (settled.ok) {
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
        core_engine_core_engine_sample_passwords(self);
#endif
        struct window_commit windows = core_engine_core_engine_project_changes(self, settled.value, false);
        struct state_session *session = &self->session.value;
        struct api_write_list recorded = {};
        EACH (id, settled.value) {
            const struct plan_value *value = state_session_slot(session, *id);
            if (value)
                PUSH(&recorded, journal_write(self->plan, *id, value));
        }
        core_engine_core_engine_record(self, cause, VERDICT_ACCEPTED, recorded);
        core_engine_core_engine_apply_changes(self, windows);
        return VERDICT_ACCEPTED;
    }
    uint64_t index = turn_log_next_index(&self->log);
    struct refusal_reason_verdict_pair refusal =
        refusal_reason_delivery((struct u32_option){}, settled.error);
    struct u64_refusal_reason_pair entry = {index, refusal.first};
    PUSH(&self->log.refused, entry);
    core_engine_core_engine_record(self, cause, refusal.second, (struct api_write_list){});
    return refusal.second;
}
#endif
