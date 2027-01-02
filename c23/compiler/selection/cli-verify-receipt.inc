// cli/src/ops/verify.rs, session/verify/src/{facts,served}.rs,
// session/verify/api/src/lib.rs; receipt allocations use the session arena.
// ---- Receipt ------------------------------------------------------------------------

struct verify_report {
    size_t render_loops, list_sites, list_loops, declared_maxima;
    uint64_t max_render_rows, max_list_steps;
    size_t expected[16], visited[16];
    struct warnings_finding_compile_error_list warnings;
    bool outlet_visits;
};

static struct verify_report verify_termination_report(const struct verify_app *app) {
    const struct plan *plan = app->plan;
    struct termination_check check = termination_check_new(plan);
    struct verify_report report = {};
    report.list_loops = check.iteration_sites;
    for (uint32_t i = 0; i < check.bounds.count; i++) {
        const struct site_bound *bound = &check.bounds.at[i];
        if (!(bound->steps.kind == TERMINATION_BOUND_AT_MOST && bound->steps.at_most == 0))
            report.list_sites++;
        if (bound->steps.kind == TERMINATION_BOUND_AT_MOST
            && bound->steps.at_most <= LIST_STEP_LIMIT
            && bound->steps.at_most > report.max_list_steps)
            report.max_list_steps = bound->steps.at_most;
        if (bound->site.kind == TERMINATION_SITE_RENDER_REGION
            && plan->regions.at[bound->site.render_region].kind == REGION_KIND_EACH) {
            report.render_loops++;
            if (bound->instances.kind == TERMINATION_BOUND_AT_MOST
                && bound->instances.at_most > report.max_render_rows)
                report.max_render_rows = bound->instances.at_most;
        }
    }
    EACH (row, plan->list_maxima)
        if (row->maximum > 0)
            report.declared_maxima++;
    for (uint32_t i = 0; i < VERIFY_COVERAGE_SIZE; i++) {
        report.expected[i] = check.coverage.expected.value.at[i];
        report.visited[i] = check.coverage.visited.value.at[i];
    }
    report.warnings = termination_warnings(check, source_map_parts(app->map));
    report.outlet_visits = !app->map->walks_visits;
    return report;
}
static struct json verify_walk_json(const struct verify_walk *walk, const struct slice_list *fixed,
                                    const struct slice_list *varied) {
    struct json json = json_object();
    json_set(&json, TEXT("budget"), json_u64(walk->budget));
    json_set(&json, TEXT("cut"), json_u64(walk->cut));
    json_set(&json, TEXT("deepest"), json_u64(walk->deepest));
    json_set(&json, TEXT("depth"), json_u64(walk->depth));
    json_set(&json, TEXT("elapsed_ms"), json_u64((uint64_t)walk->elapsed_ms));
    json_set(&json, TEXT("events"), json_u64(walk->events));
    json_set(&json, TEXT("fixed"), json_texts(*fixed));
    json_set(&json, TEXT("merge"), json_text(walk->merge_word));
    json_set(&json, TEXT("roots"), json_texts(walk->roots));
    json_set(&json, TEXT("states"), json_u64(walk->states.count));
    json_set(&json, TEXT("varied"), json_texts(*varied));
    struct slice_list degraded = {};
    if (walk->merge_kind == 1 && walk->projection_degraded)
        PUSH(&degraded, TEXT("canonical projection is degraded"));
    if (walk->merge_kind == 1 && walk->exact_falsified)
        PUSH(&degraded, TEXT("merge-falsification replay failed"));
    if (walk->merge_kind == 1 && walk->projection_opaque.count)
        EACH (field, walk->projection_opaque)
            if (*field == VERIFY_PROJECTION_OPAQUE_CORE_ENGINE_NATIVE)
                PUSH(&degraded, TEXT("CoreEngine.native is opaque"));
    if (degraded.count)
        json_set(&json, TEXT("exact_degraded"), json_texts(degraded));
    if (walk->merge_kind == 1) {
        struct slice_list opaque = {};
        EACH (field, walk->projection_opaque)
            if (*field == VERIFY_PROJECTION_OPAQUE_CORE_ENGINE_NATIVE)
                PUSH(&opaque, TEXT("CoreEngine.native"));
        struct json projection = json_object();
        json_set(&projection, TEXT("status"),
                 json_text(walk->projection_degraded ? TEXT("DEGRADED") : TEXT("COMPLETE")));
        json_set(&projection, TEXT("opaque"), json_texts(opaque));
        json_set(&json, TEXT("projection"), projection);
    }
    return json;
}

