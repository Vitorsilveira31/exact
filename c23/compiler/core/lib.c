// engine/core/src/lib.rs
#include "../core-plan/core-plan.h"

// lib.rs:97-99
struct core_fault core_fault_from_unit(void) {
    return (struct core_fault){.kind = CORE_FAULT_ALLOCATION_REFUSED};
}

// lib.rs:230-232
const struct table_work_table_work *core_session_table_work(const struct core_session *self) {
    return &self->table;
}

// lib.rs:239-241
struct journal_revision_dedup_stamp_pair core_session_clocks(const struct core_session *self) {
    return pre_admission_reserve_clocks(&self->protocol);
}

// lib.rs:242-244
struct turn_record_list core_session_outcomes(const struct core_session *self) {
    return self->protocol.records;
}

// lib.rs:252-265
void core_session_forget_settled_outcomes(struct core_session *self) {
    size_t settled = self->settled_records;
    struct size_option keep =
        self->refusal_end > 0 ? (struct size_option){true, self->refusal_end - 1} : (struct size_option){};
    size_t forgotten = pre_admission_reserve_forget(&self->protocol, settled, keep);
    self->settled_records -= forgotten;
    if (self->refusal_end > 0)
        self->refusal_end = self->refusal_end <= settled ? 1 : self->refusal_end - forgotten;
}

// lib.rs:290-292
struct reader_projection core_session_reader(const struct core_session *self) {
    return reader_projection_clone(&self->scene.reader);
}

// lib.rs:295-297
struct extended_option core_session_reader_extended(const struct core_session *self, struct slot_id id) {
    return reader_projection_extended(&self->scene.reader, id);
}

// The door's check of a completion, as deliver makes it before the turn (lib.rs:344).
static bool deliver_door_check(struct core_session *self, struct capability_record cap,
                               struct door_completion reply, struct core_verdict *error) {
    enum door_verdict verdict;
    if (completion_door_validate(&self->door, cap, reply, &verdict))
        return true;
    *error = (struct core_verdict){.kind = CORE_VERDICT_DOOR, .door = verdict};
    return false;
}

// lib.rs:338-346
bool core_session_deliver_state_prepared_u32_list_pair(
    struct core_session *self, struct capability_record cap, struct door_completion reply,
    bool (*action)(void *context, struct core_turn *, struct state_prepared_u32_list_pair *out,
                   struct core_fault *error),
    void *context, struct state_prepared_u32_list_pair *out, struct core_verdict *error) {
    if (!deliver_door_check(self, cap, reply, error))
        return false;
    return core_session_run_state_prepared_u32_list_pair(self, (struct capability_record_option){true, cap},
                                                         action, context, out, error);
}

// lib.rs:338-346
bool core_session_deliver_unit(struct core_session *self, struct capability_record cap,
                               struct door_completion reply,
                               bool (*action)(void *context, struct core_turn *, struct core_fault *error),
                               void *context, struct core_verdict *error) {
    if (!deliver_door_check(self, cap, reply, error))
        return false;
    return core_session_run_unit(self, (struct capability_record_option){true, cap}, action, context, error);
}

// lib.rs:347-352
bool core_session_turn_any_box_live_times_box_pair(struct core_session *self,
                                                   bool (*action)(void *context, struct core_turn *,
                                                                  struct any_box_live_times_box_pair *out,
                                                                  struct core_fault *error),
                                                   void *context, struct any_box_live_times_box_pair *out,
                                                   struct core_verdict *error) {
    return core_session_run_any_box_live_times_box_pair(self, (struct capability_record_option){}, action,
                                                        context, out, error);
}

// lib.rs:347-352
bool core_session_turn_capability_record_option(struct core_session *self,
                                                bool (*action)(void *context, struct core_turn *,
                                                               struct capability_record_option *out,
                                                               struct core_fault *error),
                                                void *context, struct capability_record_option *out,
                                                struct core_verdict *error) {
    return core_session_run_capability_record_option(self, (struct capability_record_option){}, action,
                                                     context, out, error);
}

// lib.rs:347-352
bool core_session_turn_feedback_change_window_feedback_slice_list_triple(
    struct core_session *self,
    bool (*action)(void *context, struct core_turn *,
                   struct feedback_change_window_feedback_slice_list_triple *out, struct core_fault *error),
    void *context, struct feedback_change_window_feedback_slice_list_triple *out,
    struct core_verdict *error) {
    return core_session_run_feedback_change_window_feedback_slice_list_triple(
        self, (struct capability_record_option){}, action, context, out, error);
}

