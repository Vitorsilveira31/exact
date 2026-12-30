// apple/src/ibex_carrier.rs
#include "ibex-carrier.h"
#include "kept-secrets.h"
#include "../base/host.h"
#include "../base/thread.h"

#if APPLE_SESSION_IBEX_CARRIER
struct ibex_session {
    struct plan plan;
    const struct ibex_runtime *provider;
    void *runtime;
};

const struct ibex_runtime *apple_ibex_provider(const struct apple_ibex_carrier *holder) {
    const struct ibex_session *session = holder ? holder->carrier : nullptr;
    return session ? session->provider : nullptr;
}

void *apple_ibex_runtime(const struct apple_ibex_carrier *holder) {
    if (!holder)
        return nullptr;
    const struct ibex_session *session = holder->carrier;
    return session ? session->runtime : nullptr;
}

#if EXACT_APP_HTTP
bool apple_ibex_configure_http(struct apple_ibex_carrier *holder, struct sender_data_capability sender) {
    void *runtime = apple_ibex_runtime(holder);
    if (!runtime)
        return false;
    const struct ibex_runtime *provider = apple_ibex_provider(holder);
    if (provider->with_http_transport(runtime, sender, &holder->error))
        return true;
    provider->close(runtime);
    holder->carrier = nullptr;
    return false;
}
#endif

#if EXACT_APP_SECRETS
static bool secret_read(const void *store, struct slice name, struct slice_option *out, struct slice *error) {
    return kept_secrets_read(store, name, out, error);
}

static bool secret_write(const void *store, struct slice name, struct slice_option_option seen,
                         struct slice_option value, bool *out, struct slice *error) {
    return kept_secrets_write(store, name, seen, value, out, error);
}

static bool install_secrets(struct ibex_session *session, struct slice *error) {
    struct kept_secrets *store = NEW(struct kept_secrets);
    if (!kept_secrets_open(store, error))
        return false;
    struct ibex_secret_store services = {store, secret_read, secret_write};
    return session->provider->with_secret_store(session->runtime, services, error);
}
#endif

static struct ibex_session *open_session(const uint8_t *plan, size_t plan_len, const uint8_t *ibc,
                                         size_t ibc_len, struct slice *error) {
    if (!plan || !plan_len || !ibc || !ibc_len) {
        *error = TEXT("plan and .ibc bytecode must be non-empty");
        return nullptr;
    }
    if (plan_len > UINT32_MAX || ibc_len > UINT32_MAX) {
        *error = TEXT("plan or .ibc bytecode exceeds the app size limit");
        return nullptr;
    }
    // A native-only module bundle can still import the carrier through the shared Swift host.
#if EXACT_IOS && EXACT_NO_APP_IBC
    const struct ibex_runtime *provider = nullptr;
#else
    extern const struct ibex_runtime IBEX_RUNTIME;
    const struct ibex_runtime *provider = &IBEX_RUNTIME;
#endif
    if (!provider) {
        *error = TEXT("This native module bundle does not include a bytecode runtime");
        return nullptr;
    }
    struct ibex_session *session = NEW(struct ibex_session);
    session->provider = provider;
    struct plan_error failure = {};
    struct u8_list bytes = {copied(plan, plan_len), (uint32_t)plan_len, (uint32_t)plan_len};
    if (!plan_decode(bytes, &session->plan, &failure)) {
        *error = format("decode app plan: {}", plan_error_text(&failure));
        return nullptr;
    }
    struct u8_list bytecode = {copied(ibc, ibc_len), (uint32_t)ibc_len, (uint32_t)ibc_len};
    session->runtime = provider->from_plan(&session->plan, bytecode, error);
    if (!session->runtime)
        return nullptr;
#if EXACT_APP_SECRETS
    if (!install_secrets(session, error)) {
        session->provider->close(session->runtime);
        return nullptr;
    }
#endif
    return session;
}
#endif

