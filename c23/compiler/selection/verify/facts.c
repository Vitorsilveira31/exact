// From session/verify/src/facts.rs: assemble the seven V4 interface claims.
// Include after cli-verify-receipt.inc and urls-adapter.inc.

#include "facts.h"

static struct verify_fact_result verify_facts_replayed_or_unknown(
    struct slice fact, struct json evidence, struct slice detail, struct slice_list assumptions,
    const struct verify_fact_replay *replay, uint64_t expected_key, bool expect_panic) {
    if (replay && replay->status == VERIFY_FACT_REPLAY_CONFIRMED
        && replay->walk_key == expected_key && replay->replay_key == expected_key
        && replay->panicked_at_last_input == expect_panic && replay->inputs.count
        && replay->checkpoint.length)
        return verify_fact_replayed_violation(
            fact, evidence, detail, assumptions, replay->inputs, replay->checkpoint,
            replay->test_contract, true);
    struct slice why = TEXT("fresh-session replay was not provided");
    if (replay && replay->reason.length)
        why = replay->reason;
    else if (replay && replay->status == VERIFY_FACT_REPLAY_CONFIRMED)
        why = TEXT("fresh session did not repeat the expected key and outcome with inputs and checkpoint");
    return verify_fact_gap(fact, format("a counterexample that replays ({})", why), detail);
}

static bool verify_facts_url_inputs(struct slice packed, struct slice_list *out) {
    static const struct slice prefix = TEXT("urls-test-inputs-v1");
    if (!slice_starts(packed, prefix))
        return false;
    size_t at = prefix.length;
    uint64_t count = 0;
    if (!verify_url_adapter_take_u64(packed, &at, &count) || count > UINT32_MAX)
        return false;
    for (uint64_t i = 0; i < count; i++) {
        uint64_t length = 0;
        if (!verify_url_adapter_take_u64(packed, &at, &length) || length > packed.length - at)
            return false;
        PUSH(out, slice_range(packed, at, at + (size_t)length));
        at += (size_t)length;
    }
    if (at != packed.length)
        return false;
    return out->count != 0;
}

static struct verify_fact_result verify_facts_urls(
    const struct verify_url_claim *url, struct json evidence) {
    if (!url)
        return verify_fact_gap(TEXT("urls"), TEXT("an observed URL adapter claim"),
                               TEXT("the URL adapter result was not supplied"));
    if (url->kind == VERIFY_URL_HELD)
        return verify_fact_observed(TEXT("urls"), evidence, url->detail, (struct slice_list){});
    if (url->kind == VERIFY_URL_REFUTED) {
        struct slice_list recorded = {};
        if (!verify_facts_url_inputs(url->replay_inputs, &recorded)
            || !url->replay_checkpoint.length)
            return verify_fact_gap(
                TEXT("urls"), TEXT("a replay-confirmed URL counterexample with inputs and checkpoint"),
                url->detail);
        return verify_fact_replayed_violation(
            TEXT("urls"), evidence, url->detail, (struct slice_list){}, recorded,
            url->replay_checkpoint, url->test_contract, true);
    }
    if (url->replay_inputs.length)
        return verify_fact_gap(
            TEXT("urls"), format("a counterexample that replays ({})", url->detail), url->detail);
    if (!url->reached)
        return verify_fact_gap(TEXT("urls"), TEXT("a URL the walk can open from launch"),
                               url->detail.length ? url->detail : TEXT("no reached states"));
    return verify_fact_gap(
        TEXT("urls"),
        format("a readable cold URL round trip ({})",
               url->detail.length ? url->detail : TEXT("not every reached state was checked")),
        format("cold opened the URLs of {} reached states", (uint64_t)url->reached));
}

