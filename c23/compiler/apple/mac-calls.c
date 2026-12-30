// apple/src/mac_calls.rs
#include "mac-calls/work.h"
#include "../base/host.h"
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
#include "url-session.h"
#endif

#if EXACT_MAC_STORE || APPLE_SESSION_IBEX_CARRIER
void mac_calls_wake_post(const struct mac_calls_wake *self, bool refused) {
    self->notify(self->context, refused);
}

void mac_calls_wake_drop(struct mac_calls_wake *self) {
    self->release(self->context);
}

struct api_reply runtime_unavailable(struct slice message) {
    return (struct api_reply){
        .kind = API_REPLY_CALLED,
        .called = {.ok = false, .error = api_call_failure_new(API_CALL_FAILURE_KIND_UNAVAILABLE, message)},
    };
}

static bool post_request(const struct worker *worker, struct mac_calls_request request) {
    struct mac_message message = {.request = request};
    return channel_send(worker->requests, &message) == CHANNEL_OK;
}

#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
bool exact_http_sender_install(void *raw, typeof(((struct sender_data_capability *)0)->start) start,
                               void (*control)(void *, bool)) {
    HOST_CALL;
    const struct worker *worker = raw;
    if (!worker)
        return false;
    struct sender_data_capability sender = {
        .owner = worker->http,
        .start = start,
        .control = control,
#if EXACT_APP_UPLOAD
        .upload = worker->upload,
#endif
#if EXACT_APP_DOWNLOAD
        .download = worker->download,
#endif
    };
    return post_request(worker, (struct mac_calls_request){.kind = MAC_CALLS_REQUEST_CONFIGURE,
                                                          .configure = sender});
}
#endif

#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_UPLOAD
void exact_http_upload_install(void *raw, int32_t (*open)(const uint8_t *, size_t),
                               typeof(((struct upload *)0)->start) start) {
    HOST_CALL;
    struct worker *worker = raw;
    if (worker)
        worker->upload = (struct upload_option){true, {open, start}};
}
#endif

#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_DOWNLOAD
void exact_http_download_install(void *raw, const uint8_t *folder, size_t len,
                                 typeof(((struct download *)0)->start) start) {
    HOST_CALL;
    struct worker *worker = raw;
    if (!worker || !folder || len > UINT32_MAX)
        return;
    struct slice path = {(const char *)folder, (uint32_t)len};
    if (text_is_utf8(path))
        worker->download = (struct download_option){true, {slice_copy(path), start}};
}
#endif

bool worker_exchange(struct worker *self,
                     bool (*next)(void *, struct worker *, mac_answers, mac_batch *, struct slice *),
                     void *context, struct slice *error) {
    mac_answers answers = {};
    while (self->waiting) {
        mac_answers batch = {};
        enum channel_answer status = channel_try_receive(self->replies, &batch);
        if (status == CHANNEL_EMPTY)
            break;
        if (status != CHANNEL_OK || batch.count > self->waiting) {
            *error = TEXT("Mac app worker stopped");
            return false;
        }
        self->waiting -= batch.count;
        if (answers.count)
            EXTEND(&answers, batch);
        else
            answers = batch;
    }
#if !(APPLE_SESSION_APP_MODULES && APPLE_SESSION_IBEX_CARRIER)
    if (self->waiting)
        return true;
#endif
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
    mac_http_finish(self->http, answers);
#endif
    mac_batch calls = {};
    if (!next(context, self, answers, &calls, error))
        return false;
    if (!calls.count)
        return true;
    struct mac_calls_request request = {.kind = MAC_CALLS_REQUEST_CALLS, .calls.first = calls};
#if APPLE_SESSION_DATA_ACTOR
    request.calls.second = scope_capture(&self->scope);
    EACH (call, calls) {
        struct api_call_data_capability data = {
            .capability = mac_data(call->capability), .source = call->source};
        struct api_call_data_capability_list one = {&data, 1, 1};
        actor_issued_record(&self->issued, one, self->scope.epoch);
    }
#endif
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
    mac_http_issue(self->http, calls);
#endif
    if (!post_request(self, request)) {
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
        mac_http_retain(self->http, nullptr);
#endif
        *error = TEXT("Mac app worker closed");
        return false;
    }
    self->waiting += calls.count;
    return true;
}

static bool pump_answers(void *context, [[maybe_unused]] struct worker *worker, mac_answers answers,
                         mac_batch *out, struct slice *error) {
    struct session_state_core_engine_core_engine *session = context;
    EACH (pair, answers) {
        struct data_capability ticket = mac_data(pair->first);
        struct api_reply reply = pair->second;
        struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
        if (!session_state_core_engine_core_engine_engine(session, &loaded, error))
            return false;
        uint64_t before = core_engine_core_engine_next_turn_index(&loaded->engine);
#if APPLE_SESSION_DATA_ACTOR
        reply = actor_issued_settle(&worker->issued, data_capability_info(&ticket).ticket,
                                    core_engine_core_engine_navigation_epoch(&loaded->engine), reply);
#endif
        core_engine_core_engine_deliver(&loaded->engine, &ticket, reply);
        if (before != core_engine_core_engine_next_turn_index(&loaded->engine))
            session_state_core_engine_core_engine_settler(session, loaded);
    }
#if APPLE_SESSION_DATA_ACTOR
    // A reply handler can reset navigation before issuing the next call.
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    if (!session_state_core_engine_core_engine_engine(session, &loaded, error))
        return false;
    core_engine_core_engine_sync_auth_fence(&loaded->engine);
    uint64_t epoch = core_engine_core_engine_navigation_epoch(&loaded->engine);
    if (epoch != worker->scope.epoch) {
        scope_advance(&worker->scope, epoch);
        struct mac_calls_request reset = {.kind = MAC_CALLS_REQUEST_RESET, .reset = worker->scope};
        if (!post_request(worker, reset)) {
            *error = TEXT("actor worker closed");
            return false;
        }
    }
#endif
#if EXACT_SOUNDS
    return session_state_core_engine_core_engine_ordinary_calls(session, out, error);
#else
    struct api_call_data_capability_list calls = {};
    if (!session_state_core_engine_core_engine_ordinary_calls(session, &calls, error))
        return false;
    EACH (call, calls)
        PUSH(out, ((mac_call){mac_ordinary(call->capability), call->target, call->source, call->args}));
    return true;
#endif
}

