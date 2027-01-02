// session/verify/src/world.rs::Process adapted to verify_world's owned carrier callbacks.
#include "verify_process.h"
#include "verify_process_carrier_built.h"
#include "verify_process_transport.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

struct process_context {
    struct verify_process_transport *process;
    struct slice executable;
    void *token;
    bool (*cancelled)(void *);
    uint64_t key;
    bool ready;
    struct verify_world_heard pending;
};

static struct api_reply failure(struct slice source, struct slice why) {
    struct slice message = format("{}: {}", source, why);
    return (struct api_reply){
        .kind = API_REPLY_CALLED,
        .called = {.ok = false,
                   .error = api_call_failure_new(API_CALL_FAILURE_KIND_UNAVAILABLE, message)},
    };
}

static bool json_bytes(const struct json *json, struct u8_list *out) {
    struct json_list *items = json_is_array(json);
    if (items == NULL) return false;
    uint8_t *bytes = items->count ? allocate(items->count) : nullptr;
    for (uint32_t i = 0; i < items->count; ++i) {
        uint64_t byte;
        if (!json_is_u64(&items->at[i], &byte) || byte > UINT8_MAX) return false;
        bytes[i] = (uint8_t)byte;
    }
    *out = (struct u8_list){bytes, items->count, items->count};
    return true;
}

static bool failure_kind(struct json *json, enum api_call_failure_kind *out) {
    struct slice value;
    if (!json_is_text(json, &value)) return false;
    if (slice_equal(value, TEXT("UnknownSource"))) *out = API_CALL_FAILURE_KIND_UNKNOWN_SOURCE;
    else if (slice_equal(value, TEXT("BadArguments"))) *out = API_CALL_FAILURE_KIND_BAD_ARGUMENTS;
    else if (slice_equal(value, TEXT("Unavailable"))) *out = API_CALL_FAILURE_KIND_UNAVAILABLE;
    else return false;
    return true;
}

static bool reply_from_json(struct slice text, struct api_reply *out, struct slice *error) {
    struct json envelope = {};
    if (!json_parse(text, &envelope, error) || envelope.kind != JSON_OBJECT)
        return false;
    struct json *called = json_get(&envelope, TEXT("Called"));
    if (called == NULL || called->kind != JSON_OBJECT)
        return false;
    struct json *success = json_get(called, TEXT("Ok"));
    if (success != NULL) {
        struct u8_list bytes = {};
        if (!json_bytes(success, &bytes)) return false;
        *out = (struct api_reply){.kind = API_REPLY_CALLED,
                                  .called = {.ok = true, .value = bytes}};
        return true;
    }
    struct json *failure = json_get(called, TEXT("Err"));
    if (failure == NULL || failure->kind != JSON_OBJECT) return false;
    struct json *kind_value = json_get(failure, TEXT("kind"));
    struct json *message_value = json_get(failure, TEXT("message"));
    enum api_call_failure_kind kind;
    struct slice message;
    if (!failure_kind(kind_value, &kind) || !json_is_text(message_value, &message)) return false;
    struct slice_option source_code = {};
    struct json *code_value = json_get(failure, TEXT("source_code"));
    if (code_value != NULL && code_value->kind != JSON_NULL) {
        if (!json_is_text(code_value, &source_code.value)) return false;
        source_code.some = true;
    }
    *out = (struct api_reply){
        .kind = API_REPLY_CALLED,
        .called = {.ok = false,
                   .error = api_call_failure_with_source_code(kind, message, source_code)},
    };
    return true;
}

static enum verify_carrier_event process_call(struct process_context *context, uint64_t key,
                                              struct slice source, struct u8_list args,
                                              struct api_reply *out, struct slice *why) {
    uint64_t answered = 0;
    const uint8_t *reply_json = NULL;
    size_t reply_count = 0;
    const char *transport_error = NULL;
    enum verify_carrier_event event = verify_process_transport_ask(
        context->process, key, (const uint8_t *)source.at, source.length,
        args.at, args.count, 30000, NULL, &answered, &reply_json, &reply_count, &transport_error);
    if (event != VERIFY_CARRIER_ANSWERED) {
        *why = slice_of(transport_error ? transport_error : "carrier ended");
        return event;
    }
    if (answered != key) {
        *why = TEXT("carrier answer key did not match the call");
        return VERIFY_CARRIER_ENDED;
    }
    struct slice parse_error = {};
    if (!reply_from_json((struct slice){(const char *)reply_json, reply_count},
                         out, &parse_error)) {
        *why = format("it wrote an answer that does not decode: {}", parse_error);
        return VERIFY_CARRIER_ENDED;
    }
    return VERIFY_CARRIER_ANSWERED;
}

static bool start_transport(struct process_context *context, struct slice *error) {
    const char *spawn_error = nullptr;
    context->process = verify_process_transport_spawn(slice_c(context->executable), nullptr, 0,
                                                       &spawn_error);
    if (!context->process) {
        *error = slice_copy(slice_of(spawn_error ? spawn_error : "the carrier did not start"));
        free((void *)spawn_error);
        return false;
    }
    verify_process_transport_set_cancel(context->process, context->token, context->cancelled);
    return true;
}

struct api_reply verify_process_call(struct process_context *context, struct slice source,
                                     struct u8_list args) {
    if (context->key == UINT64_MAX)
        return failure(source, TEXT("carrier call key overflow"));
    uint64_t key = ++context->key;
    struct api_reply reply = {};
    struct slice why = {};
    if (!context->process && !start_transport(context, &why))
        return failure(source, why);
    enum verify_carrier_event event = process_call(context, key, source, args, &reply, &why);
    if (event == VERIFY_CARRIER_ANSWERED)
        return reply;
    reply = failure(source, why);
    verify_process_close(context);
    return reply;
}

