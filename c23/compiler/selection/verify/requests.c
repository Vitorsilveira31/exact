// session/verify/src/requests.rs
// Included by requests.inc after walk and failure-replay definitions.
#include "failure_view.h"

static void verify_calls_failures_check(struct verify_app *app, struct verify_walk *walk,
                                        const struct verify_input_list *path,
                                        const struct verify_observed *observed,
                                        const struct verify_release *released);

static void verify_failure_candidate_admit(struct verify_app *app,
                                           struct verify_request_checks *checks, int target_kind,
                                           uint32_t target_index, struct slice target,
                                           const struct verify_input_list *path, uint64_t base,
                                           uint64_t key, bool call, int failure_kind,
                                           const struct verify_work *work, struct slice *gap);

static struct slice verify_target_name(const struct plan *plan,
                                       struct verify_failure_target target) {
    if (target.kind == VERIFY_FAILURE_TARGET_MUTATION) {
        if (target.index >= plan->mutations.count)
            return (struct slice){};
        return plan_str(plan, plan->mutations.at[target.index].name);
    }
    if (target.index >= plan->resources.count)
        return (struct slice){};
    return plan_str(plan, plan->resources.at[target.index].name);
}

static void verify_release_remove_pending(struct verify_release *released, uint64_t ticket) {
    verify_work_remove(&released->pending, ticket);
}

static const struct verify_work *verify_release_pending(const struct verify_release *released,
                                                        uint64_t ticket) {
    for (uint32_t i = 0; i < released->pending.count; i++)
        if (released->pending.at[i].ticket == ticket)
            return &released->pending.at[i];
    return nullptr;
}

static bool verify_same_request(const struct verify_work *a, const struct verify_work *b) {
    if (!slice_equal(a->target, b->target) || !slice_equal(a->method, b->method)
        || !slice_equal(a->url, b->url) || a->forced != b->forced
        || a->cacheable != b->cacheable || a->body_bytes.count != b->body_bytes.count
        || a->headers.count != b->headers.count)
        return false;
    if (a->body_bytes.count
        && memcmp(a->body_bytes.at, b->body_bytes.at, a->body_bytes.count) != 0)
        return false;
    for (uint32_t i = 0; i < a->headers.count; i++)
        if (!slice_equal(a->headers.at[i].first, b->headers.at[i].first)
            || !slice_equal(a->headers.at[i].second, b->headers.at[i].second))
            return false;
    return true;
}

static bool verify_refused_after_delivery(const struct api_turn *turn, uint64_t ticket) {
    if (turn->verdict == VERDICT_ACCEPTED)
        return false;
    return !(turn->cause.kind == API_CAUSE_DELIVER && turn->cause.deliver == ticket
             && verdict_delivered(turn->verdict));
}

static bool verify_refused_unspent(const struct api_turn *turn) {
    if (turn->verdict == VERDICT_ACCEPTED)
        return false;
    return !(turn->cause.kind == API_CAUSE_DELIVER && verdict_delivered(turn->verdict));
}

static const char *verify_failure_name(int kind) {
    static const char *names[] = {"Network", "Timeout", "Refused", "Status", "Decode"};
    return names[kind];
}

static struct api_reply verify_failure_reply(int kind, struct slice url) {
    struct api_reply reply = {.kind = API_REPLY_FAILED};
    reply.failed.kind = (enum api_failure_kind)kind;
    reply.failed.message =
        kind == 0 ? format("fetch failed (driver fault): {}", url)
                  : format("the verification world returned {} for {}", slice_of(verify_failure_name(kind)),
                           url);
    return reply;
}

static bool verify_requests_unobserved(struct core_engine_core_engine *engine,
                                       struct verify_world *world, struct verify_app *app,
                                       struct verify_release *released,
                                       struct verify_failure_target target,
                                       bool *unobserved, uint64_t *key,
                                       struct slice *error) {
    bool read = false;
    if (!verify_failure_read(engine, target, &read, error))
        return false;
    *unobserved = !read;
    if (read)
        return true;
    struct verify_observed observed = {};
    if (!verify_key_observe(engine, app->plan, core_engine_core_engine_url(engine), world,
                            released, &observed)) {
        *error = TEXT("the scene could not be read after failure delivery");
        return false;
    }
    *key = observed.key;
    return true;
}