static struct slice verify_walk_evidence_kind(const struct verify_walk *walk) {
    if (walk->cut == 0 && walk->merge_kind == 2)
        return TEXT("exhaustive");
    if (walk->cut == 0 && walk->merge_kind == 1 && !walk->exact_falsified
        && !walk->projection_degraded && walk->projection_opaque.count == 0)
        return TEXT("exhaustive");
    return TEXT("tested");
}

static struct json verify_evidence(const struct verify_walk *walk, const struct slice_list *fixed,
                                   const struct slice_list *varied, const struct slice *kind) {
    struct json evidence = json_object();
    json_set(&evidence, TEXT("kind"), json_text(*kind));
    if (slice_equal(*kind, TEXT("checked"))) {
        struct json inner = json_object();
        json_set(&inner, TEXT("validator"), json_text(TEXT("contract-termination")));
        json_set(&evidence, TEXT("walk"), inner);
    } else {
        json_set(&evidence, TEXT("walk"), verify_walk_json(walk, fixed, varied));
    }
    return evidence;
}

static struct json verify_claim(struct slice fact, struct slice verdict, struct json evidence,
                                struct slice detail, struct slice_list assumes) {
    struct json claim = json_object();
    json_set(&claim, TEXT("assumes"), json_texts(assumes));
    json_set(&claim, TEXT("detail"), json_text(detail));
    json_set(&claim, TEXT("evidence"), evidence);
    json_set(&claim, TEXT("fact"), json_text(fact));
    json_set(&claim, TEXT("verdict"), json_text(verdict));
    return claim;
}

static struct json verify_claim_unknown(struct slice fact, struct slice obligation,
                                        struct slice detail) {
    struct json claim = json_object();
    json_set(&claim, TEXT("assumes"), json_texts((struct slice_list){}));
    json_set(&claim, TEXT("detail"), json_text(detail));
    json_set(&claim, TEXT("fact"), json_text(fact));
    json_set(&claim, TEXT("obligation"), json_text(obligation));
    json_set(&claim, TEXT("verdict"), json_text(TEXT("unknown")));
    return claim;
}

static struct json verify_claim_not_proven(struct slice fact, struct slice reason,
                                           struct slice detail) {
    struct json claim = json_object();
    json_set(&claim, TEXT("assumes"), json_texts((struct slice_list){}));
    json_set(&claim, TEXT("detail"), json_text(detail));
    json_set(&claim, TEXT("fact"), json_text(fact));
    json_set(&claim, TEXT("reason"), json_text(reason));
    json_set(&claim, TEXT("verdict"), json_text(TEXT("not-proven")));
    return claim;
}

enum verify_fact_state : uint8_t {
    VERIFY_FACT_OBSERVED,
    VERIFY_FACT_GAP,
    VERIFY_FACT_VIOLATION_REPLAYED,
    VERIFY_FACT_NOT_PROVEN,
    VERIFY_FACT_NOT_EXECUTED,
};

static struct json verify_claim_replayed(struct slice fact, struct json evidence,
                                         struct slice detail, struct slice_list assumes,
                                         struct slice_list inputs, struct slice checkpoint,
                                         struct slice test_contract);

struct verify_fact_result {
    enum verify_fact_state state;
    struct slice fact, detail, obligation, reason;
    struct json evidence;
    struct slice_list assumes, inputs;
    struct slice checkpoint, test_contract;
    bool replay_confirmed;
};

static struct verify_fact_result verify_fact_observed(struct slice fact, struct json evidence,
                                                       struct slice detail,
                                                       struct slice_list assumes) {
    return (struct verify_fact_result){.state = VERIFY_FACT_OBSERVED, .fact = fact,
                                       .detail = detail, .evidence = evidence,
                                       .assumes = assumes};
}

