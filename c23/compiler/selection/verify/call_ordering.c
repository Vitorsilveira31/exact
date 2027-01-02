// session/verify/src/call_ordering.rs
// Included through results.inc after results.c; this fragment uses its private verifier types.
struct verify_call_fork {
    struct verify_app *app;
    struct verify_walk *walk;
    struct verify_result_checks *checks;
    struct verify_world *world;
    struct core_engine_core_engine *engine;
    struct verify_collection_engine *collection;
    struct verify_release *rel;
    struct verify_settle_opts opts;
    uint64_t turn;
    bool has_key;
    uint64_t key;
};

static bool verify_call_matching(const struct verify_release *rel, uint64_t ticket,
                                 const struct verify_call *expected,
                                 struct data_capability *capability) {
    for (uint32_t i = 0; i < rel->calls.all.count; i++) {
        const struct verify_call *actual = &rel->calls.all.at[i];
        if (actual->ticket != ticket || !verify_same_call(actual, expected))
            continue;
        if (!verify_u64_contains(&rel->calls.held, ticket)
            && !verify_u64_contains(&rel->calls.cancelled, ticket))
            continue;
        *capability = actual->capability;
        return true;
    }
    return false;
}

static bool verify_call_replay(struct verify_app *app, struct verify_walk *walk,
                               const struct verify_input_list *path, const struct verify_call *expected,
                               bool has_hold, uint64_t hold,
                               struct core_engine_core_engine **out_engine,
                               struct verify_collection_engine **out_collection,
                               struct verify_release *out_rel, struct verify_settle_opts *out_opts,
                               struct data_capability *capability, bool *late, struct slice *error) {
    struct core_engine_core_engine *engine = nullptr;
    struct verify_collection_engine *collection = nullptr;
    if (!verify_make_engine(app, &engine, &collection, error))
        return false;
    struct verify_settle_opts opts = {.has_stop_at = true, .stop_at = expected->ticket,
                                      .has_hold = has_hold, .hold = hold};
    struct verify_release rel = {};
    struct verify_drive_result result = {};
    if (!verify_drive_engine_opts(app, walk->world, engine, collection, &walk->unanswered, path,
                                  &rel, false, opts, false, &result, error))
        return false;
    if (!result.ok) {
        *error = result.error;
        return false;
    }
    *late = false;
    if (path->count <= walk->depth) {
        struct api_event tick = {.kind = API_EVENT_CLOCK};
        tick.clock.by_ms.some = true;
        tick.clock.by_ms.value = 0;
        enum verdict accepted = core_engine_core_engine_post(engine, tick);
        if (accepted == VERDICT_QUEUED)
            accepted = core_engine_core_engine_run(engine);
        *late = accepted == VERDICT_ACCEPTED;
        if (!verify_settle_with(walk->world, engine, collection, &rel, &walk->unanswered, &opts,
                                error))
            return false;
    }
    if (!verify_call_matching(&rel, expected->ticket, expected, capability)) {
        *error = format("the deferred replay did not release the same call for ticket {}",
                        expected->ticket);
        return false;
    }
    *out_engine = engine;
    *out_collection = collection;
    *out_rel = rel;
    *out_opts = opts;
    return true;
}

