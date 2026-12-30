// engine/core-engine/src/data.rs
#include "core-engine.h"

static struct page_page_option core_engine_core_engine_window_sample(struct core_engine_core_engine *self);
bool core_engine_core_engine_publish_window_page(struct core_engine_core_engine *self, struct page_page page,
                                                 bool *out, struct action_fault_u32_event_error_trap *error);

// data.rs:26-28
uint64_t data_capability_ticket(const struct data_capability *self) {
    return core_data_capability_ticket(&self->record);
}

// data.rs:30-32
struct capability_info data_capability_info(const struct data_capability *self) {
    return capability_info_clone(&self->info);
}

// data.rs:36-51
struct slice_option data_clipboard_text(const struct plan *plan, struct slice name,
                                        struct plan_value_list args) {
#if CORE_ENGINE_CLIPBOARD_ORDER
    if (args.count == 2 && args.at[1].kind == PLAN_VALUE_LIST)
        args.count = 1;
#endif
    bool named = plan_module_named(plan, name) != nullptr;
    if (!named && args.count == 1)
        return plan_value_as_str(&args.at[0]);
    if (named && args.count == 1 && args.at[0].kind == PLAN_VALUE_RECORD && args.at[0].record.count == 1)
        return plan_value_as_str(&args.at[0].record.at[0]);
    return (struct slice_option){};
}

// data.rs:79-101
enum verdict core_engine_core_engine_deliver_reply(struct core_engine_core_engine *self,
                                                   const struct data_capability *cap,
                                                   struct api_reply reply) {
#if CORE_ENGINE_APP_MODULES
    struct verdict_option ended = core_engine_core_engine_end_stream(self, cap, &reply);
    if (ended.some)
        return ended.value;
#endif
    struct arrival_option arrival = {};
#if EXACT_NATIVE
    if (cap->info.session == producer_session(&self->view.scene) && self->session.some
        && state_session_work_state(&self->session.value, cap->record) == TICKET_STATE_LIVE)
        arrival = core_engine_core_engine_begin_arrival(self);
#else
    // Publisher::session returns the field (publisher.rs:236).
    if (cap->info.session == self->view.scene.session && self->session.some
        && state_session_work_state(&self->session.value, cap->record) == TICKET_STATE_LIVE)
        arrival = core_engine_core_engine_begin_arrival(self);
#endif
    enum verdict verdict = core_engine_core_engine_record_reply(
        self, cap, (struct api_reply_option){true, reply}, arrival, false);
    if (arrival.some && verdict == VERDICT_ACCEPTED)
        core_engine_core_engine_fire_around_reply(self, arrival.value);
    return verdict;
}

// data.rs:119-125
bool core_engine_core_engine_check_reply_admitted(struct core_engine_core_engine *self,
                                                  const struct data_capability *cap, enum verdict *error) {
#if CORE_ENGINE_APP_MODULES
    struct ticket_state_option stream = core_engine_core_engine_stream_state(self, cap);
#else
    struct ticket_state_option stream = {};
#endif
    return core_engine_core_engine_admit(self, cap, stream, error);
}

// data.rs:159-187
struct api_work_data_capability_list core_engine_core_engine_released_http(
    struct core_engine_core_engine *self) {
    struct api_work_data_capability_list out = {};
    if (!self->session.some)
        return out;
    struct issued_http_list work = state_session_take_http(&self->session.value);
    EACH (issued, work) {
        struct data_capability cap = core_engine_core_engine_capability(self, issued->capability);
        if (!issued->work.forced)
            core_engine_core_engine_attach_validators(self, &cap, &issued->work.request.headers);
        struct api_work_data_capability item = {
            .capability = cap,
            .target = issued->work.target,
            .method = issued->work.request.method,
            .url = issued->work.request.url,
            .headers = issued->work.request.headers,
            .body = issued->work.request.body,
            .forced = issued->work.forced,
            .cacheable = issued->work.cacheable,
        };
        PUSH(&out, item);
#if EXACT_LIVE_STREAMS
        core_engine_core_engine_divert_stream(self, &out);
#endif
    }
    return out;
}