static struct verify_fact_result verify_fact_gap(struct slice fact, struct slice obligation,
                                                  struct slice detail) {
    return (struct verify_fact_result){.state = VERIFY_FACT_GAP, .fact = fact,
                                       .obligation = obligation, .detail = detail};
}

static struct verify_fact_result verify_fact_not_proven(struct slice fact, struct slice reason,
                                                         struct slice detail) {
    return (struct verify_fact_result){.state = VERIFY_FACT_NOT_PROVEN, .fact = fact,
                                       .reason = reason, .detail = detail};
}

static struct verify_fact_result verify_fact_not_executed(struct slice fact,
                                                           struct slice obligation) {
    return (struct verify_fact_result){.state = VERIFY_FACT_NOT_EXECUTED, .fact = fact,
                                       .obligation = obligation,
                                       .detail = TEXT("this verification check did not run")};
}

// Only a replay adapter can set replay_confirmed after matching the walk key and checkpoint.
static struct verify_fact_result verify_fact_replayed_violation(
    struct slice fact, struct json evidence, struct slice detail, struct slice_list assumes,
    struct slice_list inputs, struct slice checkpoint, struct slice test_contract,
    bool replay_confirmed) {
    return (struct verify_fact_result){
        .state = VERIFY_FACT_VIOLATION_REPLAYED,
        .fact = fact,
        .detail = detail,
        .evidence = evidence,
        .assumes = assumes,
        .inputs = inputs,
        .checkpoint = checkpoint,
        .test_contract = test_contract,
        .replay_confirmed = replay_confirmed,
    };
}

static struct json verify_fact_json(const struct verify_fact_result *fact) {
    switch (fact->state) {
    case VERIFY_FACT_OBSERVED:
        return verify_claim(fact->fact, TEXT("held"), fact->evidence, fact->detail,
                            fact->assumes);
    case VERIFY_FACT_GAP:
    case VERIFY_FACT_NOT_EXECUTED:
        return verify_claim_unknown(fact->fact, fact->obligation, fact->detail);
    case VERIFY_FACT_NOT_PROVEN:
        return verify_claim_not_proven(fact->fact, fact->reason, fact->detail);
    case VERIFY_FACT_VIOLATION_REPLAYED:
        if (fact->replay_confirmed && fact->inputs.count && fact->checkpoint.length)
            return verify_claim_replayed(fact->fact, fact->evidence, fact->detail,
                                         fact->assumes, fact->inputs, fact->checkpoint,
                                         fact->test_contract);
        return verify_claim_unknown(
            fact->fact, TEXT("a counterexample that replays in a fresh session"),
            fact->detail);
    }
    return verify_claim_unknown(fact->fact, TEXT("a recognized verification result"),
                                fact->detail);
}

// Call only after a fresh-session replay has confirmed the recorded state and checkpoint.
static struct json verify_claim_replayed(struct slice fact, struct json evidence,
                                         struct slice detail, struct slice_list assumes,
                                         struct slice_list inputs, struct slice checkpoint,
                                         struct slice test_contract) {
    struct json counterexample = json_object();
    json_set(&counterexample, TEXT("inputs"), json_texts(inputs));
    json_set(&counterexample, TEXT("checkpoint"), json_text(checkpoint));
    if (test_contract.length)
        json_set(&counterexample, TEXT("test_contract"), json_text(test_contract));
    struct json claim = verify_claim(fact, TEXT("false"), evidence, detail, assumes);
    json_set(&claim, TEXT("counterexample"), counterexample);
    return claim;
}

static struct slice_list verify_fixed_base(void) {
    struct slice_list fixed = {};
    PUSH(&fixed, TEXT("typed text"));
    PUSH(&fixed, TEXT("scroll positions short of an end"));
    PUSH(&fixed, TEXT("time"));
    PUSH(&fixed, TEXT("HTTP answers (none arrives)"));
    return fixed;
}

static struct slice_list verify_varied_base(void) {
    struct slice_list varied = {};
    PUSH(&varied, TEXT("a press on each control that takes one"));
    PUSH(&varied, TEXT("a scroll to the end of each list and scroll view"));
    PUSH(&varied, TEXT("Back"));
    PUSH(&varied, TEXT("each declared route's URL, opened from launch"));
    return varied;
}

