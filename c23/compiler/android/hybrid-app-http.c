// android/hybrid/src/app_http.rs (LLP 1209.001 D1)
#include "../base/flags.h"
#if EXACT_ANDROID && EXACT_APP_HTTP
#include "hybrid-app-http.h"
#include "hybrid-app-transport.h"
#include "hybrid-ibex.h"

enum job_kind { HTTP_JOB_START, HTTP_JOB_COMPLETE, HTTP_JOB_RETIRE };
struct http_job {
    enum job_kind kind;
    uint64_t ticket;
    union {
        struct api_call_data_capability call;
        struct {
            uint64_t request;
            struct u8_list_api_call_failure_result result;
        } complete;
    };
};
struct http_event {
    uint64_t ticket;
    bool replied;
    struct api_reply reply;
    struct hybrid_ibex_requests requests;
};
struct http_issued {
    struct data_capability cap;
    uint64_t activation;
};
struct waiting_call {
    void *job;
};
MAP(waiting_calls, uint64_t, struct waiting_call, u64_order);
MAP(http_issued_map, uint64_t, struct http_issued, u64_order);
MAP(http_modules, uint64_t, struct u64_u64_pair, u64_order);

struct http_worker {
    const struct plan *plan;
    struct hybrid_ibex ibex;
    struct hybrid_http_transport transport;
    struct channel_receiver *jobs;
    struct channel_sender *events;
    struct waiting_calls waiting;
};

struct hybrid_app_http {
    struct hybrid_http_client *client;
    struct http_issued_map issued;
    struct http_modules modules;
    struct channel_sender *jobs;
    struct channel_receiver *events;
    struct http_worker *idle;
};

static struct api_reply failed(void) {
    struct api_call_failure failure =
        api_call_failure_new(API_CALL_FAILURE_KIND_UNAVAILABLE, TEXT("the app's HTTP worker stopped"));
    return (struct api_reply){.kind = API_REPLY_CALLED, .called = {.error = failure}};
}

static bool post(struct http_worker *worker, struct http_event event) {
    if (channel_send(worker->events, &event) != CHANNEL_OK)
        return false;
    hybrid_http_wake(worker->transport.client);
    return true;
}

static bool run_job(struct http_worker *worker, const struct http_job *job) {
    struct hybrid_http_client *client = worker->transport.client;
    client->ticket = job->ticket;
    struct waiting_call waiting = {};
    if (job->kind != HTTP_JOB_START) {
        if (!waiting_calls_remove(&worker->waiting, job->ticket, &waiting))
            return true;
        worker->waiting.at[worker->waiting.count] = (struct waiting_calls_entry){};
    }
    mutex_lock(client->lock);
    bool live = u64_set_has(client->issued, job->ticket);
    mutex_unlock(client->lock);
    if (!live || job->kind == HTTP_JOB_RETIRE) {
        hybrid_ibex_drop(waiting.job);
        return true;
    }
    struct http_event event = {.ticket = job->ticket};
    if (job->kind == HTTP_JOB_START)
        waiting.job = hybrid_ibex_begin(&worker->ibex, &job->call);
    else if (!hybrid_ibex_complete(waiting.job, job->complete.request, &job->complete.result)) {
        hybrid_ibex_drop(waiting.job);
        event.replied = true;
        event.reply = failed();
        return post(worker, event);
    }
    event.replied = hybrid_ibex_take_reply(waiting.job, &event.reply);
    if (event.replied)
        hybrid_ibex_drop(waiting.job);
    else {
        event.requests = hybrid_ibex_take_requests(waiting.job);
        waiting_calls_put(&worker->waiting, job->ticket, waiting);
    }
    return post(worker, event);
}

static void close_channels(struct http_worker *worker) {
    channel_receiver_drop(worker->jobs);
    channel_sender_drop(worker->events);
}

