// engine/core-engine/src/data.rs
#include "core-engine.h"
#include "development-turn.h"

// data.rs:583-584, defined in data.c
extern const bool CORE_ENGINE_CORE_ENGINE_HAS_DEADLINES;

static struct u32_option core_engine_core_engine_due_action(struct core_engine_core_engine *self,
                                                            struct due due);

// One committed turn of the firings a live clock pass made, with the time each was due.
struct live_fired_turn {
    size_t turn;
    struct due due;
    double at;
};
LIST(live_fired_turn_list, struct live_fired_turn);

// The state that the firing callback of `drive_due_with_live` shares with its caller.
struct drive_due_context {
    bool live;
    double cutoff;
    double frame_ms;
    struct f64_option live_start;
    struct armed_deadline_ref_arrival_option_pair_option armed;
    struct f64_size_pair_option seek;
    bool refresh_frames;
    bool halted;
    enum verdict result;
    struct window_commit windows;
    struct live_fired_turn_list live_fired;
};

static struct state_session *drive_due_session(void *context, struct core_engine_core_engine *engine);
static bool drive_due_firing(void *context, struct core_engine_core_engine *engine, double at, struct due due,
                             double *through);

// data.rs:641-652
struct verdict_bool_pair core_engine_core_engine_clock_due_armed(struct core_engine_core_engine *self,
                                                                 const struct armed_deadline *arm, double end,
                                                                 struct arrival_option arrival) {
    if (CORE_ENGINE_CORE_ENGINE_HAS_DEADLINES) {
        struct armed_deadline_ref_arrival_option_pair_option armed = {true, {arm, arrival}};
        return core_engine_core_engine_drive_due_with_live(self, end, armed, (struct f64_option){});
    }
    return (struct verdict_bool_pair){VERDICT_ACCEPTED, false};
}

// data.rs:654-681
void core_engine_core_engine_live_due(struct core_engine_core_engine *self, double arrival_ms) {
    struct deadline_option issued = core_engine_core_engine_issued_deadline(self);
    if (!issued.some)
        return;
    struct deadline first = issued.value;
    if (self->timing.arm.uncaptured_live && !self->timing.arm.selected) {
        struct f64_due_pair_option due = {};
        if (self->session.some)
            due = state_session_due_for_clock(&self->session.value, true);
        if (due.some && !due_is_mutation(due.value.second))
            return;
    }
    if (!(first.at_ms <= arrival_ms && arrival_ms <= MAX_CLOCK))
        return;
    if (self->timing.clock == nullptr)
        return;
    double sample = self->timing.clock(self->timing.clock_context);
    double now = first.now_ms <= sample && sample <= MAX_CLOCK ? sample : first.now_ms;
    core_engine_core_engine_drive_due_with_live(self, fmin(arrival_ms, now),
                                                (struct armed_deadline_ref_arrival_option_pair_option){},
                                                (struct f64_option){});
}

// data.rs:683-685
static struct u32_option core_engine_core_engine_due_action(struct core_engine_core_engine *self,
                                                            struct due due) {
    return due_action(due, self->plan);
}

// data.rs:687-722
struct verdict_api_write_list_pair core_engine_core_engine_run_firing(struct core_engine_core_engine *self,
                                                                      struct due due, bool live,
                                                                      double cutoff,
                                                                      struct window_commit *windows) {
    if (due.kind == DUE_TIMEOUT)
        return core_engine_core_engine_time_out(self, due.timeout, live);
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
    core_engine_core_engine_start_password_turn(self);
#endif
    if (!self->session.some)
        UNREACHABLE("open session");
    struct state_session *session = &self->session.value;
    state_session_clear_last_write_pcs(session);
    struct u32_list slots = {};
    struct action_fault_u32_event_error_trap error = {};
    if (state_session_run_due_at(session, live, cutoff, &slots, &error)) {
        window_commit_append(windows, core_engine_core_engine_project_changes(self, slots, false));
        struct api_write_list writes = {};
        bool held = REFRESHES && core_engine_core_engine_hold_writes(self, slots);
        if (!held)
            core_engine_core_engine_append_writes(self, slots, &writes);
        return (struct verdict_api_write_list_pair){.first = VERDICT_ACCEPTED, .second = writes};
    }
    struct refusal_reason_verdict_pair refused =
        refusal_reason_delivery(core_engine_core_engine_due_action(self, due), error);
    PUSH(&self->log.refused,
         ((struct u64_refusal_reason_pair){core_engine_core_engine_recorded(self), refused.first}));
    return (struct verdict_api_write_list_pair){.first = refused.second};
}