static struct verify_fact_result verify_facts_panic(
    const struct verify_walk *walk, struct json evidence,
    const struct verify_fact_panic *panic, struct slice_list assumptions) {
    if (!panic || panic->status == VERIFY_FACT_PANIC_NOT_OBSERVED)
        return verify_fact_gap(TEXT("no-runtime-error"),
                               TEXT("a completed panic scan of the attempted inputs"),
                               TEXT("the runner did not supply an observed panic result"));
    if (panic->status == VERIFY_FACT_NO_PANIC) {
        struct builder detail = {};
        put_format(&detail, "no input the walk tried panicked the engine ({} inputs over {} states)",
                   (uint64_t)walk->events, (uint64_t)walk->states.count);
        if (walk->declined_paths.count) {
            struct slice why = walk->declined_whys.count ? walk->declined_whys.at[0] : TEXT("");
            put_format(&detail, "; {} were refused by name, first `{}`: {}",
                       (uint64_t)walk->declined_paths.count, walk->declined_paths.at[0], why);
        }
        return verify_fact_observed(TEXT("no-runtime-error"), evidence, built(&detail), assumptions);
    }
    if (!panic->count || !panic->first_path.length)
        return verify_fact_gap(TEXT("no-runtime-error"),
                               TEXT("a panic count and the first panicking input path"),
                               TEXT("the runner marked a panic without its count and input path"));
    struct slice detail = format("the engine panicked on {} input sequences, first on `{}`: {}",
                                 (uint64_t)panic->count, panic->first_path,
                                 panic->first_message);
    return verify_facts_replayed_or_unknown(TEXT("no-runtime-error"), evidence, detail,
                                            assumptions, &panic->replay, panic->before_key, true);
}

static struct verify_fact_result verify_facts_controls(
    const struct verify_walk *walk, struct json evidence, const struct verify_fact_replay *replay,
    struct slice_list assumptions) {
    const struct verify_state *unnamed_state = nullptr;
    const struct verify_control *unnamed = nullptr;
    const struct verify_state *unread_state = nullptr;
    size_t unread_count = 0, control_count = 0;
    EACH (state, walk->states) {
        if (state->observed.unread) {
            unread_count++;
            if (!unread_state)
                unread_state = state;
        }
        EACH (control, state->observed.controls) {
            control_count++;
            if (!unnamed && (!slice_trim(control->name).length
                             || slice_equal(control->role, TEXT("none"))
                             || slice_equal(control->role, TEXT("absent")))) {
                unnamed_state = state;
                unnamed = control;
            }
        }
    }
    if (!unnamed && unread_state) {
        return verify_fact_gap(
            TEXT("controls"),
            format("a scene for every reached state ({} at {})", unread_state->observed.unread_why,
                   unread_state->observed.url),
            format("{} of {} states have no scene the walk can read", (uint64_t)unread_count,
                   (uint64_t)walk->states.count));
    }
    struct builder detail = {};
    if (!unnamed) {
        put_format(&detail,
                   "{} controls across {} states each have a role and a non-empty name; the compiler refuses a control with no name it can see (LLP 1172.024 V11), so what the walk adds is each name bound to state, read in the states it reached",
                   (uint64_t)control_count, (uint64_t)walk->states.count);
    } else {
        put_format(&detail, "node {} ({}) at {} has the name {:?}",
                   (uint64_t)unnamed->node, unnamed->role, unnamed_state->observed.url,
                   unnamed->name);
    }
    if (unread_state && unnamed) {
        put_format(&detail, "; {} of {} states have no scene the walk can read, first at {} ({})",
                   (uint64_t)unread_count, (uint64_t)walk->states.count,
                   unread_state->observed.url, unread_state->observed.unread_why);
    }
    if (!unnamed)
        return verify_fact_observed(TEXT("controls"), evidence, built(&detail), assumptions);
    return verify_facts_replayed_or_unknown(TEXT("controls"), evidence, built(&detail),
                                            assumptions, replay, unnamed_state->observed.key, false);
}

static bool verify_facts_root_open(const struct verify_state *state, struct slice url) {
    return state->path.count == 1 && state->path.at[0].kind == VINPUT_OPEN
           && slice_equal(state->path.at[0].url, url);
}

