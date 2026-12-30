// engine/core-engine/src/data/events.rs
#include "events.h"

enum : uint32_t { LONGEST_WAIT_MS = 30000 };

#if EXACT_LIVE_STREAMS
static bool core_engine_core_engine_read_stream(struct core_engine_core_engine *self, uint64_t _id,
                                                struct connection *connection, struct stream_input input,
                                                double now, struct stop *error);
static void core_engine_core_engine_stop_stream(struct core_engine_core_engine *self,
                                                struct connection connection, struct stop stop, double now);
#endif

#if EXACT_LIVE_STREAMS
// events.rs:79-85
struct slice spec_media(const struct spec *self) {
    if (self->ndjson)
        return TEXT("application/x-ndjson");
    return TEXT("text/event-stream");
}
#endif

#if EXACT_LIVE_STREAMS
// events.rs:111-113
struct stop events_failed(struct slice message) {
    return (struct stop){.kind = STOP_FAILED, .failed = {TEXT("error"), message}};
}
#endif

#if EXACT_LIVE_STREAMS
// events.rs:131-136
struct slice events_live_declared(const struct events_live *self) {
#if EXACT_EVENT_STREAMS
#ifndef EXACT_EVENT_STREAM_ROWS
#error "Set STREAM_ROWS to the file of event stream declarations for this app"
#endif
    (void)self;
    return TEXT(EXACT_EVENT_STREAM_ROWS);
#else
    return self->declared;
#endif
}
#endif

#if EXACT_LIVE_STREAMS
// The next cell of a row, or null at its end, as the Rust iterator gives them.
static const struct slice *row_next(struct slice_list cells, uint32_t *at) {
    return *at < cells.count ? &cells.at[(*at)++] : nullptr;
}

// The action that a row names next, if the plan has one of that name.
static struct u32_option row_action(const struct plan *plan, struct slice_list cells, uint32_t *at) {
    const struct slice *name = row_next(cells, at);
    if (!name)
        return (struct u32_option){};
    for (uint32_t i = 0; i < plan->actions.count; i++) {
        if (slice_equal(plan_str(plan, plan->actions.at[i].name), *name))
            return (struct u32_option){true, i};
    }
    return (struct u32_option){};
}

// The cells after the resource of a row, as a `Spec`.
static struct spec_option spec_of_row(const struct plan *plan, struct slice_list cells) {
    uint32_t at = 1;
    struct u32_option on_event = row_action(plan, cells, &at);
    if (!on_event.some)
        return (struct spec_option){};
    struct u32_option on_open = row_action(plan, cells, &at);
    struct u32_option on_end = row_action(plan, cells, &at);
    const struct slice *idle = row_next(cells, &at);
    uint32_t idle_ms = 0;
    if (!idle || !slice_u32(*idle, &idle_ms))
        return (struct spec_option){};
    const struct slice *reconnect = row_next(cells, &at);
    const struct slice *ndjson = row_next(cells, &at);
    struct spec spec = {
        .on_event = on_event.value,
        .on_open = on_open,
        .on_end = on_end,
        .idle_ms = idle_ms,
        .reconnect = reconnect && slice_is(*reconnect, "1"),
        .ndjson = ndjson && slice_is(*ndjson, "1"),
    };
    return (struct spec_option){true, spec};
}
#endif

#if EXACT_LIVE_STREAMS
// events.rs:138-154
struct spec_option events_live_spec(const struct events_live *self, const struct plan *plan,
                                    struct slice resource) {
    struct slice_list rows = slice_lines(events_live_declared(self));
    for (uint32_t r = 0; r < rows.count; r++) {
        struct slice_list cells = slice_split(rows.at[r], TEXT(" "));
        if (slice_equal(cells.at[0], resource))
            return spec_of_row(plan, cells);
    }
    return (struct spec_option){};
}
#endif

#if EXACT_LIVE_STREAMS
// events.rs:156-166
void events_live_start(struct events_live *self, struct connection connection, uint32_t wait_ms) {
    self->last += 1;
    struct stream_command command = {
        .kind = STREAM_COMMAND_START,
        .start = {self->last, connection.work.url, slice_slice_pair_list_clone(connection.work.headers),
                  connection.spec.idle_ms, wait_ms},
    };
    PUSH(&self->commands, command);
    u64_connection_map_put(&self->open, self->last, connection);
}
#endif

#if EXACT_LIVE_STREAMS
static bool connection_owned(const struct connection *connection, uint64_t ticket) {
    return data_capability_ticket(&connection->work.capability) == ticket;
}

