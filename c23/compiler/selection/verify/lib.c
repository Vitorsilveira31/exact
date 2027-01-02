// session/verify/src/lib.rs: verify and walked orchestration.
//
// Include after walk.inc, world.c, urls-adapter.inc,
// properties-walk.inc, and cli-verify-receipt.inc. Those translation-unit
// fragments own the private walk and receipt records used here.
#include "authored.h"
#include "../assets.h"

enum : uint32_t {
    VERIFY_LIB_DEFAULT_DEPTH = 6,
    VERIFY_LIB_DEFAULT_BUDGET = 400,
};

static struct slice verify_lib_options(const struct json *args, struct verify_walk *walk,
                                       bool *offline_images) {
    const struct json *depth = json_get(args, TEXT("depth"));
    const struct json *states = json_get(args, TEXT("states"));
    const struct json *merge = json_get(args, TEXT("merge"));
    const struct json *offline = json_get(args, TEXT("offline_images"));

    if (depth && depth->kind != JSON_NULL
        && (depth->kind != JSON_UNSIGNED || depth->whole > UINT32_MAX))
        return TEXT("malformed verify depth");
    if (states && states->kind != JSON_NULL
        && (states->kind != JSON_UNSIGNED || states->whole > UINT32_MAX))
        return TEXT("malformed verify state budget");
    if (merge && merge->kind != JSON_NULL && merge->kind != JSON_STRING)
        return TEXT("malformed verify merge mode");
    if (offline && offline->kind != JSON_NULL && offline->kind != JSON_BOOL)
        return TEXT("malformed verify offline_images option");

    walk->depth = VERIFY_LIB_DEFAULT_DEPTH;
    walk->budget = VERIFY_LIB_DEFAULT_BUDGET;
    walk->merge_kind = 0;
    walk->merge_word = TEXT("key");
    if (depth && depth->kind == JSON_UNSIGNED)
        walk->depth = (uint32_t)depth->whole;
    if (states && states->kind == JSON_UNSIGNED)
        walk->budget = (uint32_t)states->whole;
    if (merge && merge->kind == JSON_STRING) {
        if (slice_equal(merge->string, TEXT("key"))) {
            walk->merge_kind = 0;
            walk->merge_word = TEXT("key");
        } else if (slice_equal(merge->string, TEXT("exact-state"))) {
            walk->merge_kind = 1;
            walk->merge_word = TEXT("exact-state");
        } else if (slice_equal(merge->string, TEXT("path"))) {
            walk->merge_kind = 2;
            walk->merge_word = TEXT("path");
        } else {
            return format("unknown --merge mode `{}`; use key, exact-state, or path",
                          merge->string);
        }
    }
    *offline_images = offline && offline->kind == JSON_BOOL && offline->boolean;
    return (struct slice){};
}

static struct cli_outcome verify_lib_refusal(struct slice error) {
    struct json finding = cli_session_internal_diag(
        error.length ? error : TEXT("verification did not complete"));
    struct json_list findings = {};
    PUSH(&findings, finding);
    return cli_outcome_refused(findings);
}

static void verify_lib_unique(struct slice_list *items, struct slice value) {
    if (!value.length)
        return;
    EACH (item, *items)
        if (slice_equal(*item, value))
            return;
    PUSH(items, value);
}

static struct slice verify_lib_package_name(struct slice name) {
    struct slice package = {};
    return slice_strip_prefix(name, TEXT("local/"), &package) ? package : name;
}

static bool verify_lib_package_reached(const struct slice_list *packages, struct slice package) {
    EACH (item, *packages)
        if (slice_equal(*item, package))
            return true;
    return false;
}