static struct api_reply answer(void *opaque, struct slice source, struct u8_list args) {
    return verify_process_call(opaque, source, args);
}

static bool issued(void *opaque, const struct data_capability *capability,
                   struct slice target, struct slice source, struct u8_list args,
                   struct api_reply *out) {
    (void)capability;
    (void)target;
    *out = verify_process_call(opaque, source, args);
    return true;
}

static bool reads_target(void *opaque) {
    (void)opaque;
    return false;
}

static bool stateful(void *opaque, struct slice source) {
    (void)opaque;
    (void)source;
    return false;
}

static bool state_key(void *opaque, struct u8_list *out) {
    (void)opaque;
    (void)out;
    return false;
}

static void reset(void *opaque) {
    (void)opaque;
}

static bool ask(void *opaque, uint64_t key, struct slice source, struct u8_list args,
                struct slice *error) {
    struct process_context *context = opaque;
    if (context->ready) {
        *error = TEXT("carrier already has an unread answer");
        return false;
    }
    if (context->key == UINT64_MAX) {
        *error = TEXT("carrier call key overflow");
        return false;
    }
    uint64_t carrier_key = ++context->key;
    struct api_reply reply = {};
    struct slice why = {};
    enum verify_carrier_event event =
        process_call(context, carrier_key, source, args, &reply, &why);
    if (event == VERIFY_CARRIER_ENDED || event == VERIFY_CARRIER_WRITE_FAILED) {
        context->pending = (struct verify_world_heard){
            .kind = event == VERIFY_CARRIER_ENDED ? VERIFY_WORLD_ENDED : VERIFY_WORLD_WRITE_FAILED,
            .key = key,
            .error = why,
        };
    } else {
        context->pending = (struct verify_world_heard){
            .kind = VERIFY_WORLD_ANSWERED,
            .key = key,
            .reply = event == VERIFY_CARRIER_ANSWERED ? reply : failure(source, why),
        };
    }
    context->ready = true;
    return true;
}

static bool receive(void *opaque, uint64_t timeout_ms, struct verify_world_heard *out) {
    (void)timeout_ms;
    struct process_context *context = opaque;
    if (!context->ready) return false;
    *out = context->pending;
    context->pending = (struct verify_world_heard){};
    context->ready = false;
    return true;
}

void verify_process_close(struct process_context *context) {
    if (context == NULL) return;
    verify_process_transport_drop(context->process);
    context->process = NULL;
}

static void destroy(void *opaque) {
    verify_process_close(opaque);
}

static struct process_context *start_process(struct slice executable, struct slice *error,
                                             void *token, bool (*cancelled)(void *)) {
    if (!executable.length || memchr(executable.at, '\0', executable.length)) {
        *error = TEXT("invalid carrier executable path");
        return nullptr;
    }
    struct process_context *context = NEW(struct process_context);
    context->executable = executable;
    context->token = token;
    context->cancelled = cancelled;
    return start_transport(context, error) ? context : nullptr;
}

struct process_context *verify_process_open_cancellable(struct slice app, struct slice checkout,
                                                        struct slice *error, void *token,
                                                        bool (*cancelled)(void *)) {
    struct verify_carrier_build_result built =
        verify_carrier_built_for_app_cancellable(app, checkout, token, cancelled);
    if (built.kind != VERIFY_CARRIER_BUILT) {
        *error = built.refusal.length ? built.refusal : TEXT("the app carrier did not build");
        return nullptr;
    }
    if (cancelled && cancelled(token)) {
        *error = TEXT("cancelled");
        return nullptr;
    }
    return start_process(built.executable, error, token, cancelled);
}

struct process_context *verify_process_open(struct slice app, struct slice checkout,
                                            struct slice *error) {
    return verify_process_open_cancellable(app, checkout, error, nullptr, nullptr);
}

struct verify_world_process_prepared verify_world_process_prepare(struct slice app,
                                                                  struct slice checkout) {
    struct verify_carrier_build_result built = verify_carrier_built_for_app(app, checkout);
    if (built.kind == VERIFY_CARRIER_NO_MODULE)
        return (struct verify_world_process_prepared){
            .kind = VERIFY_WORLD_PROCESS_MODULE_ABSENT,
            .reason = TEXT("the app has no data/Cargo.toml carrier module"),
        };
    if (built.kind != VERIFY_CARRIER_BUILT)
        return (struct verify_world_process_prepared){
            .kind = VERIFY_WORLD_PROCESS_BUILD_REFUSED,
            .reason = built.refusal.length ? built.refusal : TEXT("the app carrier did not build"),
        };

    struct slice error = {};
    struct process_context *context = start_process(built.executable, &error, nullptr, nullptr);
    if (!context)
        return (struct verify_world_process_prepared){
            .kind = VERIFY_WORLD_PROCESS_START_REFUSED,
            .reason = error.length ? error : TEXT("the app carrier did not start"),
        };
    struct verify_world_carrier carrier = {
        .context = context,
        .answer = answer,
        .issued = issued,
        .reads_target = reads_target,
        .stateful = stateful,
        .state_key = state_key,
        .reset = reset,
        .destroy = destroy,
        .ask = ask,
        .receive = receive,
    };
    return (struct verify_world_process_prepared){
        .kind = VERIFY_WORLD_PROCESS_READY,
        .world = verify_world_new(&carrier),
    };
}