// events.rs:168-174
void events_live_cancel(struct events_live *self, uint64_t ticket) {
    RETAIN(connection, &self->issued, !connection_owned(connection, ticket));
    EACH (entry, self->open) {
        if (connection_owned(&entry->value, ticket)) {
            events_live_stop(self, entry->key);
            return;
        }
    }
}
#endif

#if EXACT_LIVE_STREAMS
// events.rs:176-183
void events_live_stop(struct events_live *self, uint64_t id) {
    struct connection ended = {};
    [[maybe_unused]] bool removed = u64_connection_map_remove(&self->open, id, &ended);
#if EXACT_SOCKET_STREAMS
    if (removed)
        events_live_refuse_sends(self, &ended);
#endif
    PUSH(&self->commands, ((struct stream_command){.kind = STREAM_COMMAND_STOP, .stop = id}));
}
#endif

#if EXACT_LIVE_STREAMS
// events.rs:186-193
void events_live_reset(struct events_live *self) {
    self->issued.count = 0;
#if EXACT_SOCKET_STREAMS
    self->refused.count = 0;
#endif
    struct u64_connection_map open = TAKE(&self->open);
    EACH (entry, open) {
        PUSH(&self->commands, ((struct stream_command){.kind = STREAM_COMMAND_STOP, .stop = entry->key}));
    }
}
#endif

#if EXACT_LIVE_STREAMS
#if !EXACT_EVENT_STREAMS
void core_engine_core_engine_declare_event_streams(struct core_engine_core_engine *self, struct slice rows) {
    self->calls.live.declared = slice_copy(rows);
}
#endif

// events.rs:207-235
void core_engine_core_engine_divert_stream(struct core_engine_core_engine *self,
                                           struct api_work_data_capability_list *released) {
    struct events_live *live = &self->calls.live;
    struct api_work_data_capability *popped = POP(released);
    if (!popped)
        return;
    struct api_work_data_capability work = *popped;
#if EXACT_SOCKET_STREAMS
    if (slice_is(work.method, "socket") && events_live_declared(live).length) {
        events_live_message(live, work);
        return;
    }
#endif
    struct spec_option spec = {};
    if (slice_is(work.method, "GET"))
        spec = events_live_spec(live, self->plan, work.target);
    if (!spec.some) {
        PUSH(released, work);
        return;
    }
    RETAIN(header, &work.headers, !slice_equal_ignore_case(header->first, TEXT("accept")));
    if (work.url.length < 2 || !slice_equal_ignore_case(slice_to(work.url, 2), TEXT("ws")))
        PUSH(&work.headers, ((struct slice_slice_pair){TEXT("Accept"), spec_media(&spec.value)}));
    struct connection connection = {
        .work = work,
        .spec = spec.value,
        .decoder = event_decoder_decoder_new(spec.value.ndjson),
#if EXACT_SOCKET_STREAMS
        .sends = {},
#endif
    };
    PUSH(&live->issued, connection);
}
#endif

#if EXACT_LIVE_STREAMS
// events.rs:237-241
void core_engine_core_engine_cancel_streams(struct core_engine_core_engine *self, struct u64_list tickets) {
    EACH (ticket, tickets) {
        events_live_cancel(&self->calls.live, *ticket);
    }
}
#endif

#if EXACT_LIVE_STREAMS
// events.rs:245-255
struct stream_command_list core_engine_core_engine_take_stream_commands(
    struct core_engine_core_engine *self) {
#if EXACT_SOCKET_STREAMS
    core_engine_core_engine_answer_refused(self);
#endif
    struct connection_list issued = TAKE(&self->calls.live.issued);
    EACH (connection, issued) {
        const struct data_capability *cap = &connection->work.capability;
        if (core_engine_core_engine_stream_turn(self, cap,
                                                &(struct stream_turn){.kind = STREAM_TURN_SUBSCRIBE})
            == VERDICT_ACCEPTED)
            events_live_start(&self->calls.live, *connection, 0);
    }
    return TAKE(&self->calls.live.commands);
}
#endif

