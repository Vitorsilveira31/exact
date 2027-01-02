// Producers for the UI facts in session/verify/src/facts.rs.
// Include after replay.c in the verifier translation unit.

static struct verify_fact_replay verify_facts_replay_state(
    struct verify_app *app, const struct verify_walk *walk, const struct verify_state *state,
    struct slice *reason) {
    struct verify_fact_replay fact = {
        .status = VERIFY_FACT_REPLAY_UNCONFIRMED,
        .reason = TEXT("the fresh engine replay was not completed"),
    };
    if (!state || !state->path.count) {
        fact.reason = TEXT("the observed counterexample has no UI input sequence");
        return fact;
    }

    struct verify_input_list path = state->path;
    struct verify_replay_result replay = {};
    struct slice_list unanswered = walk->unanswered;
    if (!verify_replay_observe(app, walk->world, &unanswered, &path, &replay, reason)) {
        fact.reason = reason->length ? *reason : TEXT("the fresh engine refused the UI replay");
        return fact;
    }
    fact.walk_key = state->observed.key;
    fact.replay_key = replay.drive.observed.key;
    fact.inputs = replay.inputs;
    fact.checkpoint = replay.drive.checkpoint;
    if (fact.walk_key != fact.replay_key) {
        fact.reason = TEXT("the fresh engine replay reached a different observed key");
        return fact;
    }
    if (!fact.inputs.count || !fact.checkpoint.length) {
        fact.reason = TEXT("the fresh engine replay returned no recorded inputs or checkpoint");
        return fact;
    }
    fact.status = VERIFY_FACT_REPLAY_CONFIRMED;
    fact.reason = (struct slice){};
    return fact;
}

static void verify_facts_replay_ui_candidates(struct verify_app *app, struct verify_walk *walk,
                                              struct verify_fact_replay *controls,
                                              struct verify_fact_replay *reachability) {
    *controls = (struct verify_fact_replay){
        .status = VERIFY_FACT_REPLAY_NOT_PROVIDED,
        .reason = TEXT("the walk found no unnamed control"),
    };
    *reachability = (struct verify_fact_replay){
        .status = VERIFY_FACT_REPLAY_NOT_PROVIDED,
        .reason = TEXT("the walk found no route opened into a different state"),
    };

    const struct verify_state *unnamed_state = nullptr;
    EACH (state, walk->states) {
        EACH (control, state->observed.controls) {
            if (slice_trim(control->name).length
                && !slice_equal(control->role, TEXT("none"))
                && !slice_equal(control->role, TEXT("absent")))
                continue;
            unnamed_state = state;
            break;
        }
        if (unnamed_state)
            break;
    }
    if (unnamed_state) {
        struct slice reason = {};
        *controls = verify_facts_replay_state(app, walk, unnamed_state, &reason);
    }

    const struct verify_route *unreached = nullptr;
    EACH (route, walk->routes) {
        bool reached = false;
        EACH (state, walk->states) {
            if (state->observed.has_route && state->observed.route == route->number) {
                reached = true;
                break;
            }
        }
        if (!reached) {
            unreached = route;
            break;
        }
    }
    if (!unreached)
        return;
    const struct verify_state *landed = nullptr;
    EACH (state, walk->states) {
        if (state->path.count == 1 && state->path.at[0].kind == VINPUT_OPEN
            && slice_equal(state->path.at[0].url, unreached->url)) {
            landed = state;
            break;
        }
    }
    if (!landed)
        return;
    struct slice reason = {};
    *reachability = verify_facts_replay_state(app, walk, landed, &reason);
}