static struct slice verify_termination_detail(const struct verify_report *report) {
    struct builder coverage = {};
    put_format(&coverage, "Entries checked by kind (1 main). Bodies visited / in plan:\nmain entry `app`: ");
    for (uint32_t i = 0; i < VERIFY_COVERAGE_SIZE; i++) {
        if (i)
            put(&coverage, TEXT(", "));
        put_format(&coverage, "{} {}/{}", VERIFY_COVERAGE_NAMES[i], (uint64_t)report->visited[i],
                   (uint64_t)report->expected[i]);
    }
    struct slice basis = report->declared_maxima == 0
                             ? TEXT("Constants and inferred cardinalities supply the bounds.")
                             : format("Bounds use constants and inferred cardinalities, including declared list maxima ({} across the plans).",
                                      (uint64_t)report->declared_maxima);
    return format("The compiler bounded {} render loops (up to {} instances of any loop per render) and {} list iteration instructions across {} list-step evaluation sites (up to {} steps per evaluation, within the runner's 65,536-step limit). {} {}",
                  (uint64_t)report->render_loops, report->max_render_rows,
                  (uint64_t)report->list_loops, (uint64_t)report->list_sites,
                  report->max_list_steps, basis, built(&coverage));
}

static struct verify_fact_result verify_termination_result(const struct verify_app *app,
                                                            const struct verify_walk *walk,
                                                            struct verify_report *report,
                                                            const struct slice_list *fixed,
                                                            const struct slice_list *varied) {
    struct slice_list warnings = {}, limits = {};
    for (uint32_t i = 0; i < VERIFY_COVERAGE_SIZE; i++)
        if (report->visited[i] != report->expected[i])
            PUSH(&warnings,
                 format("app.contract: main entry `app`: Incomplete analysis of {} ({} of {} visited). This is a fault in the analysis, not in the app. Report this coverage mismatch with the entry and counts.",
                       VERIFY_COVERAGE_NAMES[i], (uint64_t)report->visited[i],
                       (uint64_t)report->expected[i]));
    struct termination report_term = {
        .warnings = report->warnings,
        .outlet_visits = report->outlet_visits,
    };
    struct compile_error_list_bool_compile_error_pair_list_pair grouped =
        termination_grouped(&report_term, TEXT("app.contract"), app->canonical);
    EACH (error, grouped.first) {
        struct slice file = termination_file(error, TEXT("app.contract"), app->canonical);
        struct slice place = termination_place(file, error->span.line, error->span.col);
        PUSH(&warnings, format("main entry `app`: {}: {}", place, error->message));
    }
    EACH (pair, grouped.second) {
        if (pair->first)
            PUSH(&limits, format("main entry `app`: {}", pair->second.message));
        else
            PUSH(&warnings, format("main entry `app`: {}", pair->second.message));
    }
    if (warnings.count || limits.count) {
        struct builder obligation = {};
        EACH (item, warnings) {
            if (obligation.length)
                put_byte(&obligation, '\n');
            put(&obligation, *item);
        }
        EACH (item, limits) {
            if (obligation.length)
                put_byte(&obligation, '\n');
            put(&obligation, *item);
        }
        struct slice detail =
            format("The runner refuses an evaluation that exceeds 65,536 list steps. {}",
                   verify_termination_detail(report));
        if (warnings.count)
            return verify_fact_gap(TEXT("termination"), built(&obligation), detail);
        return verify_fact_not_proven(TEXT("termination"), built(&obligation), detail);
    }
    struct slice_list assumes = {};
    PUSH(&assumes, TEXT("all values admitted by these plans (LLP 1172.024 V4)"));
    struct slice checked_kind = TEXT("checked");
    return verify_fact_observed(TEXT("termination"),
                                verify_evidence(walk, fixed, varied, &checked_kind),
                                verify_termination_detail(report), assumes);
}

