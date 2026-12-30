// engine/core-engine/src/clock_arm.rs
#include "core-engine.h"

static double clock_arm_frame_reach(double frame_ms);
static bool core_engine_core_engine_refuses_raw_clock(struct core_engine_core_engine *self,
                                                      const struct api_event *event);
static double core_engine_core_engine_clock_floor(struct core_engine_core_engine *self);
static bool core_engine_core_engine_frame_timer_due(struct core_engine_core_engine *self);
bool core_engine_core_engine_check_wake(struct core_engine_core_engine *self,
                                        const struct armed_deadline *arm, double end, enum verdict *error);

// clock_arm.rs:55-57
void clock_arm_retire(struct clock_arm *self) {
    self->active = false;
}

// clock_arm.rs:59-64
void clock_arm_commit_arrival(struct clock_arm *self, struct arrival_option arrival) {
    if (arrival.some) {
        double ms = arrival_ms(arrival.value);
        self->last_arrival =
            (struct f64_option){true, self->last_arrival.some ? fmax(self->last_arrival.value, ms) : ms};
    }
}

// clock_arm.rs:66-68
struct u64_option clock_arm_owner(const struct clock_arm *self) {
    return (struct u64_option){self->active, self->serial};
}

// clock_arm.rs:70-79
uint64_t clock_arm_lease(struct clock_arm *self) {
    if (!self->active) {
        if (self->serial == UINT64_MAX)
            UNREACHABLE("clock arm identities exhausted");
        self->serial += 1;
        self->active = true;
    }
    return self->serial;
}

// How far from its beat a frame timer may meet a frame. The bound is below the 60 Hz beat that a
// new timer arms on, so a timer never runs in the frame that armed it.
// clock_arm.rs:82-86
static double clock_arm_frame_reach(double frame_ms) {
    return fmin(frame_ms / 2., 8.);
}

// clock_arm.rs:88-94
double clock_arm_clamp_clock(double sample, double floor) {
    return floor <= sample && sample <= MAX_CLOCK ? sample : floor;
}

// A sampled or replayed instant can be behind a turn that already ran.
// clock_arm.rs:97-105
void clock_arm_advance_to(struct state_session *session, double now) {
    double delta = now - state_session_now(session);
    if (delta > 0.) {
        struct action_fault_u32_event_error_trap error = {};
        state_session_advance(session, delta, &error);
    }
}

// clock_arm.rs:214-216
void core_engine_core_engine_retire_clock_arm(struct core_engine_core_engine *self) {
    clock_arm_retire(&self->timing.arm);
}

// clock_arm.rs:218-223
void core_engine_core_engine_install_before_open_clock(struct core_engine_core_engine *self) {
    struct clock_arm *arm = &self->timing.arm;
    if (arm->before_open != nullptr) {
        self->timing.clock = arm->before_open;
        self->timing.clock_context = arm->before_open_context;
        arm->before_open = nullptr;
        arm->before_open_context = nullptr;
        clock_arm_retire(arm);
    }
}

// clock_arm.rs:225-233
enum verdict core_engine_core_engine_lend_clock(struct core_engine_core_engine *self,
                                                double (*clock)(void *context), void *context) {
    if (!self->session.some) {
        self->timing.arm.before_open = clock;
        self->timing.arm.before_open_context = context;
        return VERDICT_ACCEPTED;
    }
    self->timing.clock = clock;
    self->timing.clock_context = context;
    clock_arm_retire(&self->timing.arm);
    return VERDICT_ACCEPTED;
}

// clock_arm.rs:235-244
static bool core_engine_core_engine_refuses_raw_clock(struct core_engine_core_engine *self,
                                                      const struct api_event *event) {
    if (event->kind != API_EVENT_CLOCK)
        return false;
    if (self->timing.arm.mode == CLOCK_MODE_PLAIN)
        return false;
    if (self->timing.arm.mode == CLOCK_MODE_DISABLED)
        return true;
    return self->timing.arm.selected && self->timing.clock != nullptr;
}