static struct verify_fact_result verify_facts_reachability(
    const struct verify_walk *walk, struct json evidence, const struct verify_fact_replay *replay,
    struct slice_list assumptions) {
    const struct verify_route *first_unreached = nullptr;
    struct builder how = {};
    struct builder missing = {};
    put(&how, TEXT("every declared route is reached: "));
    bool first = true;
    EACH (route, walk->routes) {
        const struct verify_state *reached = nullptr;
        EACH (state, walk->states)
            if (state->observed.has_route && state->observed.route == route->number) {
                reached = state;
                break;
            }
        if (!reached) {
            if (!first_unreached)
                first_unreached = route;
            else
                put(&missing, TEXT(", "));
            put(&missing, route->name);
            continue;
        }
        if (!first)
            put(&how, TEXT(", "));
        first = false;
        put_format(&how, "{} by `{}`", route->name, verify_path_text(&reached->path));
    }
    if (!first_unreached) {
        if (!walk->states.count)
            return verify_fact_gap(TEXT("reachability"), TEXT("at least one route state observed"),
                                   TEXT("the walk reached no readable state"));
        EACH (state, walk->states)
            if (state->observed.unread)
                return verify_fact_gap(
                    TEXT("reachability"),
                    format("the active scene at every reached state ({})",
                           state->observed.unread_why),
                    built(&how));
        return verify_fact_observed(TEXT("reachability"), evidence, built(&how), assumptions);
    }

    struct slice detail = format("not reached from its URL or from launch within the bound: {}{}",
                                 first_unreached->name,
                                 missing.length ? format(", {}", built(&missing)) : TEXT(""));
    const struct verify_state *landed = nullptr;
    EACH (state, walk->states)
        if (verify_facts_root_open(state, first_unreached->url)) {
            landed = state;
            break;
        }
    if (!landed) {
        struct slice obligation = walk->cut
                                      ? format("a higher `--states` limit: this walk reached its limit of {} before `{}`",
                                               (uint64_t)walk->budget, first_unreached->url)
                                      : format("a counterexample that replays (opening `{}` reached no state)",
                                               first_unreached->url);
        return verify_fact_gap(TEXT("reachability"), obligation, detail);
    }
    if (landed->observed.unread)
        return verify_fact_gap(
            TEXT("reachability"),
            format("a scene at `{}` the walk can read ({})", first_unreached->url,
                   landed->observed.unread_why),
            detail);
    struct slice actual = TEXT("no route");
    if (landed->observed.has_route)
        EACH (route, walk->routes)
            if (route->number == landed->observed.route) {
                actual = route->name;
                break;
            }
    detail = format("{}; `{}` opens {} instead", detail, first_unreached->url, actual);
    return verify_facts_replayed_or_unknown(TEXT("reachability"), evidence, detail, assumptions,
                                            replay, landed->observed.key, false);
}

static struct json verify_facts_claim_json(const struct verify_fact_result *fact) {
    if (fact->state == VERIFY_FACT_GAP && fact->assumes.count) {
        struct json claim =
            verify_claim_unknown(fact->fact, fact->obligation, fact->detail);
        json_set(&claim, TEXT("assumes"), json_texts(fact->assumes));
        return claim;
    }
    return verify_fact_json(fact);
}

static const struct verify_fact_request_witness *verify_facts_request_witness(
    const struct verify_fact_inputs *inputs, uint32_t candidate_index) {
    if (!inputs)
        return nullptr;
    if (!inputs->request_witnesses)
        return nullptr;
    for (size_t i = 0; i < inputs->request_witness_count; i++)
        if (inputs->request_witnesses[i].candidate_index == candidate_index)
            return &inputs->request_witnesses[i];
    return nullptr;
}

static int verify_replay_gap_order(const void *a, const void *b) {
    const struct verify_replay_gap *x = a, *y = b;
    int order = slice_order(&x->why, &y->why);
    return order ? order : slice_order(&x->target, &y->target);
}

static struct slice verify_replay_gap_reasons(struct verify_replay_gap_list gaps) {
    struct builder out = {};
    if (gaps.count > 1)
        qsort(gaps.at, gaps.count, sizeof *gaps.at, verify_replay_gap_order);
    for (uint32_t i = 0; i < gaps.count;) {
        struct slice why = gaps.at[i].why;
        if (i)
            put(&out, TEXT("; "));
        put_format(&out, "{} (targets: ", why);
        put(&out, gaps.at[i++].target);
        while (i < gaps.count && slice_equal(gaps.at[i].why, why)) {
            if (!slice_equal(gaps.at[i].target, gaps.at[i - 1].target))
                put_format(&out, ", {}", gaps.at[i].target);
            i++;
        }
        put_byte(&out, ')');
    }
    return built(&out);
}