static struct slice verify_reachability_detail(const struct verify_walk *walk) {
    if (!walk->routes.count)
        return TEXT("every declared route is reached: ");
    struct builder out = {};
    put(&out, TEXT("every declared route is reached: "));
    bool first = true;
    EACH (route, walk->routes) {
        const struct verify_state *reached = nullptr;
        EACH (state, walk->states)
            if (state->observed.has_route && state->observed.route == route->number) {
                reached = state;
                break;
            }
        if (!reached)
            continue;
        if (!first)
            put(&out, TEXT(", "));
        first = false;
        put_format(&out, "{} by `{}`", route->name, verify_path_text(&reached->path));
    }
    return built(&out);
}

static struct slice verify_controls_detail(const struct verify_walk *walk) {
    size_t controls = 0;
    EACH (state, walk->states)
        controls += state->observed.controls.count;
    return format("{} controls across {} states each have a role and a non-empty name; the compiler refuses a control with no name it can see (LLP 1172.024 V11), so what the walk adds is each name bound to state, read in the states it reached",
                  (uint64_t)controls, (uint64_t)walk->states.count);
}

static struct verify_fact_result verify_reachability_result(
    const struct verify_walk *walk, struct json evidence) {
    if (!walk->states.count)
        return verify_fact_gap(TEXT("reachability"), TEXT("at least one route state observed"),
                               TEXT("the walk reached no readable state"));
    EACH (state, walk->states)
        if (state->observed.unread)
            return verify_fact_gap(
                TEXT("reachability"),
                format("a readable route state for `{}`", state->observed.url),
                format("route state could not be read: {}", state->observed.unread_why));
    struct slice_list assumptions = {};
    PUSH(&assumptions, TEXT("each route parameter takes the value `1`"));
    PUSH(&assumptions,
         TEXT("the scene's entry at a state's URL names the route on top of the selected stack"));
    PUSH(&assumptions,
         TEXT("the hostless engine's runner is the one a host runs (LLP 1172.024 §1.2 item 3)"));
    EACH (route, walk->routes) {
        bool reached = false;
        EACH (state, walk->states)
            reached |= state->observed.has_route && state->observed.route == route->number;
        if (!reached)
            return verify_fact_gap(
                TEXT("reachability"),
                format("a replayed route counterexample for `{}`", route->url),
                format("route `{}` was not observed in {} reached states", route->name,
                       (uint64_t)walk->states.count));
    }
    return verify_fact_observed(TEXT("reachability"), evidence,
                                verify_reachability_detail(walk), assumptions);
}

static struct verify_fact_result verify_controls_result(const struct verify_walk *walk,
                                                         struct json evidence) {
    if (!walk->states.count)
        return verify_fact_gap(TEXT("controls"), TEXT("a readable reached scene"),
                               TEXT("the walk reached no readable state"));
    size_t unread = 0;
    size_t controls = 0;
    EACH (state, walk->states) {
        if (state->observed.unread) {
            unread++;
            continue;
        }
        EACH (control, state->observed.controls) {
            controls++;
            if (!control->name.length || slice_equal(control->role, TEXT("none"))
                || slice_equal(control->role, TEXT("absent")))
                return verify_fact_gap(
                    TEXT("controls"),
                    format("a counterexample that replays at `{}`", state->observed.url),
                    format("node {} has role `{}` and name `{}`; fresh-session replay is not available",
                           (uint64_t)control->node, control->role, control->name));
        }
    }
    struct slice detail =
        format("{} controls across {} states have a role and a non-empty name", (uint64_t)controls,
               (uint64_t)walk->states.count);
    if (unread)
        return verify_fact_gap(
            TEXT("controls"), TEXT("a readable scene for every reached state"),
            format("{}; {} states had no readable scene", detail, (uint64_t)unread));
    struct slice_list assumptions = {};
    PUSH(&assumptions,
         TEXT("each admitted host exposes equivalent names and roles in its accessibility tree (hostless evidence only)"));
    PUSH(&assumptions,
         TEXT("the hostless engine's runner is the one a host runs (LLP 1172.024 §1.2 item 3)"));
    return verify_fact_observed(TEXT("controls"), evidence, detail, assumptions);
}

static struct slice verify_app_name(const struct verify_app *app) {
    struct slice_option name = path_file_name(app->canonical);
    return name.some ? name.value : app->canonical;
}