static struct verify_result_fault verify_call_arrive(struct verify_call_fork *fork, uint64_t ticket,
                                                     struct data_capability capability,
                                                     struct api_reply reply, const char *retired) {
    bool has_before = retired != nullptr;
    uint64_t before = 0;
    if (has_before) {
        if (!fork->has_key) {
            struct verify_observed observed = {};
            if (!verify_key_observe(fork->engine, fork->app->plan,
                                    core_engine_core_engine_url(fork->engine), fork->world,
                                    fork->rel, &observed))
                return (struct verify_result_fault){1, TEXT("the scene could not be read")};
            fork->key = observed.key;
            fork->has_key = true;
        }
        before = fork->key;
    }
    enum verdict verdict = core_engine_core_engine_deliver(fork->engine, &capability, reply);
    if (!has_before && verdict_delivered(verdict))
        verify_u64_remove(&fork->rel->calls.held, ticket);
    struct slice error = {};
    if (!verify_settle_with(fork->world, fork->engine, fork->collection, fork->rel,
                            &fork->walk->unanswered, &fork->opts, &error))
        return (struct verify_result_fault){1, error};
    struct api_turn_list turns = core_engine_core_engine_turns(fork->engine, fork->turn);
    fork->turn += turns.count;
    if (has_before) {
        struct verify_observed after = {};
        if (!verify_key_observe(fork->engine, fork->app->plan,
                                core_engine_core_engine_url(fork->engine), fork->world,
                                fork->rel, &after))
            return (struct verify_result_fault){1, TEXT("the scene could not be read")};
        bool effects = false;
        EACH (turn, turns)
            if (verify_turn_has_effects(turn))
                effects = true;
        if (verdict_delivered(verdict) || effects || after.key != before)
            return (struct verify_result_fault){
                2, format("{} app-call reply changed the state for ticket {} ({})", slice_of(retired),
                          ticket, slice_of(session_verdict_name(verdict)))};
        bool retired_verdict = verdict == VERDICT_CANCELLED || verdict == VERDICT_CONSUMED
                               || verdict == VERDICT_UNKNOWN_CAPABILITY
                               || verdict == VERDICT_WRONG_SESSION
                               || verdict == VERDICT_STALE_GENERATION;
        if (!retired_verdict)
            return (struct verify_result_fault){
                1, format("{} app-call reply was {}", slice_of(retired),
                          slice_of(session_verdict_name(verdict)))};
        fork->key = after.key;
        fork->has_key = true;
    } else if (!verdict_delivered(verdict)) {
        return (struct verify_result_fault){
            1, format("live app-call reply was {}", slice_of(session_verdict_name(verdict)))};
    }
    return (struct verify_result_fault){};
}

static struct verify_result_fault verify_call_record_gap(struct verify_result_checks *checks,
                                                         struct slice name, struct slice why) {
    if (!checks->app_gap.length)
        checks->app_gap = format("{}: {}", name, why);
    return (struct verify_result_fault){0, {}};
}

// Engine-only replay of a held app-call reply across two root opens.
static bool verify_call_restore_engine(
    struct verify_app *app, struct verify_walk *walk, const struct verify_input_list *path,
    const struct verify_call *expected, struct core_engine_core_engine **out_engine,
    struct verify_release *out_rel, struct data_capability *out_capability, struct slice *error) {
    struct core_engine_core_engine *engine = nullptr;
    struct verify_collection_engine *collection = nullptr;
    if (!verify_make_engine(app, &engine, &collection, error))
        return false;

    struct verify_settle_opts opts = {.has_stop_at = true, .stop_at = expected->ticket};
    struct verify_release rel = {};
    struct verify_drive_result result = {};
    if (!verify_drive_engine_opts(app, walk->world, engine, collection, &walk->unanswered, path,
                                  &rel, false, opts, false, &result, error))
        return false;
    if (!result.ok) {
        *error = result.error;
        return false;
    }

    const struct verify_call *actual = nullptr;
    for (uint32_t i = 0; i < rel.calls.all.count; i++) {
        const struct verify_call *candidate = &rel.calls.all.at[i];
        if (candidate->ticket == expected->ticket && verify_same_call(candidate, expected)) {
            actual = candidate;
            break;
        }
    }
    if (!actual || !verify_u64_contains(&rel.calls.held, expected->ticket)) {
        *error = format("root replay did not hold the same app call for ticket {}",
                        expected->ticket);
        return false;
    }

    *out_engine = engine;
    if (out_rel)
        *out_rel = rel;
    if (out_capability)
        *out_capability = actual->capability;
    return true;
}

