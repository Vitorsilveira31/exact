// android/hybrid/src/sources.rs and jni/window.rs
#include "../base/flags.h"
#if EXACT_ANDROID && EXACT_RUST_SOURCES
#include "hybrid-ibex.h"
#include "hybrid-window.h"
#include "../core-engine/data/events.h"

extern const struct hybrid_source_registration *hybrid_linked_sources(void) __attribute__((weak));

MAP(source_tickets, uint64_t, struct data_capability, u64_order);
struct hybrid_sources {
    const struct hybrid_source_registration *api;
    void *provider;
    struct source_tickets issued;
    bool dispatching;
    struct data_capability_list batch;
};

bool hybrid_sources_open(struct hybrid_session *s, void (*wake)(void *), struct slice *error) {
    const struct hybrid_source_registration *api = hybrid_linked_sources ? hybrid_linked_sources() : nullptr;
    if (!api) {
        *error = TEXT("the Android app source provider is not linked");
        return false;
    }
    struct slice_list names = queries_app_source_names(s->engine->plan);
    if (!slice_list_equal(names, api->names)) {
        *error = TEXT("plan and linked Rust app sources differ. Register the plan's app sources in order "
                      "with register_rust_sources!");
        return false;
    }
    if (!names.count)
        return true;
    void *provider = api->start && api->pump && api->close ? api->start(wake, s->waker) : nullptr;
    if (!provider) {
        *error = TEXT("the Android app source provider could not start");
        return false;
    }
    s->sources = BOX((struct hybrid_sources){.api = api, .provider = provider});
    return true;
}

void hybrid_sources_close(struct hybrid_session *s) {
    struct hybrid_sources *sources = s->sources;
    if (!sources)
        return;
    s->sources = nullptr;
    // Stop the worker before the session releases its reference to the Activity.
    sources->api->close(sources->provider);
}

bool hybrid_dispatch_sources(struct hybrid_session *s, uint64_t now_ms) {
    struct hybrid_sources *sources = s->sources;
    if (!sources || sources->dispatching)
        return false;
    uint64_t turn = core_engine_core_engine_next_turn_index(s->engine);
    struct u32_u32_pair before = hybrid_http_counts(s);
    sources->dispatching = true;
    sources->api->pump(sources->provider, s, now_ms);
    sources->dispatching = false;
    // A reply can become eligible only after the dispatch that issued its ticket returns.
    EACH (cap, sources->batch)
        source_tickets_put(&sources->issued, data_capability_ticket(cap), *cap);
    sources->batch = (struct data_capability_list){};
    struct u32_u32_pair after = hybrid_http_counts(s);
    return turn != core_engine_core_engine_next_turn_index(s->engine) || before.first != after.first
           || before.second != after.second;
}

static bool admitted(struct hybrid_session *s, const struct data_capability *cap) {
    enum verdict refusal;
    return core_engine_core_engine_check_reply_admitted(s->engine, cap, &refusal);
}

struct api_call_data_capability_list hybrid_source_calls(struct hybrid_session *s, uint64_t now_ms) {
    struct hybrid_sources *sources = s->sources;
    if (!sources)
        return (struct api_call_data_capability_list){};
    hybrid_drain_engine(s);
    hybrid_pump_loader(s, now_ms);
    struct api_call_data_capability_list calls = core_engine_core_engine_released_calls(s->engine);
    RETAIN(call, &calls, admitted(s, &call->capability));
    EACH (call, calls) {
        struct data_capability cap = data_capability_clone(&call->capability);
        if (sources->dispatching)
            PUSH(&sources->batch, cap);
        else
            source_tickets_put(&sources->issued, data_capability_ticket(&cap), cap);
    }
    return calls;
}

// HTTP drains the engine's mixed cancellation queue. Report only calls given to this provider.
struct u64_list hybrid_source_cancels(struct hybrid_session *s) {
    struct u64_list cancelled = {};
    if (!s->sources)
        return cancelled;
    hybrid_drain_engine(s);
    struct source_tickets *issued = &s->sources->issued;
    uint32_t kept = 0;
    EACH (entry, *issued) {
        if (admitted(s, &entry->value))
            issued->at[kept++] = *entry;
        else
            PUSH(&cancelled, entry->key);
    }
    for (uint32_t i = kept; i < issued->count; ++i)
        issued->at[i] = (struct source_tickets_entry){};
    issued->count = kept;
    return cancelled;
}

enum verdict hybrid_source_complete(struct hybrid_session *s, const struct data_capability *cap,
                                    struct u8_list_api_call_failure_result result, uint64_t now_ms) {
    hybrid_drain_engine(s);
    enum verdict refusal;
    bool accepted = core_engine_core_engine_check_reply_admitted(s->engine, cap, &refusal);
    uint64_t ticket = data_capability_ticket(cap);
    struct source_tickets *issued = s->sources ? &s->sources->issued : nullptr;
    const struct data_capability *own = issued ? source_tickets_get(*issued, ticket) : nullptr;
    if (!own)
        return accepted ? VERDICT_REPLY_REFUSED : refusal;
    struct api_reply reply = {.kind = API_REPLY_CALLED, .called = result};
    enum verdict verdict = accepted ? core_engine_core_engine_deliver(s->engine, cap, reply) : refusal;
    // Ticket numbers can coincide across sessions. Only the original capability retires the ticket.
    if (!admitted(s, own)) {
        source_tickets_remove(issued, ticket, nullptr);
        issued->at[issued->count] = (struct source_tickets_entry){};
    }
    if (accepted) {
        hybrid_drain_engine(s);
        hybrid_pump_loader(s, now_ms);
    }
    return verdict;
}

JNIEXPORT jboolean JNICALL Java_exact_android_RustSources_wake(JNIEnv *, jclass, jlong handle, jlong now_ms) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    uint64_t now = now_ms > 0 ? (uint64_t)now_ms : 0;
    return s && (hybrid_wake_window(s, now) || hybrid_dispatch_sources(s, now));
}
#endif
