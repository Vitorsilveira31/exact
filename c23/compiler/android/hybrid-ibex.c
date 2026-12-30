// android/hybrid/src/core_engine.rs and engine/core-engine/src/ibex_carrier.rs
#include "../base/flags.h"
#if EXACT_ANDROID && ANDROID_IBEX_CARRIER
#include "hybrid-ibex.h"
#include "../core-engine/data/events.h"
#if EXACT_APP_HTTP
#include "hybrid-app-http.h"
#endif

bool hybrid_ibex_open(struct hybrid_session *s, struct u8_list code, struct slice *error) {
    if (!code.count) {
        if (!queries_has_app_sources(s->engine->plan))
            return true;
        *error = TEXT("plan declares app sources but app.ibc bytecode was not provided");
        return false;
    }
#if EXACT_IBEX_VM
    const struct hybrid_ibex_runtime *api = hybrid_ibex_provider();
    struct slice why = {};
    void *runtime = api->open(s->engine->plan, code, nullptr, &why);
    if (!runtime) {
        *error = format("open_ibex_carrier: {}", why);
        return false;
    }
    s->ibex = BOX((struct hybrid_ibex){api, runtime, code});
    return true;
#else
    *error = TEXT("open_ibex_carrier: the Android runtime is not linked");
    return false;
#endif
}

void hybrid_ibex_close(struct hybrid_session *s) {
#if EXACT_APP_HTTP
    hybrid_close_app_http(s);
#endif
#if EXACT_LOCAL_CALLS
    hybrid_close_local(s);
#endif
    if (s->ibex) {
        s->ibex->api->close(s->ibex->runtime);
        s->ibex = nullptr;
    }
}

static struct api_reply refused(void) {
    struct api_call_failure error =
        api_call_failure_new(API_CALL_FAILURE_KIND_UNAVAILABLE, TEXT("the app's runtime is unavailable"));
    return (struct api_reply){.kind = API_REPLY_CALLED, .called = {.error = error}};
}

struct api_reply hybrid_ibex_answer(struct hybrid_session *s, const struct api_call_data_capability *call) {
    return s->ibex ? s->ibex->api->answer(s->ibex->runtime, call) : refused();
}

#if EXACT_LOCAL_CALLS
struct hybrid_job {
    const struct hybrid_ibex_runtime *api;
    void *call;
};

void *hybrid_ibex_begin(struct hybrid_ibex *ibex, const struct api_call_data_capability *call) {
    if (!ibex)
        return nullptr;
    void *job = ibex->api->start(ibex->runtime, call);
    return job ? BOX((struct hybrid_job){ibex->api, job}) : nullptr;
}

void *hybrid_ibex_start(struct hybrid_session *s, const struct api_call_data_capability *call) {
    return hybrid_ibex_begin(s->ibex, call);
}

bool hybrid_ibex_take_reply(void *call, struct api_reply *out) {
    struct hybrid_job *job = call;
    if (!job) {
        *out = refused();
        return true;
    }
    struct api_reply reply;
    if (!job->api->take_reply(job->call, &reply))
        return false;
    *out = api_reply_clone(&reply);
    return true;
}

struct hybrid_ibex_requests hybrid_ibex_take_requests(void *call) {
    struct hybrid_job *job = call;
    struct hybrid_ibex_requests from = job->api->take_requests(job->call);
    struct hybrid_ibex_requests requests = {};
    // The worker may retire the call before its owner receives a queued request.
    EACH (request, from) {
        struct hybrid_ibex_request copy = {
            request->id, slice_copy(request->package), slice_copy(request->operation),
            u8_list_clone(request->args),
        };
        PUSH(&requests, copy);
    }
    return requests;
}

bool hybrid_ibex_complete(void *call, uint64_t id, const struct u8_list_api_call_failure_result *result) {
    struct hybrid_job *job = call;
    return job && job->api->complete(job->call, id, result);
}

void hybrid_ibex_drop(void *call) {
    struct hybrid_job *job = call;
    if (job)
        job->api->drop(job->call);
}
#else
bool hybrid_drive_ibex(struct hybrid_session *s) {
    if (!s->ibex)
        return false;
    bool progress = false;
    for (unsigned round = 0; round < 64; ++round) {
        progress |= core_engine_core_engine_sync_auth_fence(s->engine);
        struct api_call_data_capability_list calls = core_engine_core_engine_released_calls(s->engine);
        if (!calls.count)
            break;
        EACH (call, calls) {
            if (core_engine_core_engine_sync_auth_fence(s->engine)) {
                progress = true;
                break;
            }
            enum verdict refusal;
            if (!core_engine_core_engine_check_reply_admitted(s->engine, &call->capability, &refusal))
                continue;
            struct api_reply reply = hybrid_ibex_answer(s, call);
            progress = true;
            if (core_engine_core_engine_sync_auth_fence(s->engine))
                break;
            core_engine_core_engine_deliver(s->engine, &call->capability, reply);
        }
    }
    return progress;
}
#endif
#endif