// lib.rs:347-352
bool core_session_turn_live_times_bool_pair(struct core_session *self,
                                            bool (*action)(void *context, struct core_turn *,
                                                           struct live_times_bool_pair *out,
                                                           struct core_fault *error),
                                            void *context, struct live_times_bool_pair *out,
                                            struct core_verdict *error) {
    return core_session_run_live_times_bool_pair(self, (struct capability_record_option){}, action, context,
                                                 out, error);
}

// lib.rs:347-352
bool core_session_turn_state_prepared_u32_list_pair(struct core_session *self,
                                                    bool (*action)(void *context, struct core_turn *,
                                                                   struct state_prepared_u32_list_pair *out,
                                                                   struct core_fault *error),
                                                    void *context, struct state_prepared_u32_list_pair *out,
                                                    struct core_verdict *error) {
    return core_session_run_state_prepared_u32_list_pair(self, (struct capability_record_option){}, action,
                                                         context, out, error);
}

// lib.rs:347-352
bool core_session_turn_unit(struct core_session *self,
                            bool (*action)(void *context, struct core_turn *, struct core_fault *error),
                            void *context, struct core_verdict *error) {
    return core_session_run_unit(self, (struct capability_record_option){}, action, context, error);
}

// The checks and the stamp that open a turn, in run's order (lib.rs:357-378). The writer flag is set
// last: a refused turn never sets it.
static bool run_open_turn(struct core_session *self, struct dedup_stamp *stamp, uint64_t *epoch,
                          struct core_verdict *error) {
    if (self->door.writer) {
        *error = (struct core_verdict){.kind = CORE_VERDICT_DOOR, .door = DOOR_VERDICT_BUSY};
        return false;
    }
    if (self->scratch.document.some) {
        *error = (struct core_verdict){
            .kind = CORE_VERDICT_REFUSED,
            .refused = {.kind = REFUSAL_CAUSE_FAULT, .fault = {.kind = CORE_FAULT_INVALID_PHASE}}};
        return false;
    }
    uint64_t current = reader_projection_epoch(&self->scene.reader);
    if (current == UINT64_MAX) {
        *error = (struct core_verdict){.kind = CORE_VERDICT_RESOURCE_EXHAUSTED};
        return false;
    }
    *epoch = current + 1;
    struct journal_revision previous = core_session_clocks(self).first;
    if (!pre_admission_reserve_reserve(&self->protocol, self->limits, stamp, error))
        return false;
    demand_turn_begin(&self->evaluation, (struct journal_revision){previous.value + 1}, *stamp);
    self->door.writer = true;
    return true;
}

// lib.rs:353-379
bool core_session_run_any_box_live_times_box_pair(struct core_session *self,
                                                  struct capability_record_option cap,
                                                  bool (*action)(void *context, struct core_turn *,
                                                                 struct any_box_live_times_box_pair *out,
                                                                 struct core_fault *error),
                                                  void *context, struct any_box_live_times_box_pair *out,
                                                  struct core_verdict *error) {
    struct dedup_stamp stamp = {};
    uint64_t epoch;
    if (!run_open_turn(self, &stamp, &epoch, error))
        return false;
    bool result = core_session_run_open_any_box_live_times_box_pair(self, cap, action, context, stamp, epoch,
                                                                    out, error);
    self->door.writer = false;
    return result;
}

// lib.rs:353-379
bool core_session_run_capability_record_option(struct core_session *self, struct capability_record_option cap,
                                               bool (*action)(void *context, struct core_turn *,
                                                              struct capability_record_option *out,
                                                              struct core_fault *error),
                                               void *context, struct capability_record_option *out,
                                               struct core_verdict *error) {
    struct dedup_stamp stamp = {};
    uint64_t epoch;
    if (!run_open_turn(self, &stamp, &epoch, error))
        return false;
    bool result =
        core_session_run_open_capability_record_option(self, cap, action, context, stamp, epoch, out, error);
    self->door.writer = false;
    return result;
}