// data.rs:762 (the session that the batch fires into)
static struct state_session *drive_due_session(void *context, struct core_engine_core_engine *engine) {
    (void)context;
    if (!engine->session.some)
        UNREACHABLE("open session");
    return &engine->session.value;
}

// One firing of the clock batch, in the order of the Rust closure.
// data.rs:767-844
static bool drive_due_firing(void *context, struct core_engine_core_engine *engine, double at, struct due due,
                             double *through) {
    struct drive_due_context *c = context;
    if (c->refresh_frames) {
        c->refresh_frames = false;
        core_engine_core_engine_sync_geometry_frames(engine);
    }
#if EXACT_ENGINE_DEVELOPMENT
    struct dev_turn turn = dev_snapshot_slots(engine);
    if (turn.active) {
        struct u32_option action = core_engine_core_engine_due_action(engine, due);
        if (action.some)
            turn.input.handler = (struct slice_option){
                true, plan_str(engine->plan, plan_action(engine->plan, action.value)->name)};
    }
#endif
    struct state_session *session = drive_due_session(nullptr, engine);
    // On a seek, only the next app deadline or the destination can observe the presentation.
    // Keep the nominal deadline for replay.
    double sample_at = at;
    if (!c->live && due.kind == DUE_LIVE_TIME) {
        struct f64_due_pair_option next = state_session_task_due(session, false);
        sample_at = next.some ? fmin(next.value.first, *through) : *through;
    }
    double by = fmax(sample_at - state_session_now(session), 0.);
    double target_now = c->live_start.some ? c->live_start.value : sample_at;
    double advance_by = fmax(target_now - state_session_now(session), 0.);
    struct action_fault_u32_event_error_trap advance_error = {};
    if (!state_session_advance(session, advance_by, &advance_error))
        UNREACHABLE("validated clock interval");
    struct verdict_api_write_list_pair fired =
        core_engine_core_engine_run_firing(engine, due, c->live, c->cutoff, &c->windows);
    struct api_cause cause = {};
    struct arrival_option arrival = {};
    if (c->armed.some) {
        arrival = c->armed.value.second;
        struct live_clock_step_option live = {};
        if (c->live_start.some) {
            live.some = true;
            live.value = (struct live_clock_step){c->cutoff, LIST_OF(struct f64_list, c->live_start.value),
                                                  c->frame_ms};
        }
        struct clock_firing *firing = BOX((struct clock_firing){
            .arm = *c->armed.value.first,
            .now_ms = target_now,
            .step = {true, {{true, at}, by}},
            .live = live,
            .arrival = arrival,
        });
        cause = (struct api_cause){.kind = API_CAUSE_CLOCK_FIRED, .clock_fired = firing};
    } else {
        cause =
            (struct api_cause){.kind = API_CAUSE_EVENT, .event = {API_EVENT_CLOCK, .clock = {{true, by}}}};
    }
    size_t turn_pos = engine->log.turns.count;
    enum verdict verdict =
        core_engine_core_engine_record_turn(engine, cause, fired.first, fired.second, arrival);
    c->halted |= verdict != VERDICT_ACCEPTED && due.kind == DUE_TIMER;
    // A resize handler can release work too. Finish this deadline before the test host supplies
    // replies for the whole turn.
    if (c->seek.some && engine->log.turns.at[turn_pos].released.count != 0) {
        *through = at;
        c->halted = true;
    }
#if EXACT_ENGINE_DEVELOPMENT
    if (turn.active) {
        dev_describe_last_turn(engine, turn, false);
        c->refresh_frames = core_engine_core_engine_authored_test(engine);
    }
#endif
    if (verdict != VERDICT_ACCEPTED && c->result == VERDICT_ACCEPTED)
        c->result = verdict;
    clock_arm_commit_arrival(&engine->timing.arm, arrival);
    if (c->live && verdict == VERDICT_ACCEPTED)
        PUSH(&c->live_fired, ((struct live_fired_turn){turn_pos, due, at}));
    return verdict == VERDICT_ACCEPTED;
}