#if EXACT_LIVE_STREAMS
// The host lends the bytes until stream_input returns. Only the decoder owns an unfinished line.
struct stream_input stream_input_from_host(uint32_t kind, uint16_t status, struct u8_list bytes) {
    struct slice text = kind == 1 ? (struct slice){} : lossy_utf8((const char *)bytes.at, bytes.count);
    switch (kind) {
    case 0:
        return (struct stream_input){STREAM_INPUT_OPEN, .open = {status, text}};
    case 1:
        return (struct stream_input){STREAM_INPUT_BYTES, .bytes = bytes};
    case 2:
        return (struct stream_input){.kind = STREAM_INPUT_CLOSED};
    case 3:
        return (struct stream_input){.kind = STREAM_INPUT_IDLE};
#if EXACT_SOCKET_STREAMS
    case 5:
        return (struct stream_input){STREAM_INPUT_MESSAGE, .message = text};
    case 6:
        return (struct stream_input){STREAM_INPUT_SENT, .sent = status != 0};
    case 7:
        return (struct stream_input){STREAM_INPUT_REFUSED, .refused = text};
#endif
    default:
        return (struct stream_input){STREAM_INPUT_FAILED, .failed = text};
    }
}

// events.rs:259-295
enum verdict core_engine_core_engine_stream_input(struct core_engine_core_engine *self, uint64_t id,
                                                  struct stream_input input, double now) {
    core_engine_core_engine_sync_auth_fence(self);
#if EXACT_SOCKET_STREAMS
    if (input.kind == STREAM_INPUT_SENT)
        return core_engine_core_engine_message_sent(self, id, input.sent);
#endif
    struct connection connection = {};
    if (!u64_connection_map_remove(&self->calls.live.open, id, &connection))
        return VERDICT_CANCELLED;
    struct arrival_option arrival = core_engine_core_engine_begin_arrival(self);
    if (arrival.some && self->session.some)
        clock_arm_advance_to(&self->session.value, arrival_ms(arrival.value));
    bool reads = input.kind == STREAM_INPUT_BYTES;
#if EXACT_SOCKET_STREAMS
    reads = reads || input.kind == STREAM_INPUT_MESSAGE;
#endif
    struct stop stop = {};
    struct events_live *live = &self->calls.live;
    if (core_engine_core_engine_read_stream(self, id, &connection, input, now, &stop)) {
        u64_connection_map_put(&live->open, id, connection);
        if (reads)
            PUSH(&live->commands, ((struct stream_command){.kind = STREAM_COMMAND_READ, .read = id}));
    } else {
#if EXACT_SOCKET_STREAMS
        events_live_refuse_sends(live, &connection);
#endif
        events_live_stop(live, id);
        core_engine_core_engine_stop_stream(self, connection, stop, now);
    }
    if (arrival.some)
        core_engine_core_engine_fire_around_reply(self, arrival.value);
    return VERDICT_ACCEPTED;
}
#endif

#if EXACT_LIVE_STREAMS
// events.rs:297-350
static bool core_engine_core_engine_read_stream(struct core_engine_core_engine *self, uint64_t _id,
                                                struct connection *connection, struct stream_input input,
                                                double now, struct stop *error) {
    (void)_id;
    struct spec spec = connection->spec;
    switch (input.kind) {
    case STREAM_INPUT_OPEN:
#if EXACT_SOCKET_STREAMS
        if (input.open.first == 101) {
            if (!core_engine_core_engine_open_socket(self, _id, connection, now, error))
                return false;
            break;
        }
#endif
        {
            struct slice media = input.open.second;
            struct slice before = {};
            if (slice_split_once(media, TEXT(";"), &before, nullptr))
                media = before;
            media = slice_trim(media);
            if (input.open.first != 200 || !slice_equal_ignore_case(media, spec_media(&spec))) {
                struct slice_slice_pair why = {TEXT("error"),
                                               format("Expected HTTP 200 {}", spec_media(&spec))};
                if (input.open.first >= 500 || input.open.first == 429)
                    *error = (struct stop){.kind = STOP_DROPPED, .dropped = {true, why}};
                else
                    *error = (struct stop){.kind = STOP_FAILED, .failed = why};
                return false;
            }
            connection->opened = (struct f64_option){true, now};
            if (spec.on_open.some
                && !core_engine_core_engine_publish(
                    self, connection,
                    (struct stream_turn){.kind = STREAM_TURN_OPEN, .open = spec.on_open.value}, error))
                return false;
        }
        break;
    case STREAM_INPUT_BYTES: {
        struct u8_list bytes = input.bytes;
        for (;;) {
            struct slice_u8_list_pair_option next = {};
            struct slice decode_error = {};
            if (!event_decoder_decoder_next(&connection->decoder, bytes, &next, &decode_error)) {
                *error = events_failed(decode_error);
                return false;
            }
            if (!next.some)
                break;
            bytes = next.value.second;
            if (!core_engine_core_engine_publish(
                    self, connection,
                    (struct stream_turn){.kind = STREAM_TURN_EVENT,
                                         .event = {next.value.first, spec.on_event}},
                    error))
                return false;
            connection->tries = 0;
        }
        break;
    }
    case STREAM_INPUT_CLOSED: {
        struct slice_slice_pair_option why = {};
        if (event_decoder_decoder_unfinished(&connection->decoder))
            why = (struct slice_slice_pair_option){true,
                                                   {TEXT("error"), TEXT("The last line is not complete")}};
        *error = (struct stop){.kind = STOP_DROPPED, .dropped = why};
        return false;
    }
    case STREAM_INPUT_IDLE:
        *error =
            (struct stop){.kind = STOP_DROPPED, .dropped = {true, {TEXT("timeout"), TEXT("Stream idle")}}};
        return false;
    case STREAM_INPUT_FAILED:
        *error = (struct stop){.kind = STOP_DROPPED, .dropped = {true, {TEXT("error"), input.failed}}};
        return false;
#if EXACT_SOCKET_STREAMS
    case STREAM_INPUT_MESSAGE:
        if (!core_engine_core_engine_publish(
                self, connection,
                (struct stream_turn){.kind = STREAM_TURN_EVENT, .event = {input.message, spec.on_event}},
                error))
            return false;
        connection->tries = 0;
        break;
    case STREAM_INPUT_REFUSED:
        *error = events_failed(input.refused);
        return false;
    case STREAM_INPUT_SENT:
        break;
#endif
    }
    return true;
}
#endif

