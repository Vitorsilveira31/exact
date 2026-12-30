// apple/src/mac_calls/actor.rs
#include "work.h"
#include "../ibex-actor.h"
#include "../../base/host.h"
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
#include "../url-session.h"
#endif

#if (EXACT_MAC_STORE || APPLE_SESSION_IBEX_CARRIER) && APPLE_SESSION_DATA_ACTOR
// actor.rs:32-34
struct slice_option actor_sources_find(struct actor_sources self, struct slice source) {
    EACH (name, slice_lines(self.value))
        if (slice_equal(*name, source))
            return (struct slice_option){true, *name};
    return (struct slice_option){};
}

// actor.rs:38-43
struct actor_issued actor_issued_new(struct actor_sources sources) {
    return (struct actor_issued){.sources = sources};
}

// actor.rs:45-52
void actor_issued_record(struct actor_issued *self, struct api_call_data_capability_list calls,
                         uint64_t epoch) {
    EACH (call, calls) {
        struct slice_option name = actor_sources_find(self->sources, call->source);
        if (name.some)
            u64_u64_slice_pair_map_put(&self->epochs, data_capability_info(&call->capability).ticket,
                                       (struct u64_slice_pair){epoch, name.value});
    }
}

// actor.rs:54-61
struct api_reply actor_issued_settle(struct actor_issued *self, uint64_t ticket, uint64_t epoch,
                                     struct api_reply reply) {
    struct u64_slice_pair issued;
    if (u64_u64_slice_pair_map_remove(&self->epochs, ticket, &issued) && issued.first != epoch)
        return runtime_unavailable(format("{}: [js:retired]", issued.second));
    return reply;
}

#if EXACT_APP_HTTP
LIST(actor_http_owners, void *);
struct actor_http_scope {
    struct mutex *lock;
    struct actor_http_owners owners;
};

static void actor_free_lock(void *lock) {
    mutex_free(lock);
}
#endif

struct scope actor_scope_new(void) {
    struct scope scope = scope_default();
#if EXACT_APP_HTTP
    struct actor_http_scope *http = NEW(struct actor_http_scope);
    http->lock = mutex_new();
    owns(http, actor_free_lock, http->lock);
    scope.http = http;
#endif
    return scope;
}

void scope_advance(struct scope *self, uint64_t epoch) {
    scope_invalidate(self);
    *self = actor_scope_new();
    self->epoch = epoch;
}

void scope_invalidate(const struct scope *self) {
    __atomic_fetch_add(self->generation, 1, __ATOMIC_ACQ_REL);
#if EXACT_APP_HTTP
    struct actor_http_scope *http = self->http;
    if (http) {
        mutex_lock(http->lock);
        struct actor_http_owners owners = TAKE(&http->owners);
        mutex_unlock(http->lock);
        EACH (owner, owners)
            mac_http_retain(*owner, nullptr);
    }
#endif
}

struct lease scope_capture(const struct scope *self) {
    return (struct lease){*self, __atomic_load_n(self->generation, __ATOMIC_ACQUIRE)};
}

bool lease_live(const struct lease *self, uint64_t epoch) {
    return self->first.epoch == epoch && lease_current(self);
}

bool lease_current(const struct lease *self) {
    return __atomic_load_n(self->first.generation, __ATOMIC_ACQUIRE) == self->second;
}

#if APPLE_SESSION_IBEX_CARRIER && APPLE_SESSION_APP_MODULES
struct actor_call {
    const void *instance;
    struct data_capability cap;
    struct slice source;
};
MAP(actor_calls, uint64_t, struct actor_call, u64_order);

struct actor_operation {
    const void *instance;
    uint64_t id;
    struct lease lease;
    struct data_capability cap;
};

bool actor_new(struct actor_sources sources, struct scope scope, struct u8_list bytes, struct actor *out,
               struct slice *error) {
    void *vm = IBEX_ACTOR_RUNTIME.new_stateful(scope.epoch, error);
    if (!vm)
        return false;
    *out = (struct actor){
        .sources = sources,
        .scope = scope,
        .vm = vm,
        .digest = core_sha256_sha256(bytes),
        .calls = NEW(struct actor_calls),
    };
    return true;
}