static struct json verify_symmetry_report_json(const struct verify_app *app,
                                               const struct verify_walk *walk) {
    struct json report = json_object();
    struct slice_list entities = {}, reasons = {};
    for (uint32_t i = 0; i < app->symmetry.report.entity_count; i++)
        PUSH(&entities, app->symmetry.report.entities[i]);
    EACH (reason, app->symmetry.report.disabled_reasons)
        PUSH(&reasons, *reason);
    uint64_t observed = 0, tagged_ids = 0;
    EACH (state, walk->states)
        EACH (write, state->observed.writes) {
            struct verify_orbit_value value = {};
            if (!verify_symmetry_observed_write_value(
                    &app->symmetry,
                    (struct verify_symmetry_observed_write){write->slot, write->value},
                    &value))
                continue;
            observed++;
            tagged_ids += value.kind == VERIFY_ORBIT_ID;
        }
    json_set(&report, TEXT("eligible"),
             json_bool(verify_symmetry_report_eligible(&app->symmetry.report)));
    json_set(&report, TEXT("entities"), json_texts(entities));
    json_set(&report, TEXT("disabled_reasons"), json_texts(reasons));
    json_set(&report, TEXT("observed_slot_values"), json_u64(observed));
    json_set(&report, TEXT("observed_typed_ids"), json_u64(tagged_ids));
    json_set(&report, TEXT("walk_key"),
             json_text(TEXT("unchanged; URL parameters, requests, and world events are not yet in the orbit projection")));
    return report;
}

static struct slice verify_world_json_text(struct slice_list world) {
    return verify_join_slices(&world, TEXT("; "));
}