// data.rs:724-870
struct verdict_bool_pair core_engine_core_engine_drive_due_with_live(
    struct core_engine_core_engine *self, double end,
    struct armed_deadline_ref_arrival_option_pair_option armed, struct f64_option pre_sampled_live) {
    bool live = self->timing.clock != nullptr;
    struct f64_option live_start = {};
    if (live)
        live_start = pre_sampled_live.some ? pre_sampled_live : core_engine_core_engine_read_live_now(self);
    double cutoff = live_start.some ? fmin(end, live_start.value) : end;
    double frame_ms = live ? turn_log_frame_ms(&self->log) : 0.;
    core_engine_core_engine_meet_frame(self, armed.some ? armed.value.first : nullptr, cutoff, frame_ms);
    // A host presents once per batch. An authored test presents between firings.
    struct f64_size_pair_option seek = clock_state_authored_seek(&self->timing);
    // Bound total commits across timestamps on `Event::Clock` seeks as well as live advances, while
    // keeping armed `post_deadline` seeks resumable up to their existing per-timestamp cap.
    bool limit_total = live || !armed.some;
    struct drive_due_context ctx = {
        .live = live,
        .cutoff = cutoff,
        .frame_ms = frame_ms,
        .live_start = live_start,
        .armed = armed,
        .seek = seek,
        .refresh_frames = true,
        .result = VERDICT_ACCEPTED,
    };
    size_t fires = seek.some ? seek.value.second : 0;
    bool completed = state_session_visit_clock_batch_on_core_engine_core_engine_true_true_true_4294967295(
        self, drive_due_session, nullptr, cutoff, limit_total, live, fires, drive_due_firing, &ctx);
    if (live && ctx.live_fired.count != 0) {
        struct f64_option done =
            pre_sampled_live.some ? pre_sampled_live : core_engine_core_engine_read_live_now(self);
        if (done.some && self->session.some) {
            struct state_session *session = &self->session.value;
            clock_arm_advance_to(session, done.value);
            EACH (fired, ctx.live_fired) {
                state_session_reschedule_live_due(session, fired->due, fired->at, done.value, cutoff,
                                                  frame_ms);
                if (fired->turn < self->log.turns.count) {
                    struct api_cause *cause = &self->log.turns.at[fired->turn].cause;
                    if (cause->kind == API_CAUSE_CLOCK_FIRED && cause->clock_fired->live.some)
                        PUSH(&cause->clock_fired->live.value.samples, done.value);
                }
            }
        }
    }
    core_engine_core_engine_apply_changes(self, ctx.windows);
    if (!completed && ctx.result == VERDICT_ACCEPTED)
        ctx.result = VERDICT_COMMIT_REFUSED;
    return (struct verdict_bool_pair){ctx.result, !completed || ctx.halted};
}

// data.rs:919-930
struct data_capability core_engine_core_engine_capability(struct core_engine_core_engine *self,
                                                          struct core_data_capability record) {
    if (!self->reply_epoch.some)
        UNREACHABLE("selected data carrier");
    uint64_t ticket = core_data_capability_ticket(&record);
    // data.rs:919-930: `self.view.scene.session()`, a `Producer` in a native build and a `Publisher` in the others.
    struct capability_info_reply_stamp_pair issued = reply_epoch_issue_for_owner(
#if EXACT_NATIVE
        &self->reply_epoch.value, producer_session(&self->view.scene), ticket, ticket);
#else
        &self->reply_epoch.value, self->view.scene.session, ticket, ticket);
#endif
    return (struct data_capability){.record = record, .info = issued.first, .stamp = issued.second};
}

// The state that the ticket check of `admit` reads: the session, the stream's state if one is given,
// and the capability's own work state.
struct admit_state {
    struct state_session *session;
    struct ticket_state_option stream;
    struct core_data_capability record;
};

// data.rs:947-955 (the ticket check of the reply epoch)
static struct u64_verdict_pair_option admit_ticket(void *context, uint64_t ticket) {
    struct admit_state *s = context;
    enum ticket_state state =
        s->stream.some ? s->stream.value : state_session_work_state(s->session, s->record);
    enum verdict verdict = VERDICT_ACCEPTED;
    switch (state) {
    case TICKET_STATE_LIVE:
        verdict = VERDICT_QUEUED;
        break;
    case TICKET_STATE_CONSUMED:
        verdict = VERDICT_CONSUMED;
        break;
    case TICKET_STATE_CANCELLED:
        verdict = VERDICT_CANCELLED;
        break;
    case TICKET_STATE_UNKNOWN:
        return (struct u64_verdict_pair_option){};
    }
    return (struct u64_verdict_pair_option){true, {ticket, verdict}};
}