// lib.rs:353-379
bool core_session_run_feedback_change_window_feedback_slice_list_triple(
    struct core_session *self, struct capability_record_option cap,
    bool (*action)(void *context, struct core_turn *,
                   struct feedback_change_window_feedback_slice_list_triple *out, struct core_fault *error),
    void *context, struct feedback_change_window_feedback_slice_list_triple *out,
    struct core_verdict *error) {
    struct dedup_stamp stamp = {};
    uint64_t epoch;
    if (!run_open_turn(self, &stamp, &epoch, error))
        return false;
    bool result = core_session_run_open_feedback_change_window_feedback_slice_list_triple(
        self, cap, action, context, stamp, epoch, out, error);
    self->door.writer = false;
    return result;
}

// lib.rs:353-379
bool core_session_run_live_times_bool_pair(struct core_session *self, struct capability_record_option cap,
                                           bool (*action)(void *context, struct core_turn *,
                                                          struct live_times_bool_pair *out,
                                                          struct core_fault *error),
                                           void *context, struct live_times_bool_pair *out,
                                           struct core_verdict *error) {
    struct dedup_stamp stamp = {};
    uint64_t epoch;
    if (!run_open_turn(self, &stamp, &epoch, error))
        return false;
    bool result =
        core_session_run_open_live_times_bool_pair(self, cap, action, context, stamp, epoch, out, error);
    self->door.writer = false;
    return result;
}

// lib.rs:353-379
bool core_session_run_state_prepared_u32_list_pair(struct core_session *self,
                                                   struct capability_record_option cap,
                                                   bool (*action)(void *context, struct core_turn *,
                                                                  struct state_prepared_u32_list_pair *out,
                                                                  struct core_fault *error),
                                                   void *context, struct state_prepared_u32_list_pair *out,
                                                   struct core_verdict *error) {
    struct dedup_stamp stamp = {};
    uint64_t epoch;
    if (!run_open_turn(self, &stamp, &epoch, error))
        return false;
    bool result = core_session_run_open_state_prepared_u32_list_pair(self, cap, action, context, stamp, epoch,
                                                                     out, error);
    self->door.writer = false;
    return result;
}

// lib.rs:353-379
bool core_session_run_unit(struct core_session *self, struct capability_record_option cap,
                           bool (*action)(void *context, struct core_turn *, struct core_fault *error),
                           void *context, struct core_verdict *error) {
    struct dedup_stamp stamp = {};
    uint64_t epoch;
    if (!run_open_turn(self, &stamp, &epoch, error))
        return false;
    bool result = core_session_run_open_unit(self, cap, action, context, stamp, epoch, error);
    self->door.writer = false;
    return result;
}

// The cleanup of the ticket that finish makes (lib.rs:470-474).
struct finish_call {
    struct core_session *self;
    struct capability_record_option cap;
    struct refusal_cause_option cause;
};
static bool finish_ticket(void *context, struct core_verdict *error) {
    struct finish_call *call = context;
    if (!call->cap.some)
        return true;
    enum door_verdict verdict;
    if (completion_door_finish(&call->self->door, call->cap.value, call->cause, &verdict))
        return true;
    *error = (struct core_verdict){.kind = CORE_VERDICT_DOOR, .door = verdict};
    return false;
}

// lib.rs:465-480
bool core_session_finish(struct core_session *self, struct capability_record_option cap,
                         struct refusal_cause_option cause, struct core_verdict *error) {
    struct finish_call call = {self, cap, cause};
    if (!pre_admission_reserve_finish(&self->protocol, cap, cause, finish_ticket, &call, error))
        return false;
    if (cause.some)
        self->refusal_end = core_session_outcomes(self).count;
    return true;
}