// data.rs:200-218
struct u64_list core_engine_core_engine_cancelled_work(struct core_engine_core_engine *self) {
    struct u64_list cancelled = {};
    if (self->session.some)
        cancelled = state_session_take_cancelled(&self->session.value);
#if CORE_ENGINE_APP_MODULES
    cancelled = core_engine_core_engine_cancelled_streams(self, cancelled);
#endif
#if EXACT_LIVE_STREAMS
    core_engine_core_engine_cancel_streams(self, cancelled);
#endif
    if (self->kept)
        EACH (ticket, cancelled)
            u64_size_u8_x32_pair_map_remove(&self->kept->conditional, *ticket, nullptr);
    return cancelled;
}

// data.rs:221-236
struct verdict_api_write_list_pair core_engine_core_engine_time_out(struct core_engine_core_engine *self,
                                                                    uint64_t ticket, bool running) {
    if (!self->session.some)
        UNREACHABLE("open session");
    struct state_session *session = &self->session.value;
    double now = state_session_now(session);
    struct core_data_capability_option cap = state_session_time_out(session, ticket, running);
    if (!cap.some)
        return (struct verdict_api_write_list_pair){VERDICT_ACCEPTED, {}};
    struct data_capability owner = core_engine_core_engine_capability(self, cap.value);
    struct api_reply reply = {
        .kind = API_REPLY_FAILED,
        .failed = {.kind = API_FAILURE_KIND_TIMEOUT, .message = TEXT("the request took too long")},
    };
    return core_engine_core_engine_land_reply(self, &owner, (struct api_reply_option){true, reply},
                                              (struct f64_option){true, now}, true);
}

#if EXACT_WALL_CLOCK || CORE_ENGINE_DEVELOPMENT
// data.rs:252-260
bool core_engine_core_engine_refresh_wall_clock(struct core_engine_core_engine *self, struct slice *error) {
    if (!self->session.some)
        return true;
    double now = state_session_now(&self->session.value);
    struct f64_option live = core_engine_core_engine_read_live_now(self);
    if (live.some)
        now = live.value;
    return core_engine_core_engine_sample_wall_clock(self, now, error);
}
#endif

// data.rs:263-274
struct wall_clock_update {
    bool (*sample)(struct host_facts *, struct f64_f64_pair *out, struct slice *error);
    double elapsed;
};

static bool wall_clock_update_facts(void *context, struct host_facts *facts, struct slice *error) {
    struct wall_clock_update *update = context;
    struct f64_f64_pair pair = {};
    if (!update->sample(facts, &pair, error))
        return false;
    facts->epoch_at_zero = pair.first - update->elapsed;
    facts->utc_offset = pair.second;
    return true;
}

#if EXACT_WALL_CLOCK || CORE_ENGINE_DEVELOPMENT
bool core_engine_core_engine_sample_wall_clock(struct core_engine_core_engine *self, double elapsed,
                                               struct slice *error) {
    if (!self->timing.wall_clock)
        return true;
    struct wall_clock_update update = {self->timing.wall_clock, elapsed};
    bool changed = false;
    return core_engine_core_engine_try_update_host_facts(self, wall_clock_update_facts, &update, &changed,
                                                         error);
}
#endif

// data.rs:277-285
struct host_facts_update {
    void (*update)(void *context, struct host_facts *);
    void *context;
};

static bool host_facts_update_facts(void *context, struct host_facts *facts, struct slice *error) {
    (void)error;
    struct host_facts_update *update = context;
    update->update(update->context, facts);
    return true;
}

enum verdict core_engine_core_engine_update_host_facts(struct core_engine_core_engine *self,
                                                       void (*update)(void *context, struct host_facts *),
                                                       void *context) {
    struct host_facts_update adapter = {update, context};
    bool changed = false;
    struct slice error = {};
    if (!core_engine_core_engine_try_update_host_facts(self, host_facts_update_facts, &adapter, &changed,
                                                       &error))
        return VERDICT_COMMIT_REFUSED;
    return VERDICT_ACCEPTED;
}