// data.rs:933-961
bool core_engine_core_engine_admit(struct core_engine_core_engine *self, const struct data_capability *cap,
                                   struct ticket_state_option stream, enum verdict *error) {
#if EXACT_NATIVE
    uint64_t session_id = producer_session(&self->view.scene);
#else
    uint64_t session_id = self->view.scene.session;
#endif
    if (cap->info.session != session_id) {
        *error = VERDICT_WRONG_SESSION;
        return false;
    }
    if (!self->session.some || !self->reply_epoch.some) {
        *error = VERDICT_STALE_GENERATION;
        return false;
    }
    struct admit_state state = {&self->session.value, stream, cap->record};
    enum verdict verdict =
        reply_epoch_admit(&self->reply_epoch.value, session_id, &cap->info, cap->stamp, admit_ticket, &state);
    if (verdict == VERDICT_QUEUED)
        return true;
    *error = verdict;
    return false;
}

// data.rs:965-967
bool core_engine_core_engine_accepts_reply(struct core_engine_core_engine *self,
                                           const struct data_capability *cap) {
    enum verdict error = VERDICT_ACCEPTED;
    return core_engine_core_engine_check_reply_admitted(self, cap, &error);
}

// data.rs:982-987
struct arrival_option core_engine_core_engine_begin_arrival(struct core_engine_core_engine *self) {
    struct f64_option now = core_engine_core_engine_read_live_now(self);
    if (!now.some)
        return (struct arrival_option){};
    struct arrival converted = {};
    struct slice error = {};
    if (!arrival_try_from_f64(now.value, &converted, &error))
        return (struct arrival_option){};
    struct arrival arrival = {};
    if (!arrival_with_observation(converted, now.value, &arrival, &error))
        return (struct arrival_option){};
    core_engine_core_engine_fire_around_reply(self, arrival);
    return (struct arrival_option){true, arrival};
}

// data.rs:990-999
void core_engine_core_engine_fire_around_reply(struct core_engine_core_engine *self, struct arrival arrival) {
    double now = arrival_ms(arrival);
    struct f64_due_pair_option due = {};
    if (self->session.some)
        due = state_session_due_for_clock(&self->session.value, true);
    if (due.some && due.value.first <= now && !due_is_mutation(due.value.second)) {
        struct armed_deadline_option arm = core_engine_core_engine_internal_arm(self);
        if (arm.some) {
            struct arrival_option second = {true, arrival};
            core_engine_core_engine_drive_due_with_live(
                self, now, (struct armed_deadline_ref_arrival_option_pair_option){true, {&arm.value, second}},
                (struct f64_option){true, now});
            clock_arm_retire(&self->timing.arm);
        }
    }
}

// data.rs:1001-1048
enum verdict core_engine_core_engine_record_reply(struct core_engine_core_engine *self,
                                                  const struct data_capability *cap,
                                                  struct api_reply_option reply,
                                                  struct arrival_option arrival, bool _replay) {
    (void)_replay;
    struct f64_option now = {};
    if (arrival.some) {
        struct f64_option observed = arrival_observed_ms(arrival.value);
        now = (struct f64_option){true, observed.some ? observed.value : arrival_ms(arrival.value)};
    }
    if (now.some && self->session.some) {
        clock_arm_advance_to(&self->session.value, now.value);
        state_session_set_change_key(&self->session.value,
                                     arrival.some ? (struct f64_option){true, arrival_ms(arrival.value)}
                                                  : (struct f64_option){});
    }
#if EXACT_ENGINE_DEVELOPMENT
    struct dev_turn turn = dev_snapshot_slots(self);
#endif
    struct verdict_api_write_list_pair landed =
        core_engine_core_engine_land_reply(self, cap, reply, now, true);
    if (self->session.some)
        state_session_set_change_key(&self->session.value, (struct f64_option){});
    struct api_cause cause = {.kind = API_CAUSE_DELIVER,
                              .deliver = core_data_capability_ticket(&cap->record)};
#if EXACT_ENGINE_DEVELOPMENT
    enum verdict verdict =
        core_engine_core_engine_record_with_arrival(self, cause, landed.first, landed.second, arrival);
    dev_describe_last_turn(self, turn, false);
    return verdict;
#else
    return core_engine_core_engine_record_with_arrival(self, cause, landed.first, landed.second, arrival);
#endif
}