#if APPLE_SESSION_IBEX_CARRIER
// ibex_carrier.rs:14-40
bool ibex_carrier_pump_session_calls(struct session_state_core_engine_core_engine *session,
                                     struct apple_ibex_carrier *carrier) {
    bool delivered = false;
    for (uint32_t attempt = 0; attempt < 64; attempt++) {
        struct api_call_data_capability_list calls = {};
        struct slice error = {};
        if (!session_state_core_engine_core_engine_ordinary_calls(session, &calls, &error))
            break;
        if (calls.count == 0)
            break;
        struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
        if (!session_state_core_engine_core_engine_engine(session, &loaded, &error))
            break;
        EACH (call, calls) {
            struct capability_info info = core_engine_core_engine_info(&call->capability);
            struct protocol_kind kind = capability_info_kind(&info);
            struct slice_protocol_kind_pair_option target = {true, {call->target, kind}};
            struct api_reply reply = apple_ibex_carrier_reply(carrier, target, call->source, call->args);
            core_engine_core_engine_deliver(&loaded->engine, &call->capability, reply);
            delivered = true;
        }
    }
    return delivered;
}
#endif

#if APPLE_SESSION_IBEX_CARRIER
// ibex_carrier.rs:75-77
struct api_reply apple_ibex_carrier_call(struct apple_ibex_carrier *self, struct slice source,
                                         struct u8_list args_bytes) {
    return apple_ibex_carrier_reply(self, (struct slice_protocol_kind_pair_option){}, source, args_bytes);
}
#endif

#if APPLE_SESSION_IBEX_CARRIER
// ibex_carrier.rs:80-93
struct api_reply apple_ibex_carrier_reply(struct apple_ibex_carrier *self,
                                          struct slice_protocol_kind_pair_option target, struct slice source,
                                          struct u8_list args_bytes) {
    struct ibex_session *session = self->carrier;
    if (session)
        return session->provider->reply(session->runtime, target, source, args_bytes);
    return (struct api_reply){
        .kind = API_REPLY_CALLED,
        .called = {.ok = false,
                   .error = api_call_failure_new(API_CALL_FAILURE_KIND_UNAVAILABLE, self->error)},
    };
}
#endif

#if APPLE_SESSION_IBEX_CARRIER
// ibex_carrier.rs:96-113
bool apple_ibex_carrier_write_reply(struct apple_ibex_carrier *self, struct api_reply reply,
                                    const uint8_t **out, size_t *len) {
    if (reply.kind != API_REPLY_CALLED)
        return false;
    if (reply.called.ok) {
        self->reply = reply.called.value;
        self->error = (struct slice){};
        *out = self->reply.at;
        *len = self->reply.count;
        return true;
    }
    self->error = reply.called.error.message;
    *out = nullptr;
    *len = 0;
    return false;
}
#endif

#if APPLE_SESSION_IBEX_CARRIER
// ibex_carrier.rs:124-143
void *exact_ibex_carrier_create(const uint8_t *plan, size_t plan_len, const uint8_t *ibc, size_t ibc_len) {
    HOST_CALL;
    struct apple_ibex_carrier *holder = NEW(struct apple_ibex_carrier);
    holder->carrier = open_session(plan, plan_len, ibc, ibc_len, &holder->error);
    return hold(holder);
}

static bool read_call(struct apple_ibex_carrier *holder, const uint8_t *source, size_t source_len,
                      const uint8_t *args, size_t args_len, struct slice *name, struct u8_list *bytes) {
    holder->reply = (struct u8_list){};
    *name = (struct slice){(const char *)source, (uint32_t)source_len};
    if (source_len > UINT32_MAX || !text_is_utf8(*name)) {
        holder->error = TEXT("source name must be valid UTF-8");
        return false;
    }
    if (args && args_len > UINT32_MAX) {
        holder->error = TEXT("source arguments exceed the app size limit");
        return false;
    }
    if (args && args_len)
        *bytes = (struct u8_list){(uint8_t *)args, (uint32_t)args_len, 0};
    return true;
}

bool exact_ibex_carrier_call(void *raw, const uint8_t *source, size_t source_len, const uint8_t *args,
                             size_t args_len, const uint8_t **out_ptr, size_t *out_len) {
    HOST_CALL;
    if (!raw || !source || !out_ptr || !out_len)
        return false;
    *out_ptr = nullptr;
    *out_len = 0;
    struct slice name = {};
    struct u8_list bytes = {};
    if (!read_call(raw, source, source_len, args, args_len, &name, &bytes))
        return false;
    struct api_reply reply = apple_ibex_carrier_call(raw, name, bytes);
    return apple_ibex_carrier_write_reply(raw, reply, out_ptr, out_len);
}

