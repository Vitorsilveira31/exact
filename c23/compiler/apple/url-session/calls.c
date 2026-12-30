// js/ibex/src/capsec_carriers.rs, HttpCalls and PendingHop.
#include "relay.h"
#include "../../base/host.h"

#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
struct issued_call {
    struct data_capability capability;
    struct url_pending *pending;
};
LIST(issued_calls, struct issued_call);

struct url_session_owner {
    struct mutex *lock;
    struct issued_calls calls;
    uint64_t current;
    bool closed;
};

static void release_lock(void *lock) {
    mutex_free(lock);
}

void *mac_http_new(void) {
    struct url_session_owner *owner = NEW(struct url_session_owner);
    owner->lock = mutex_new();
    owns(owner, release_lock, owner->lock);
    return owner;
}

#if APPLE_SESSION_DATA_ACTOR
// Each actor fetch owns its cancellation table and uses ticket zero for all hops.
void *mac_http_actor_new(void) {
    struct url_session_owner *owner = mac_http_new();
    PUSH(&owner->calls, {});
    return owner;
}
#endif

void mac_http_enter(void *http, uint64_t ticket) {
    struct url_session_owner *owner = http;
    if (owner) {
        mutex_lock(owner->lock);
        owner->current = ticket;
        mutex_unlock(owner->lock);
    }
}

static struct issued_call *issued(struct url_session_owner *owner, uint64_t ticket) {
    EACH (call, owner->calls) {
        if (call->capability.info.ticket == ticket)
            return call;
    }
    return nullptr;
}

static void retire(struct url_session_owner *owner, struct issued_call *call) {
    url_session_cancel(call->pending);
    *call = *LAST(owner->calls);
    *LAST(owner->calls) = (struct issued_call){};
    owner->calls.count--;
}

void mac_http_issue(void *http, mac_batch calls) {
    struct url_session_owner *owner = http;
    mutex_lock(owner->lock);
    if (!owner->closed) {
        EACH (call, calls) {
            struct data_capability cap = mac_data(call->capability);
            struct issued_call *old = issued(owner, cap.info.ticket);
            if (old)
                retire(owner, old);
            PUSH(&owner->calls, {.capability = cap});
        }
    }
    mutex_unlock(owner->lock);
}

void mac_http_finish(void *http, mac_answers answers) {
    struct url_session_owner *owner = http;
    mutex_lock(owner->lock);
    EACH (answer, answers) {
        struct issued_call *call = issued(owner, mac_data(answer->first).info.ticket);
        if (call)
            retire(owner, call);
    }
    mutex_unlock(owner->lock);
}

void mac_http_retain(void *http, struct core_engine_core_engine *engine) {
    struct url_session_owner *owner = http;
    mutex_lock(owner->lock);
    if (!engine)
        owner->closed = true;
    for (uint32_t i = owner->calls.count; i; i--) {
        struct issued_call *call = &owner->calls.at[i - 1];
        if (!engine || !core_engine_core_engine_accepts_reply(engine, &call->capability))
            retire(owner, call);
    }
    mutex_unlock(owner->lock);
}

bool url_session_start(const struct sender_data_capability *sender, const struct url_request *request,
                       struct url_response *response, struct slice *error) {
    struct url_session_owner *owner = sender->owner;
    if (!owner) {
        *error = TEXT("HTTP call cancelled");
        return false;
    }
    mutex_lock(owner->lock);
    uint64_t ticket = owner->current;
    bool live = issued(owner, ticket) != nullptr;
    mutex_unlock(owner->lock);
    if (!live) {
        *error = TEXT("HTTP call cancelled");
        return false;
    }
    struct url_pending *pending = NEW(struct url_pending);
    struct url_response stream = {};
    TRY(url_session_prepare(sender, request, pending, &stream, error));

    // The issuer may have retired the capability while Swift prepared the suspended task.
    mutex_lock(owner->lock);
    struct issued_call *call = issued(owner, ticket);
    if (!call) {
        mutex_unlock(owner->lock);
        url_session_cancel(pending);
        url_session_discard(pending->relay);
        url_session_response_drop(&stream);
        *error = TEXT("HTTP call cancelled");
        return false;
    }
    pending->task.second(pending->task.first, true);
    url_session_cancel(call->pending);
    call->pending = pending;
    stream.ticket = ticket;
    stream.owner = owner;
    stream.pending = pending;
    mutex_unlock(owner->lock);
    if (!url_session_forward(pending->relay, error)) {
        url_session_response_drop(&stream);
        return false;
    }
    *response = stream;
    return true;
}

void url_session_release(struct url_response *response) {
    struct url_session_owner *owner = response->owner;
    if (!owner)
        return;
    mutex_lock(owner->lock);
    struct issued_call *call = issued(owner, response->ticket);
    if (call && call->pending == response->pending) {
        url_session_cancel(call->pending);
        call->pending = nullptr;
    }
    mutex_unlock(owner->lock);
}
#endif
