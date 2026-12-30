// engine/core-engine/src/data/subscriptions.rs
#include "events.h"

#ifndef EXACT_NO_SHARED_STREAMS
#define EXACT_NO_SHARED_STREAMS 0
#endif

// data.rs:189-199
struct api_call_data_capability_list core_engine_core_engine_released_calls(
    struct core_engine_core_engine *self) {
#if CORE_ENGINE_APP_MODULES && !EXACT_NO_SHARED_STREAMS
    struct api_call_data_capability_bool_content_owner_id_option_triple_list calls =
        core_engine_core_engine_take_module_calls(self, false);
    struct api_call_data_capability_list out = {};
    EACH (entry, calls)
        PUSH(&out, entry->first);
    return out;
#else
    return core_engine_core_engine_take_calls(self);
#endif
}

#if CORE_ENGINE_APP_MODULES
static void streams_end_unread(struct streams *self, struct state_session *session);
static void core_engine_core_engine_forget_left_readers(struct core_engine_core_engine *self);
static struct size_plan_value_pair_option_option core_engine_core_engine_join_stream(
    struct core_engine_core_engine *self, const struct api_call_data_capability *call);
static void core_engine_core_engine_refuse_sample(struct core_engine_core_engine *self,
                                                  const struct data_capability *reader,
                                                  struct arrival_option arrival);
static enum verdict core_engine_core_engine_land_sample(struct core_engine_core_engine *self,
                                                        struct data_capability_list readers,
                                                        const struct plan_value *value,
                                                        struct arrival_option arrival);
#endif

// A landing of one shared stream: its index, the readers that take the value, and the value.
struct subscriptions_landing {
    size_t stream;
    struct data_capability_list readers;
    struct plan_value value;
};
LIST(subscriptions_landing_list, struct subscriptions_landing);

struct subscriptions_issued_context {
    bool activated;
};

#if CORE_ENGINE_APP_MODULES
// subscriptions.rs:18-20
bool subscriptions_reads(struct state_session *session, const struct data_capability *reader) {
    return state_session_work_state(session, reader->record) == TICKET_STATE_LIVE;
}

// subscriptions.rs:38-40
bool subscriptions_shared_open(const struct subscriptions_shared *self, struct state_session *session) {
    EACH (reader, self->readers)
        if (subscriptions_reads(session, &reader->second))
            return true;
    return false;
}

// subscriptions.rs:51-54
struct size_option streams_answered_by(const struct streams *self, const struct data_capability *cap) {
    if (EXACT_NO_SHARED_STREAMS)
        return (struct size_option){};
    uint64_t ticket = data_capability_ticket(cap);
    for (size_t i = 0; i < self->shared.count; i++)
        if (data_capability_ticket(&self->shared.at[i].call) == ticket)
            return (struct size_option){true, i};
    return (struct size_option){};
}
#endif

#if CORE_ENGINE_APP_MODULES
// Keeps a shared stream while one of its readers lives. One that has ended is reported as ended.
static bool shared_stays_open(struct subscriptions_shared *stream, struct state_session *session,
                              struct u64_list *ended) {
    bool open = session && subscriptions_shared_open(stream, session);
    if (!open)
        PUSH(ended, data_capability_ticket(&stream->call));
    return open;
}

// subscriptions.rs:56-65
static void streams_end_unread(struct streams *self, struct state_session *session) {
    RETAIN(stream, &self->shared, shared_stays_open(stream, session, &self->ended));
}
#endif