static struct slice verify_facts_request_coverage(const struct verify_request_checks *checks,
                                                  bool calls_checked) {
    struct builder out = {};
    put_format(&out,
               "{} failure outcomes delivered for {} live HTTP releases; {} already cancelled at their release boundary",
               checks->outcomes, checks->requests, checks->cancelled);
    if (calls_checked || checks->app_releases) {
        put_format(&out,
                   "; {} app-call failure outcomes delivered for {} live app-call releases; {} already cancelled at their release boundary",
                   checks->app_outcomes, checks->app_releases, checks->app_cancelled);
    }
    if (checks->app_unnamed)
        put_format(&out,
                   "; native calls that answer nothing, which no app can show as failed: {}",
                   checks->app_unnamed);
    return built(&out);
}

static struct slice_list verify_without_http_answers(const struct slice_list *fixed) {
    struct slice_list retained = {};
    EACH (item, *fixed)
        if (!slice_starts(*item, TEXT("HTTP answers")))
            PUSH(&retained, *item);
    return retained;
}

static struct verify_fact_result verify_facts_requests(
    const struct verify_walk *walk, const struct slice_list *fixed,
    const struct slice_list *varied, const struct verify_fact_inputs *inputs) {
    const struct verify_request_checks *checks = &walk->requests;
    bool calls_checked = inputs && inputs->app_calls_checked;
    struct slice_list claim_fixed = verify_without_http_answers(fixed);
    struct slice_list claim_varied = slice_list_clone(*varied);
    PUSH(&claim_varied,
         TEXT("each live HTTP capability receives one Network, Timeout, Refused, Status or Decode failure in a separate fork"));
    PUSH(&claim_fixed,
         TEXT("one failure per path; every other HTTP reply is withheld; inspect the settled scene before more input; a release already cancelled at the turn boundary gets no failure"));
    if (calls_checked || checks->app_releases) {
        PUSH(&claim_varied,
             TEXT("each live app call receives one UnknownSource, BadArguments or Unavailable failure in a separate fork"));
        PUSH(&claim_fixed,
             calls_checked
                 ? TEXT("cached carrier answers before the chosen app-call release batch; all other app-call answers withheld from that batch onward")
                 : TEXT("every other native call left waiting"));
    }
    struct slice coverage = verify_facts_request_coverage(checks, calls_checked);
    struct slice_list limits = {};
    struct slice unread[] = {checks->fail_gap, checks->app_gap};
    for (uint32_t i = 0; i < 2; i++)
        if (unread[i].length)
            PUSH(&limits, format("unread outcome in a failure probe: {}", unread[i]));
    struct slice kind = verify_walk_evidence_kind(walk);
    struct json evidence = verify_evidence(walk, &claim_fixed, &claim_varied, &kind);

    for (int call_pass = 0; call_pass < 2; call_pass++)
        for (uint32_t i = 0; i < checks->candidates.count; i++) {
            const struct verify_candidate *candidate = &checks->candidates.at[i];
            if (candidate->call != (call_pass != 0) || !candidate->replayed)
                continue;
            const struct verify_fact_request_witness *witness =
                verify_facts_request_witness(inputs, i);
            if (!witness || !witness->inputs.count || !candidate->replay_checkpoint.length
                || !slice_equal(witness->checkpoint, candidate->replay_checkpoint)) {
                struct verify_fact_result unknown = verify_fact_gap(
                    TEXT("requests"),
                    TEXT("a replay-confirmed failure-presentation test with its recorded inputs and checkpoint"),
                    format("{}; {}", verify_failure_candidate_detail(candidate), coverage));
                unknown.assumes = limits;
                return unknown;
            }
            struct slice detail =
                format("{}; its settled scene had no active failure presentation; {}",
                       verify_failure_candidate_detail(candidate), coverage);
            return verify_fact_replayed_violation(
                TEXT("requests"), evidence, detail, limits, witness->inputs,
                candidate->replay_checkpoint, witness->test_contract, true);
        }

    struct slice_list obligations = {};
    if (inputs && inputs->scene_limits.count)
        PUSH(&obligations, TEXT("a scene that can offer inputs from every reached state"));
    if (checks->gaps.count) {
        PUSH(&obligations, format("a replayable failure-presentation test ({})",
                                  verify_replay_gap_reasons(checks->gaps)));
        coverage = format("{}; no active failure presentation for at least one delivered outcome",
                          coverage);
    }
    for (uint32_t i = 0; i < 2; i++)
        if (unread[i].length)
            PUSH(&obligations,
                 format("a settled failure presentation the session can inspect ({})", unread[i]));
    if (obligations.count) {
        struct verify_fact_result unknown =
            verify_fact_gap(TEXT("requests"), verify_join_slices(&obligations, TEXT("; ")), coverage);
        unknown.assumes = limits;
        return unknown;
    }
    return verify_fact_observed(TEXT("requests"), evidence, coverage, (struct slice_list){});
}