static struct slice_list verify_lib_reached_packages(const struct plan *plan,
                                                      const struct ast_file *file,
                                                      struct slice_list *world_lines) {
    struct slice_list packages = {}, declared = {};
    EACH (module, plan->modules)
        verify_lib_unique(&packages, verify_lib_package_name(plan_str(plan, module->package)));
    EACH (view, plan->views)
        verify_lib_unique(&packages, verify_lib_package_name(plan_str(plan, view->package)));
    EACH (event, plan->module_events)
        verify_lib_unique(&packages, verify_lib_package_name(plan_str(plan, event->package)));
    EACH (module, file->modules) {
        struct slice package = verify_lib_package_name(module->package);
        verify_lib_unique(&declared, package);
        if (module->kind != MODULE_DECL_MODULE_KIND_SURFACE)
            continue;
        struct slice prefix = format("{}:", package);
        EACH (surface, plan->surfaces)
            if (slice_starts(plan_str(plan, surface->name), prefix))
                verify_lib_unique(&packages, package);
    }
    EACH (package, declared)
        if (!verify_lib_package_reached(&packages, *package))
            PUSH(world_lines,
                 format("interface `{}` declares names but has no native operation in the plan",
                        *package));
    return packages;
}

static void verify_lib_protocol_coverage(struct json *properties, const struct plan *plan,
                                         const struct ast_file *file,
                                         struct slice_list *world_lines) {
    struct slice_list packages = verify_lib_reached_packages(plan, file, world_lines);
    if (!packages.count)
        return;
    PUSH(&properties->array,
         verify_claim_unknown(
             TEXT("protocol-coverage"),
             TEXT("a concrete native protocol provider or modeled-protocol table"),
             format("C has no ProtocolCoverage provider for the reached packages: {}",
                    verify_join_slices(&packages, TEXT(", ")))));
}

static void verify_lib_authored_tests(struct verify_app *prepared, struct json *properties,
                                      const struct ast_file *authored_file,
                                      struct slice authored_streams, bool authored_present) {
    if (!authored_present)
        return;
    // The C worker accepts no Answer object. As in Rust, this is true only
    // when a caller supplied answers and the app actually makes app calls.
    bool supplied_answers = false && queries_has_app_sources(prepared->plan);
    EACH (test, authored_file->tests)
        PUSH(&properties->array,
             verify_authored_check(test, supplied_answers, prepared->plan, prepared->map,
                                   prepared->collection, authored_streams, authored_file));
}

static void verify_lib_scene_advisories(const struct expanded *expanded,
                                        struct slice_list *world_lines) {
    struct verify_quiet_scroll_advisory_list advisories =
        verify_check_quiet_scroll_advisory(expanded);
    uint32_t quiet = 0;
    EACH (advisory, advisories)
        quiet += !advisory->has_scroll_reader;
    if (advisories.count)
        PUSH(world_lines,
             format("quiet-scroll app-authoring advisory: {}/{} scroll container(s) have zero engine scroll readers",
                    (uint64_t)quiet, (uint64_t)advisories.count));
}

static bool verify_lib_prefix_key(const struct verify_walk *walk,
                                  const struct verify_input_list *path, uint64_t *key) {
    if (!path->count)
        return false;
    uint32_t prefix_count = path->count - 1;
    EACH (state, walk->states) {
        if (state->path.count != prefix_count)
            continue;
        bool same = true;
        for (uint32_t i = 0; i < prefix_count; i++)
            if (!verify_input_equal(state->path.at[i], path->at[i])) {
                same = false;
                break;
            }
        if (same) {
            *key = state->observed.key;
            return true;
        }
    }
    return false;
}