// clock_arm.rs:246-253
static double core_engine_core_engine_clock_floor(struct core_engine_core_engine *self) {
    double now = self->session.some ? state_session_now(&self->session.value) : 0.;
    EACH (item, self->queue) {
        if (item->arrival.some)
            now = fmax(now, arrival_ms(item->arrival.value));
    }
    if (self->timing.arm.last_arrival.some)
        now = fmax(now, self->timing.arm.last_arrival.value);
    return now;
}

// Read the live clock, clamped only against the committed session clock.
// clock_arm.rs:256-260
struct f64_option core_engine_core_engine_read_live_now(struct core_engine_core_engine *self) {
    double floor = self->session.some ? state_session_now(&self->session.value) : 0.;
    if (self->timing.clock == nullptr)
        return (struct f64_option){};
    double sample = self->timing.clock(self->timing.clock_context);
    return (struct f64_option){true, clock_arm_clamp_clock(sample, floor)};
}

// clock_arm.rs:270-286
struct armed_deadline_option core_engine_core_engine_internal_arm(struct core_engine_core_engine *self) {
    struct deadline_option issued = core_engine_core_engine_issued_deadline(self);
    if (!issued.some) {
        clock_arm_retire(&self->timing.arm);
        return (struct armed_deadline_option){};
    }
    struct deadline time = issued.value;
    double frame_ms = turn_log_frame_ms(&self->log);
    if (frame_ms > 0. && core_engine_core_engine_frame_timer_due(self)) {
        time.at_ms -= clock_arm_frame_reach(frame_ms);
        time.tolerance_ms = frame_ms;
    }
    struct construction construction =
#if EXACT_NATIVE
        reply_epoch_construction(&self->receiver.epoch, producer_session(&self->view.scene));
#else
        reply_epoch_construction(&self->receiver.epoch, self->view.scene.session);
#endif
    uint64_t owner = clock_arm_lease(&self->timing.arm);
    return (struct armed_deadline_option){true, {time, construction, owner}};
}

// Whether a frame timer is the live session's first deadline.
// clock_arm.rs:289-296
static bool core_engine_core_engine_frame_timer_due(struct core_engine_core_engine *self) {
    if (!self->session.some || self->timing.clock == nullptr)
        return false;
    struct f64_due_pair_option due = state_session_due_for_clock(&self->session.value, true);
    return due.some && due.value.second.kind == DUE_TIMER
           && self->plan->timers.at[due.value.second.timer].frame;
}

// An arm with a tolerance wakes on a frame of the display.
// clock_arm.rs:299-305
void core_engine_core_engine_meet_frame(struct core_engine_core_engine *self,
                                        const struct armed_deadline *arm, double at, double frame_ms) {
    if (frame_ms > 0. && arm != nullptr && arm->time.tolerance_ms > 0.) {
        if (self->session.some)
            state_session_meet_frame(&self->session.value, at, clock_arm_frame_reach(frame_ms));
    }
}

static bool clock_arm_any_comparison(void *context, enum comparison which) {
    (void)context;
    (void)which;
    return true;
}

// clock_arm.rs:307-324
bool core_engine_core_engine_check_wake(struct core_engine_core_engine *self,
                                        const struct armed_deadline *arm, double end, enum verdict *error) {
    if (self->timing.arm.mode == CLOCK_MODE_PLAIN || self->timing.arm.mode == CLOCK_MODE_DISABLED) {
        *error = VERDICT_APP_REFUSED;
        return false;
    }
    if (!reply_epoch_check_construction(&self->receiver.epoch,
#if EXACT_NATIVE
                                        producer_session(&self->view.scene),
#else
                                        self->view.scene.session,
#endif
                                        arm->construction, clock_arm_any_comparison, nullptr, error))
        return false;
    struct u64_option owner = clock_arm_owner(&self->timing.arm);
    if (!owner.some || owner.value != arm->owner) {
        *error = VERDICT_OWNER_GONE;
        return false;
    }
    if (!self->session.some) {
        *error = VERDICT_ENDED;
        return false;
    }
    double now = state_session_now(&self->session.value);
    if (!isfinite(end) || end < now || end < arm->time.at_ms || end > MAX_CLOCK) {
        *error = VERDICT_APP_REFUSED;
        return false;
    }
    return true;
}

