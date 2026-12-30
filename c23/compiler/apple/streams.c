// apple/src/streams.rs
#include "apple.h"
#include "../base/host.h"
#include "../core-engine/data/events.h"

#if EXACT_EVENT_STREAMS
// Takes the stream commands of the turn in which the engine has them.
static enum verdict streams_take_commands(void *context,
                                          struct loaded_loaded_core_engine_core_engine_callback *loaded) {
    *(struct stream_command_list *)context = core_engine_core_engine_take_stream_commands(&loaded->engine);
    return VERDICT_ACCEPTED;
}

// streams.rs:16-60
bool streams_exact_session_take_streams(struct session_state_core_engine_core_engine *raw, void *context,
                                        void (*emit)(void *, uint32_t, uint64_t, uint32_t, uint32_t,
                                                     const uint8_t *, size_t)) {
    if (!raw || !emit)
        return false;
    struct stream_command_list commands = {};
    struct verdict_bool_pair ran = {};
    struct slice error = {};
    bool ok = session_state_core_engine_core_engine_run_recorded(raw, streams_take_commands, &commands, &ran,
                                                                 &error);
    EACH (command, commands) {
        uint32_t kind = 0, idle = 0, wait = 0;
        uint64_t id = 0;
        struct builder request = {};
        switch (command->kind) {
        case STREAM_COMMAND_START:
            kind = 0;
            id = command->start.id;
            idle = command->start.idle_ms;
            wait = command->start.wait_ms;
            put(&request, command->start.url);
            put_byte(&request, '\0');
            EACH (header, command->start.headers) {
                put(&request, header->first);
                put_byte(&request, '\0');
                put(&request, header->second);
                put_byte(&request, '\0');
            }
            break;
        case STREAM_COMMAND_READ:
            kind = 1;
            id = command->read;
            break;
        case STREAM_COMMAND_STOP:
            kind = 2;
            id = command->stop;
            break;
#if EXACT_SOCKET_STREAMS
        case STREAM_COMMAND_SEND:
            kind = 3;
            id = command->send.first;
            put(&request, command->send.second);
            break;
#endif
        }
        struct slice text = built(&request);
        emit(context, kind, id, idle, wait, (const uint8_t *)text.at, text.length);
    }
    return ok && ran.second;
}
#endif

#if EXACT_EVENT_STREAMS
// The input and the host's clock that a turn of streams_exact_session_stream_input hands to the engine.
struct stream_input_turn {
    uint64_t id;
    struct stream_input input;
    double now;
};

static enum verdict streams_run_input(void *context,
                                      struct loaded_loaded_core_engine_core_engine_callback *loaded) {
    struct stream_input_turn *turn = context;
    return core_engine_core_engine_stream_input(&loaded->engine, turn->id, turn->input, turn->now);
}

// streams.rs:69-104
bool streams_exact_session_stream_input(struct session_state_core_engine_core_engine *raw, uint64_t id,
                                        uint32_t kind, uint16_t status, const uint8_t *bytes, size_t len,
                                        double now) {
    if (!raw || (bytes && len > UINT32_MAX))
        return false;
    struct u8_list data = {.at = (uint8_t *)bytes, .count = bytes ? (uint32_t)len : 0};
    struct stream_input_turn turn = {id, stream_input_from_host(kind, status, data), now};
    struct verdict_bool_pair ran = {};
    struct slice error = {};
    bool ok = session_state_core_engine_core_engine_run_recorded(raw, streams_run_input, &turn, &ran, &error);
    return ok && ran.second;
}

bool exact_session_take_streams(void *raw, void *context,
                                void (*emit)(void *, uint32_t, uint64_t, uint32_t, uint32_t,
                                             const uint8_t *, size_t)) {
    HOST_CALL;
    return streams_exact_session_take_streams(raw, context, emit);
}

bool exact_session_stream_input(void *raw, uint64_t id, uint32_t kind, uint16_t status,
                                const uint8_t *bytes, size_t len, double now) {
    HOST_CALL;
    return streams_exact_session_stream_input(raw, id, kind, status, bytes, len, now);
}
#endif