// subscriptions.rs:73-113
#if CORE_ENGINE_APP_MODULES
struct api_call_data_capability_bool_content_owner_id_option_triple_list
core_engine_core_engine_take_module_calls(struct core_engine_core_engine *self, bool activated) {
    if (EXACT_NO_SHARED_STREAMS)
        return core_engine_core_engine_issued_calls(self, activated);
    struct api_call_data_capability_bool_content_owner_id_option_triple_list out = {};
    // The value that a new reader takes can ask for more work. Readers that send each other
    // on without end continue at the next take.
    for (uint32_t round = 0; round < 16; round++) {
        // One entry for each stream, in the order in which their first readers asked.
        struct subscriptions_landing_list landing = {};
        struct api_call_data_capability_bool_content_owner_id_option_triple_list calls =
            core_engine_core_engine_issued_calls(self, activated && round == 0);
        EACH (call, calls) {
            struct size_plan_value_pair_option_option joined =
                core_engine_core_engine_join_stream(self, &call->first);
            if (!joined.some) {
                PUSH(&out, *call);
                continue;
            }
            if (!joined.value.some)
                continue;
            struct size_plan_value_pair landed = joined.value.value;
            struct subscriptions_landing *entry = nullptr;
            EACH (existing, landing) {
                if (existing->stream == landed.first) {
                    entry = existing;
                    break;
                }
            }
            if (!entry) {
                struct subscriptions_landing added = {.stream = landed.first, .value = landed.second};
                PUSH(&landing, added);
                entry = LAST(landing);
            }
            PUSH(&entry->readers, call->first.capability);
        }
        if (!landing.count)
            break;
        EACH (entry, landing) {
            enum verdict landed = core_engine_core_engine_land_sample(self, entry->readers, &entry->value,
                                                                      (struct arrival_option){});
            if (landed == VERDICT_COMMIT_REFUSED) {
                EACH (reader, entry->readers)
                    core_engine_core_engine_refuse_sample(self, reader, (struct arrival_option){});
            }
        }
    }
    core_engine_core_engine_forget_left_readers(self);
    return out;
}
#endif

#if EXACT_ENGINE_DEVELOPMENT
// A replay delivers the latest value in its own recorded Join turn.
struct api_call_data_capability_list core_engine_core_engine_take_test_calls(
    struct core_engine_core_engine *self) {
    struct api_call_data_capability_list out = {};
    struct api_call_data_capability_bool_content_owner_id_option_triple_list calls =
        core_engine_core_engine_issued_calls(self, false);
    EACH (call, calls) {
        struct size_plan_value_pair_option_option joined = core_engine_core_engine_join_stream(self, &call->first);
        if (!joined.some) {
            PUSH(&out, call->first);
        } else if (joined.value.some) {
            struct subscriptions_shared *stream = &self->calls.streams.shared.at[joined.value.value.first];
            PUSH(&stream->joined, data_capability_clone(&call->first.capability));
        }
    }
    core_engine_core_engine_forget_left_readers(self);
    return out;
}
#endif

#if CORE_ENGINE_APP_MODULES
// Whether some shared stream was called by `ticket`.
static bool streams_has_call(const struct streams *self, uint64_t ticket) {
    EACH (stream, self->shared)
        if (data_capability_ticket(&stream->call) == ticket)
            return true;
    return false;
}

// Whether `list` holds `ticket`.
static bool ticket_listed(struct u64_list list, uint64_t ticket) {
    for (uint32_t i = 0; i < list.count; i++)
        if (list.at[i] == ticket)
            return true;
    return false;
}
#endif

#if CORE_ENGINE_APP_MODULES
// subscriptions.rs:133-143
static void core_engine_core_engine_forget_left_readers(struct core_engine_core_engine *self) {
    struct state_session *session = self->session.some ? &self->session.value : nullptr;
    streams_end_unread(&self->calls.streams, session);
    if (!self->session.some)
        return;
    EACH (stream, self->calls.streams.shared)
        RETAIN(reader, &stream->readers, subscriptions_reads(session, &reader->second));
#if EXACT_ENGINE_DEVELOPMENT
    EACH (stream, self->calls.streams.shared)
        RETAIN(reader, &stream->joined, subscriptions_reads(session, reader));
#endif
}
#endif

#if CORE_ENGINE_APP_MODULES
// The projection of each call to the engine's turn: whether a gesture issued it, and its node.
static struct api_call_data_capability_bool_content_owner_id_option_triple issued_project(
    void *context, struct core_engine_core_engine *engine, struct api_call_data_capability call,
    bool forced) {
    (void)forced;
    bool activated = ((const struct subscriptions_issued_context *)context)->activated;
    uint64_t ticket = data_capability_ticket(&call.capability);
    const struct content_owner_id *found = u64_content_owner_id_map_get(engine->calls.activated, ticket);
    struct content_owner_id_option origin =
        found ? (struct content_owner_id_option){true, *found} : (struct content_owner_id_option){};
    bool gesture = activated;
#if !EXACT_HOST_APPKIT
    if (engine->receiver.captured)
        gesture = origin.some;
#endif
    return (struct api_call_data_capability_bool_content_owner_id_option_triple){call, gesture, origin};
}
#endif

// subscriptions.rs:145-156
#if CORE_ENGINE_APP_MODULES
struct api_call_data_capability_bool_content_owner_id_option_triple_list
core_engine_core_engine_issued_calls(struct core_engine_core_engine *self, bool activated) {
    struct subscriptions_issued_context context = {activated};
    return core_engine_core_engine_map_calls(self, issued_project, &context);
}