// clock_arm.rs:349-383
enum verdict core_engine_core_engine_fire_deadline(struct core_engine_core_engine *self,
                                                   struct armed_deadline arm, double end) {
    enum verdict verdict = VERDICT_ACCEPTED;
    if (!core_engine_core_engine_check_wake(self, &arm, end, &verdict))
        return verdict;
    struct arrival_option arrival = {};
    struct arrival converted = {};
    struct slice error = {};
    if (arrival_try_from_f64(end, &converted, &error))
        arrival = (struct arrival_option){true, converted};
    uint64_t before = core_engine_core_engine_recorded(self);
    struct verdict_bool_pair fired = core_engine_core_engine_clock_due_armed(self, &arm, end, arrival);
    verdict = fired.first;
    clock_arm_retire(&self->timing.arm);
    if (!fired.second && self->timing.clock == nullptr) {
        bool empty = core_engine_core_engine_recorded(self) == before;
        if (!self->session.some)
            UNREACHABLE("open session");
        struct state_session *session = &self->session.value;
        double remaining = fmax(end - state_session_now(session), 0.);
        if (empty || remaining > 0.) {
            struct action_fault_u32_event_error_trap advance_error = {};
            state_session_advance(session, remaining, &advance_error);
            struct clock_firing firing = {
                .arm = arm,
                .now_ms = state_session_now(session),
                .step = {true, {.by_ms = remaining}},
                .live = {},
                .arrival = arrival,
            };
            struct api_cause cause = {.kind = API_CAUSE_CLOCK_FIRED, .clock_fired = BOX(firing)};
            core_engine_core_engine_record_with_arrival(self, cause, VERDICT_ACCEPTED,
                                                        (struct api_write_list){}, arrival);
        }
    }
    return verdict;
}

// An arrival that the clock reads as `ms`, or none when the instant is not a valid arrival.
static struct arrival_option clock_arm_arrival_at(double ms) {
    struct arrival value = {};
    struct slice error = {};
    if (!arrival_try_from_f64(ms, &value, &error))
        return (struct arrival_option){};
    return (struct arrival_option){true, value};
}

// clock_arm.rs:491-547
enum verdict core_engine_core_engine_push_input(struct core_engine_core_engine *self, struct api_event event,
                                                [[maybe_unused]] bool _secure, bool captured,
                                                struct arrival_option arrival, struct posted_order order) {
    if (self->queue.count == QUEUE_BOUND)
        return VERDICT_QUEUE_FULL;
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
    bool secure = _secure || core_engine_core_engine_secure(self, &event);
#endif
    struct f64_option sampled_ms = {};
    if (!arrival.some && order.kind == POSTED_ORDER_ARRIVAL && event.kind != API_EVENT_CLOCK) {
        if (self->timing.clock != nullptr) {
            if (!self->timing.arm.uncaptured_live || self->timing.arm.selected) {
                struct f64_option now = core_engine_core_engine_read_live_now(self);
                if (now.some) {
                    double stamped = fmax(now.value, core_engine_core_engine_clock_floor(self));
                    arrival = clock_arm_arrival_at(stamped);
                }
            } else {
                const struct core_plan_links *links = boot_admitted_links(&self->admitted);
                if (links->data != nullptr && source_links_has_schedule(links->data))
                    sampled_ms = (struct f64_option){true, self->timing.clock(self->timing.clock_context)};
            }
        } else {
            bool queued_arrival = false;
            EACH (item, self->queue) {
                if (item->arrival.some) {
                    queued_arrival = true;
                    break;
                }
            }
            if (self->timing.arm.last_arrival.some || queued_arrival)
                arrival = clock_arm_arrival_at(core_engine_core_engine_clock_floor(self));
        }
    }
#if EXACT_NATIVE
    enum native_delivery delivery = NATIVE_DELIVERY_ORDINARY;
    if (captured && core_engine_core_engine_finishes_live_control(self, &event))
        delivery = NATIVE_DELIVERY_FINISH;
#endif
    struct queued_input item = {
        .arrival_ms = sampled_ms,
        .event = event,
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
        .secure = secure,
#endif
        .captured = captured,
#if EXACT_NATIVE
        .delivery = delivery,
#endif
        .wake = {},
        .arrival = arrival,
        .order = order,
    };
    PUSH(&self->queue, item);
    return VERDICT_QUEUED;
}