const uint8_t *exact_ibex_carrier_error(void *raw, size_t *len) {
    HOST_CALL;
    struct apple_ibex_carrier *holder = raw;
    *len = holder->error.length;
    return (const uint8_t *)holder->error.at;
}

void exact_ibex_carrier_free(void *raw) {
    HOST_CALL;
    if (!raw)
        return;
    struct apple_ibex_carrier *holder = raw;
    struct ibex_session *session = holder->carrier;
    if (session)
        session->provider->close(session->runtime);
    let_go(holder);
}

bool exact_ibex_carrier_pump_session(void *session, void *carrier) {
    HOST_CALL;
    return session && carrier && ibex_carrier_pump_session_calls(session, carrier);
}
#endif

#if APPLE_SESSION_IBEX_CARRIER && APPLE_SESSION_APP_MODULES
struct local_wake {
    struct mutex *lock;
    struct condition *ready;
};

static void release_mutex(void *lock) {
    mutex_free(lock);
}

static void release_condition(void *ready) {
    condition_free(ready);
}

void *exact_ibex_local_bridge_create(void) {
    HOST_CALL;
    struct local_bridge *bridge = NEW(struct local_bridge);
    struct local_wake *wake = NEW(struct local_wake);
    wake->lock = mutex_new();
    wake->ready = condition_new();
    owns(wake, release_mutex, wake->lock);
    owns(wake, release_condition, wake->ready);
    bridge->wake = wake;
    return hold(bridge);
}

void exact_ibex_local_bridge_free(void *raw) {
    HOST_CALL;
    if (raw)
        let_go(raw);
}

void exact_ibex_local_bridge_cancel(void *raw) {
    HOST_CALL;
    if (!raw)
        return;
    struct local_bridge *bridge = raw;
    struct local_wake *wake = bridge->wake;
    mutex_lock(wake->lock);
    bridge->state.cancelled = true;
    bridge->state.events = (struct local_event_list){};
    condition_broadcast(wake->ready);
    mutex_unlock(wake->lock);
}

void exact_ibex_local_bridge_complete(void *raw, uint64_t id, bool ok, const uint8_t *body, size_t length) {
    HOST_CALL;
    if (!raw)
        return;
    struct local_bridge *bridge = raw;
    struct local_wake *wake = bridge->wake;
    mutex_lock(wake->lock);
    if (!bridge->state.cancelled) {
        struct u8_list bytes = {};
        if (body && length > UINT32_MAX)
            ok = false;
        else if (body && length)
            bytes = (struct u8_list){copied(body, length), (uint32_t)length, (uint32_t)length};
        PUSH(&bridge->state.events, {.kind = LOCAL_EVENT_DONE, .done = {id, ok, bytes}});
        condition_signal(wake->ready);
    }
    mutex_unlock(wake->lock);
}

static bool local_bridge_is_cancelled(struct local_bridge *self) {
    struct local_wake *wake = self->wake;
    mutex_lock(wake->lock);
    bool cancelled = self->state.cancelled;
    mutex_unlock(wake->lock);
    return cancelled;
}

struct local_event local_bridge_recv(struct local_bridge *self) {
    struct local_wake *wake = self->wake;
    mutex_lock(wake->lock);
    while (!self->state.cancelled && !self->state.events.count) {
        thread_idle_begin();
        condition_wait(wake->ready, wake->lock);
        thread_idle_end();
    }
    struct local_event next = {.kind = LOCAL_EVENT_CANCEL};
    if (!self->state.cancelled)
        next = *POP_FRONT(&self->state.events);
    mutex_unlock(wake->lock);
    return next;
}

const struct modules_row *ibex_local_operation(const struct plan *plan,
                                               const struct ibex_local_request *request, bool background) {
    if (!slice_starts(request->package, TEXT("local/")))
        return nullptr;
    if (background && slice_contains(request->operation, TEXT(".")))
        return nullptr;
    EACH (row, plan->modules) {
        if (background && (!row->send || row->live))
            continue;
        if (slice_equal(plan_str(plan, row->package), request->package) &&
            slice_equal(plan_str(plan, row->declared), request->operation))
            return row;
    }
    return nullptr;
}

MAP(local_pending, uint64_t, struct js_value_shape, u64_order);