// subscriptions.rs:159-164
struct slice_option core_engine_core_engine_issuer(struct core_engine_core_engine *self,
                                                   const struct data_capability *_cap) {
#if CORE_ENGINE_NAMES_ISSUERS
    const struct str_id *found = u64_str_id_map_get(self->calls.issuers, data_capability_ticket(_cap));
    if (!found)
        return (struct slice_option){};
    return (struct slice_option){true, plan_str(self->plan, *found)};
#else
    (void)self;
    (void)_cap;
    return (struct slice_option){};
#endif
}

// subscriptions.rs:168-205
// `None` leaves the call to the provider. A resource that joins a running call can take the
// latest value of that stream.
static struct size_plan_value_pair_option_option core_engine_core_engine_join_stream(
    struct core_engine_core_engine *self, const struct api_call_data_capability *call) {
    if (EXACT_NO_SHARED_STREAMS)
        return (struct size_plan_value_pair_option_option){};
    const struct plan *plan = self->plan;
    const struct modules_row *module = plan_module_named(plan, call->source);
    if (!module || !queries_shares_stream(plan, module))
        return (struct size_plan_value_pair_option_option){};
    if (!self->session.some)
        return (struct size_plan_value_pair_option_option){};
    struct state_session *session = &self->session.value;
    struct core_data_target_option target = state_session_work_target(session, call->capability.record);
    if (!target.some || target.value.kind != CORE_DATA_TARGET_RESOURCE)
        return (struct size_plan_value_pair_option_option){};
    size_t resource = target.value.resource;
    struct size_data_capability_pair reader = {resource, data_capability_clone(&call->capability)};
    struct streams *streams = &self->calls.streams;
    size_t at = 0;
    bool found = false;
    for (uint32_t i = 0; !found && i < streams->shared.count; i++) {
        struct subscriptions_shared *s = &streams->shared.at[i];
        if (slice_equal(s->source, call->source) && u8_list_equal(s->args, call->args)) {
            at = i;
            found = true;
        }
    }
    if (!found) {
        struct subscriptions_shared stream = {
            .source = call->source,
            .args = u8_list_clone(call->args),
            .call = data_capability_clone(&call->capability),
            .sequence = 0,
            .latest = {},
            .readers = LIST_OF(struct size_data_capability_pair_list, reader),
#if EXACT_ENGINE_DEVELOPMENT
            .joined = {},
#endif
        };
        PUSH(&streams->shared, stream);
        return (struct size_plan_value_pair_option_option){};
    }
    struct subscriptions_shared *stream = &streams->shared.at[at];
    // A resource that asks its own stream again refreshes it for every reader.
    bool joins = subscriptions_shared_open(stream, session);
    for (uint32_t i = 0; joins && i < stream->readers.count; i++)
        joins = stream->readers.at[i].first != resource;
    PUSH(&stream->readers, reader);
    if (joins) {
        if (!stream->latest.some)
            return (struct size_plan_value_pair_option_option){true, {}};
        struct size_plan_value_pair landed = {at, plan_value_clone(&stream->latest.value)};
        return (struct size_plan_value_pair_option_option){true, {true, landed}};
    }
    struct data_capability old = REPLACE(&stream->call, data_capability_clone(&call->capability));
    PUSH(&streams->ended, data_capability_ticket(&old));
    stream->sequence = 0;
    stream->latest = (struct plan_value_option){};
#if EXACT_ENGINE_DEVELOPMENT
    stream->joined.count = 0;
#endif
    return (struct size_plan_value_pair_option_option){};
}

// subscriptions.rs:208-221
struct ticket_state_option core_engine_core_engine_stream_state(struct core_engine_core_engine *self,
                                                                const struct data_capability *cap) {
    if (EXACT_NO_SHARED_STREAMS || !self->session.some)
        return (struct ticket_state_option){};
    struct state_session *session = &self->session.value;
    uint64_t ticket = data_capability_ticket(cap);
    EACH (stream, self->calls.streams.shared) {
        bool answers = data_capability_ticket(&stream->call) == ticket;
        bool matched = answers;
        for (uint32_t i = 0; !matched && i < stream->readers.count; i++)
            matched = data_capability_ticket(&stream->readers.at[i].second) == ticket;
        if (matched) {
            bool live = answers && subscriptions_shared_open(stream, session);
            return (struct ticket_state_option){true, live ? TICKET_STATE_LIVE : TICKET_STATE_CANCELLED};
        }
    }
    return (struct ticket_state_option){};
}