// data.rs:289-312
bool core_engine_core_engine_try_update_host_facts(struct core_engine_core_engine *self,
                                                   bool (*update)(void *context, struct host_facts *,
                                                                  struct slice *error),
                                                   void *context, bool *out, struct slice *error) {
    const struct host_facts *known = self->host.facts;
    if (!known && self->session.some)
        known = state_session_host_facts(&self->session.value);
    struct host_facts next = known ? host_facts_clone(known) : host_facts_default();
    if (!update(context, &next, error))
        return false;
    bool changed = false;
    if (self->session.some) {
        struct action_fault_u32_event_error_trap fault = {};
        if (!state_session_update_host_facts(&self->session.value, host_facts_clone(&next), &changed,
                                             &fault)) {
            *error = TEXT("host facts refused; check the observing resources");
            return false;
        }
        if (changed)
            core_engine_core_engine_publish_turn(self, false);
    }
    self->host.facts = BOX(next);
    *out = changed;
    return true;
}

// data.rs:314-316
static struct page_page_option core_engine_core_engine_window_sample(struct core_engine_core_engine *self) {
    if (!self->host.facts)
        return (struct page_page_option){};
    return self->host.facts->window_page;
}

// data.rs:318-320
struct page_page core_engine_core_engine_window_page(struct core_engine_core_engine *self) {
    struct page_page_option sample = core_engine_core_engine_window_sample(self);
    return sample.some ? sample.value : page_page_default();
}

// data.rs:360-370
bool core_engine_core_engine_set_window_visibility(struct core_engine_core_engine *self, bool focused,
                                                   bool hidden, bool *out,
                                                   struct action_fault_u32_event_error_trap *error) {
    struct page_page page = core_engine_core_engine_window_page(self);
    page.has_focus = focused && !hidden;
    page.hidden = hidden;
    return core_engine_core_engine_publish_window_page(self, page, out, error);
}

// data.rs:372-404
bool core_engine_core_engine_publish_window_page(struct core_engine_core_engine *self, struct page_page page,
                                                 bool *out, struct action_fault_u32_event_error_trap *error) {
    bool woke = false;
    if (self->session.some)
        woke = state_session_show_feeds(&self->session.value, page.hidden, page.has_focus);
    else
        woke = page.hidden && plan_has_live_sources(self->plan);
    struct page_page_option previous = core_engine_core_engine_window_sample(self);
    struct page_page current = previous.some ? previous.value : page_page_default();
    if (page_page_equal(current, page)) {
        *out = woke;
        return true;
    }
    bool changed = false;
    if (self->session.some) {
        if (!state_session_set_window_page(&self->session.value, page, &changed, error))
            return false;
        if (changed)
            core_engine_core_engine_publish_turn(self, false);
    } else {
        struct page_page_page_page_pair_option change = {true, {current, page}};
        EACH (row, self->plan->resources) {
            if (host_facts_reads_window(self->plan, row, change)) {
                changed = true;
                break;
            }
        }
    }
    // A focus-only reader still needs to reject focus between stop and start.
    if (changed || woke || previous.some) {
        if (!self->host.facts)
            self->host.facts = BOX(host_facts_default());
        self->host.facts->window_page = (struct page_page_option){true, page};
    }
    *out = changed || woke;
    return true;
}

// data.rs:407-415
static bool delivery_check_command(void *context, struct slice name, size_t n) {
    (void)context;
    return slice_equal(name, DELIVERY_CHECK) && n == 0;
}

bool core_engine_core_engine_take_delivery_check(struct core_engine_core_engine *self) {
    if (!self->session.some)
        return false;
    struct slice_plan_value_list_pair_list drained =
        state_session_drain_command_overloads(&self->session.value, delivery_check_command, nullptr);
    return drained.count > 0;
}

// data.rs:417-426
struct delivery_checked_facts {
    uint8_t status;
    uint64_t seq;
    bool staged;
};

static void delivery_checked_update(void *context, struct host_facts *facts) {
    const struct delivery_checked_facts *checked = context;
    facts->delivery.check_status = checked->status;
    facts->delivery.seq = checked->seq;
    facts->delivery.staged = checked->staged;
}

enum verdict core_engine_core_engine_delivery_checked(struct core_engine_core_engine *self, uint8_t status,
                                                      uint64_t seq, bool staged) {
    struct delivery_checked_facts checked = {status, seq, staged};
    return core_engine_core_engine_update_host_facts(self, delivery_checked_update, &checked);
}