static void verify_call_restore_pair(struct verify_app *app, struct verify_walk *walk,
                                     const struct verify_call_root *root,
                                     const struct verify_call *new_call,
                                     const struct verify_input_list *new_path,
                                     struct verify_result_checks *checks, struct slice name) {
    if (root->ticket != new_call->ticket || !slice_equal(root->target, new_call->target)
        || !slice_equal(root->source, new_call->source)) {
        if (!checks->app_gap.length)
            checks->app_gap = format("{}: retained and current calls do not match", name);
        return;
    }

    struct verify_call old_expected = {
        .ticket = root->ticket,
        .target = root->target,
        .source = root->source,
        .args = root->args,
    };
    struct verify_input old_open = {.kind = VINPUT_OPEN, .url = root->url};
    struct verify_input_list old_path = {};
    PUSH(&old_path, old_open);

    struct core_engine_core_engine *old_engine = nullptr;
    struct data_capability old_capability = {};
    struct slice error = {};
    if (!verify_call_restore_engine(app, walk, &old_path, &old_expected, &old_engine, nullptr,
                                    &old_capability, &error)) {
        if (!checks->app_gap.length)
            checks->app_gap = format("{}: earlier root replay: {}", name, error);
        return;
    }

    struct core_engine_core_engine *new_engine = nullptr;
    struct verify_release new_rel = {};
    if (!verify_call_restore_engine(app, walk, new_path, new_call, &new_engine, &new_rel,
                                    nullptr, &error)) {
        if (!checks->app_gap.length)
            checks->app_gap = format("{}: newer root replay: {}", name, error);
        return;
    }
    if (old_engine == new_engine) {
        if (!checks->app_gap.length)
            checks->app_gap = format("{}: root replays did not create distinct engines", name);
        return;
    }

    uint64_t before = core_engine_core_engine_next_turn_index(new_engine);
    struct api_call_data_capability arrival = {
        .capability = old_capability,
        .target = root->target,
        .source = root->source,
        .args = root->args,
    };
    struct api_reply reply = verify_world_arrival(walk->world, &arrival);
    enum verdict verdict = core_engine_core_engine_deliver(new_engine, &old_capability, reply);
    struct api_turn_list turns = core_engine_core_engine_turns(new_engine, before);
    bool effects = false;
    EACH (turn, turns)
        if (verify_turn_has_effects(turn))
            effects = true;
    if (verdict_delivered(verdict) || effects) {
        if (!checks->app_violation.length)
            checks->app_violation =
                format("{}: retired app-call reply changed state ({})", name,
                       slice_of(session_verdict_name(verdict)));
        return;
    }
    bool retired_verdict = verdict == VERDICT_CANCELLED || verdict == VERDICT_CONSUMED
                           || verdict == VERDICT_UNKNOWN_CAPABILITY
                           || verdict == VERDICT_WRONG_SESSION
                           || verdict == VERDICT_STALE_GENERATION;
    if (!retired_verdict && !checks->app_gap.length) {
        checks->app_gap =
            format("{}: retired app-call reply was {}", name,
                   slice_of(session_verdict_name(verdict)));
    }
}
static void verify_call_ordering_check(struct verify_app *app, struct verify_walk *walk,
                                       const struct verify_input_list *path,
                                       const struct verify_observed *observed,
                                       const struct verify_release *released) {
    struct verify_result_checks *checks = &walk->results;
    for (uint32_t li = 0; li < released->calls.latest.count; li++) {
        if (verify_cancelled(app))
            return;
        uint64_t ticket = released->calls.latest.at[li];
        const struct verify_call *call = nullptr;
        for (uint32_t i = 0; i < released->calls.all.count; i++)
            if (released->calls.all.at[i].ticket == ticket)
                call = &released->calls.all.at[i];
        if (!call)
            continue;
        bool has_earlier = false;
        uint64_t earlier = 0;
        for (uint32_t i = 0; i < released->calls.earlier.count; i++)
            if (released->calls.earlier.at[i].ticket == ticket) {
                has_earlier = true;
                earlier = released->calls.earlier.at[i].earlier;
            }
        struct slice name = format("app-call ordering for {} ({}) ticket {} after {}", call->source,
                                   call->target, ticket, verify_path_text(path));
        struct core_engine_core_engine *engine = nullptr;
        struct verify_collection_engine *collection = nullptr;
        struct verify_release rel = {};
        struct verify_settle_opts opts = {};
        bool late = false;
        struct slice error = {};
        bool paired = has_earlier;
        struct data_capability capability = {};
        bool ok = verify_call_replay(app, walk, path, call, has_earlier, earlier, &engine,
                                     &collection, &rel, &opts, &capability, &late, &error);
        if (!ok && has_earlier) {
            bool found = false;
            for (uint32_t i = 0; i < checks->unpaired.count; i++)
                if (slice_equal(checks->unpaired.at[i].target, call->target)) {
                    checks->unpaired.at[i].count++;
                    found = true;
                }
            if (!found)
                PUSH(&checks->unpaired, ((struct verify_unpaired){call->target, 1}));
            if (!checks->app_gap.length)
                checks->app_gap =
                    format("{} while holding ticket {}: {}", name, earlier, error);
            paired = false;
            error = (struct slice){};
            ok = verify_call_replay(app, walk, path, call, false, 0, &engine, &collection,
                                    &rel, &opts, &capability, &late, &error);
        }
        if (!ok) {
            verify_call_record_gap(checks, name, error);
            continue;
        }
        checks->app_late += late;
        struct api_call_data_capability arrival = {
            .capability = capability,
            .target = call->target,
            .source = call->source,
            .args = call->args,
        };
        struct api_reply reply = verify_world_arrival(walk->world, &arrival);
        struct verify_call_fork fork = {
            .app = app, .walk = walk, .checks = checks, .world = walk->world, .engine = engine,
            .collection = collection, .rel = &rel, .opts = opts,
            .turn = core_engine_core_engine_next_turn_index(engine),
        };
        bool cancelled = verify_u64_contains(&rel.calls.cancelled, ticket);
        struct verify_result_fault fault =
            verify_call_arrive(&fork, ticket, capability, reply, cancelled ? "cancelled" : nullptr);
        if (fault.kind == 1) {
            verify_call_record_gap(checks, name, fault.text);
            continue;
        }
        if (fault.kind == 2) {
            if (!checks->app_violation.length)
                checks->app_violation = format("{}: {}", name, fault.text);
            continue;
        }
        checks->app_duplicates++;
        fault = verify_call_arrive(&fork, ticket, capability, reply, "duplicate");
        if (fault.kind == 1) {
            verify_call_record_gap(checks, name, fault.text);
            continue;
        }
        if (fault.kind == 2) {
            if (!checks->app_violation.length)
                checks->app_violation = format("{}: {}", name, fault.text);
            continue;
        }
        if (paired) {
            const struct verify_call *old_call = nullptr;
            for (uint32_t i = 0; i < released->calls.all.count; i++)
                if (released->calls.all.at[i].ticket == earlier)
                    old_call = &released->calls.all.at[i];
            struct data_capability older_capability = {};
            if (!old_call || !verify_call_matching(&rel, earlier, old_call, &older_capability)) {
                verify_call_record_gap(checks, name,
                                       format("the deferred replay did not release the same call for ticket {}",
                                              earlier));
                continue;
            }
            struct api_call_data_capability older_arrival = {
                .capability = older_capability,
                .target = old_call->target,
                .source = old_call->source,
                .args = old_call->args,
            };
            struct api_reply older_reply = verify_world_arrival(walk->world, &older_arrival);
            bool superseded = verify_u64_contains(&rel.calls.cancelled, earlier);
            checks->app_pairs++;
            if (superseded)
                checks->app_superseded++;
            fault = verify_call_arrive(&fork, earlier, older_capability, older_reply,
                                       superseded ? "superseded" : nullptr);
            if (fault.kind == 1) {
                verify_call_record_gap(checks, name, fault.text);
                continue;
            }
            if (fault.kind == 2) {
                if (!checks->app_violation.length)
                    checks->app_violation = format("{}: {}", name, fault.text);
                continue;
            }
        }
        checks->app_schedules++;
        if (path->count == 1 && !checks->app_tried_restore
            && !verify_u64_contains(&released->calls.cancelled, ticket)) {
            bool found = false;
            for (uint32_t i = 0; i < checks->call_roots.count; i++) {
                struct verify_call_root *root = &checks->call_roots.at[i];
                if (root->ticket != ticket || !slice_equal(root->target, call->target)
                    || !slice_equal(root->source, call->source))
                    continue;
                found = true;
                if (!slice_equal(root->url, observed->url)
                    && (root->args.count != call->args.count
                        || (root->args.count
                            && memcmp(root->args.at, call->args.at, call->args.count) != 0))) {
                    checks->app_tried_restore = true;
                    verify_call_restore_pair(app, walk, root, call, path, checks, name);
                }
                break;
            }
            if (!found) {
                struct verify_call_root root = {.ticket = ticket, .target = call->target,
                                                .source = call->source, .url = observed->url,
                                                .args = verify_bytes_copy(call->args)};
                PUSH(&checks->call_roots, root);
            }
        }
    }
}