static struct verify_fact_panic verify_lib_panic_fact(struct verify_app *app,
                                                       struct verify_walk *walk) {
    struct verify_fact_panic panic = {
        .status = walk->panicked.count ? VERIFY_FACT_PANIC_OBSERVED : VERIFY_FACT_NO_PANIC,
        .count = walk->panicked.count,
    };
    if (!walk->panicked.count)
        return panic;

    const struct verify_walk_panic *first = &walk->panicked.at[0];
    panic.first_path = verify_path_text(&first->path);
    panic.first_message = first->message;
    bool has_before_key = verify_lib_prefix_key(walk, &first->path, &panic.before_key);
    struct slice named = panic.first_path;
    struct slice ignored = {};
    struct verify_child_journal journal = {};
    if (!has_before_key || !verify_child_journal_from_env(&journal, &ignored)) {
        panic.replay.status = VERIFY_FACT_REPLAY_UNCONFIRMED;
        panic.replay.reason = has_before_key ? ignored
                                             : TEXT("the walk did not retain the state before the panicking input");
        return panic;
    }

    const struct verify_child_reached *cached = nullptr;
    if (verify_child_replay_cached(&journal, named, true, &cached)) {
        struct verify_replay_result replay = {};
        struct slice replay_error = {};
        if (verify_replay_panicking(app, walk->world, &walk->unanswered,
                                    &first->path, &replay, &replay_error)
            && replay.drive.ok && replay.drive.observed.key == panic.before_key
            && replay.inputs.count && replay.drive.checkpoint.length) {
            panic.replay = (struct verify_fact_replay){
                .status = VERIFY_FACT_REPLAY_CONFIRMED,
                .walk_key = panic.before_key,
                .replay_key = replay.drive.observed.key,
                .panicked_at_last_input = true,
                .inputs = replay.inputs,
                .checkpoint = replay.drive.checkpoint,
            };
        } else {
            panic.replay.status = VERIFY_FACT_REPLAY_UNCONFIRMED;
            panic.replay.reason = replay_error.length
                                      ? replay_error
                                      : TEXT("the cached panic replay did not match the walk key");
        }
    } else {
        panic.replay.status = VERIFY_FACT_REPLAY_UNCONFIRMED;
        panic.replay.reason = TEXT("no completed panic replay is recorded for this input path");
    }
    verify_child_journal_close(&journal);
    return panic;
}

// This is the C counterpart of lib.rs::verify followed by walked. It owns
// one prepared program, one World, one URL adapter and one walk for the whole
// receipt; all replays use those same session-scoped objects.
static struct cli_outcome verify_lib_run(struct slice app, const struct json *args, void *token) {
    struct verify_walk walk = {
        .fixed = verify_fixed_base(),
        .varied = verify_varied_base(),
    };
    bool offline_images = false;
    struct slice error = verify_lib_options(args, &walk, &offline_images);
    if (error.length)
        return verify_lib_refusal(error);
    if (verify_cancelled(&(struct verify_app){.token = token}))
        return verify_lib_refusal(TEXT("the walk was cancelled"));

    struct verify_app prepared = {};
    if (!verify_prepare(app, token, offline_images, &prepared, &error)) {
        if (verify_cancelled(&(struct verify_app){.token = token}))
            return verify_lib_refusal(TEXT("the walk was cancelled"));
        return verify_lib_refusal(error);
    }
    struct ast_file authored_file = {};
    struct slice authored_streams = TEXT("");
    bool authored_present = false;
    if (!verify_authored_read(prepared.app, prepared.plan, prepared.map, &authored_file,
                              &authored_streams, &authored_present, &error))
        return verify_lib_refusal(error);

    struct verify_world *world = verify_world_new(nullptr);
    if (!world)
        return verify_lib_refusal(TEXT("could not create the verification world"));
    struct verify_url_adapter url_adapter = {
        .app = &prepared,
        .unanswered = &walk.unanswered,
    };
    walk.world = world;
    walk.url_context = &url_adapter;
    walk.url_ops = verify_url_adapter_engine_ops();
    walk.fixed = verify_world_fixed(world);
    walk.started_ns = clock_monotonic();

    if (!verify_walk_run(&prepared, prepared.expanded, &walk, &error) || walk.cancelled) {
        verify_world_drop(world);
        return verify_lib_refusal(walk.cancelled ? TEXT("the walk was cancelled") : error);
    }
    walk.elapsed_ms = (clock_monotonic() - walk.started_ns) / 1000000;

    struct json properties = json_array((struct json_list){});
    struct slice property_error = {};
    bool properties_complete =
        verify_properties_receipt(&prepared, &walk, &properties, &property_error);
    bool has_streams = false;
    if (prepared.map->sources && prepared.map->sources->manifest.some) {
        const struct manifest *manifest = &prepared.map->sources->manifest.value;
        has_streams = json_get(&manifest->json, TEXT("event_streams")) != nullptr;
    }
    verify_lib_authored_tests(&prepared, &properties, &authored_file, authored_streams,
                              authored_present);