// lib.rs:483-536
bool core_session_prepare(struct core_session *self, struct watermark mark, uint64_t epoch,
                          struct reader_projection *reader, struct scene_delta_pending *pending, bool *out,
                          struct core_fault *error) {
    if (!core_session_apply_splices(self, epoch, reader, pending, error))
        return false;
    bool changed = false;
#if EXACT_POSITIONS
    changed |= core_session_prepare_positions(self, reader, pending);
#endif
    struct recent_properties recent = recent_properties_default();
    struct size_range writes = {mark.writes, self->scratch.writes.count};
    if (!core_session_prepare_writes(self, writes, epoch, &recent, error))
        return false;
    for (size_t i = mark.touched, end = self->scratch.touched.count; i < end; i++) {
        bool settled;
        if (!core_session_settle_prepared_node(self, self->scratch.touched.at[i], reader, pending, &settled,
                                               error))
            return false;
        changed |= settled;
    }
    struct txn_journal *journal = &self->scratch.journal;
    for (size_t i = mark.layout_rows, end = txn_journal_layout_rows_len(journal); i < end; i++) {
        struct slot_id id = txn_journal_layout_row_id(journal, i);
        if (txn_journal_node_touched(journal, id.slot))
            continue;
        bool settled;
        if (!core_session_settle_prepared_node(self, id, reader, pending, &settled, error))
            return false;
        changed |= settled;
    }
    // Every splice has already been validated and staged. Comparing
    // orders again matters only if no node advanced the head.
    if (!changed) {
        bool orders;
        if (!core_session_orders_changed(self, epoch, &orders, error))
            return false;
        changed = orders;
    }
    // The Rust reserves the timers and effects vectors first (`try_reserve`); an allocation here is never
    // refused, so only the committed-effects limit is checked.
    size_t additional = self->scratch.effects.count - mark.effects;
    size_t total = self->effects.count + additional;
    if (total < self->effects.count || total > self->limits.committed_effects) {
        *error = (struct core_fault){.kind = CORE_FAULT_ALLOCATION_REFUSED};
        return false;
    }
    *out = changed;
    return true;
}

// lib.rs:559-577
bool core_turn_with_baked_styles_any_box_live_times_box_pair(
    struct core_turn *self, struct literal_baked *baked,
    bool (*publish)(void *context, struct core_turn *, struct any_box_live_times_box_pair *out,
                    struct core_fault *error),
    void *context, struct any_box_live_times_box_pair *out, struct core_fault *error) {
    if (!baked)
        return publish(context, self, out, error);
    struct core_turn scoped = {
        .session = self->session, .baked = baked, .fault = self->fault, .style_run = self->style_run};
    bool result = publish(context, &scoped, out, error);
    self->fault = scoped.fault;
    self->style_run = scoped.style_run;
    return result;
}

// lib.rs:559-577
bool core_turn_with_baked_styles_feedback_change_window_feedback_slice_list_triple(
    struct core_turn *self, struct literal_baked *baked,
    bool (*publish)(void *context, struct core_turn *,
                    struct feedback_change_window_feedback_slice_list_triple *out, struct core_fault *error),
    void *context, struct feedback_change_window_feedback_slice_list_triple *out, struct core_fault *error) {
    if (!baked)
        return publish(context, self, out, error);
    struct core_turn scoped = {
        .session = self->session, .baked = baked, .fault = self->fault, .style_run = self->style_run};
    bool result = publish(context, &scoped, out, error);
    self->fault = scoped.fault;
    self->style_run = scoped.style_run;
    return result;
}

// lib.rs:559-577
bool core_turn_with_baked_styles_state_prepared_u32_list_pair(
    struct core_turn *self, struct literal_baked *baked,
    bool (*publish)(void *context, struct core_turn *, struct state_prepared_u32_list_pair *out,
                    struct core_fault *error),
    void *context, struct state_prepared_u32_list_pair *out, struct core_fault *error) {
    if (!baked)
        return publish(context, self, out, error);
    struct core_turn scoped = {
        .session = self->session, .baked = baked, .fault = self->fault, .style_run = self->style_run};
    bool result = publish(context, &scoped, out, error);
    self->fault = scoped.fault;
    self->style_run = scoped.style_run;
    return result;
}

// lib.rs:579-587
struct value_style_value_option core_turn_baked_style(const struct core_turn *self,
                                                      struct u32_option declaration,
                                                      struct style_prop_id property, bool written,
                                                      struct literal_literal value) {
    if (!self->baked)
        return (struct value_style_value_option){};
    return self->baked->get(self->baked->self, declaration, property, written, value);
}

// lib.rs:588-590
const struct table_work_table_work *core_turn_table_work(const struct core_turn *self) {
    return &self->session->table;
}

// lib.rs:591-593
struct text_node_option core_turn_read(const struct core_turn *self, struct slot_id id) {
    return reader_projection_get(&self->session->scene.reader, id);
}

// lib.rs:608-613, the phase check of stage
static bool stage_phase_ok(struct core_session *s, struct core_fault *error) {
    if (s->evaluation.phase != TURN_PHASE_ACTION_SNAPSHOT && !s->scratch.document.some) {
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PHASE};
        return false;
    }
    return true;
}

