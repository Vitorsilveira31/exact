// session/verify/src/lib.rs: verify and walked orchestration.
//
// Include after walk.inc, world.c, urls-adapter.inc,
// properties-walk.inc, and cli-verify-receipt.inc. Those translation-unit
// fragments own the private walk and receipt records used here.
#include "authored.h"
#include "../assets.h"
#include "api/lib.h"
#include "facts.h"
#include "verify_protocol.h"
#include "verify_lowering.h"
#include "verify_providers.h"
#include "served.h"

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

static void verify_lib_protocol_coverage(struct json *properties, const struct plan *plan,
                                         const struct ast_file *file,
                                         struct slice_list *world_lines,
                                         const verify_protocol_model_list *modeled_protocols) {
    struct slice_list reached =
        verify_protocol_reached_packages(plan, file, world_lines);
    if (reached.count > 1)
        qsort(reached.at, reached.count, sizeof *reached.at, verify_slice_compare);
    struct verify_protocol_coverage coverage =
        verify_protocol_evaluate(&reached, modeled_protocols);
    EACH (line, verify_protocol_receipt_lines(&coverage))
        PUSH(world_lines, *line);
    struct json claim = verify_protocol_claim(&coverage);
    if (claim.kind != JSON_NULL)
        PUSH(&properties->array, claim);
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

static const struct slice verify_scene_scope = TEXT(
    "hostless input eligibility and focus structure only (monospace measurer; visual pixel occlusion requires rendered-pixel or painted ID-pass oracle)");

static void verify_lib_pointer_reachability(struct verify_app *app, struct verify_walk *walk,
                                            struct json *properties) {
    EACH (state, walk->states) {
        if (!state->observed.occluded.count)
            continue;
        const struct verify_occluded_control *control = &state->observed.occluded.at[0];
        struct builder hits = {};
        EACH (hit, control->hits_observed) {
            if (hits.length)
                put(&hits, TEXT(", "));
            if (hit->some)
                put_format(&hits, "Some({})", hit->value);
            else
                put(&hits, TEXT("None"));
        }
        struct f32_f32_f32_f32_tuple b = control->bounds;
        struct slice detail = format(
            "control node {} at {} is occluded in hostless hit-test (bounds ({:?}, {:?}, {:?}, {:?}), hits [{}])",
            control->node, state->observed.url, b.first, b.second, b.third, b.fourth, built(&hits));
        struct slice reason = {};
        struct verify_fact_replay replay = verify_facts_replay_state(app, walk, state, &reason);
        struct slice kind = verify_walk_evidence_kind(walk);
        struct json evidence = verify_evidence(walk, &walk->fixed, &walk->varied, &kind);
        struct slice_list scope = {};
        PUSH(&scope, verify_scene_scope);
        struct verify_fact_result claim = verify_facts_replayed_or_unknown(
            TEXT("pointer-reachability"), evidence, detail, scope, &replay, state->observed.key, false);
        PUSH(&properties->array, verify_fact_json(&claim));
        return;
    }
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
        if (verify_replay_run(app, walk->world, &first->path, true, &replay, &replay_error)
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
static struct cli_outcome verify_lib_run_with_prepared(
    struct slice app, const struct json *args, void *token,
    const struct verify_run_options *options, const struct verify_app *prepared_override) {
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
    if (prepared_override) {
        prepared = *prepared_override;
    } else if (!verify_prepare(app, token, offline_images, &prepared, &error)) {
        if (verify_cancelled(&(struct verify_app){.token = token}))
            return verify_lib_refusal(TEXT("the walk was cancelled"));
        struct json_list findings = {};
        PUSH(&findings, cli_session_explained(&SESSION_NO_APP, error));
        return cli_outcome_refused(findings);
    }
    struct ast_file authored_file = {};
    struct slice authored_streams = TEXT("");
    bool authored_present = false;
    if (!verify_authored_read(prepared.app, prepared.plan, prepared.map, &authored_file,
                              &authored_streams, &authored_present, &error))
        return verify_lib_refusal(error);

    bool calls = queries_has_app_sources(prepared.plan);
    if (calls && !(options && options->answers) && !session_admit_hostless_calls(prepared.map, &error)) {
        struct json_list findings = {};
        PUSH(&findings, cli_session_explained(&SESSION_NO_APP, error));
        return cli_outcome_refused(findings);
    }
    struct verify_world_provider_options provider_options = {
        .app = prepared.app,
        .checkout = options && options->checkout.length ? options->checkout : root_checkout(),
        .plan = prepared.plan,
        .built_host = false,
        .answers = options ? options->answers : nullptr,
        .process = options ? options->process : nullptr,
    };
    struct verify_world *world = nullptr;
    enum verify_world_provider_kind provider_kind = VERIFY_WORLD_PROVIDER_NONE;
    if (!verify_world_provider_new(&provider_options, &world, &provider_kind, &error)
        || !world) {
        if (!error.length) {
            error = provider_kind == VERIFY_WORLD_PROVIDER_SCRIPT_UNAVAILABLE
                        ? TEXT("the app selects a TypeScript carrier, which is unavailable")
                    : provider_kind == VERIFY_WORLD_PROVIDER_PROCESS_MODULE_ABSENT
                        ? TEXT("the app has no process carrier module")
                    : provider_kind == VERIFY_WORLD_PROVIDER_PROCESS_BUILD_REFUSED
                        ? TEXT("the app process carrier could not be built")
                    : provider_kind == VERIFY_WORLD_PROVIDER_PROCESS_START_REFUSED
                        ? TEXT("the app process carrier could not be started")
                        : TEXT("could not create the verification world");
        }
        verify_world_drop(world);
        return verify_lib_refusal(error);
    }
    bool supplied_answers = calls && provider_kind == VERIFY_WORLD_PROVIDER_ANSWERS;
    struct verify_url_adapter url_adapter = {
        .app = &prepared,
        .world = world,
        .unanswered = &walk.unanswered,
    };
    walk.world = world;
    walk.url_context = &url_adapter;
    walk.url_ops = verify_url_adapter_engine_ops();
    walk.started_ns = clock_monotonic();

    if (!verify_walk_run(&prepared, prepared.expanded, &walk, &error) || walk.cancelled) {
        verify_world_drop(world);
        if (prepared.unsupported && !walk.cancelled) {
            struct json finding = cli_diagnostic_new(
                &VERIFY_INCOMPLETE,
                TEXT("Neither the portable preview nor the hostless UIKit model can run this app."));
            json_set(&finding, TEXT("actual"), json_text(error));
            json_set(&finding, TEXT("lost"), json_text(TEXT("Nothing ran.")));
            cli_diagnostic_add_fix(&finding, cli_fix_command(
                TEXT("Locate unsupported preview features"), APPLICABILITY_NONE,
                TEXTS(TEXT("exact"), TEXT("check"), TEXT("--strict"))));
            struct json_list findings = {};
            PUSH(&findings, finding);
            return cli_outcome_refused(findings);
        }
        return verify_lib_refusal(walk.cancelled ? TEXT("the walk was cancelled") : error);
    }
    walk.elapsed_ms = (clock_monotonic() - walk.started_ns) / 1000000;

    struct json properties = json_array((struct json_list){});
    bool has_streams = false;
    if (prepared.map->sources && prepared.map->sources->manifest.some) {
        const struct manifest *manifest = &prepared.map->sources->manifest.value;
        has_streams = json_get(&manifest->json, TEXT("event_streams")) != nullptr;
    }
    // Authored Answers tests require an explicit caller provider; the provider
    // selector has already established whether one was supplied.
    if (authored_present)
        EACH (test, authored_file.tests)
            PUSH(&properties.array,
                 verify_authored_check(test, supplied_answers, prepared.plan, prepared.map,
                                       prepared.collection, authored_streams, &authored_file));
    if (walk.unanswered.count) {
        qsort(walk.unanswered.at, walk.unanswered.count, sizeof *walk.unanswered.at,
              verify_slice_compare);
        struct slice reason = format(
            "the walk runs no native code, so it left the calls to {} waiting for an answer",
            verify_join_slices(&walk.unanswered, TEXT(", ")));
        struct slice detail = has_streams
            ? TEXT("tests in app.test.contract cover the replies: `answer events` for streams and `answer call` for single replies. Run the app on its platform to check the native code")
            : TEXT("tests in app.test.contract cover the replies with `answer call`. Run the app on its platform to check the native code");
        PUSH(&properties.array, verify_claim_not_proven(TEXT("native-calls"), reason, detail));
    }
    struct slice property_error = {};
    bool properties_complete =
        verify_properties_receipt(&prepared, &walk, &properties, &property_error);

    struct verify_report report = verify_termination_report(&prepared);
    struct slice_list fixed = walk.fixed;
    struct slice_list varied = walk.varied;
    struct verify_url_claim url_claim =
        verify_url_adapter_claim(&walk.urls, &prepared, world, &walk.unanswered);
    struct verify_fact_panic panic = verify_lib_panic_fact(&prepared, &walk);
    struct verify_fact_replay controls = {};
    struct verify_fact_replay reachability = {};
    verify_facts_replay_ui_candidates(&prepared, &walk, &controls, &reachability);
    struct verify_failure_request_witness_list request_witnesses =
        verify_failure_candidate_request_witnesses(&walk.requests);
    struct slice_list scene_limits = {};
    EACH (state, walk.states)
        if (state->observed.unread)
            verify_slice_list_add_unique(
                &scene_limits, format("unread scene part: {}", state->observed.unread_why));
    if (scene_limits.count > 1)
        qsort(scene_limits.at, scene_limits.count, sizeof *scene_limits.at, verify_slice_compare);
    struct verify_fact_inputs fact_inputs = {
        .scene_limits = scene_limits,
        .urls = &url_claim,
        .controls = &controls,
        .reachability = &reachability,
        .panic = &panic,
        .request_witnesses = request_witnesses.at,
        .request_witness_count = request_witnesses.count,
        .app_calls_checked = calls,
    };
    struct json claims =
        verify_v4_claims_from_facts(&prepared, &walk, &report, &fixed, &varied, &fact_inputs);
    struct slice_list world_lines = {};
    PUSH(&world_lines, prepared.model && prepared.model->native == &NATIVE_TABLES_UIKIT_TEST
                           ? VERIFY_UIKIT_MODEL
                           : TEXT("the session's own engine, with no host, at a 390 x 844 viewport, text measured monospace"));
    PUSH(&world_lines,
         TEXT("HTTP is withheld in the main walk; separate worlds inject failures and late, duplicate and newer-first HTTP replies"));
    PUSH(&world_lines, prepared.plan->timers.count
                           ? TEXT("the walk may take the next engine deadline when the plan declares timers")
                           : TEXT("time does not move"));
    PUSH(&world_lines, verify_scene_scope);
    if (has_streams)
        PUSH(&world_lines,
             TEXT("the generated walk omits stream events. Authored tests deliver the schedules in `answer events`"));
    if (calls) {
        PUSH(&world_lines, TEXT("each app call is answered by the app's carrier once per source and arguments, and that answer is kept"));
        PUSH(&world_lines, TEXT("the app-call failure world withholds carrier replies from the selected release batch onward and delivers one protocol failure"));
        PUSH(&world_lines, TEXT("the app-call ordering world holds selected calls for late, duplicate and newer-first delivery and tries one same-identity root pair across an engine restore"));
    }
    if (walk.orbit_scope.length)
        PUSH(&world_lines, walk.orbit_scope);
    struct verify_lowering_report lowering =
        verify_lowering_validate(prepared.file, prepared.expanded, prepared.plan);
    if (lowering.mismatches.count) {
        PUSH(&properties.array,
             verify_claim_unknown(
                 TEXT("vm-lowering"), verify_join_slices(&lowering.mismatches, TEXT("; ")),
                 TEXT("VM lowering validation detected a semantic mismatch between Contract IR and plan bytecode")));
    } else if (lowering.unknown && options && options->strict_lowering) {
        PUSH(&properties.array,
             verify_claim_unknown(
                 TEXT("vm-lowering"), verify_join_slices(&lowering.unknowns, TEXT("; ")),
                 TEXT("strict VM lowering validation requires every body in the validated fragment")));
    } else if (lowering.unknown) {
        PUSH(&world_lines,
             format("VM lowering partially validated ({} body/bodies outside Stage 2 fragment)",
                    (uint64_t)lowering.unknown));
    } else {
        PUSH(&world_lines, TEXT("VM lowering validated (contract-validate-vm-lowering)"));
    }

    verify_lib_scene_advisories(prepared.expanded, &world_lines);
    const verify_protocol_model_list no_models = {};
    verify_lib_protocol_coverage(&properties, prepared.plan, prepared.file, &world_lines,
                                 options ? &options->modeled_protocols : &no_models);
    verify_lib_pointer_reachability(&prepared, &walk, &properties);
    if (world->script_error.length) {
        struct slice why = world->script_error;
        verify_world_drop(world);
        return verify_lib_refusal(why);
    }
    struct verify_api_bridge_result bridge =
        verify_api_receipt_bridge(verify_app_name(&prepared), world_lines, claims, properties,
                                  properties_complete, property_error, json_null());
    if (!bridge.ok) {
        verify_world_drop(world);
        return verify_lib_refusal(bridge.error);
    }
    struct slice text = verify_api_receipt_text(&bridge.receipt);
    struct cli_outcome outcome = cli_outcome_new(bridge.json, text);
    verify_world_drop(world);
    return outcome;
}

// Internal test seam: reuse the prepared plan while the source on disk changes.
static struct cli_outcome verify_lib_run_prepared(
    const struct verify_app *prepared, const struct json *args,
    const struct verify_run_options *options) {
    return verify_lib_run_with_prepared(prepared->app, args, prepared->token, options, prepared);
}