    struct verify_report report = verify_termination_report(&prepared);
    struct slice_list fixed = walk.fixed;
    struct slice_list varied = walk.varied;
    struct verify_url_claim url_claim =
        verify_url_adapter_claim(&walk.urls, &prepared, world, &walk.unanswered);
    struct verify_fact_panic panic = verify_lib_panic_fact(&prepared, &walk);
    struct verify_fact_inputs fact_inputs = {
        .urls = &url_claim,
        .panic = &panic,
        .app_calls_checked = queries_has_app_sources(prepared.plan),
    };
    struct json claims =
        verify_v4_claims_from_facts(&prepared, &walk, &report, &fixed, &varied, &fact_inputs);
    struct json symmetry = verify_symmetry_report_json(&prepared, &walk);
    struct slice_list world_lines = {};
    PUSH(&world_lines,
         TEXT("the session's own engine, with no host, at a 390 x 844 viewport, text measured monospace"));
    PUSH(&world_lines,
         TEXT("HTTP failure and result-ordering observations come from the walk's release replays"));
    PUSH(&world_lines, prepared.plan->timers.count
                           ? TEXT("the walk may take the next engine deadline when the plan declares timers")
                           : TEXT("time does not move"));
    PUSH(&world_lines,
         TEXT("hostless input eligibility and focus structure only; visual pixel occlusion requires a rendered-pixel or painted ID-pass oracle"));
    if (has_streams)
        PUSH(&world_lines,
             TEXT("the generated walk omits event-stream deliveries; authored tests use the selected development stream fixtures"));
    EACH (line, verify_world_fixed(world))
        PUSH(&world_lines, *line);
    verify_lib_scene_advisories(prepared.expanded, &world_lines);
    verify_lib_protocol_coverage(&properties, prepared.plan, prepared.file, &world_lines);

    size_t held = 0, falsified = 0, unknown = 0, not_proven = 0;
    for (uint32_t group = 0; group < 2; group++) {
        struct json *items = group ? &properties : &claims;
        if (items->kind != JSON_ARRAY)
            continue;
        EACH (item, items->array) {
            struct json verdict = json_member(item, TEXT("verdict"));
            if (verdict.kind != JSON_STRING)
                continue;
            if (slice_equal(verdict.string, TEXT("held")))
                held++;
            else if (slice_equal(verdict.string, TEXT("false")))
                falsified++;
            else if (slice_equal(verdict.string, TEXT("unknown")))
                unknown++;
            else if (slice_equal(verdict.string, TEXT("not-proven")))
                not_proven++;
        }
    }
    if (!properties_complete)
        unknown++;
    struct slice word = falsified == 0 ? (unknown == 0 ? TEXT("verified") : TEXT("incomplete"))
                                       : (unknown == 0 ? TEXT("not verified")
                                                       : TEXT("not verified, incomplete"));
    struct slice verdict_text =
        format("{} (hostless): {} held, {} false, {} unknown", word,
               (uint64_t)held, (uint64_t)falsified, (uint64_t)unknown);
    if (not_proven)
        verdict_text = format("{}, {} not proven", verdict_text, (uint64_t)not_proven);

    struct json result = json_object();
    json_set(&result, TEXT("app"), json_text(verify_app_name(&prepared)));
    json_set(&result, TEXT("claims"), claims);
    json_set(&result, TEXT("properties"), properties);
    json_set(&result, TEXT("coverage"),
             json_text(unknown ? TEXT("incomplete") : TEXT("complete")));
    json_set(&result, TEXT("execution"),
             json_text(falsified ? TEXT("failed") : TEXT("zero-defects")));
    json_set(&result, TEXT("scope"), json_text(TEXT("hostless")));
    json_set(&result, TEXT("verdict"), json_text(verdict_text));
    json_set(&result, TEXT("world"), json_texts(world_lines));
    json_set(&result, TEXT("symmetry"), symmetry);
    if (!properties_complete)
        json_set(&result, TEXT("properties_error"),
                 json_text(property_error.length ? property_error
                                                 : TEXT("named-property receipt was unavailable")));
    struct slice text = verify_render_text(&prepared, result, &fixed, &varied);
    struct cli_outcome outcome = cli_outcome_new(result, text);
    verify_world_drop(world);
    return outcome;
}