// Each stage_* below is the closure of stage (lib.rs:608-615) for one result type.
struct stage_bool_call {
    bool (*f)(void *context, struct core_session *, bool *out, struct core_fault *error);
    void *context;
};
static bool stage_bool_in_session(void *context, struct core_session *s, bool *out,
                                  struct core_fault *error) {
    struct stage_bool_call *call = context;
    return stage_phase_ok(s, error) && call->f(call->context, s, out, error);
}

// lib.rs:604-616
bool core_turn_stage_bool(struct core_turn *self,
                          bool (*f)(void *context, struct core_session *, bool *out,
                                    struct core_fault *error),
                          void *context, bool *out, struct core_fault *error) {
    struct stage_bool_call call = {f, context};
    return core_turn_guarded_bool(self, stage_bool_in_session, &call, out, error);
}

struct stage_capability_record_call {
    bool (*f)(void *context, struct core_session *, struct capability_record *out, struct core_fault *error);
    void *context;
};
static bool stage_capability_record_in_session(void *context, struct core_session *s,
                                               struct capability_record *out, struct core_fault *error) {
    struct stage_capability_record_call *call = context;
    return stage_phase_ok(s, error) && call->f(call->context, s, out, error);
}

// lib.rs:604-616
bool core_turn_stage_capability_record(struct core_turn *self,
                                       bool (*f)(void *context, struct core_session *,
                                                 struct capability_record *out, struct core_fault *error),
                                       void *context, struct capability_record *out,
                                       struct core_fault *error) {
    struct stage_capability_record_call call = {f, context};
    return core_turn_guarded_capability_record(self, stage_capability_record_in_session, &call, out, error);
}

struct stage_demand_value_call {
    bool (*f)(void *context, struct core_session *, struct demand_value *out, struct core_fault *error);
    void *context;
};
static bool stage_demand_value_in_session(void *context, struct core_session *s, struct demand_value *out,
                                          struct core_fault *error) {
    struct stage_demand_value_call *call = context;
    return stage_phase_ok(s, error) && call->f(call->context, s, out, error);
}

// lib.rs:604-616
bool core_turn_stage_demand_value(struct core_turn *self,
                                  bool (*f)(void *context, struct core_session *, struct demand_value *out,
                                            struct core_fault *error),
                                  void *context, struct demand_value *out, struct core_fault *error) {
    struct stage_demand_value_call call = {f, context};
    return core_turn_guarded_demand_value(self, stage_demand_value_in_session, &call, out, error);
}

struct stage_inline_changes_call {
    bool (*f)(void *context, struct core_session *, struct inline_changes *out, struct core_fault *error);
    void *context;
};
static bool stage_inline_changes_in_session(void *context, struct core_session *s, struct inline_changes *out,
                                            struct core_fault *error) {
    struct stage_inline_changes_call *call = context;
    return stage_phase_ok(s, error) && call->f(call->context, s, out, error);
}

// lib.rs:604-616
bool core_turn_stage_inline_changes(struct core_turn *self,
                                    bool (*f)(void *context, struct core_session *,
                                              struct inline_changes *out, struct core_fault *error),
                                    void *context, struct inline_changes *out, struct core_fault *error) {
    struct stage_inline_changes_call call = {f, context};
    return core_turn_guarded_inline_changes(self, stage_inline_changes_in_session, &call, out, error);
}

struct stage_slot_id_call {
    bool (*f)(void *context, struct core_session *, struct slot_id *out, struct core_fault *error);
    void *context;
};
static bool stage_slot_id_in_session(void *context, struct core_session *s, struct slot_id *out,
                                     struct core_fault *error) {
    struct stage_slot_id_call *call = context;
    return stage_phase_ok(s, error) && call->f(call->context, s, out, error);
}

// lib.rs:604-616
bool core_turn_stage_slot_id(struct core_turn *self,
                             bool (*f)(void *context, struct core_session *, struct slot_id *out,
                                       struct core_fault *error),
                             void *context, struct slot_id *out, struct core_fault *error) {
    struct stage_slot_id_call call = {f, context};
    return core_turn_guarded_slot_id(self, stage_slot_id_in_session, &call, out, error);
}

struct stage_unit_call {
    bool (*f)(void *context, struct core_session *, struct core_fault *error);
    void *context;
};
static bool stage_unit_in_session(void *context, struct core_session *s, struct core_fault *error) {
    struct stage_unit_call *call = context;
    return stage_phase_ok(s, error) && call->f(call->context, s, error);
}