void actor_drop(struct actor *self) {
    scope_invalidate(&self->scope);
    IBEX_ACTOR_RUNTIME.close(self->vm);
    *self = (struct actor){};
}

struct data_capability_api_reply_pair_list actor_reset(struct actor *self, struct scope scope) {
    IBEX_ACTOR_RUNTIME.retire(self->vm);
    self->scope = scope;
    return actor_answers(self);
}

struct data_capability_api_reply_pair_list actor_answers(struct actor *self) {
    struct slice diagnostic;
    while (IBEX_ACTOR_RUNTIME.take_diagnostic(self->vm, &diagnostic))
        print_error(format("dataActor {}\n", diagnostic));
    struct actor_calls *calls = self->calls;
    struct data_capability_api_reply_pair_list answers = {};
    struct ibex_actor_ticket ticket;
    struct api_reply reply;
    while (IBEX_ACTOR_RUNTIME.take_reply(self->vm, &ticket, &reply)) {
        const struct actor_call *found = actor_calls_get(*calls, ticket.id);
        if (found && found->instance == ticket.instance) {
            PUSH(&answers, {found->cap, reply});
            actor_calls_remove(calls, ticket.id, nullptr);
            continue;
        }
        // A reply with no matching instance makes every remaining ticket unreliable.
        scope_invalidate(&self->scope);
        IBEX_ACTOR_RUNTIME.retire(self->vm);
        while (IBEX_ACTOR_RUNTIME.take_reply(self->vm, &ticket, &reply)) {}
        EACH (pending, *calls) {
            struct slice reason = format("{}: invalid actor ticket", pending->value.source);
            PUSH(&answers, {pending->value.cap, runtime_unavailable(reason)});
        }
        *calls = (struct actor_calls){};
        break;
    }
    return answers;
}

#if EXACT_APP_HTTP
struct actor_transport {
    struct sender_data_capability sender;
    struct channel_sender *resume;
};

struct actor_fetch {
    struct actor_transport transport;
    void *fetch;
    struct lease lease;
    struct data_capability cap;
};

void actor_configure_http(struct actor *self, struct sender_data_capability sender, struct channel_sender *resume) {
    IBEX_ACTOR_RUNTIME.enable_http(self->vm);
    sender.owner = nullptr;
    self->http = BOX((struct actor_transport){sender, resume});
}

static void finish_fetch(struct actor_fetch *work) {
    struct actor_http_scope *http = work->lease.first.http;
    void *owner = work->transport.sender.owner;
    mutex_lock(http->lock);
    RETAIN(p, &http->owners, *p != owner);
    mutex_unlock(http->lock);
    mac_http_retain(owner, nullptr);
}

static void *run_fetch(void *raw) {
    struct actor_fetch *work = raw;
    void *reply = IBEX_ACTOR_RUNTIME.send_fetch(work->fetch, work->transport.sender);
    finish_fetch(work);
    struct mac_message message = {.request = {
        .kind = MAC_CALLS_REQUEST_FETCHED,
        .fetched = {reply, work->lease, work->cap},
    }};
    channel_send(work->transport.resume, &message);
    channel_sender_drop(work->transport.resume);
    return nullptr;
}

// Callers can share a pending operation. Only the scope and the exchange can cancel it.
static bool send_fetch(struct actor *self, void *fetch, struct lease lease, struct data_capability cap) {
    struct actor_http_scope *http = lease.first.http;
    if (!http || !self->http)
        return false;
    mutex_lock(http->lock);
    if (!lease_current(&lease)) {
        mutex_unlock(http->lock);
        return false;
    }
    void *owner = mac_http_actor_new();
    PUSH(&http->owners, owner);
    mutex_unlock(http->lock);
    struct actor_fetch *work = BOX((struct actor_fetch){*(struct actor_transport *)self->http, fetch, lease, cap});
    work->transport.sender.owner = owner;
    work->transport.resume = channel_sender_clone(work->transport.resume);
    struct thread *thread;
    struct file_error error;
    if (!thread_spawn(TEXT("exact.actor.http"), 0, run_fetch, work, &thread, &error)) {
        finish_fetch(work);
        channel_sender_drop(work->transport.resume);
        return false;
    }
    thread_detach(thread);
    return true;
}
#endif