static int verify_unpaired_order(const void *a, const void *b) {
    const struct verify_unpaired *left = a, *right = b;
    return slice_compare(left->target, right->target);
}

static struct verify_fact_result verify_facts_single_results(
    const struct verify_walk *walk, const struct slice_list *fixed,
    const struct slice_list *varied, bool app_calls_checked) {
    const struct verify_result_checks *checks = &walk->results;
    struct slice_list claim_fixed = verify_without_http_answers(fixed);
    struct slice_list claim_varied = slice_list_clone(*varied);
    PUSH(&claim_fixed,
         TEXT("one preceding same-target request (otherwise the preceding release), one zero-time later turn if depth permits, and one pair of distinct root requests across a restore; synthetic shape samples, or a refusal for other source forms; all other replies withheld"));
    PUSH(&claim_varied, TEXT("late, duplicate, and newer-first delivery through the one-shot door"));
    struct builder detail = {};
    put_format(&detail,
               "{} late schedules, {} duplicate deliveries, {} newer-first pairs and {} retired-capability deliveries",
               checks->late, checks->duplicates, checks->pairs, checks->retired);
    if (app_calls_checked || checks->app_schedules) {
        struct slice reply = app_calls_checked ? TEXT("the kept carrier reply")
                                               : TEXT("a refusal, because the walk runs no native code");
        PUSH(&claim_varied,
             TEXT("app-call replies late, twice, and newer-first through the one-shot door; one retired capability across an engine restore"));
        PUSH(&claim_fixed,
             format("app calls use {}; pair each release with its preceding same-target call or a preceding call in its release batch; withhold other calls from the selected batch onward; the restore pair shares a session identity and uses two different root arguments", reply));
        put_format(&detail,
                   "; {} app-call schedules, {} late, {} duplicate, {} newer-first ({} superseded), {} restore pairs",
                   checks->app_schedules, checks->app_late, checks->app_duplicates,
                   checks->app_pairs, checks->app_superseded, (uint64_t)checks->app_tried_restore);
        if (checks->unpaired.count) {
            struct verify_unpaired *targets = copied(checks->unpaired.at,
                                                       checks->unpaired.count * sizeof *targets);
            qsort(targets, checks->unpaired.count, sizeof *targets, verify_unpaired_order);
            put(&detail, TEXT("; unresolved newer-first pairs by target: "));
            for (uint32_t i = 0; i < checks->unpaired.count; i++) {
                if (i)
                    put(&detail, TEXT(", "));
                put_format(&detail, "{} ({})", targets[i].target, targets[i].count);
            }
        }
    }
    struct slice kind = verify_walk_evidence_kind(walk);
    struct json evidence = verify_evidence(walk, &claim_fixed, &claim_varied, &kind);
    if (checks->violation.length)
        return verify_fact_gap(
            TEXT("single-results"),
            TEXT("a Contract completion step that selects a held capability and can deliver it twice or after supersession"),
            format("{}; {}", checks->violation, built(&detail)));
    if (checks->restart.some && checks->gap.length)
        return verify_fact_gap(
            TEXT("single-results"),
            format("a replayable restore delivery ({})", checks->gap), built(&detail));
    if (checks->restart.some) {
        put(&detail, TEXT("; one restore replay refused the old release as StaleGeneration"));
        PUSH(&claim_fixed,
             TEXT("The restore delivery uses the session's Answer operation. A Contract completion step for a held capability is still missing."));
        evidence = verify_evidence(walk, &claim_fixed, &claim_varied, &kind);
    }
    if (checks->gap.length)
        return verify_fact_gap(TEXT("single-results"),
                               format("an admitted completion fixture ({})", checks->gap),
                               built(&detail));
    if (checks->app_violation.length)
        return verify_fact_gap(
            TEXT("single-results"),
            TEXT("a Contract completion step that can hold and redeliver an app call by its captured capability"),
            format("{}; {}", checks->app_violation, built(&detail)));
    if (checks->app_restore.length)
        return verify_fact_gap(
            TEXT("single-results"),
            TEXT("a Contract completion step that carries a captured app-call capability and reply across engine restore"),
            format("{}; {}", checks->app_restore, built(&detail)));
    if (checks->app_gap.length)
        return verify_fact_gap(
            TEXT("single-results"),
            format("an admitted app-call completion schedule ({})", checks->app_gap),
            built(&detail));
    return verify_fact_observed(TEXT("single-results"), evidence, built(&detail),
                                (struct slice_list){});
}