// lib.rs:604-616
bool core_turn_stage_unit(struct core_turn *self,
                          bool (*f)(void *context, struct core_session *, struct core_fault *error),
                          void *context, struct core_fault *error) {
    struct stage_unit_call call = {f, context};
    return core_turn_guarded_unit(self, stage_unit_in_session, &call, error);
}

// lib.rs:617-629
bool core_turn_guarded_bool(struct core_turn *self,
                            bool (*f)(void *context, struct core_session *, bool *out,
                                      struct core_fault *error),
                            void *context, bool *out, struct core_fault *error) {
    if (self->fault.some) {
        *error = self->fault.value;
        return false;
    }
    if (f(context, self->session, out, error))
        return true;
    self->fault = (struct core_fault_option){true, *error};
    return false;
}

// lib.rs:617-629
bool core_turn_guarded_capability_record(struct core_turn *self,
                                         bool (*f)(void *context, struct core_session *,
                                                   struct capability_record *out, struct core_fault *error),
                                         void *context, struct capability_record *out,
                                         struct core_fault *error) {
    if (self->fault.some) {
        *error = self->fault.value;
        return false;
    }
    if (f(context, self->session, out, error))
        return true;
    self->fault = (struct core_fault_option){true, *error};
    return false;
}

// lib.rs:617-629
bool core_turn_guarded_demand_value(struct core_turn *self,
                                    bool (*f)(void *context, struct core_session *, struct demand_value *out,
                                              struct core_fault *error),
                                    void *context, struct demand_value *out, struct core_fault *error) {
    if (self->fault.some) {
        *error = self->fault.value;
        return false;
    }
    if (f(context, self->session, out, error))
        return true;
    self->fault = (struct core_fault_option){true, *error};
    return false;
}

// lib.rs:617-629
bool core_turn_guarded_inline_changes(struct core_turn *self,
                                      bool (*f)(void *context, struct core_session *,
                                                struct inline_changes *out, struct core_fault *error),
                                      void *context, struct inline_changes *out, struct core_fault *error) {
    if (self->fault.some) {
        *error = self->fault.value;
        return false;
    }
    if (f(context, self->session, out, error))
        return true;
    self->fault = (struct core_fault_option){true, *error};
    return false;
}

// lib.rs:617-629
bool core_turn_guarded_layout_seam_rect(struct core_turn *self,
                                        bool (*f)(void *context, struct core_session *,
                                                  struct layout_seam_rect *out, struct core_fault *error),
                                        void *context, struct layout_seam_rect *out,
                                        struct core_fault *error) {
    if (self->fault.some) {
        *error = self->fault.value;
        return false;
    }
    if (f(context, self->session, out, error))
        return true;
    self->fault = (struct core_fault_option){true, *error};
    return false;
}

// lib.rs:617-629
bool core_turn_guarded_slot_id(struct core_turn *self,
                               bool (*f)(void *context, struct core_session *, struct slot_id *out,
                                         struct core_fault *error),
                               void *context, struct slot_id *out, struct core_fault *error) {
    if (self->fault.some) {
        *error = self->fault.value;
        return false;
    }
    if (f(context, self->session, out, error))
        return true;
    self->fault = (struct core_fault_option){true, *error};
    return false;
}

// lib.rs:617-629
bool core_turn_guarded_unit(struct core_turn *self,
                            bool (*f)(void *context, struct core_session *, struct core_fault *error),
                            void *context, struct core_fault *error) {
    if (self->fault.some) {
        *error = self->fault.value;
        return false;
    }
    if (f(context, self->session, error))
        return true;
    self->fault = (struct core_fault_option){true, *error};
    return false;
}

// The closure of create_text (lib.rs:631-636).
struct create_text_call {
    struct slice text;
};
static bool create_text_in_session(void *context, struct core_session *s, struct slot_id *out,
                                   struct core_fault *error) {
    struct create_text_call *call = context;
    struct scene_delta_text text = {};
    if (!core_session_text(s, call->text, &text, error))
        return false;
    if (!slot_allocator_allocate(&s->arena, &s->scratch.journal, out, error))
        return false;
    return core_session_stage(s, (struct journal_write){.kind = JOURNAL_WRITE_CREATE, .create = {*out, text}},
                              error);
}

// lib.rs:630-637
bool core_turn_create_text(struct core_turn *self, struct slice text, struct slot_id *out,
                           struct core_fault *error) {
    struct create_text_call call = {text};
    return core_turn_stage_slot_id(self, create_text_in_session, &call, out, error);
}

