// apple/src/mac_calls/modules.rs
#include "work.h"
#include "../ibex-carrier.h"
#include "../../base/host.h"

#if APPLE_SESSION_APP_MODULES && APPLE_SESSION_IBEX_CARRIER
#if EXACT_APP_HTTP
#include "../url-session.h"
#endif

// Only the worker touches suspended calls. The UI receives requests and returns their answers.
struct live_job {
    const struct ibex_runtime *provider;
    struct data_capability capability;
    void *job;
};
MAP(live_jobs, uint64_t, struct live_job, u64_order);

void jobs_drop(struct jobs *self) {
    struct live_jobs *jobs = TAKE(&self->live);
    if (jobs) {
        EACH (entry, *jobs)
            entry->value.provider->drop_call(entry->value.job);
    }
}

static void resume_job(struct jobs *self, uint64_t ticket, struct live_job entry,
                       struct data_capability_api_reply_pair_list *answers) {
    struct api_reply reply = {};
    if (entry.provider->take_reply(entry.job, &reply)) {
        PUSH(answers, {entry.capability, reply});
        entry.provider->drop_call(entry.job);
        return;
    }
    struct ibex_local_requests requests = entry.provider->take_requests(entry.job);
    EACH (request, requests) {
        struct mac_dispatch message = {
            .capability = entry.capability,
            .request = BOX(*request),
            .id = request->id,
        };
        if (channel_send(self->dispatch, &message) != CHANNEL_OK) {
            entry.provider->drop_call(entry.job);
            return;
        }
    }
    if (!self->live)
        self->live = NEW(struct live_jobs);
    bool fresh;
    struct live_job *slot = live_jobs_entry(self->live, ticket, &fresh);
    if (!fresh)
        slot->provider->drop_call(slot->job);
    *slot = entry;
}

struct data_capability_api_reply_pair_list jobs_start(struct jobs *self, struct runtime *runtime,
#if APPLE_SESSION_DATA_ACTOR
                                                      struct api_call_data_capability_list batch,
                                                      struct lease lease) {
#else
                                                      struct api_call_data_capability_list batch) {
#endif
    struct data_capability_api_reply_pair_list answers = {};
    void *ibex = apple_ibex_runtime(runtime->ibex);
    EACH (call, batch) {
        if (!ibex) {
            PUSH(&answers, {call->capability, runtime_unavailable(TEXT("app worker did not start"))});
            continue;
        }
#if APPLE_SESSION_DATA_ACTOR
        if (actor_sources_find(self->actor.sources, call->source).some) {
            struct data_capability_api_reply_pair_list done =
                actor_start(&self->actor, ibex, *call, lease, self->dispatch);
            EXTEND(&answers, done);
            continue;
        }
#endif
        struct capability_info info = core_engine_core_engine_info(&call->capability);
#if EXACT_APP_HTTP
        mac_http_enter(runtime->http, info.ticket);
#endif
        const struct ibex_runtime *provider = apple_ibex_provider(runtime->ibex);
        struct live_job entry = {
            .provider = provider,
            .capability = call->capability,
            .job = provider->start_local_answer(ibex, call, capability_info_kind(&info)),
        };
        resume_job(self, info.ticket, entry, &answers);
    }
    return answers;
}

struct data_capability_api_reply_pair_list jobs_complete(struct jobs *self, struct completion done) {
#if APPLE_SESSION_DATA_ACTOR
    if (done.actor)
        return actor_complete(&self->actor, done.actor, done.result, self->dispatch);
#endif
    struct data_capability_api_reply_pair_list answers = {};
    struct live_jobs *jobs = self->live;
    struct live_job entry;
    if (!jobs || !live_jobs_remove(jobs, done.ticket, &entry))
        return answers;
    jobs->at[jobs->count] = (struct live_jobs_entry){};
    if (done.result.some && entry.provider->complete_reply(entry.job, done.id, done.result.value)) {
        resume_job(self, done.ticket, entry, &answers);
    } else {
        PUSH(&answers, {entry.capability, runtime_unavailable(TEXT("module call retired"))});
        entry.provider->drop_call(entry.job);
    }
    return answers;
}

struct mac_completion {
    struct channel_sender *sender;
    struct completion completion;
};

static void mac_drop_sender(void *raw) {
    channel_sender_drop(raw);
}

static void mac_complete(void *raw, struct u8_list_api_call_failure_result_option result) {
    struct mac_completion *context = raw;
    struct mac_message message = {.request = {.kind = MAC_CALLS_REQUEST_COMPLETE,
                                               .complete = context->completion}};
    message.request.complete.result = result;
    channel_send(context->sender, &message);
}

struct app_modules_nested_data_capability_list worker_drain_nested(const struct worker *self) {
    struct app_modules_nested_data_capability_list nested = {};
    struct mac_dispatch work;
    while (channel_try_receive(self->nested, &work) == CHANNEL_OK) {
        struct mac_completion *context = NEW(struct mac_completion);
        context->sender = channel_sender_clone(self->requests);
        owns(context, mac_drop_sender, context->sender);
        context->completion.ticket = core_engine_core_engine_info(&work.capability).ticket;
        context->completion.id = work.id;
#if APPLE_SESSION_DATA_ACTOR
        context->completion.actor = work.actor;
#endif
        struct app_modules_nested_data_capability item = {
            .capability = work.capability,
            .request = work.request,
            .complete = {
#if APPLE_SESSION_DATA_ACTOR
                .actor = work.lease,
#endif
                .send = mac_complete,
                .send_context = context,
            },
        };
        PUSH(&nested, item);
    }
    return nested;
}
#endif
