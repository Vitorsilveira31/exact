// android/hybrid/src/sources.rs, register_rust_sources!
#include "../base/flags.h"
#if EXACT_ANDROID && EXACT_RUST_SOURCES
#include "hybrid-source-worker.h"
#include "../base/thread.h"
#include <stdatomic.h>

struct source_request {
    uint64_t ticket;
    struct slice source;
    struct u8_list args;
    atomic_bool cancelled;
};
struct source_response {
    uint64_t ticket;
    struct u8_list_api_call_failure_result result;
};
struct source_pending {
    struct data_capability cap;
    struct source_request *request;
};
MAP(pending_requests, uint64_t, struct source_pending, u64_order);

struct source_worker {
    app_query *query;
    void (*wake)(void *);
    void *context;
    struct channel_receiver *requests;
    struct channel_sender *responses;
};
struct source_owner {
    struct thread *thread;
    void (*wake)(void *);
    void *context;
    struct channel_sender *requests;
    struct channel_receiver *responses;
    struct pending_requests pending;
};

static void close_worker(struct source_worker *worker) {
    channel_receiver_drop(worker->requests);
    channel_sender_drop(worker->responses);
}

static void *work(void *context) {
    struct source_worker *worker = context;
    for (;;) {
        thread_idle_begin();
        enum channel_answer status = channel_wait(worker->requests);
        thread_idle_end();
        struct source_request *request;
        if (status != CHANNEL_OK || channel_try_receive(worker->requests, &request) != CHANNEL_OK)
            break;
        if (atomic_load(&request->cancelled))
            continue;
        struct source_response reply = {
            .ticket = request->ticket,
            .result = app_source_answer(worker->query, request->source, request->args),
        };
        if (atomic_load(&request->cancelled))
            continue;
        if (channel_send(worker->responses, &reply) != CHANNEL_OK)
            break;
        worker->wake(worker->context);
    }
    close_worker(worker);
    return nullptr;
}

void hybrid_worker_close(void *provider) {
    struct source_owner *owner = provider;
    EACH (entry, owner->pending)
        atomic_store(&entry->value.request->cancelled, true);
    channel_receiver_drop(owner->responses);
    channel_sender_drop(owner->requests);
    if (owner->thread)
        thread_join(owner->thread);
}

void *hybrid_worker_start(app_query *query, void (*wake)(void *), void *context) {
    struct source_owner *owner = NEW(struct source_owner);
    owner->wake = wake;
    owner->context = context;
    struct source_worker *worker =
        BOX((struct source_worker){.query = query, .wake = wake, .context = context});
    struct file_error error;
    if (!channel_open(sizeof(struct source_request *), SIZE_MAX, &owner->requests, &worker->requests)
        || !channel_open(sizeof(struct source_response), SIZE_MAX, &worker->responses, &owner->responses)
        || !thread_spawn(TEXT("exact-sources"), 0, work, worker, &owner->thread, &error)) {
        close_worker(worker);
        hybrid_worker_close(owner);
        return nullptr;
    }
    return owner;
}

static bool retire(struct source_owner *owner, uint64_t ticket, struct source_pending *pending) {
    if (!pending_requests_remove(&owner->pending, ticket, pending))
        return false;
    owner->pending.at[owner->pending.count] = (struct pending_requests_entry){};
    return true;
}

void hybrid_worker_pump(void *provider, struct hybrid_session *session, uint64_t now_ms) {
    struct source_owner *owner = provider;
    struct source_pending pending;
    struct u64_list cancelled = hybrid_source_cancels(session);
    EACH (ticket, cancelled)
        if (retire(owner, *ticket, &pending))
            atomic_store(&pending.request->cancelled, true);

    // Keep capabilities on the owner. A cancellation can overtake a reply already in the queue.
    struct source_response reply;
    enum channel_answer status;
    while ((status = channel_try_receive(owner->responses, &reply)) == CHANNEL_OK)
        if (retire(owner, reply.ticket, &pending))
            hybrid_source_complete(session, &pending.cap, reply.result, now_ms);
    if (status == CHANNEL_DISCONNECTED) {
        struct u8_list_api_call_failure_result failure = {
            .error = api_call_failure_new(API_CALL_FAILURE_KIND_UNAVAILABLE,
                                          TEXT("the app's source worker stopped"))};
        EACH (entry, owner->pending)
            hybrid_source_complete(session, &entry->value.cap, failure, now_ms);
        owner->pending = (struct pending_requests){};
    }

    struct api_call_data_capability_list calls = hybrid_source_calls(session, now_ms);
    bool disconnected = false;
    EACH (call, calls) {
        uint64_t ticket = data_capability_ticket(&call->capability);
        struct source_request *request = NEW(struct source_request);
        request->ticket = ticket;
        request->source = call->source;
        request->args = call->args;
        atomic_init(&request->cancelled, false);
        pending_requests_put(&owner->pending, ticket, (struct source_pending){call->capability, request});
        disconnected |= channel_send(owner->requests, &request) != CHANNEL_OK;
    }
    if (disconnected)
        owner->wake(owner->context);
}
#endif