// The closure of set_text (lib.rs:639-644).
struct set_text_call {
    struct slot_id id;
    struct slice text;
};
static bool set_text_in_session(void *context, struct core_session *s, struct core_fault *error) {
    struct set_text_call *call = context;
    const struct scene_delta_text *current = core_session_current_text(s, call->id);
    if (current && scene_delta_text_equal_slice(current, call->text))
        return true;
    struct scene_delta_text text = {};
    if (!core_session_text(s, call->text, &text, error))
        return false;
    return core_session_stage(s, (struct journal_write){.kind = JOURNAL_WRITE_SET, .set = {call->id, text}},
                              error);
}

// lib.rs:638-646
bool core_turn_set_text(struct core_turn *self, struct slot_id id, struct slice text,
                        struct core_fault *error) {
    struct set_text_call call = {id, text};
    return core_turn_stage_unit(self, set_text_in_session, &call, error);
}

// The closure of the string properties (lib.rs:655-661).
struct set_string_call {
    struct slot_id id;
    enum string_property kind;
    struct slice value;
};
static bool set_string_in_session(void *context, struct core_session *s, struct core_fault *error) {
    struct set_string_call *call = context;
    struct scene_delta_text text = {};
    if (!core_session_text(s, call->value, &text, error))
        return false;
    struct property_write write = {.kind = PROPERTY_WRITE_STRING, .string = {call->kind, {true, text}}};
    return core_session_stage(
        s, (struct journal_write){.kind = JOURNAL_WRITE_PROPERTY, .property = {call->id, write}}, error);
}

// The closure of the writes that set a property with no text (lib.rs:673, 683-693).
struct property_call {
    struct slot_id id;
    struct property_write write;
};
static bool stage_property_in_session(void *context, struct core_session *s, struct core_fault *error) {
    struct property_call *call = context;
    return core_session_stage(
        s, (struct journal_write){.kind = JOURNAL_WRITE_PROPERTY, .property = {call->id, call->write}},
        error);
}

// lib.rs:647-662
bool core_turn_set_string_property(struct core_turn *self, struct slot_id id, enum string_property kind,
                                   struct slice value, struct core_fault *error) {
    if (kind == STRING_PROPERTY_SEMANTIC_TAG) {
        if (!core_turn_field_multiline(self, id, slice_is(value, "textarea"), error))
            return false;
    } else if (kind == STRING_PROPERTY_HREF) {
        if (!core_turn_pressable_link(self, id, true, error))
            return false;
    }
    struct set_string_call call = {id, kind, value};
    return core_turn_stage_unit(self, set_string_in_session, &call, error);
}

// lib.rs:663-674
bool core_turn_clear_string_property(struct core_turn *self, struct slot_id id, enum string_property kind,
                                     struct core_fault *error) {
    if (kind == STRING_PROPERTY_SEMANTIC_TAG) {
        if (!core_turn_field_multiline(self, id, false, error))
            return false;
    } else if (kind == STRING_PROPERTY_HREF) {
        if (!core_turn_pressable_link(self, id, false, error))
            return false;
    }
    struct property_call call = {id, {.kind = PROPERTY_WRITE_STRING, .string = {kind, {}}}};
    return core_turn_stage_unit(self, stage_property_in_session, &call, error);
}

// lib.rs:675-682
bool core_turn_set_style_choice(struct core_turn *self, struct slot_id id, uint16_t field, uint32_t choice,
                                struct core_fault *error) {
    struct property_call call = {id, {.kind = PROPERTY_WRITE_CHOICE, .choice = {field, choice}}};
    return core_turn_stage_unit(self, stage_property_in_session, &call, error);
}

// lib.rs:683-685
bool core_turn_clear_style_choice(struct core_turn *self, struct slot_id id, uint16_t field,
                                  struct core_fault *error) {
    struct property_call call = {id, {.kind = PROPERTY_WRITE_CLEAR_CHOICE, .clear_choice = field}};
    return core_turn_stage_unit(self, stage_property_in_session, &call, error);
}

// lib.rs:686-693
bool core_turn_set_style_choice_pair(struct core_turn *self, struct slot_id id, uint16_t field,
                                     struct u32_x2 pair, struct core_fault *error) {
    struct property_call call = {id, {.kind = PROPERTY_WRITE_CHOICE_PAIR, .choice_pair = {field, pair}}};
    return core_turn_stage_unit(self, stage_property_in_session, &call, error);
}