#if EXACT_LIVE_STREAMS
// events.rs:353-360
bool core_engine_core_engine_publish(struct core_engine_core_engine *self,
                                     const struct connection *connection, struct stream_turn turn,
                                     struct stop *error) {
    switch (core_engine_core_engine_stream_turn(self, &connection->work.capability, &turn)) {
    case VERDICT_ACCEPTED:
        return true;
    case VERDICT_REPLY_REFUSED:
        *error = events_failed(TEXT("Invalid stream event"));
        return false;
    case VERDICT_COMMIT_REFUSED:
    case VERDICT_DELAYED:
        *error = events_failed(TEXT("Stream turn refused"));
        return false;
    default:
        *error = (struct stop){.kind = STOP_RETIRED};
        return false;
    }
}
#endif

#if EXACT_LIVE_STREAMS
// events.rs:362-385
static void core_engine_core_engine_stop_stream(struct core_engine_core_engine *self,
                                                struct connection connection, struct stop stop, double now) {
    if (connection.spec.reconnect && stop.kind == STOP_DROPPED) {
        struct stop refused = {};
        if (core_engine_core_engine_publish(self, &connection, (struct stream_turn){.kind = STREAM_TURN_LOST},
                                            &refused)) {
            double lasted = connection.opened.some ? now - connection.opened.value : 0.;
            connection.opened = (struct f64_option){};
            if (lasted >= LONGEST_WAIT_MS)
                connection.tries = 0;
            uint32_t wait = 1000u << (connection.tries < 5 ? connection.tries : 5);
            connection.tries += 1;
            connection.decoder = event_decoder_decoder_new(connection.spec.ndjson);
            events_live_start(&self->calls.live, connection, wait < LONGEST_WAIT_MS ? wait : LONGEST_WAIT_MS);
            return;
        }
        stop = refused;
    }
    if (stop.kind == STOP_RETIRED)
        return;
    struct slice_slice_pair_option why = {};
    if (stop.kind == STOP_DROPPED)
        why = stop.dropped;
    else
        why = (struct slice_slice_pair_option){true, stop.failed};
    struct stream_turn end = {.kind = STREAM_TURN_END, .end = {why, connection.spec.on_end}};
    core_engine_core_engine_stream_turn(self, &connection.work.capability, &end);
}
#endif

#if EXACT_ENGINE_DEVELOPMENT
// engine/core-engine/src/development/streams.rs
typedef struct u32_list_action_fault_u32_event_error_trap_option_pair streamed;
typedef struct action_fault_u32_event_error_trap stream_fault;