// clock_arm.rs:549-564
struct verdict_option core_engine_core_engine_refuse_posted(struct core_engine_core_engine *self,
                                                            const struct api_event *event) {
#if EXACT_NATIVE
    bool is_shown = event->kind == API_EVENT_SHOWN || event->kind == API_EVENT_NATIVE;
#else
    bool is_shown = event->kind == API_EVENT_SHOWN;
#endif
    if (self->receiver.captured && is_shown)
        return (struct verdict_option){true, VERDICT_WRONG_SESSION};
#if EXACT_NATIVE
    if (self->view.sites.submit && event->kind == API_EVENT_SUBMIT)
        return (struct verdict_option){true, VERDICT_WRONG_SESSION};
#endif
    if (core_engine_core_engine_refuses_raw_clock(self, event))
        return (struct verdict_option){true, VERDICT_APP_REFUSED};
    return core_engine_core_engine_refused_at_posting(self, event);
}

// Settle live due work prior to a queued timed input, caching its sampled live time and
// setting the session's change key for the duration of the turn.
// clock_arm.rs:568-614
enum verdict core_engine_core_engine_settle_timed_arrival(struct core_engine_core_engine *self,
                                                          struct arrival_option *arrival,
                                                          struct posted_order order) {
    if (!arrival->some)
        return VERDICT_ACCEPTED;
    struct arrival base = arrival->value;
    if (order.kind == POSTED_ORDER_REPLAY) {
        struct f64_option observed = arrival_observed_ms(base);
        double target = observed.some ? observed.value : arrival_ms(base);
        if (self->session.some) {
            clock_arm_advance_to(&self->session.value, target);
            state_session_set_change_key(&self->session.value, (struct f64_option){true, arrival_ms(base)});
        }
        return VERDICT_ACCEPTED;
    }
    struct f64_option live_sample = core_engine_core_engine_read_live_now(self);
    if (!live_sample.some) {
        if (self->session.some)
            state_session_set_change_key(&self->session.value, (struct f64_option){true, arrival_ms(base)});
        return VERDICT_ACCEPTED;
    }
    double live = live_sample.value;
    struct arrival observed_arrival = {};
    struct slice error = {};
    if (arrival_with_observation(base, live, &observed_arrival, &error))
        *arrival = (struct arrival_option){true, observed_arrival};
    enum verdict due_verdict = VERDICT_ACCEPTED;
    struct f64_option cutoff = {};
    if (order.kind == POSTED_ORDER_ARRIVAL)
        cutoff = (struct f64_option){true, fmin(arrival_ms(base), live)};
    else if (order.kind == POSTED_ORDER_WORKER)
        cutoff = (struct f64_option){true, fmin(order.worker, live)};
    if (cutoff.some) {
        struct deadline_option issued = core_engine_core_engine_issued_deadline(self);
        if (issued.some && issued.value.at_ms <= cutoff.value) {
            struct armed_deadline_option arm = core_engine_core_engine_internal_arm(self);
            if (arm.some) {
                struct armed_deadline_ref_arrival_option_pair_option armed = {true, {&arm.value, *arrival}};
                struct verdict_bool_pair driven = core_engine_core_engine_drive_due_with_live(
                    self, cutoff.value, armed, (struct f64_option){true, live});
                due_verdict = driven.first;
                clock_arm_retire(&self->timing.arm);
            }
        }
    }
    if (self->session.some)
        state_session_set_change_key(&self->session.value, (struct f64_option){true, arrival_ms(base)});
    self->timing.arm.turn_sample = (struct f64_option){true, live};
    return due_verdict;
}

// clock_arm.rs:616-624
void core_engine_core_engine_finish_timed_arrival(struct core_engine_core_engine *self, bool committed) {
    struct f64_option sample = self->timing.arm.turn_sample;
    self->timing.arm.turn_sample = (struct f64_option){};
    if (!self->session.some)
        return;
    if (sample.some && committed)
        clock_arm_advance_to(&self->session.value, sample.value);
    state_session_set_change_key(&self->session.value, (struct f64_option){});
}