static struct json verify_v4_claims_from_facts(
    const struct verify_app *app, const struct verify_walk *walk, struct verify_report *report,
    const struct slice_list *fixed, const struct slice_list *varied,
    const struct verify_fact_inputs *inputs) {
    struct slice kind = verify_walk_evidence_kind(walk);
    struct json evidence = verify_evidence(walk, fixed, varied, &kind);
    struct json claims = json_array((struct json_list){});

    struct slice_list assumptions = {};
    PUSH(&assumptions,
         TEXT("a turn refused by name is not a runtime error: the closed list of refusals a source declares (LLP 1172.024 step 3) does not exist yet"));
    PUSH(&assumptions,
         TEXT("the hostless engine's runner is the one a host runs (LLP 1172.024 §1.2 item 3)"));
    const struct verify_fact_panic *panic = inputs ? inputs->panic : nullptr;
    struct verify_fact_result no_runtime =
        verify_facts_panic(walk, evidence, panic, assumptions);
    PUSH(&claims.array, verify_fact_json(&no_runtime));

    struct verify_fact_result termination =
        verify_termination_result(app, walk, report, fixed, varied);
    PUSH(&claims.array, verify_fact_json(&termination));

    struct slice_list url_fixed = slice_list_clone(*fixed);
    struct slice_list url_varied = slice_list_clone(*varied);
    PUSH(&url_fixed, TEXT("URL projection: selected tab, destination, declared parent path parameters and declared query values; visit history, local state, requests, scene and node identities are omitted"));
    PUSH(&url_varied, TEXT("a cold open at every reached state's URL"));
    struct verify_fact_result urls = verify_facts_urls(
        inputs ? inputs->urls : nullptr, verify_evidence(walk, &url_fixed, &url_varied, &kind));
    PUSH(&claims.array, verify_fact_json(&urls));

    struct slice_list reachability_assumptions = {};
    PUSH(&reachability_assumptions, TEXT("each route parameter takes the value `1`"));
    PUSH(&reachability_assumptions,
         TEXT("the scene's entry at a state's URL names the route on top of the selected stack"));
    PUSH(&reachability_assumptions,
         TEXT("the hostless engine's runner is the one a host runs (LLP 1172.024 §1.2 item 3)"));
    struct verify_fact_result reachability = verify_facts_reachability(
        walk, evidence, inputs ? inputs->reachability : nullptr, reachability_assumptions);
    PUSH(&claims.array, verify_fact_json(&reachability));

    struct slice_list controls_assumptions = {};
    PUSH(&controls_assumptions,
         TEXT("each admitted host exposes equivalent names and roles in its accessibility tree (V8, hostless evidence only). For date and time inputs without a scene role, the walk uses the input kind as the role"));
    PUSH(&controls_assumptions,
         TEXT("the hostless engine's runner is the one a host runs (LLP 1172.024 §1.2 item 3)"));
    struct verify_fact_result controls = verify_facts_controls(
        walk, evidence, inputs ? inputs->controls : nullptr, controls_assumptions);
    PUSH(&claims.array, verify_fact_json(&controls));

    struct verify_fact_result requests = verify_facts_requests(walk, fixed, varied, inputs);
    PUSH(&claims.array, verify_facts_claim_json(&requests));

    struct verify_fact_result results = verify_facts_single_results(
        walk, fixed, varied, inputs && inputs->app_calls_checked);
    PUSH(&claims.array, verify_fact_json(&results));
    if (inputs && inputs->scene_limits.count) {
        EACH (claim, claims.array) {
            if (slice_is(json_member(claim, TEXT("fact")).string, "termination"))
                continue;
            struct json assumes = json_member(claim, TEXT("assumes"));
            EACH (limit, inputs->scene_limits)
                PUSH(&assumes.array, json_text(*limit));
            json_set(claim, TEXT("assumes"), assumes);
        }
    }
    return claims;
}
