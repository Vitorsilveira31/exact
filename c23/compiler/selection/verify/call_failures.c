// Port of session/verify/src/call_failures.rs.
// Included by requests.inc after requests.c.

static bool verify_same_call(const struct verify_call *a, const struct verify_call *b) {
    if (!slice_equal(a->target, b->target) || !slice_equal(a->source, b->source)
        || a->args.count != b->args.count)
        return false;
    return !a->args.count || memcmp(a->args.at, b->args.at, a->args.count) == 0;
}

static const char *verify_call_failure_name(int kind) {
    static const char *names[] = {"UnknownSource", "BadArguments", "Unavailable"};
    return kind >= 0 && kind < 3 ? names[kind] : "Unavailable";
}

static struct api_reply verify_call_failure_reply(int kind, struct slice source) {
    struct api_reply reply = {.kind = API_REPLY_CALLED};
    reply.called.ok = false;
    reply.called.error =
        api_call_failure_new((enum api_call_failure_kind)kind,
                             format("{}: the verification world returned {}",
                                    source, slice_of(verify_call_failure_name(kind))));
    return reply;
}

static void verify_calls_failures_check(struct verify_app *app, struct verify_walk *walk,
                                        const struct verify_input_list *path,
                                        const struct verify_observed *observed,
                                        const struct verify_release *released) {
    struct verify_request_checks *checks = &walk->requests;
    for (uint32_t li = 0; li < released->calls.latest.count; li++) {
        if (verify_cancelled(app))
            return;

        uint64_t ticket = released->calls.latest.at[li];
        struct verify_call *call = nullptr;
        for (uint32_t i = 0; i < released->calls.all.count; i++)
            if (released->calls.all.at[i].ticket == ticket) {
                call = (struct verify_call *)&released->calls.all.at[i];
                break;
            }
        if (!call)
            continue;
        if (verify_u64_contains(&released->calls.cancelled_at_release, ticket)) {
            checks->app_cancelled++;
            continue;
        }
        if (slice_equal(call->target, TEXT("@local/effects"))) {
            checks->app_unnamed++;
            continue;
        }

        checks->app_releases++;
        struct verify_failure_target_option target =
            verify_failure_target_of(app->plan, call->target);
        if (!target.some) {
            if (!checks->app_gap.length)
                checks->app_gap = format("app call {} has no declared failure target {}",
                                         call->source, call->target);
            continue;
        }

        for (int kind = 0; kind < 3; kind++) {
            if (verify_cancelled(app))
                return;
            struct slice name =
                format("app call {} ({}) ticket {} with {} after {}", call->source, call->target,
                       ticket, slice_of(verify_call_failure_name(kind)), verify_path_text(path));
            struct core_engine_core_engine *engine = nullptr;
            struct verify_collection_engine *collection = nullptr;
            struct slice error = {};
            if (!verify_make_engine(app, &engine, &collection, &error)) {
                if (!checks->app_gap.length)
                    checks->app_gap = format("{}: {}", name, error);
                continue;
            }

            struct verify_settle_opts opts = {.has_stop_at = true, .stop_at = ticket};
            struct verify_release replay_rel = {};
            struct verify_drive_result result = {};
            if (!verify_drive_engine_opts(app, walk->world, engine, collection,
                                          &walk->unanswered, path, &replay_rel, false, opts,
                                          app->exact_state, &result, &error)
                || !result.ok) {
                if (!checks->app_gap.length)
                    checks->app_gap = format("{}: {}", name, result.ok ? error : result.error);
                continue;
            }

            struct verify_call *actual = verify_call_find(&replay_rel.calls, ticket);
            if (!actual || !verify_same_call(call, actual)
                || verify_u64_contains(&replay_rel.calls.cancelled, ticket)) {
                if (!checks->app_gap.length)
                    checks->app_gap =
                        format("{}: the replay did not leave the same call live", name);
                continue;
            }

            struct verify_failure_target release_target =
                verify_failure_target_at_release(target.value, engine, actual->target);
            struct data_capability capability = actual->capability;
            uint64_t before = core_engine_core_engine_next_turn_index(engine);
            enum verdict verdict = core_engine_core_engine_deliver(
                engine, &capability, verify_call_failure_reply(kind, call->source));
            if (!verify_settle_with(walk->world, engine, collection, &replay_rel,
                                    &walk->unanswered, &opts, &error)) {
                if (!checks->app_gap.length)
                    checks->app_gap = format("{}: {}", name, error);
                continue;
            }
            bool refused = false;
            EACH (turn, core_engine_core_engine_turns(engine, before))
                if (verify_refused_after_delivery(turn, ticket))
                    refused = true;
            if (!verdict_delivered(verdict) || refused) {
                if (!checks->app_gap.length)
                    checks->app_gap =
                        format("{}: failure delivery was {}", name,
                               slice_of(session_verdict_name(verdict)));
                continue;
            }

            checks->app_outcomes++;
            bool read = false;
            struct slice read_error = {};
            if (!verify_failure_read(engine, release_target, &read, &read_error)) {
                if (!checks->app_gap.length)
                    checks->app_gap = format("{}: {}", name, read_error);
                continue;
            }
            if (read)
                continue;

            struct verify_observed after = {};
            if (!verify_key_observe(engine, app->plan, core_engine_core_engine_url(engine),
                                    walk->world, &replay_rel, &after)) {
                if (!checks->app_gap.length)
                    checks->app_gap = TEXT("the scene could not be read after failure delivery");
                continue;
            }
            struct verify_work failed_work = {
                .ticket = actual->ticket,
                .capability = actual->capability,
                .method = TEXT("call"),
                .url = actual->source,
                .target = actual->target,
                .body = (struct slice){(const char *)actual->args.at, actual->args.count},
                .body_bytes = actual->args,
            };
            verify_failure_candidate_admit(
                app, checks, (int)release_target.kind, (uint32_t)release_target.index,
                verify_target_name(app->plan, release_target), path, observed->key, after.key,
                true, kind, &failed_work, &checks->app_gap);
        }
    }
}
