// android/hybrid/src/streams.rs and jni/streams.rs (LLP 1016.000 D12)
#include "../base/flags.h"
#if EXACT_ANDROID && EXACT_EVENT_STREAMS
#include "hybrid.h"
#include "hybrid-frame.h"
#include "../core-engine/data/events.h"

#if EXACT_SOCKET_STREAMS
#error "The Android stream host accepts SSE and NDJSON. WebSocket messages require a socket host."
#endif

static void stream_encode(struct u8_list *frame, const struct stream_command *command) {
    switch (command->kind) {
    case STREAM_COMMAND_START: {
        PUSH(frame, 0);
        push_u64(frame, command->start.id);
        push_u32(frame, command->start.idle_ms);
        push_u32(frame, command->start.wait_ms);
        // The Kotlin reader splits on zero. A trailing zero would add another field.
        struct builder request = {};
        put(&request, command->start.url);
        EACH (header, command->start.headers) {
            put_byte(&request, 0);
            put(&request, header->first);
            put_byte(&request, 0);
            put(&request, header->second);
        }
        push_field(frame, bytes_of_text(built(&request)));
        break;
    }
    case STREAM_COMMAND_READ:
        PUSH(frame, 1);
        push_u64(frame, command->read);
        break;
    case STREAM_COMMAND_STOP:
        PUSH(frame, 2);
        push_u64(frame, command->stop);
        break;
    }
}

JNIEXPORT jbyteArray JNICALL Java_exact_android_StreamNative_take(JNIEnv *env, jclass, jlong handle,
                                                                  jlong now_ms) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return nullptr;
    struct u8_list frame = {};
    for (;;) {
        uint64_t turn = core_engine_core_engine_next_turn_index(s->engine);
        struct stream_command_list commands = core_engine_core_engine_take_stream_commands(s->engine);
        EACH (command, commands)
            stream_encode(&frame, command);
        if (core_engine_core_engine_next_turn_index(s->engine) == turn)
            return frame.count ? hybrid_bytes(env, frame) : nullptr;
        hybrid_pump_loader(s, now_ms < 0 ? 0 : (uint64_t)now_ms);
    }
}

JNIEXPORT void JNICALL Java_exact_android_StreamNative_input(JNIEnv *env, jclass, jlong handle, jlong id,
                                                             jint kind, jint status, jbyteArray data,
                                                             jlong now_ms) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    struct u8_list bytes;
    if (!s || !hybrid_read_bytes(env, data, &bytes))
        return;
    uint64_t now = now_ms < 0 ? 0 : (uint64_t)now_ms;
    struct stream_input input = stream_input_from_host((uint32_t)kind, (uint16_t)status, bytes);
    core_engine_core_engine_stream_input(s->engine, (uint64_t)id, input, (double)now);
    hybrid_pump_loader(s, now);
}
#endif
