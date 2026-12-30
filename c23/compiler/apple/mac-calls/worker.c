// apple/src/mac_calls.rs
#include "work.h"
#include "../ibex-carrier.h"
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
#include "../url-session.h"
#endif

#if EXACT_MAC_STORE || APPLE_SESSION_IBEX_CARRIER
// The thread owns these values across waits. It never borrows a session.
struct mac_thread {
    struct channel_receiver *receive;
    struct channel_sender *send;
    struct mac_calls_wake wake;
    struct boot_bytes plan;
    struct u8_list bytecode;
    struct slice library;
    struct runtime runtime;
#if EXACT_MAC_STORE
    void *store;
    struct slice store_error;
#endif
#if APPLE_SESSION_IBEX_CARRIER && APPLE_SESSION_APP_MODULES
    struct jobs jobs;
#endif
#if APPLE_SESSION_DATA_ACTOR
    struct actor_sources sources;
    struct scope initial;
#if EXACT_APP_HTTP
    struct channel_sender *resume;
#endif
#endif
};

struct runtime runtime_open([[maybe_unused]] struct u8_list plan, [[maybe_unused]] struct u8_list bytecode,
                            [[maybe_unused]] struct slice library) {
    struct runtime runtime = {};
#if APPLE_SESSION_IBEX_CARRIER
    runtime.ibex = exact_ibex_carrier_create(plan.at, plan.count, bytecode.at, bytecode.count);
#endif
    return runtime;
}

#if EXACT_MAC_STORE
static struct api_reply store_call(struct mac_thread *self, struct slice source, struct u8_list args) {
    if (!self->store)
        return runtime_unavailable(self->store_error);
    return MAC_STORE.call(self->store, source, args);
}

static bool discard_draft(struct mac_thread *self) {
    struct plan_value args = plan_value_list((struct plan_value_list){});
    struct api_reply reply = store_call(self, TEXT("discardDraft"), plan_value_to_bytes(&args));
    struct plan_value value;
    struct plan_error error;
    return reply.kind == API_REPLY_CALLED && reply.called.ok
           && plan_value_from_bytes(reply.called.value, &value, &error) && value.kind == PLAN_VALUE_BOOL
           && value.bool_;
}

static void discard_message(void *raw) {
    struct mac_message *message = raw;
    if (message->discard.release)
        mac_calls_wake_drop(&message->discard);
}
#endif

static void finish_thread(struct mac_thread *self) {
#if APPLE_SESSION_DATA_ACTOR
    if (self->jobs.actor.vm)
        actor_drop(&self->jobs.actor);
#if EXACT_APP_HTTP
    channel_sender_drop(self->resume);
#endif
#endif
#if APPLE_SESSION_IBEX_CARRIER && APPLE_SESSION_APP_MODULES
    jobs_drop(&self->jobs);
#endif
#if APPLE_SESSION_IBEX_CARRIER
    exact_ibex_carrier_free(self->runtime.ibex);
#endif
#if EXACT_MAC_STORE
    channel_receiver_drain_drop(self->receive, discard_message);
    if (self->store)
        MAC_STORE.close(self->store);
#else
    channel_receiver_drop(self->receive);
#endif
#if APPLE_SESSION_IBEX_CARRIER && APPLE_SESSION_APP_MODULES
    channel_sender_drop(self->jobs.dispatch);
#endif
    channel_sender_drop(self->send);
    mac_calls_wake_drop(&self->wake);
}

static void drop_plan(struct mac_thread *self) {
#if EXACT_MACOS
    boot_bytes_storage_drop(&self->plan.value);
#endif
    self->plan = (struct boot_bytes){};
}

