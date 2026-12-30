// engine/core-engine/src/data/events/sockets.rs
#include "../../core-engine.h"

#if EXACT_LIVE_STREAMS && EXACT_SOCKET_STREAMS
// sockets.rs:18-33
void events_live_message(struct events_live *self, struct api_work_data_capability work) {
    uint64_t id = 0, parsed;
    if (slice_u64(work.url, &parsed))
        id = parsed;
    struct connection *connection = u64_connection_map_get(self->open, id);
    struct slice why;
    if (!connection) {
        why = TEXT("InvalidStateError");
    } else if (connection->sends.bytes > WAITING_BYTES) {
        why = TEXT("QuotaExceededError");
    } else {
        struct slice text = lossy_utf8((const char *)work.body.at, work.body.count);
        connection->sends.bytes += text.length;
        struct data_capability_size_pair sent = {work.capability, text.length};
        PUSH(&connection->sends.under_way, sent);
        struct stream_command command = {.kind = STREAM_COMMAND_SEND, .send = {id, text}};
        PUSH(&self->commands, command);
        return;
    }
    struct data_capability_slice_pair refusal = {work.capability, why};
    PUSH(&self->refused, refusal);
}
#endif

#if EXACT_LIVE_STREAMS && EXACT_SOCKET_STREAMS
// sockets.rs:36-40
void events_live_refuse_sends(struct events_live *self, struct connection *connection) {
    struct sends sends = TAKE(&connection->sends);
    EACH (sent, sends.under_way) {
        struct data_capability_slice_pair refusal = {sent->first, TEXT("InvalidStateError")};
        PUSH(&self->refused, refusal);
    }
}
#endif

#if EXACT_LIVE_STREAMS && EXACT_SOCKET_STREAMS
// sockets.rs:46-61
bool core_engine_core_engine_open_socket(struct core_engine_core_engine *self, uint64_t id,
                                         struct connection *connection, double now, struct stop *error) {
    connection->opened = (struct f64_option){true, now};
    if (self->session.some) {
        struct action_fault_u32_event_error_trap fault = {};
        if (!state_session_connect_stream(&self->session.value, connection->work.capability.record, id,
                                          &fault)) {
            *error = (struct stop){.kind = STOP_RETIRED};
            return false;
        }
    }
    if (connection->spec.on_open.some) {
        struct stream_turn turn = {.kind = STREAM_TURN_OPEN, .open = connection->spec.on_open.value};
        return core_engine_core_engine_publish(self, connection, turn, error);
    }
    return true;
}
#endif

#if EXACT_LIVE_STREAMS && EXACT_SOCKET_STREAMS
// sockets.rs:64-84
enum verdict core_engine_core_engine_message_sent(struct core_engine_core_engine *self, uint64_t id,
                                                  bool sent) {
    struct connection *connection = u64_connection_map_get(self->calls.live.open, id);
    struct data_capability_size_pair *first = nullptr;
    if (connection) {
        first = POP_FRONT(&connection->sends.under_way);
        if (first)
            connection->sends.bytes -= first->second;
    }
    if (!first)
        return VERDICT_CANCELLED;
    struct data_capability cap = first->first;
    if (!sent) {
        struct data_capability_slice_pair refusal = {cap, TEXT("InvalidStateError")};
        PUSH(&self->calls.live.refused, refusal);
        return VERDICT_CANCELLED;
    }
    struct api_reply reply = {
        .kind = API_REPLY_RESPONSE,
        .response = {200, {}, bytes_of_text(TEXT("true"))},
    };
    return core_engine_core_engine_deliver_reply(self, &cap, reply);
}
#endif

#if EXACT_LIVE_STREAMS && EXACT_SOCKET_STREAMS
// sockets.rs:86-94
void core_engine_core_engine_answer_refused(struct core_engine_core_engine *self) {
    struct data_capability_slice_pair_list refused = TAKE(&self->calls.live.refused);
    EACH (refusal, refused) {
        struct api_reply reply = {
            .kind = API_REPLY_FAILED,
            .failed = {API_FAILURE_KIND_STATUS, refusal->second},
        };
        core_engine_core_engine_deliver_reply(self, &refusal->first, reply);
    }
}
#endif