static struct data_capability_list stream_readers(const struct streams *streams, struct size_option shared,
                                                  const struct data_capability *cap) {
    struct data_capability_list readers = {};
    if (shared.some) {
        EACH (pair, streams->shared.at[shared.value].readers)
            PUSH(&readers, data_capability_clone(&pair->second));
    } else {
        PUSH(&readers, data_capability_clone(cap));
    }
    return readers;
}

static bool end_stream_readers(struct core_engine_core_engine *self, struct data_capability_list readers,
                               struct core_data_failure_option failure, struct u32_option action,
                               streamed *out, stream_fault *error) {
    streamed result = {};
    EACH (reader, readers) {
        // A preceding callback may have retired this reader.
        enum verdict refused;
        if (!core_engine_core_engine_admit(self, reader, (struct ticket_state_option){}, &refused))
            continue;
        streamed ended = {};
        if (!state_session_end_stream(&self->session.value, reader->record,
                                      core_data_failure_option_clone(failure), action, &ended, error))
            return false;
        EXTEND(&result.first, ended.first);
        if (!result.second.some)
            result.second = ended.second;
    }
    *out = result;
    return true;
}

static bool end_readers(struct core_engine_core_engine *self, const struct data_capability *cap,
                        struct core_data_failure_option failure, struct u32_option action,
                        streamed *out, stream_fault *error) {
    struct streams *streams = &self->calls.streams;
    struct size_option shared = streams_answered_by(streams, cap);
    struct data_capability_list readers = stream_readers(streams, shared, cap);
    if (shared.some)
        REMOVE(&streams->shared, shared.value, 1);
    return end_stream_readers(self, readers, failure, action, out, error);
}

static bool sample(struct core_engine_core_engine *self, struct data_capability_list readers,
                   const struct plan_value *value, bool joined, streamed *out, stream_fault *error) {
    struct u32_list changed = {};
    struct verdict_data_capability_ref_action_fault_u32_event_error_trap_pair_list_pair taken =
        core_engine_core_engine_take_sample(self, readers, value, (struct f64_option){}, &changed);
    if (taken.first != VERDICT_ACCEPTED && !joined) {
        const struct data_capability_ref_action_fault_u32_event_error_trap_pair *last = LAST(taken.second);
        *error = last ? last->second : (stream_fault){.kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER};
        return false;
    }
    EACH (refused, taken.second) {
        struct core_data_failure_option failure = {
            true, core_data_failure_new(TEXT("error"), TEXT("the value was refused"), TEXT(""))};
        struct data_capability reader = *refused->first;
        streamed ended = {};
        if (!end_stream_readers(self, (struct data_capability_list){&reader, 1, 1}, failure,
                                (struct u32_option){}, &ended, error))
            return false;
        EXTEND(&changed, ended.first);
    }
    *out = (streamed){.first = changed};
    return true;
}

static bool sample_readers(struct core_engine_core_engine *self, const struct data_capability *cap,
                           const struct plan_value *value, streamed *out, stream_fault *error) {
    struct streams *streams = &self->calls.streams;
    struct size_option shared = streams_answered_by(streams, cap);
    struct data_capability_list readers = stream_readers(streams, shared, cap);
    if (!sample(self, readers, value, false, out, error))
        return false;
    if (shared.some) {
        struct subscriptions_shared *stream = &streams->shared.at[shared.value];
        stream->latest = (struct plan_value_option){true, plan_value_clone(value)};
        stream->joined.count = 0;
    }
    return true;
}

// A join without a waiting reader consumes no turn. A refused join consumes one.
static bool sample_joined(struct core_engine_core_engine *self, const struct data_capability *cap,
                          bool *ok, streamed *out, stream_fault *error) {
    struct size_option at = streams_answered_by(&self->calls.streams, cap);
    if (!at.some)
        return false;
    struct subscriptions_shared *stream = &self->calls.streams.shared.at[at.value];
    struct data_capability_list joined = TAKE(&stream->joined);
    if (!stream->latest.some || !joined.count)
        return false;
    struct plan_value value = plan_value_clone(&stream->latest.value);
    *ok = sample(self, joined, &value, true, out, error);
    return true;
}

struct slice_list core_engine_core_engine_stream_readers(struct core_engine_core_engine *self, uint64_t ticket) {
    struct slice_list names = {};
    EACH (stream, self->calls.streams.shared) {
        if (data_capability_ticket(&stream->call) != ticket)
            continue;
        EACH (reader, stream->readers) {
            enum verdict refused;
            if (core_engine_core_engine_admit(self, &reader->second, (struct ticket_state_option){}, &refused))
                PUSH(&names, plan_str(self->plan, self->plan->resources.at[reader->first].name));
        }
        break;
    }
    return names;
}