static struct slice verify_render_text(const struct verify_app *app, struct json result,
                                       const struct slice_list *fixed, const struct slice_list *varied) {
    struct builder out = {};
    struct json app_value = json_member(&result, TEXT("app"));
    struct json verdict = json_member(&result, TEXT("verdict"));
    put_format(&out, "verify {}: {}\n", app_value.kind == JSON_STRING ? app_value.string : TEXT(""),
               verdict.kind == JSON_STRING ? verdict.string : TEXT(""));
    struct json world = json_member(&result, TEXT("world"));
    struct builder world_text = {};
    if (world.kind == JSON_ARRAY)
        EACH (line, world.array) {
            if (world_text.length)
                put(&world_text, TEXT("; "));
            put(&world_text, line->string);
        }
    put_format(&out, "world: {}\n", built(&world_text));
    struct json claims = json_member(&result, TEXT("claims"));
    if (claims.kind == JSON_ARRAY)
        EACH (claim, claims.array) {
            struct json fact = json_member(claim, TEXT("fact"));
            struct json claim_verdict = json_member(claim, TEXT("verdict"));
            struct json evidence = json_member(claim, TEXT("evidence"));
            struct json kind = json_member(&evidence, TEXT("kind"));
            struct json detail = json_member(claim, TEXT("detail"));
            struct json assumes = json_member(claim, TEXT("assumes"));
            put_format(&out, "{}: {}", fact.string, claim_verdict.string);
            if (slice_equal(claim_verdict.string, TEXT("false"))) {
                struct json counterexample = json_member(claim, TEXT("counterexample"));
                struct json inputs = json_member(&counterexample, TEXT("inputs"));
                struct json checkpoint = json_member(&counterexample, TEXT("checkpoint"));
                struct slice_list recorded = {};
                if (inputs.kind == JSON_ARRAY)
                    EACH (input, inputs.array)
                        if (input->kind == JSON_STRING)
                            PUSH(&recorded, input->string);
                struct slice at = verify_join_slices(&recorded, TEXT("; "));
                put_format(&out, "; counterexample: {} -> checkpoint {}, replayed by a fresh session",
                           at, checkpoint.kind == JSON_STRING ? checkpoint.string : TEXT(""));
                struct json test_contract = json_member(&counterexample, TEXT("test_contract"));
                if (test_contract.kind == JSON_STRING && test_contract.string.length)
                    put_format(&out, "\n{}", test_contract.string);
            }
            if (kind.kind == JSON_STRING && slice_equal(kind.string, TEXT("checked"))) {
                struct json walk = json_member(&evidence, TEXT("walk"));
                struct json validator = json_member(&walk, TEXT("validator"));
                put_format(&out, ", checked ({})", validator.string);
            } else if (kind.kind == JSON_STRING) {
                put_format(&out, ", {} (", kind.string);
                const struct slice_list *use_fixed = fixed, *use_varied = varied;
                struct slice_list claim_fixed = {}, claim_varied = {};
                struct json walk = json_member(&evidence, TEXT("walk"));
                struct json f = json_member(&walk, TEXT("fixed"));
                struct json v = json_member(&walk, TEXT("varied"));
                if (f.kind == JSON_ARRAY && v.kind == JSON_ARRAY) {
                    EACH (item, f.array)
                        PUSH(&claim_fixed, item->string);
                    EACH (item, v.array)
                        PUSH(&claim_varied, item->string);
                    use_fixed = &claim_fixed;
                    use_varied = &claim_varied;
                }
                struct json states = json_member(&walk, TEXT("states"));
                struct json budget = json_member(&walk, TEXT("budget"));
                struct json deepest = json_member(&walk, TEXT("deepest"));
                struct json depth = json_member(&walk, TEXT("depth"));
                struct json events = json_member(&walk, TEXT("events"));
                struct json cut = json_member(&walk, TEXT("cut"));
                struct json elapsed = json_member(&walk, TEXT("elapsed_ms"));
                struct json roots = json_member(&walk, TEXT("roots"));
                struct json merge = json_member(&walk, TEXT("merge"));
                struct slice merge_text = merge.kind == JSON_STRING && slice_equal(merge.string, TEXT("path"))
                                              ? TEXT("no two input sequences merged")
                                          : merge.kind == JSON_STRING && slice_equal(merge.string, TEXT("exact-state"))
                                              ? TEXT("states merged by exact canonical state")
                                              : TEXT("states merged by key, a key not shown to determine the state");
                put_format(&out, "{} states of at most {}, depth {} of {}, {} inputs, {} cut, {}, {} ms; from",
                           states.whole, budget.whole, deepest.whole, depth.whole, events.whole,
                           cut.whole, merge_text, elapsed.whole);
                if (roots.kind == JSON_ARRAY)
                    EACH (root, roots.array)
                        put_format(&out, " {}", root->string);
                struct json projection = json_member(&walk, TEXT("projection"));
                if (projection.kind == JSON_OBJECT) {
                    struct json status = json_member(&projection, TEXT("status"));
                    struct json opaque = json_member(&projection, TEXT("opaque"));
                    put_format(&out, "; exact-state projection {}",
                               status.kind == JSON_STRING ? status.string : TEXT("unknown"));
                    if (opaque.kind == JSON_ARRAY && opaque.array.count) {
                        put(&out, TEXT(" (opaque: "));
                        bool first_opaque = true;
                        EACH (field, opaque.array) {
                            if (!first_opaque)
                                put(&out, TEXT(", "));
                            first_opaque = false;
                            put(&out, field->string);
                        }
                        put_byte(&out, ')');
                    }
                }
                put(&out, TEXT("; varied "));
                put(&out, verify_join_slices(use_varied, TEXT(", ")));
                put(&out, TEXT("; fixed "));
                put(&out, verify_join_slices(use_fixed, TEXT(", ")));
                put_byte(&out, ')');
            }
            if (slice_equal(claim_verdict.string, TEXT("unknown"))) {
                struct json obligation = json_member(claim, TEXT("obligation"));
                if (obligation.kind == JSON_STRING)
                    put_format(&out, "; needs {}", obligation.string);
            } else if (slice_equal(claim_verdict.string, TEXT("not-proven"))) {
                struct json reason = json_member(claim, TEXT("reason"));
                if (reason.kind == JSON_STRING)
                    put_format(&out, "; {}", reason.string);
            }
            put_format(&out, "; {}", detail.string);
            if (assumes.kind == JSON_ARRAY && assumes.array.count) {
                put(&out, TEXT("; assumes "));
                EACH (assume, assumes.array) {
                    if (assume != assumes.array.at)
                        put(&out, TEXT(", "));
                    put(&out, assume->string);
                }
            }
            put_byte(&out, '\n');
        }
    return built(&out);
}