static struct data_capability_api_reply_pair_list actor_drain(struct actor *self, const void *instance,
    struct data_capability cap, struct lease lease, struct channel_sender *dispatch) {
    struct ibex_local_request request;
    while (IBEX_ACTOR_RUNTIME.take_request(self->vm, &request)) {
        struct mac_dispatch message = {
            .capability = cap,
            .request = BOX(request),
            .id = request.id,
            .lease = {true, lease},
            .actor = BOX((struct actor_operation){instance, request.id, lease, cap}),
        };
        if (channel_send(dispatch, &message) != CHANNEL_OK) {
            IBEX_ACTOR_RUNTIME.retire(self->vm);
            break;
        }
    }
#if EXACT_APP_HTTP
    void *fetch;
    while ((fetch = IBEX_ACTOR_RUNTIME.take_fetch(self->vm)))
        if (!send_fetch(self, fetch, lease, cap))
            IBEX_ACTOR_RUNTIME.retire(self->vm);
#endif
    if (IBEX_ACTOR_RUNTIME.instance(self->vm) != instance)
        scope_invalidate(&self->scope);
    return actor_answers(self);
}

struct data_capability_api_reply_pair_list actor_start(struct actor *self, void *ibex,
    struct api_call_data_capability call, struct lease lease, struct channel_sender *dispatch) {
    struct data_capability cap = call.capability;
    if (!lease_current(&lease) || lease.first.generation != self->scope.generation)
        return LIST_OF(struct data_capability_api_reply_pair_list,
                       {cap, runtime_unavailable(format("{}: [js:retired]", call.source))});
    struct capability_info info = data_capability_info(&cap);
#if EXACT_APP_HTTP
    if (self->http && capability_info_kind(&info).kind != PROTOCOL_KIND_ONE_SHOT)
        return LIST_OF(struct data_capability_api_reply_pair_list,
                       {cap, runtime_unavailable(TEXT("Use a one-shot call for actor HTTP"))});
#endif
    struct ibex_actor_identity identity = {info.session, self->scope.epoch, self->digest, info.generation};
    IBEX_ACTOR_RUNTIME.bind(self->vm, identity);
    const void *instance = IBEX_ACTOR_RUNTIME.instance(self->vm);
    struct ibex_actor_ticket ticket;
    struct api_call_failure error;
    if (!IBEX_ACTOR_RUNTIME.start_local_call(self->vm, instance, ibex, call.source, call.args, &ticket, &error)) {
        struct data_capability_api_reply_pair_list answers = actor_drain(self, instance, cap, lease, dispatch);
        PUSH(&answers, {cap, {.kind = API_REPLY_CALLED, .called = {.ok = false, .error = error}}});
        return answers;
    }
    struct actor_call pending = {ticket.instance, cap, call.source};
    actor_calls_put(self->calls, ticket.id, pending);
    return actor_drain(self, instance, cap, lease, dispatch);
}

struct data_capability_api_reply_pair_list actor_complete(struct actor *self, void *actor,
    struct u8_list_api_call_failure_result_option result, struct channel_sender *dispatch) {
    const struct actor_operation *op = actor;
    if (!lease_current(&op->lease))
        return (struct data_capability_api_reply_pair_list){};
    const void *instance = IBEX_ACTOR_RUNTIME.instance(self->vm);
    struct u8_list_api_call_failure_result reply = result.some ? result.value
        : (struct u8_list_api_call_failure_result){
            .ok = false,
            .error = api_call_failure_new(API_CALL_FAILURE_KIND_UNAVAILABLE, TEXT("module operation cancelled")),
        };
    IBEX_ACTOR_RUNTIME.complete_reply(self->vm, op->instance, op->id, reply);
    return actor_drain(self, instance, op->cap, op->lease, dispatch);
}

#if EXACT_APP_HTTP
struct data_capability_api_reply_pair_list actor_fetched(struct actor *self, void *reply,
    struct lease lease, struct data_capability cap, struct channel_sender *dispatch) {
    if (!lease_current(&lease))
        return (struct data_capability_api_reply_pair_list){};
    const void *instance = IBEX_ACTOR_RUNTIME.instance(self->vm);
    IBEX_ACTOR_RUNTIME.complete_fetch(self->vm, reply);
    return actor_drain(self, instance, cap, lease, dispatch);
}
#endif
#endif
#endif