struct u64_option core_engine_core_engine_joined_stream(struct core_engine_core_engine *self) {
    EACH (stream, self->calls.streams.shared) {
        EACH (reader, stream->joined) {
            enum verdict refused;
            if (core_engine_core_engine_admit(self, reader, (struct ticket_state_option){}, &refused))
                return (struct u64_option){true, data_capability_ticket(&stream->call)};
        }
    }
    return (struct u64_option){};
}
#endif

#if EXACT_LIVE_STREAMS
// events.rs:389-446
// `ReplyRefused` leaves no turn. A refused callback leaves one, and a stream whose end callback
// refuses has still ended, as failed.
enum verdict core_engine_core_engine_stream_turn(struct core_engine_core_engine *self,
                                                 const struct data_capability *cap,
                                                 const struct stream_turn *event) {
    enum verdict refused_at = VERDICT_ACCEPTED;
    if (!core_engine_core_engine_check_reply_admitted(self, cap, &refused_at))
        return refused_at;
    struct state_session *session = &self->session.value;
    struct u32_option action = {};
    struct u32_list_action_fault_u32_event_error_trap_option_pair pair = {};
    struct action_fault_u32_event_error_trap error = {};
    bool ok = true;
    switch (event->kind) {
    case STREAM_TURN_SUBSCRIBE: {
        struct u32_list_option cleared = {};
        if (!state_session_clear_stream(session, cap->record, &cleared, &error)) {
            ok = false;
            break;
        }
        if (!cleared.some)
            return VERDICT_ACCEPTED;
        pair.first = cleared.value;
        break;
    }
    case STREAM_TURN_OPEN:
        action = (struct u32_option){true, event->open};
        ok = state_session_stream_event(session, cap->record, (struct plan_value_option){}, event->open,
                                        &pair.first, &error);
        break;
#if EXACT_ENGINE_DEVELOPMENT
    case STREAM_TURN_SAMPLE:
        ok = sample_readers(self, cap, &event->sample, &pair, &error);
        break;
    case STREAM_TURN_JOIN:
        if (!sample_joined(self, cap, &ok, &pair, &error))
            return VERDICT_DROPPED;
        break;
#endif
    case STREAM_TURN_EVENT: {
        struct plan_value_option value =
            state_session_decode_http(session, cap->record, bytes_of_text(event->event.first));
        if (!value.some)
            return VERDICT_REPLY_REFUSED;
        action = (struct u32_option){true, event->event.second};
        ok =
            state_session_stream_event(session, cap->record, value, event->event.second, &pair.first, &error);
        break;
    }
    case STREAM_TURN_LOST:
        ok = state_session_lose_stream(session, cap->record, &pair.first, &error);
        break;
    case STREAM_TURN_END: {
        [[maybe_unused]] struct core_data_failure_option failure = {};
        if (event->end.first.some)
            failure = (struct core_data_failure_option){
                true,
                core_data_failure_new(event->end.first.value.first, event->end.first.value.second, TEXT(""))};
        action = event->end.second;
#if EXACT_ENGINE_DEVELOPMENT
        ok = end_readers(self, cap, failure, action, &pair, &error);
#else
        ok = state_session_end_stream(session, cap->record, failure, event->end.second, &pair, &error);
#endif
        break;
    }
    }
    struct u32_list changed = {};
    struct action_fault_u32_event_error_trap_option refused = {};
    if (ok) {
        changed = pair.first;
        refused = pair.second;
    } else {
        refused = (struct action_fault_u32_event_error_trap_option){true, error};
    }
    struct api_write_list writes = {};
    core_engine_core_engine_append_writes(self, changed, &writes);
    struct window_commit windows = core_engine_core_engine_project_changes(self, changed, false);
    core_engine_core_engine_apply_changes(self, windows);
    enum verdict verdict = VERDICT_ACCEPTED;
    if (refused.some) {
        struct refusal_reason_verdict_pair decided = refusal_reason_delivery(action, refused.value);
        PUSH(&self->log.refused,
             ((struct u64_refusal_reason_pair){core_engine_core_engine_recorded(self), decided.first}));
        verdict = decided.second;
    }
    return core_engine_core_engine_record(
        self, (struct api_cause){.kind = API_CAUSE_DELIVER, .deliver = data_capability_ticket(cap)}, verdict,
        writes);
}
#endif