// Keep every collected value needed after a wait reachable while the host is outside the heap.
struct local_wake_call {
    struct local_bridge *bridge;
    const struct ibex_runtime *provider;
    void *job;
    struct local_pending pending;
};

static void complete_local(struct local_wake_call *call, struct local_event event) {
    struct js_value_shape shape;
    if (!local_pending_remove(&call->pending, event.done.id, &shape))
        return;
    call->pending.at[call->pending.count] = (struct local_pending_entry){};
    struct u8_list_api_call_failure_result result = {};
    struct u8_list bytes = {};
    if (app_modules_provider_reply(event.done.ok, event.done.body, &bytes, &result.error)) {
        struct api_call_failure_kind_slice_pair failure = {};
        result.ok = app_modules_decode_value(&shape, bytes, &result.value, &failure);
        if (!result.ok)
            result.error = api_call_failure_new(failure.first, failure.second);
    }
    call->provider->complete_reply(call->job, event.done.id, result);
}

static bool run_local(struct apple_ibex_carrier *holder, struct local_wake_call *call, void *swift_ctx,
                      ibex_local_start start, const uint8_t **out_ptr, size_t *out_len) {
    struct ibex_session *session = holder->carrier;
    const struct plan *plan = &session->plan;
    while (!local_bridge_is_cancelled(call->bridge)) {
        struct api_reply reply = {};
        if (call->provider->take_reply(call->job, &reply))
            return apple_ibex_carrier_write_reply(holder, reply, out_ptr, out_len);
        bool inline_reply = false;
        struct ibex_local_requests requests = call->provider->take_requests(call->job);
        EACH (req, requests) {
            if (local_bridge_is_cancelled(call->bridge)) {
                holder->error = TEXT("background wake expired");
                return false;
            }
            const struct modules_row *row = ibex_local_operation(plan, req, true);
            struct u8_list_js_value_shape_pair wired = {};
            struct slice message = TEXT("unlinked app operation");
            if (!row || !app_modules_wire(plan, row, req->args, &wired, &message)) {
                struct u8_list_api_call_failure_result result = {
                    .error = api_call_failure_new(API_CALL_FAILURE_KIND_UNAVAILABLE, message)};
                call->provider->complete_reply(call->job, req->id, result);
                inline_reply = true;
                continue;
            }
            struct slice target = format("{}.{}", req->package, req->operation);
            local_pending_put(&call->pending, req->id, wired.second);
            start(swift_ctx, req->id, (const uint8_t *)target.at, target.length,
                  wired.first.at, wired.first.count);
        }
        if (inline_reply)
            continue;
        if (!call->pending.count) {
            holder->error = TEXT("background handler stalled without pending module calls");
            return false;
        }
        struct local_event event = local_bridge_recv(call->bridge);
        if (event.kind == LOCAL_EVENT_CANCEL)
            break;
        complete_local(call, event);
    }
    holder->error = TEXT("background wake expired");
    return false;
}

bool exact_ibex_carrier_call_local(void *raw, void *bridge_raw, const uint8_t *source, size_t source_len,
                                   const uint8_t *args, size_t args_len, void *swift_ctx,
                                   ibex_local_start start_cb, const uint8_t **out_ptr, size_t *out_len) {
    HOST_CALL;
    if (!raw || !bridge_raw || !source || !out_ptr || !out_len || !start_cb)
        return false;
    *out_ptr = nullptr;
    *out_len = 0;
    struct apple_ibex_carrier *holder = raw;
    struct slice name = {};
    struct u8_list bytes = {};
    if (!read_call(holder, source, source_len, args, args_len, &name, &bytes))
        return false;
    if (local_bridge_is_cancelled(bridge_raw)) {
        holder->error = TEXT("background wake expired");
        return false;
    }
    struct ibex_session *session = holder->carrier;
    if (!session)
        return false;
    struct local_wake_call *call = hold(NEW(struct local_wake_call));
    call->bridge = bridge_raw;
    call->provider = session->provider;
    call->job = call->provider->start_local_call(session->runtime, name, bytes);
    bool ok = run_local(holder, call, swift_ctx, start_cb, out_ptr, out_len);
    call->provider->drop_call(call->job);
    let_go(call);
    return ok;
}
#endif