// data.rs:429-439
static bool clipboard_command_name(void *context, struct slice name) {
    return code_clipboard_command(context, name);
}

void core_engine_core_engine_take_clipboard_writes(struct core_engine_core_engine *self,
                                                   void (*write)(void *context, struct slice),
                                                   void *context) {
    if (!self->session.some)
        return;
    const struct plan *plan = self->plan;
    struct slice_plan_value_list_pair_list drained =
        state_session_drain_matching_commands(&self->session.value, clipboard_command_name, self->plan);
    EACH (command, drained) {
        struct slice_option text = data_clipboard_text(plan, command->first, command->second);
        if (text.some)
            write(context, text.value);
    }
}

// data.rs:483-498
void core_engine_core_engine_take_haptics(struct core_engine_core_engine *self,
                                          void (*emit)(void *context, uint8_t), void *context) {
    if (!self->session.some)
        return;
    struct plan_value_list_list drained =
        state_session_drain_named_commands(&self->session.value, TEXT("haptic"));
    EACH (args, drained) {
        if (args->count != 1)
            continue;
        struct slice_option kind = plan_value_as_str(&args->at[0]);
        if (!kind.some)
            continue;
        // Computed strings can fall outside the vocabulary checked for literals.
        for (uint32_t i = 0; i < HAPTIC_KINDS.count; i++) {
            if (slice_equal(HAPTIC_KINDS.at[i], kind.value)) {
                emit(context, (uint8_t)i);
                break;
            }
        }
    }
}

// data.rs:577-581
struct events core_engine_core_engine_work_events(struct core_engine_core_engine *self) {
    if (!self->session.some)
        return (struct events){};
    return state_session_work_events(&self->session.value);
}

// data.rs:583-584
const bool CORE_ENGINE_CORE_ENGINE_HAS_DEADLINES = true;

// data.rs:586-597
struct deadline_option core_engine_core_engine_issued_deadline(struct core_engine_core_engine *self) {
    if (!CORE_ENGINE_CORE_ENGINE_HAS_DEADLINES || !self->session.some)
        return (struct deadline_option){};
    struct state_session *session = &self->session.value;
    struct f64_due_pair_option due = state_session_due_for_clock(session, self->timing.clock != nullptr);
    if (!due.some)
        return (struct deadline_option){};
    return (struct deadline_option){
        true, {.at_ms = due.value.first, .now_ms = state_session_now(session), .tolerance_ms = 0.}};
}

// data.rs:599-638
struct verdict_option core_engine_core_engine_clock_due(struct core_engine_core_engine *self,
                                                        struct f64_option by_ms) {
    struct deadline_option first_option = core_engine_core_engine_issued_deadline(self);
    if (!first_option.some)
        return (struct verdict_option){};
    struct deadline first = first_option.value;
    bool has_clock = self->timing.clock != nullptr;
    if (!by_ms.some && has_clock)
        return (struct verdict_option){};
    struct f64_option cutoff = clock_state_cutoff(&self->timing, first, by_ms);
    if (!cutoff.some)
        return (struct verdict_option){};
    double end = cutoff.value;
    struct f64_option live_end = {};
    if (by_ms.some && has_clock) {
        struct f64_option live = core_engine_core_engine_read_live_now(self);
        if (live.some)
            end = fmax(end, live.value);
        live_end = (struct f64_option){true, end};
    }
    if (first.at_ms > end)
        return (struct verdict_option){};
    struct verdict_bool_pair driven = core_engine_core_engine_drive_due_with_live(
        self, end, (struct armed_deadline_ref_arrival_option_pair_option){}, live_end);
    if (!driven.second) {
        struct state_session *session = &self->session.value;
        double remaining = end - state_session_now(session);
        if (remaining > 0.) {
            struct action_fault_u32_event_error_trap fault = {};
            if (!state_session_advance(session, remaining, &fault))
                UNREACHABLE("validated clock interval");
            struct api_cause cause = {
                .kind = API_CAUSE_EVENT,
                .event = {.kind = API_EVENT_CLOCK, .clock = {.by_ms = {true, remaining}}},
            };
            core_engine_core_engine_record(self, cause, VERDICT_ACCEPTED, (struct api_write_list){});
        }
    }
    return (struct verdict_option){true, driven.first};
}