static mac_answers run_batch(struct mac_thread *self, const struct mac_calls_request *request) {
    mac_answers answers = {};
    EACH (call, request->calls.first) {
#if EXACT_MAC_STORE
        if (!APPLE_SESSION_IBEX_CARRIER || slice_list_has(slice_lines(MAC_STORE.sources), call->source)) {
            struct api_reply reply = store_call(self, call->source, call->args);
            PUSH(&answers, ((typeof(*answers.at)){call->capability, reply}));
            continue;
        }
#endif
#if APPLE_SESSION_IBEX_CARRIER
        struct data_capability data = mac_data(call->capability);
#if APPLE_SESSION_APP_MODULES
        struct api_call_data_capability item = {data, call->target, call->source, call->args};
        struct api_call_data_capability_list one = {&item, 1, 1};
#if APPLE_SESSION_DATA_ACTOR
        struct data_capability_api_reply_pair_list done =
            jobs_start(&self->jobs, &self->runtime, one, request->calls.second);
#else
        struct data_capability_api_reply_pair_list done = jobs_start(&self->jobs, &self->runtime, one);
#endif
        EACH (pair, done)
            PUSH(&answers, ((typeof(*answers.at)){mac_ordinary(pair->first), pair->second}));
#else
        struct capability_info info = core_engine_core_engine_info(&data);
#if EXACT_APP_HTTP
        if (self->runtime.http)
            mac_http_enter(self->runtime.http, info.ticket);
#endif
        struct slice_protocol_kind_pair_option target = {true, {call->target, capability_info_kind(&info)}};
        struct api_reply reply =
            apple_ibex_carrier_reply(self->runtime.ibex, target, call->source, call->args);
        PUSH(&answers, ((typeof(*answers.at)){call->capability, reply}));
#endif
#endif
    }
    return answers;
}

static bool dispatch(struct mac_thread *self, struct mac_message message) {
#if EXACT_MAC_STORE
    if (message.discard.release) {
        mac_calls_wake_post(&message.discard, !discard_draft(self));
        mac_calls_wake_drop(&message.discard);
        return true;
    }
#endif
    mac_answers answers = {};
    struct mac_calls_request *request = &message.request;
#if APPLE_SESSION_IBEX_CARRIER && APPLE_SESSION_APP_MODULES
    struct data_capability_api_reply_pair_list done = {};
#endif
    switch (request->kind) {
    case MAC_CALLS_REQUEST_CALLS:
        answers = run_batch(self, request);
        break;
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
    case MAC_CALLS_REQUEST_CONFIGURE:
#if APPLE_SESSION_DATA_ACTOR
        actor_configure_http(&self->jobs.actor, request->configure, self->resume);
#endif
        self->runtime.http = request->configure.owner;
        if (!apple_ibex_configure_http(self->runtime.ibex, request->configure))
            mac_calls_wake_post(&self->wake, true);
        return true;
#endif
#if APPLE_SESSION_DATA_ACTOR
#if EXACT_APP_HTTP
    case MAC_CALLS_REQUEST_FETCHED:
        done = actor_fetched(&self->jobs.actor, request->fetched.first, request->fetched.second,
                             request->fetched.third, self->jobs.dispatch);
        break;
#endif
    case MAC_CALLS_REQUEST_RESET:
        done = actor_reset(&self->jobs.actor, request->reset);
        break;
    case MAC_CALLS_REQUEST_CLOSE:
        return false;
#endif
#if APPLE_SESSION_IBEX_CARRIER && APPLE_SESSION_APP_MODULES
    case MAC_CALLS_REQUEST_COMPLETE:
#if EXACT_APP_HTTP
        if (self->runtime.http)
            mac_http_enter(self->runtime.http, request->complete.ticket);
#endif
        done = jobs_complete(&self->jobs, request->complete);
        break;
#endif
    }
#if APPLE_SESSION_IBEX_CARRIER && APPLE_SESSION_APP_MODULES
    EACH (pair, done)
        PUSH(&answers, ((typeof(*answers.at)){mac_ordinary(pair->first), pair->second}));
#endif
    if (answers.count && channel_send(self->send, &answers) != CHANNEL_OK)
        return false;
    mac_calls_wake_post(&self->wake, false);
    return true;
}