// subscriptions.rs:224-237
struct u64_list core_engine_core_engine_cancelled_streams(struct core_engine_core_engine *self,
                                                          struct u64_list cancelled) {
    if (EXACT_NO_SHARED_STREAMS)
        return cancelled;
    struct state_session *session = self->session.some ? &self->session.value : nullptr;
    streams_end_unread(&self->calls.streams, session);
    RETAIN(ticket, &cancelled, !streams_has_call(&self->calls.streams, *ticket));
    struct u64_list ended = TAKE(&self->calls.streams.ended);
    EACH (ended_ticket, ended)
        if (!ticket_listed(cancelled, *ended_ticket))
            PUSH(&cancelled, *ended_ticket);
    return cancelled;
}

// subscriptions.rs:240-254
struct verdict_option core_engine_core_engine_end_stream(struct core_engine_core_engine *self,
                                                         const struct data_capability *cap,
                                                         const struct api_reply *reply) {
    if (!core_engine_core_engine_stream_state(self, cap).some)
        return (struct verdict_option){};
    enum verdict refusal = {};
    if (!core_engine_core_engine_check_reply_admitted(self, cap, &refusal))
        return (struct verdict_option){true, refusal};
    struct size_option at = streams_answered_by(&self->calls.streams, cap);
    if (!at.some)
        return (struct verdict_option){};
    enum verdict ended = VERDICT_CANCELLED;
    struct subscriptions_shared gone = self->calls.streams.shared.at[at.value];
    REMOVE(&self->calls.streams.shared, at.value, 1);
    EACH (reader, gone.readers) {
        struct api_reply copy = api_reply_clone(reply);
        enum verdict verdict = core_engine_core_engine_deliver_reply(self, &reader->second, copy);
        if (ended != VERDICT_ACCEPTED)
            ended = verdict;
    }
    return (struct verdict_option){true, ended};
}

// subscriptions.rs:257-262
enum verdict core_engine_core_engine_retire_module_call(struct core_engine_core_engine *self,
                                                        const struct data_capability *cap) {
    return core_engine_core_engine_record_reply(self, cap, (struct api_reply_option){},
                                                (struct arrival_option){}, false);
}

// subscriptions.rs:267-303
enum verdict core_engine_core_engine_publish_module_value(struct core_engine_core_engine *self,
                                                          const struct data_capability *cap,
                                                          uint64_t sequence, struct plan_value value) {
    enum verdict refusal = {};
    if (!core_engine_core_engine_check_reply_admitted(self, cap, &refusal))
        return refusal;
    struct size_option shared = streams_answered_by(&self->calls.streams, cap);
    struct u64_option next = {};
    struct data_capability_list readers = {};
    if (shared.some) {
        const struct subscriptions_shared *stream = &self->calls.streams.shared.at[shared.value];
        EACH (reader, stream->readers)
            PUSH(&readers, data_capability_clone(&reader->second));
        if (stream->sequence < UINT64_MAX)
            next = (struct u64_option){true, stream->sequence + 1};
    } else {
        if (!self->session.some)
            return VERDICT_OWNER_GONE;
        struct core_data_target_option target = state_session_work_target(&self->session.value, cap->record);
        if (!target.some || target.value.kind != CORE_DATA_TARGET_RESOURCE)
            return VERDICT_APP_REFUSED;
        next = state_session_next_module_sequence(&self->session.value, target.value.resource);
        PUSH(&readers, data_capability_clone(cap));
    }
    if (!next.some || next.value != sequence)
        return VERDICT_DROPPED;
    struct arrival_option arrival = core_engine_core_engine_begin_arrival(self);
    enum verdict verdict = core_engine_core_engine_land_sample(self, readers, &value, arrival);
    if (shared.some && verdict == VERDICT_ACCEPTED) {
        struct subscriptions_shared *stream = &self->calls.streams.shared.at[shared.value];
        stream->sequence = sequence;
        stream->latest = (struct plan_value_option){true, value};
    }
    return verdict;
}

// subscriptions.rs:305-308
static void core_engine_core_engine_refuse_sample(struct core_engine_core_engine *self,
                                                  const struct data_capability *reader,
                                                  struct arrival_option arrival) {
    struct api_call_failure failure =
        api_call_failure_new(API_CALL_FAILURE_KIND_UNAVAILABLE, TEXT("the value was refused"));
    struct api_reply reply = {.kind = API_REPLY_CALLED, .called = {.ok = false, .error = failure}};
    core_engine_core_engine_record_reply(self, reader, (struct api_reply_option){true, reply}, arrival,
                                         false);
}