bool worker_pump(struct worker *self, struct session_state_core_engine_core_engine *session,
                 struct slice *error) {
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    if (!session_state_core_engine_core_engine_engine(session, &loaded, error))
        return false;
    mac_http_retain(self->http, &loaded->engine);
#endif
#if APPLE_SESSION_APP_MODULES && APPLE_SESSION_IBEX_CARRIER
    struct app_modules_nested_data_capability_list nested = worker_drain_nested(self);
    if (nested.count && !session->modules.some) {
        *error = TEXT("provider host missing");
        return false;
    }
    if (nested.count)
        EXTEND(&session->modules.value.inbox, nested);
#endif
    return worker_exchange(self, pump_answers, session, error);
}

#if APPLE_SESSION_APP_MODULES && APPLE_SESSION_IBEX_CARRIER
bool exact_mac_calls_transfer(void *raw, void *session) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *state = session;
    if (!raw || !state || !state->engine.some)
        return false;
    struct app_modules_pending_data_capability_option *modules = &state->modules;
    struct app_modules_nested_data_capability_list nested = worker_drain_nested(raw);
    if (nested.count) {
        if (!modules->some) {
            modules->value = app_modules_pending_data_capability_default();
            modules->some = true;
        }
        EXTEND(&modules->value.inbox, nested);
    }
    return modules->some && modules->value.inbox.count != 0;
}
#endif

void *exact_mac_calls_start(const uint8_t *plan, size_t plan_len, const uint8_t *input, size_t input_len,
                            const char *library, void *context, void (*notify)(void *, bool),
                            void (*release)(void *)) {
    HOST_CALL;
    struct mac_calls_wake wake = {context, notify, release};
    if (!plan || !plan_len || plan_len > UINT32_MAX || input_len > UINT32_MAX || (input_len && !input)
        || APPLE_SESSION_IBEX_CARRIER != (input_len > 0) || EXACT_MAC_STORE != (library != nullptr)) {
        mac_calls_wake_drop(&wake);
        return nullptr;
    }
    struct slice name = {};
    if (library) {
        size_t length = strlen(library);
        if (!length || length > UINT32_MAX || !text_is_utf8((struct slice){library, (uint32_t)length})) {
            mac_calls_wake_drop(&wake);
            return nullptr;
        }
        name = slice_copy((struct slice){library, (uint32_t)length});
    }
    // BootBytes already owns the copy unless the plan stays mapped in the app bundle.
    struct boot_bytes boot = {};
    struct u8_list bytecode = {};
#if APPLE_SESSION_IBEX_CARRIER
    boot = boot_bytes_from_u8_list((struct u8_list){(uint8_t *)plan, (uint32_t)plan_len, (uint32_t)plan_len});
    bytecode = COPY(((struct u8_list){(uint8_t *)input, (uint32_t)input_len, (uint32_t)input_len}));
#endif
    struct worker *worker = NEW(struct worker);
    struct slice error = {};
    if (!worker_start(boot, bytecode, name, wake,
#if APPLE_SESSION_DATA_ACTOR
                      MAC_ACTOR_SOURCES,
#endif
                      worker, &error))
        return nullptr;
    return hold(worker);
}

bool exact_mac_calls_pump(void *raw, void *session) {
    HOST_CALL;
    struct slice error = {};
    return raw && session && worker_pump(raw, session, &error);
}

bool exact_mac_calls_idle(void *raw) {
    HOST_CALL;
    const struct worker *worker = raw;
    return worker && !worker->waiting;
}

#if EXACT_MAC_STORE
void exact_mac_calls_discard(void *raw, void *context, void (*notify)(void *, bool),
                             void (*release)(void *)) {
    HOST_CALL;
    struct worker *worker = raw;
    struct mac_message message = {.discard = {context, notify, release}};
    if (worker && !worker->waiting && slice_list_has(slice_lines(MAC_STORE.sources), TEXT("discardDraft"))
        && channel_send(worker->requests, &message) == CHANNEL_OK)
        return;
    mac_calls_wake_drop(&message.discard);
}
#endif

#if APPLE_SESSION_DATA_ACTOR
void worker_drop(struct worker *self) {
    scope_invalidate(&self->scope);
    // Nested providers can still own senders after the window closes.
    post_request(self, (struct mac_calls_request){.kind = MAC_CALLS_REQUEST_CLOSE});
}
#endif

void exact_mac_calls_close(void *raw) {
    HOST_CALL;
    struct worker *worker = raw;
    if (!worker)
        return;
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
    mac_http_retain(worker->http, nullptr);
#endif
#if APPLE_SESSION_DATA_ACTOR
    worker_drop(worker);
#endif
#if APPLE_SESSION_IBEX_CARRIER && APPLE_SESSION_APP_MODULES
    channel_receiver_drop(worker->nested);
#endif
    channel_receiver_drop(worker->replies);
    channel_sender_drop(worker->requests);
    let_go(worker);
    collect_soon();
}
#endif