static void *call_thread(void *raw) {
    struct mac_thread *self = raw;
#if APPLE_SESSION_DATA_ACTOR
    struct slice error = {};
    if (!actor_new(self->sources, self->initial, self->bytecode, &self->jobs.actor, &error)) {
        mac_calls_wake_post(&self->wake, true);
        drop_plan(self);
        finish_thread(self);
        return nullptr;
    }
#endif
    self->runtime = runtime_open(boot_bytes_deref(&self->plan), self->bytecode, self->library);
    drop_plan(self);
    self->bytecode = (struct u8_list){};
#if EXACT_MAC_STORE
    self->store = MAC_STORE.open(self->library, &self->store_error);
#endif
#if APPLE_SESSION_IBEX_CARRIER
    struct apple_ibex_carrier *carrier = self->runtime.ibex;
    if (!carrier->carrier)
        mac_calls_wake_post(&self->wake, true);
#endif
    struct channel_receiver *receive = self->receive;
    for (;;) {
        thread_idle_begin();
        enum channel_answer status = channel_wait(receive);
        thread_idle_end();
        struct mac_message message;
        if (status != CHANNEL_OK || channel_try_receive(receive, &message) != CHANNEL_OK
            || !dispatch(self, message))
            break;
    }
    finish_thread(self);
    return nullptr;
}

bool worker_start(struct boot_bytes plan, struct u8_list bytecode, struct slice library,
                  struct mac_calls_wake wake,
#if APPLE_SESSION_DATA_ACTOR
                  struct actor_sources sources,
#endif
                  struct worker *out, struct slice *error) {
    struct mac_thread *state = NEW(struct mac_thread);
    *error = (struct slice){};
    state->plan = plan;
    state->bytecode = bytecode;
    state->library = library;
    state->wake = wake;
    struct channel_sender *requests = nullptr;
    struct channel_receiver *replies = nullptr;
#if APPLE_SESSION_DATA_ACTOR
    state->sources = sources;
    state->initial = actor_scope_new();
#endif
#if APPLE_SESSION_IBEX_CARRIER && APPLE_SESSION_APP_MODULES
    struct channel_sender *dispatch = nullptr;
    struct channel_receiver *nested = nullptr;
    if (!channel_open(sizeof(struct mac_dispatch), SIZE_MAX, &dispatch, &nested))
        goto failed;
    state->jobs.dispatch = dispatch;
#endif
    if (!channel_open(sizeof(struct mac_message), SIZE_MAX, &requests, &state->receive)
        || !channel_open(sizeof(mac_answers), SIZE_MAX, &state->send, &replies))
        goto failed;
#if APPLE_SESSION_DATA_ACTOR && EXACT_APP_HTTP
    state->resume = channel_sender_clone(requests);
#endif

    struct thread *thread;
    struct file_error failure;
    if (!thread_spawn(TEXT("exact.mac.calls"), 0, call_thread, state, &thread, &failure)) {
        *error = failure.text;
        goto failed;
    }
    thread_detach(thread);
    *out = (struct worker){
        .requests = requests,
        .replies = replies,
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
        .http = mac_http_new(),
#endif
#if APPLE_SESSION_DATA_ACTOR
        .scope = state->initial,
        .issued = actor_issued_new(sources),
#endif
#if APPLE_SESSION_IBEX_CARRIER && APPLE_SESSION_APP_MODULES
        .nested = nested,
#endif
    };
    return true;

failed:
    if (!error->length)
        *error = TEXT("Mac app worker could not open its channels");
    channel_sender_drop(requests);
    channel_receiver_drop(replies);
#if APPLE_SESSION_IBEX_CARRIER && APPLE_SESSION_APP_MODULES
    channel_receiver_drop(nested);
#endif
    drop_plan(state);
    finish_thread(state);
    return false;
}
#endif