static void verify_requests_check(struct verify_app *app, struct verify_walk *walk,
                                  const struct verify_input_list *path,
                                  const struct verify_observed *observed,
                                  const struct verify_release *released) {
    verify_calls_failures_check(app, walk, path, observed, released);
    struct verify_request_checks *checks = &walk->requests;
    for (uint32_t li = 0; li < released->latest.count; li++) {
        if (verify_cancelled(app))
            return;
        uint64_t ticket = released->latest.at[li];
        const struct verify_work *request = verify_release_pending(released, ticket);
        if (!request) {
            checks->cancelled++;
            continue;
        }
        checks->requests++;
        struct verify_failure_target_option target =
            verify_failure_target_of(app->plan, request->target);
        if (!target.some) {
            if (!checks->fail_gap.length)
                checks->fail_gap = format("release for {} has no declared failure target",
                                          request->target);
            continue;
        }
        for (int failure = 0; failure < 5; failure++) {
            if (verify_cancelled(app))
                return;
            struct slice name =
                format("HTTP {} for ticket {} after {}", slice_of(verify_failure_name(failure)),
                       ticket, verify_path_text(path));
            struct core_engine_core_engine *engine = nullptr;
            struct verify_collection_engine *collection = nullptr;
            struct slice error = {};
            if (!verify_make_engine(app, &engine, &collection, &error)) {
                if (!checks->fail_gap.length)
                    checks->fail_gap = format("{}: {}", name, error);
                continue;
            }
            struct verify_release replayed = {};
            struct verify_drive_result driven = {};
            if (!verify_drive_engine_opts(app, walk->world, engine, collection, &walk->unanswered,
                                          path, &replayed, false, (struct verify_settle_opts){},
                                          app->exact_state, &driven, &error)
                || !driven.ok) {
                if (!checks->fail_gap.length)
                    checks->fail_gap =
                        format("{}: {}", name, driven.ok ? error : driven.error);
                continue;
            }
            const struct verify_work *work = verify_release_pending(&replayed, ticket);
            if (!work) {
                if (!checks->fail_gap.length)
                    checks->fail_gap = format("{}: the HTTP release did not replay", name);
                continue;
            }
            if (!verify_same_request(request, work)) {
                if (!checks->fail_gap.length)
                    checks->fail_gap =
                        format("{}: the replay released a different request", name);
                continue;
            }
            struct verify_failure_target release_target =
                verify_failure_target_at_release(target.value, engine, work->target);
            struct data_capability capability = work->capability;
            struct verify_work failed_work = *work;
            uint64_t before = core_engine_core_engine_next_turn_index(engine);
            struct api_reply reply = verify_failure_reply(failure, work->url);
            verify_release_remove_pending(&replayed, ticket);
            replayed.latest.count = 0;
            enum verdict verdict = core_engine_core_engine_deliver(engine, &capability, reply);
            if (!verify_settle(walk->world, engine, collection, &replayed, &walk->unanswered,
                               &error)) {
                if (!checks->fail_gap.length)
                    checks->fail_gap = format("{}: {}", name, error);
                continue;
            }
            bool refused = false;
            EACH (turn, core_engine_core_engine_turns(engine, before))
                if (verify_refused_after_delivery(turn, ticket))
                    refused = true;
            if (!verdict_delivered(verdict) || refused) {
                if (!checks->fail_gap.length)
                    checks->fail_gap =
                        format("{}: failure delivery or a consequent turn was refused ({})", name,
                               slice_of(session_verdict_name(verdict)));
                continue;
            }
            checks->outcomes++;
            bool unobserved = false;
            uint64_t key = 0;
            if (!verify_requests_unobserved(engine, walk->world, app, &replayed, release_target,
                                            &unobserved, &key, &error)) {
                if (!checks->fail_gap.length)
                    checks->fail_gap = format("{}: {}", name, error);
                continue;
            }
            if (!unobserved)
                continue;
            verify_failure_candidate_admit(
                app, checks, (int)release_target.kind, (uint32_t)release_target.index,
                verify_target_name(app->plan, release_target),
                path, observed->key, key, false, failure, &failed_work, &checks->fail_gap);
        }
    }
}