static void *work(void *context) {
    struct http_worker *worker = context;
    struct slice error = {};
    struct hybrid_ibex *ibex = &worker->ibex;
    ibex->runtime = ibex->api->open(worker->plan, ibex->code, &worker->transport, &error);
    if (!ibex->runtime) {
        close_channels(worker);
        hybrid_http_wake(worker->transport.client);
        return nullptr;
    }
    struct channel_receiver *receive = worker->jobs;
    for (;;) {
        thread_idle_begin();
        enum channel_answer status = channel_wait(receive);
        thread_idle_end();
        struct http_job job;
        if (status != CHANNEL_OK || channel_try_receive(receive, &job) != CHANNEL_OK || !run_job(worker, &job))
            break;
    }
    EACH (entry, worker->waiting)
        hybrid_ibex_drop(entry->value.job);
    ibex->api->close(ibex->runtime);
    close_channels(worker);
    return nullptr;
}

static void release_mutex(void *lock) {
    mutex_free(lock);
}

static struct hybrid_app_http *app_http(struct hybrid_session *s) {
    if (s->app_http)
        return s->app_http;
    struct hybrid_app_http *http = NEW(struct hybrid_app_http);
    struct hybrid_http_client *client = NEW(struct hybrid_http_client);
    client->lock = mutex_new();
    owns(client, release_mutex, client->lock);
    http->client = client;
    struct http_worker *worker = NEW(struct http_worker);
    if (!channel_open(sizeof(struct http_job), SIZE_MAX, &http->jobs, &worker->jobs)
        || !channel_open(sizeof(struct http_event), SIZE_MAX, &worker->events, &http->events)) {
        channel_sender_drop(http->jobs);
        channel_receiver_drop(http->events);
        close_channels(worker);
        return nullptr;
    }
    worker->plan = s->engine->plan;
    worker->transport = hybrid_transport(client);
    http->idle = worker;
    s->app_http = http;
    return http;
}

// A call at launch can wait in the queue until Kotlin installs its client.
static void start_worker(struct hybrid_session *s) {
    struct hybrid_app_http *http = s->app_http;
    if (!http->idle || !s->ibex || !http->client->step || !http->issued.count)
        return;
    struct http_worker *worker = TAKE(&http->idle);
    worker->ibex.api = s->ibex->api;
    worker->ibex.code = s->ibex->code;
    struct thread *thread;
    struct file_error error;
    if (thread_spawn(TEXT("exact-app-http"), 0, work, worker, &thread, &error))
        thread_detach(thread);
    else {
        close_channels(worker);
        hybrid_http_wake(http->client);
    }
}

void hybrid_close_app_http(struct hybrid_session *s) {
    struct hybrid_app_http *http = TAKE(&s->app_http);
    if (!http)
        return;
    EACH (entry, http->issued)
        hybrid_http_retire(http->client, entry->key);
    channel_receiver_drop(http->events);
    channel_sender_drop(http->jobs);
    if (http->idle)
        close_channels(http->idle);
}

bool hybrid_send_app_http(struct hybrid_session *s, const struct api_call_data_capability *call,
                          uint64_t activation) {
    if (!s->ibex || !s->ibex->api->sends(s->ibex->runtime, call))
        return false;
    struct hybrid_app_http *http = app_http(s);
    if (!http) {
        core_engine_core_engine_deliver(s->engine, &call->capability, failed());
        return true;
    }
    uint64_t ticket = call->capability.info.ticket;
    struct http_issued issued = {call->capability, activation};
    http_issued_map_put(&http->issued, ticket, issued);
    mutex_lock(http->client->lock);
    u64_set_add(&http->client->issued, ticket);
    mutex_unlock(http->client->lock);
    struct http_job job = {.kind = HTTP_JOB_START, .ticket = ticket, .call = api_call_data_capability_clone(call)};
    if (channel_send(http->jobs, &job) != CHANNEL_OK)
        hybrid_http_wake(http->client);
    else
        start_worker(s);
    return true;
}