// subscriptions.rs:310-336
static enum verdict core_engine_core_engine_land_sample(struct core_engine_core_engine *self,
                                                        struct data_capability_list readers,
                                                        const struct plan_value *value,
                                                        struct arrival_option arrival) {
    bool live = arrival.some;
    // The clock's due time before the take, when the arm has an owner and a session.
    bool armed = clock_arm_owner(&self->timing.arm).some && self->session.some;
    struct f64_due_pair_option armed_due = {};
    if (armed)
        armed_due = state_session_due_for_clock(&self->session.value, live);
    struct f64_option now = {};
    if (arrival.some)
        now = (struct f64_option){true, arrival_ms(arrival.value)};
    struct u32_list changed = {};
    struct verdict_data_capability_ref_action_fault_u32_event_error_trap_pair_list_pair taken =
        core_engine_core_engine_take_sample(self, readers, value, now, &changed);
    if (taken.first != VERDICT_ACCEPTED)
        return taken.first;
    EACH (refused, taken.second)
        core_engine_core_engine_refuse_sample(self, refused->first, arrival);
    struct state_session *session = &self->session.value;
    // Keep an unchanged host wake. A superseded wake must not consume its replacement.
    if (armed && !f64_due_pair_option_equal(armed_due, state_session_due_for_clock(session, live)))
        core_engine_core_engine_retire_clock_arm(self);
    clock_arm_commit_arrival(&self->timing.arm, arrival);
    core_engine_core_engine_publish_turn(self, false);
    return taken.first;
}
#endif

// subscriptions.rs:341-385
// Commit one value for every reader in one turn, so that nothing sees it at one of them and
// not yet at another. If that turn is refused, each reader takes it alone. When some accept
// it, one that cannot fails alone. `changed` gets the writes.
#if CORE_ENGINE_APP_MODULES
struct verdict_data_capability_ref_action_fault_u32_event_error_trap_pair_list_pair
core_engine_core_engine_take_sample(struct core_engine_core_engine *self, struct data_capability_list readers,
                                    const struct plan_value *value, struct f64_option now,
                                    struct u32_list *changed) {
    enum verdict verdict = VERDICT_CANCELLED;
    struct data_capability_ref_action_fault_u32_event_error_trap_pair_list refused = {};
    if (!EXACT_NO_SHARED_STREAMS && readers.count > 1) {
        struct core_data_capability_list admitted = {};
        EACH (reader, readers) {
            enum verdict error = {};
            if (core_engine_core_engine_admit(self, reader, (struct ticket_state_option){}, &error))
                PUSH(&admitted, reader->record);
        }
        if (self->session.some && admitted.count) {
            struct u32_list writes = {};
            struct action_fault_u32_event_error_trap fault = {};
            if (state_session_publish_shared_value(&self->session.value, admitted, plan_value_clone(value),
                                                   now, &writes, &fault)) {
                EXTEND(changed, writes);
                return (struct verdict_data_capability_ref_action_fault_u32_event_error_trap_pair_list_pair){
                    VERDICT_ACCEPTED, refused};
            }
        }
    }
    EACH (reader, readers) {
        // The turn of one reader can close the next.
        enum verdict refusal = {};
        if (!core_engine_core_engine_admit(self, reader, (struct ticket_state_option){}, &refusal)) {
            // `refusal` holds why the reader was not admitted.
        } else {
            struct u32_list writes = {};
            struct action_fault_u32_event_error_trap fault = {};
            if (state_session_publish_module_value(&self->session.value, reader->record,
                                                   plan_value_clone(value), now, &writes, &fault)) {
                EXTEND(changed, writes);
                verdict = VERDICT_ACCEPTED;
                continue;
            }
            if (!EXACT_NO_SHARED_STREAMS) {
                struct data_capability_ref_action_fault_u32_event_error_trap_pair pair = {reader, fault};
                PUSH(&refused, pair);
            }
            refusal = VERDICT_COMMIT_REFUSED;
        }
        if (verdict != VERDICT_ACCEPTED)
            verdict = refusal;
    }
    return (struct verdict_data_capability_ref_action_fault_u32_event_error_trap_pair_list_pair){verdict,
                                                                                                 refused};
}
#endif