bool hybrid_complete_app_http(struct hybrid_session *s, uint64_t module,
                              const struct u8_list_api_call_failure_result *result) {
    struct hybrid_app_http *http = s->app_http;
    struct u64_u64_pair id;
    if (!http || !http_modules_remove(&http->modules, module, &id))
        return false;
    struct http_job job = {.kind = HTTP_JOB_COMPLETE, .ticket = id.first, .complete = {id.second, *result}};
    if (channel_send(http->jobs, &job) != CHANNEL_OK)
        hybrid_http_wake(http->client);
    return true;
}

static bool live_call(struct hybrid_session *s, const struct http_issued_map_entry *entry) {
    enum verdict reason;
    if (core_engine_core_engine_check_reply_admitted(s->engine, &entry->value.cap, &reason))
        return true;
    struct hybrid_app_http *http = s->app_http;
    hybrid_http_retire(http->client, entry->key);
    struct http_job job = {.kind = HTTP_JOB_RETIRE, .ticket = entry->key};
    channel_send(http->jobs, &job);
    return false;
}

bool hybrid_drain_app_http(struct hybrid_session *s) {
    struct hybrid_app_http *http = s->app_http;
    if (!http)
        return false;
    RETAIN(entry, &http->issued, live_call(s, entry));
    RETAIN(entry, &http->modules, http_issued_map_has(http->issued, entry->value.first));
    bool progress = false;
    for (;;) {
        struct http_event event;
        enum channel_answer status = channel_try_receive(http->events, &event);
        if (status == CHANNEL_DISCONNECTED && http->issued.count)
            event = (struct http_event){.ticket = http->issued.at[0].key, .replied = true, .reply = failed()};
        else if (status != CHANNEL_OK)
            return progress;
        struct http_issued *issued = http_issued_map_get(http->issued, event.ticket);
        if (!issued)
            continue;
        if (event.replied) {
            struct data_capability cap = issued->cap;
            hybrid_http_retire(http->client, event.ticket);
            http_issued_map_remove(&http->issued, event.ticket, nullptr);
            http->issued.at[http->issued.count] = (struct http_issued_map_entry){};
            core_engine_core_engine_deliver(s->engine, &cap, event.reply);
        } else {
            uint64_t activation = TAKE(&issued->activation);
            EACH (request, event.requests) {
                uint64_t module = hybrid_issue_local(s, &issued->cap, request->package, request->operation,
                                                     request->args, activation);
                http_modules_put(&http->modules, module, ((struct u64_u64_pair){event.ticket, request->id}));
            }
        }
        progress = true;
    }
}

JNIEXPORT void JNICALL Java_exact_android_AppHttpNative_install(JNIEnv *env, jclass, jlong handle,
                                                               jobject client, jobject owner) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return;
    struct hybrid_app_http *http = app_http(s);
    if (!http) {
        hybrid_refuse(env, TEXT("cannot open the app's HTTP worker queue"));
        return;
    }
    if (!http->idle)
        return;
    struct hybrid_callback *step =
        hybrid_callback(http->client, env, client, "step", "(IJLjava/nio/ByteBuffer;)[B");
    if (!step) {
        hybrid_refuse(env, TEXT("provide an Android HTTP client"));
        return;
    }
    struct hybrid_callback *wake = hybrid_callback(http->client, env, owner, "onAuthFenceWake", "()V");
    if (!wake) {
        hybrid_refuse(env, TEXT("provide an Android owner with onAuthFenceWake()"));
        return;
    }
    http->client->step = step;
    http->client->wake = wake;
    start_worker(s);
}

JNIEXPORT jboolean JNICALL Java_exact_android_AppHttpNative_wake(JNIEnv *, jclass, jlong handle,
                                                                jlong now_ms) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return false;
    uint64_t now = now_ms > 0 ? (uint64_t)now_ms : 0;
    bool fenced = core_engine_core_engine_sync_auth_fence(s->engine);
    if (fenced)
        hybrid_pump_loader(s, now);
    bool answered = hybrid_drain_app_http(s);
    if (answered)
        hybrid_pump_loader(s, now);
    return fenced || answered;
}
#endif
