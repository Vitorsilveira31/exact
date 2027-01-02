// session/verify/tests/exact_state.rs (LLP 1196 D1a).
#include "session_verify_tests_exact_state.h"
#include "session_verify_tests_cli_support.h"
#include "../../compiler/selection/cli-verify-exact-state.h"
#include "../../compiler/selection/verify/canonical.h"
#include "src_canonical.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#if EXACT_NATIVE
// Native C omits the native-engine projection and must report tested evidence.
#define SESSION_VERIFY_EXACT_STATE_EVIDENCE TEXT("tested")
#else
// A complete, quiescent projection supports the Rust exhaustive guarantee.
#define SESSION_VERIFY_EXACT_STATE_EVIDENCE TEXT("exhaustive")
#endif

struct session_verify_tests_exact_state_app {
    struct slice directory;
    struct slice contract;
    struct slice test_contract;
};

static bool session_verify_tests_exact_state_remove_tree(struct slice path) {
    DIR *directory = opendir(slice_c(path));
    if (!directory)
        return unlink(slice_c(path)) == 0 || rmdir(slice_c(path)) == 0;
    bool ok = true;
    struct dirent *entry;
    while ((entry = readdir(directory))) {
        struct slice name = slice_of(entry->d_name);
        if (slice_is(name, ".") || slice_is(name, ".."))
            continue;
        struct slice child = path_join(path, name);
        struct stat info = {};
        if (lstat(slice_c(child), &info) != 0) {
            ok = false;
        } else if (S_ISDIR(info.st_mode)) {
            ok = session_verify_tests_exact_state_remove_tree(child) && ok;
        } else {
            ok = unlink(slice_c(child)) == 0 && ok;
        }
    }
    ok = closedir(directory) == 0 && ok;
    return rmdir(slice_c(path)) == 0 && ok;
}

static bool session_verify_tests_exact_state_open(
    const char *source, struct session_verify_tests_exact_state_app *app) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format("{}/exact-verify-exact-state-XXXXXX", slice_of(tmp));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;
    *app = (struct session_verify_tests_exact_state_app){
        .directory = slice_of(root),
        .contract = path_join(slice_of(root), TEXT("app.contract")),
        .test_contract = path_join(slice_of(root), TEXT("app.test.contract")),
    };
    FILE *file = fopen(slice_c(app->contract), "wb");
    if (!file)
        return false;
    size_t length = strlen(source);
    bool ok = fwrite(source, 1, length, file) == length;
    return fclose(file) == 0 && ok;
}

static bool session_verify_tests_exact_state_write(struct slice path, const char *source) {
    FILE *file = fopen(slice_c(path), "wb");
    if (!file)
        return false;
    size_t length = strlen(source);
    bool ok = fwrite(source, 1, length, file) == length;
    return fclose(file) == 0 && ok;
}

static struct cli_outcome session_verify_tests_exact_state_run(
    const struct session_verify_tests_exact_state_app *app, uint64_t depth, uint64_t budget,
    struct slice merge) {
    struct json args = OBJECT({TEXT("depth"), json_u64(depth)},
                              {TEXT("states"), json_u64(budget)},
                              {TEXT("merge"), json_text(merge)});
    return verify_lib_run_with_prepared(app->directory, &args, nullptr, nullptr, nullptr);
}

static const struct json *session_verify_tests_exact_state_claim(
    const struct cli_outcome *outcome, struct slice fact) {
    const struct json *claims = json_get(&outcome->result, TEXT("claims"));
    if (!claims || claims->kind != JSON_ARRAY)
        return nullptr;
    for (uint32_t i = 0; i < claims->array.count; i++) {
        const struct json *name = json_get(&claims->array.at[i], TEXT("fact"));
        if (name && name->kind == JSON_STRING && slice_equal(name->string, fact))
            return &claims->array.at[i];
    }
    return nullptr;
}

static const struct json *session_verify_tests_exact_state_walk(
    const struct cli_outcome *outcome, struct slice fact) {
    const struct json *claim = session_verify_tests_exact_state_claim(outcome, fact);
    const struct json *evidence = claim ? json_get(claim, TEXT("evidence")) : nullptr;
    return evidence ? json_get(evidence, TEXT("walk")) : nullptr;
}

static bool session_verify_tests_exact_state_walk_is(
    const struct cli_outcome *outcome, struct slice fact, struct slice merge,
    uint64_t states, uint64_t cut, struct slice evidence_kind) {
    const struct json *walk = session_verify_tests_exact_state_walk(outcome, fact);
    const struct json *actual_merge = walk ? json_get(walk, TEXT("merge")) : nullptr;
    const struct json *actual_states = walk ? json_get(walk, TEXT("states")) : nullptr;
    const struct json *actual_cut = walk ? json_get(walk, TEXT("cut")) : nullptr;
    const struct json *claim = session_verify_tests_exact_state_claim(outcome, fact);
    const struct json *evidence = claim ? json_get(claim, TEXT("evidence")) : nullptr;
    const struct json *kind = evidence ? json_get(evidence, TEXT("kind")) : nullptr;
    bool matches = !outcome->findings.count && actual_merge && actual_merge->kind == JSON_STRING
                   && slice_equal(actual_merge->string, merge)
                   && actual_states && actual_states->kind == JSON_UNSIGNED
                   && actual_states->whole == states
                   && actual_cut && actual_cut->kind == JSON_UNSIGNED
                   && actual_cut->whole == cut && kind && kind->kind == JSON_STRING
                   && slice_equal(kind->string, evidence_kind);
    if (!matches || !slice_equal(merge, TEXT("exact-state")))
        return matches;
    const struct json *projection = json_get(walk, TEXT("projection"));
    const struct json *status = projection ? json_get(projection, TEXT("status")) : nullptr;
    const struct json *opaque = projection ? json_get(projection, TEXT("opaque")) : nullptr;
#if EXACT_NATIVE
    return status && status->kind == JSON_STRING && slice_is(status->string, "DEGRADED")
           && opaque && opaque->kind == JSON_ARRAY && opaque->array.count == 1
           && opaque->array.at[0].kind == JSON_STRING
           && slice_is(opaque->array.at[0].string, "CoreEngine.native");
#else
    return status && status->kind == JSON_STRING && slice_is(status->string, "COMPLETE")
           && opaque && opaque->kind == JSON_ARRAY && opaque->array.count == 0;
#endif
}

static struct verify_canonical_state
session_verify_tests_exact_state_state(struct slice bytes, struct u8_x32 digest) {
    return (struct verify_canonical_state){
        .status = VERIFY_PROJECTION_COMPLETE,
        .bytes = bytes,
        .digest = digest,
    };
}

static bool session_verify_tests_exact_state_provider_bytes(void) {
    struct verify_projection_result projection = {.status = VERIFY_PROJECTION_COMPLETE};
    struct verify_canonical_state absent =
        verify_canonical_state_from_core(nullptr, projection, TEXT("core"), false, (struct slice){}, false);
    struct verify_canonical_state empty =
        verify_canonical_state_from_core(nullptr, projection, TEXT("core"), true, TEXT(""), false);
    struct verify_canonical_state named =
        verify_canonical_state_from_core(nullptr, projection, TEXT("core"), true, TEXT("provider"), false);
    if (absent.status != VERIFY_PROJECTION_COMPLETE || empty.status != VERIFY_PROJECTION_COMPLETE
        || named.status != VERIFY_PROJECTION_COMPLETE || slice_equal(absent.bytes, empty.bytes)
        || slice_equal(empty.bytes, named.bytes))
        return false;

    struct verify_canonical_state collided =
        verify_canonical_state_from_core(nullptr, projection, TEXT("core"), true, TEXT("provider"), true);
    return slice_equal(named.bytes, collided.bytes)
           && u8_x32_equal(&collided.digest, &(struct u8_x32){});
}

static bool session_verify_tests_exact_state_collision_index(void) {
    struct u8_x32 digest = {};
    struct verify_canonical_index index = {};
    uint32_t existing = UINT32_MAX;
    struct verify_canonical_state first =
        session_verify_tests_exact_state_state(TEXT("positive-zero"), digest);
    struct verify_canonical_state different =
        session_verify_tests_exact_state_state(TEXT("negative-zero"), digest);
    struct verify_canonical_state same =
        session_verify_tests_exact_state_state(TEXT("positive-zero"), digest);

    if (verify_canonical_index_visit(&index, first, 3, &existing))
        return false;
    if (verify_canonical_index_visit(&index, different, 4, &existing))
        return false;
    if (!verify_canonical_index_visit(&index, same, 5, &existing) || existing != 3)
        return false;
    return verify_canonical_index_merges(&index) == 1
           && verify_canonical_index_collisions(&index) == 1;
}

static bool session_verify_tests_exact_state_engine(
    struct verify_app *prepared, struct core_engine_core_engine **engine) {
    struct verify_collection_engine *collection = nullptr;
    struct slice error = {};
    if (!verify_make_engine(prepared, engine, &collection, &error) || collection)
        return false;
    struct slice opened = {};
    struct model_refusal refusal = {};
    return core_engine_core_engine_open(*engine, TEXT("/"), &opened, &refusal);
}

static bool session_verify_tests_exact_state_press(
    struct core_engine_core_engine *engine, struct slice test_id) {
    struct api_question question = {.kind = API_QUESTION_FIND, .find = {.test_id = test_id}};
    struct answered answer = {};
    enum verdict error = VERDICT_ACCEPTED;
    if (!core_engine_core_engine_sync(engine, question, &answer, &error)
        || answer.kind != ANSWERED_NODE || !answer.node.some)
        return false;
    struct api_event event = {.kind = API_EVENT_PRESS};
    event.press.node = answer.node.value;
    return core_engine_core_engine_post(engine, event) == VERDICT_QUEUED
           && core_engine_core_engine_run(engine) == VERDICT_ACCEPTED;
}

static bool session_verify_tests_exact_state_snapshot(
    struct core_engine_core_engine *engine, struct verify_canonical_state *state) {
    struct builder core = {};
    struct verify_projection_result projection = verify_engine_state(engine, &core);
#if EXACT_NATIVE
    if (projection.status != VERIFY_PROJECTION_DEGRADED || projection.opaque.count == 0)
        return false;
#else
    if (projection.status != VERIFY_PROJECTION_COMPLETE || projection.opaque.count != 0)
        return false;
#endif
    *state = verify_canonical_state_from_core(
        engine, projection, built(&core), false, (struct slice){}, true);
    return state->status != VERIFY_PROJECTION_ERROR
           && u8_x32_equal(&state->digest, &(struct u8_x32){});
}

static bool session_verify_tests_exact_state_signed_zero(void) {
    static const char source[] =
        "component SignedZero:\n"
        "  state x = 0\n"
        "  state sign = \"unset\"\n"
        "  action negate:\n"
        "    x = -x\n"
        "  action probe:\n"
        "    sign = (1 / x > 0) ? \"pos\" : \"neg\"\n"
        "  view:\n"
        "    column:\n"
        "      text sign\n"
        "      button \"Negate\" testId=\"negate\" press=negate\n"
        "      button \"Probe\" testId=\"probe\" press=probe\n";
    struct session_verify_tests_exact_state_app app = {};
    if (!session_verify_tests_exact_state_open(source, &app))
        return false;
    struct verify_app prepared = {};
    struct slice error = {};
    bool ok = verify_prepare(app.directory, nullptr, false, &prepared, &error);
    struct verify_canonical_index index = {};
    const struct slice sequences[][3] = {
        {},
        {TEXT("negate")},
        {TEXT("negate"), TEXT("probe")},
        {TEXT("probe")},
        {TEXT("probe"), TEXT("negate")},
        {TEXT("negate"), TEXT("probe"), TEXT("negate")},
    };
    const uint32_t lengths[] = {0, 1, 2, 1, 2, 3};
    for (uint32_t i = 0; ok && i < 6; i++) {
        struct core_engine_core_engine *engine = nullptr;
        ok = session_verify_tests_exact_state_engine(&prepared, &engine);
        for (uint32_t j = 0; ok && j < lengths[i]; j++)
            ok = session_verify_tests_exact_state_press(engine, sequences[i][j]);
        struct verify_canonical_state state = {};
        if (ok)
            ok = session_verify_tests_exact_state_snapshot(engine, &state);
        uint32_t existing = UINT32_MAX;
        if (ok)
            ok = !verify_canonical_index_visit(&index, state, i, &existing);
    }
    ok = ok && index.entries.count == 6 && verify_canonical_index_merges(&index) == 0
         && verify_canonical_index_collisions(&index) == 15;

    // Replay the same probe from the direct and reciprocal paths to the same +0 state.
    struct core_engine_core_engine *direct = nullptr, *round_trip = nullptr;
    struct verify_canonical_state direct_start = {}, replay_start = {};
    struct verify_canonical_state direct_end = {}, replay_end = {};
    if (ok)
        ok = session_verify_tests_exact_state_engine(&prepared, &direct)
             && session_verify_tests_exact_state_engine(&prepared, &round_trip)
             && session_verify_tests_exact_state_snapshot(direct, &direct_start)
             && session_verify_tests_exact_state_press(round_trip, TEXT("negate"))
             && session_verify_tests_exact_state_press(round_trip, TEXT("negate"))
             && session_verify_tests_exact_state_snapshot(round_trip, &replay_start)
             && slice_equal(direct_start.bytes, replay_start.bytes)
             && session_verify_tests_exact_state_press(direct, TEXT("probe"))
             && session_verify_tests_exact_state_press(round_trip, TEXT("probe"))
             && session_verify_tests_exact_state_snapshot(direct, &direct_end)
             && session_verify_tests_exact_state_snapshot(round_trip, &replay_end)
             && slice_equal(direct_end.bytes, replay_end.bytes);
    ok = session_verify_tests_exact_state_remove_tree(app.directory) && ok;
    return ok;
}

static bool session_verify_tests_exact_state_replay(void) {
    if (!verify_exact_replay_equal(TEXT("observation"), TEXT("canonical"),
                                   TEXT("observation"), TEXT("canonical")))
        return false;
    if (verify_exact_replay_equal(TEXT("different observation"), TEXT("canonical"),
                                  TEXT("observation"), TEXT("canonical")))
        return false;
    return !verify_exact_replay_equal(TEXT("observation"), TEXT("different canonical"),
                                      TEXT("observation"), TEXT("canonical"));
}

static bool session_verify_tests_exact_state_epoch(struct slice directory) {
    struct verify_app prepared = {};
    struct slice error = {};
    struct core_engine_core_engine *engine = nullptr;
    if (!verify_prepare(directory, nullptr, false, &prepared, &error)
        || !session_verify_tests_exact_state_engine(&prepared, &engine))
        return false;
    struct verify_canonical_index normal = {}, seeded = {};
    bool ok = true;
    for (uint32_t i = 0; ok && i < 3; i++) {
        struct builder bytes = {};
        struct verify_projection_result projection = verify_engine_state(engine, &bytes);
        struct verify_canonical_state state = verify_canonical_state_from_core(
            engine, projection, built(&bytes), false, (struct slice){}, false);
        uint32_t existing = UINT32_MAX;
        bool merged = verify_canonical_index_visit(&normal, state, i, &existing);
        uint32_t generation = engine->view.generation;
        uint64_t turn = core_engine_core_engine_next_turn_index(engine);
        for (unsigned j = 0; j < sizeof generation; j++)
            put_byte(&bytes, (char)(generation >> (8 * j)));
        for (unsigned j = 0; j < sizeof turn; j++)
            put_byte(&bytes, (char)(turn >> (8 * j)));
        struct verify_canonical_state raw = verify_canonical_state_from_core(
            engine, projection, built(&bytes), false, (struct slice){}, false);
        ok = state.status != VERIFY_PROJECTION_ERROR
             && (i == 2 ? merged && existing == 0 : !merged)
             && !verify_canonical_index_visit(&seeded, raw, i, &existing)
             && (i == 2 || session_verify_tests_exact_state_press(engine, TEXT("flip")));
    }
    core_engine_core_engine_drop(engine);
    return ok;
}

static bool session_verify_tests_exact_state_toggle_cycle_and_cut(void) {
    static const char source[] =
        "component Toggle:\n"
        "  state on = false\n"
        "  action flip:\n"
        "    on = !on\n"
        "  view:\n"
        "    column:\n"
        "      text (on ? \"on\" : \"off\")\n"
        "      button \"Flip\" press=flip testId=\"flip\"\n";
    struct session_verify_tests_exact_state_app app = {};
    if (!session_verify_tests_exact_state_open(source, &app))
        return false;
    struct cli_outcome full =
        session_verify_tests_exact_state_run(&app, 8, 400, TEXT("exact-state"));
    bool ok = session_verify_tests_exact_state_walk_is(
        &full, TEXT("controls"), TEXT("exact-state"), 2, 0,
        SESSION_VERIFY_EXACT_STATE_EVIDENCE);
    struct cli_outcome cut =
        session_verify_tests_exact_state_run(&app, 8, 1, TEXT("exact-state"));
    const struct json *cut_walk =
        session_verify_tests_exact_state_walk(&cut, TEXT("controls"));
    const struct json *cut_count = cut_walk ? json_get(cut_walk, TEXT("cut")) : nullptr;
    ok = ok && !cut.findings.count && cut_count && cut_count->kind == JSON_UNSIGNED
         && cut_count->whole == 1 && session_verify_tests_exact_state_epoch(app.directory);
    return session_verify_tests_exact_state_remove_tree(app.directory) && ok;
}

static bool session_verify_tests_exact_state_lossy_slot(void) {
    static const char source[] =
        "component Lossy:\n"
        "  state shown = 0\n"
        "  state secret = 0\n"
        "  action bump:\n"
        "    secret = secret + 1\n"
        "  action reveal:\n"
        "    shown = secret\n"
        "  view:\n"
        "    column:\n"
        "      text `${shown}`\n"
        "      button \"Reveal\" press=reveal\n"
        "      button \"Bump\" press=bump\n";
    struct session_verify_tests_exact_state_app app = {};
    if (!session_verify_tests_exact_state_open(source, &app))
        return false;
    struct verify_app prepared = {};
    struct slice error = {};
    struct verify_world *world = verify_world_new(nullptr);
    bool ok = world && verify_prepare(app.directory, nullptr, false, &prepared, &error)
              && prepared.plan->slots.count == 2
              && slice_is(plan_str(prepared.plan, prepared.plan->slots.at[1].name), "secret");
    prepared.exact_state = true;
    struct verify_walk walk = {.world = world, .budget = 2, .merge_kind = 1};
    struct verify_url_adapter adapter = {.app = &prepared, .world = world, .unanswered = &walk.unanswered};
    walk.url_context = &adapter;
    walk.url_ops = verify_url_adapter_engine_ops();
    verify_url_checks_init(&walk.urls);
    struct verify_found found = {.walk = &walk, .states = &walk.states, .keys = &walk.keys};
    struct verify_walk_orbit_summary orbit = {};
    struct verify_input_list path = {};
    PUSH(&path, ((struct verify_input){.kind = VINPUT_OPEN, .url = TEXT("/")}));
    struct slice before = {};
    for (unsigned i = 0; ok && i < 2; i++) {
        struct verify_drive_result fork = {};
        ok = verify_drive(&prepared, world, &walk.unanswered, &path, &fork, &error)
             && fork.ok && fork.observed.presses.count == 2;
        if (ok) {
            // Omit the hidden slot only at the projection boundary. Replay still sees the full plan.
            struct plan truncated = *fork.engine->plan;
            truncated.slots.count--;
            struct core_engine_core_engine projected = *fork.engine;
            projected.plan = &truncated;
            struct builder bytes = {};
            struct verify_projection_result projection = verify_engine_state(&projected, &bytes);
            struct verify_canonical_state lossy = verify_canonical_state_from_core(
                &projected, projection, built(&bytes), false, (struct slice){}, false);
            ok = projection.status != VERIFY_PROJECTION_ERROR
                 && (!i || !slice_equal(before, fork.exact.bytes));
            if (ok)
                verify_visit(&prepared, world, &found, path, fork.observed, lossy, &projection,
                             true, &fork.released, fork.engine, &orbit);
            before = fork.exact.bytes;
            if (!i)
                PUSH(&path, ((struct verify_input){.kind = VINPUT_PRESS,
                                                   .node = fork.observed.presses.at[1]}));
        }
        if (fork.engine)
            core_engine_core_engine_drop(fork.engine);
    }
    ok = ok && verify_canonical_index_merges(&found.exact) == 1
         && walk.exact_falsified && walk.states.count == 2 && walk.declined_paths.count == 1
         && slice_starts(walk.declined_paths.at[0], TEXT("merge falsified:"));
    if (world)
        verify_world_drop(world);
    return session_verify_tests_exact_state_remove_tree(app.directory) && ok;
}

static bool session_verify_tests_exact_state_property_is(
    const struct json *property, struct slice verdict, const struct json *inputs) {
    const struct json *actual_verdict = property ? json_get(property, TEXT("verdict")) : nullptr;
    const struct json *counterexample = property ? json_get(property, TEXT("counterexample")) : nullptr;
    const struct json *actual_inputs = counterexample ? json_get(counterexample, TEXT("inputs")) : nullptr;
    return actual_verdict && json_equal(*actual_verdict, json_text(verdict))
           && (!inputs || (actual_inputs && json_equal(*actual_inputs, *inputs)));
}

static bool session_verify_tests_exact_state_after_properties(void) {
    static const char source[] =
        "component Toggle:\n"
        "  state on = false\n"
        "  after \"flip\" \"flip reaches on\":\n"
        "    expect on\n"
        "  after \"flip\" \"flip starts off\":\n"
        "    expect !old(on)\n"
        "  action flip:\n"
        "    on = !on\n"
        "  view:\n"
        "    column:\n"
        "      text (on ? \"on\" : \"off\")\n"
        "      button \"Flip\" press=flip testId=\"flip\"\n";
    struct session_verify_tests_exact_state_app app = {};
    if (!session_verify_tests_exact_state_open(source, &app))
        return false;
    static const struct slice merges[] = {
        TEXT("path"), TEXT("key"), TEXT("exact-state"),
    };
    struct json expected_inputs =
        json_texts(TEXTS(TEXT("open /"), TEXT("press flip"), TEXT("press flip")));
    bool ok = true;
    for (uint32_t m = 0; ok && m < sizeof merges / sizeof merges[0]; m++) {
        struct cli_outcome result =
            session_verify_tests_exact_state_run(&app, 2, 32, merges[m]);
        const struct json *properties = json_get(&result.result, TEXT("properties"));
        ok = !result.findings.count && properties && properties->kind == JSON_ARRAY
             && properties->array.count == 2;
        for (uint32_t i = 0; ok && i < properties->array.count; i++)
            ok = session_verify_tests_exact_state_property_is(
                &properties->array.at[i], TEXT("false"), &expected_inputs);
    }
    return session_verify_tests_exact_state_remove_tree(app.directory) && ok;
}

static bool session_verify_tests_exact_state_radio_actions(void) {
    static const char source[] =
        "component App:\n"
        "  state color = \"\"\n"
        "  after \"preview\" \"preview rejects blue\":\n"
        "    expect color != \"blue\"\n"
        "  after \"commit\" \"commit rejects blue\":\n"
        "    expect color != \"blue\"\n"
        "  action preview(value: string):\n"
        "    color = value\n"
        "  action commit(value: string):\n"
        "    color = value\n"
        "  view:\n"
        "    column:\n"
        "      input type=\"radio\" name=\"color\" value=\"blue\" input=preview change=commit aria-label=\"Blue\" testId=\"blue\"\n"
        "      input type=\"radio\" name=\"color\" value=\"red\" change=commit aria-label=\"Red\" testId=\"red\"\n";
    struct session_verify_tests_exact_state_app app = {};
    if (!session_verify_tests_exact_state_open(source, &app))
        return false;
    struct cli_outcome result =
        session_verify_tests_exact_state_run(&app, 4, 64, TEXT("exact-state"));
    const struct json *properties = json_get(&result.result, TEXT("properties"));
    bool ok = !result.findings.count && properties && properties->kind == JSON_ARRAY
              && properties->array.count == 2;
    if (ok)
        for (uint32_t i = 0; i < properties->array.count; i++) {
            const struct json *verdict = json_get(&properties->array.at[i], TEXT("verdict"));
            if (!verdict || verdict->kind != JSON_STRING || !slice_is(verdict->string, "false"))
                ok = false;
        }
    return session_verify_tests_exact_state_remove_tree(app.directory) && ok;
}

static bool session_verify_tests_exact_state_timer_reaches_after(void) {
    static const char source[] =
        "component Ticker:\n"
        "  state on = false\n"
        "  action enable:\n"
        "    on = true\n"
        "  task timeout when !on:\n"
        "    after(10, enable)\n"
        "  view:\n"
        "    button \"On\" press=enable\n";
    struct session_verify_tests_exact_state_app app = {};
    if (!session_verify_tests_exact_state_open(source, &app))
        return false;
    bool ok = session_verify_tests_exact_state_write(
        app.test_contract, "after clock \"still off\":\n  expect !on\n");
    struct cli_outcome result =
        ok ? session_verify_tests_exact_state_run(&app, 1, 16, TEXT("key"))
           : (struct cli_outcome){};
    const struct json *properties = json_get(&result.result, TEXT("properties"));
    struct json expected_inputs = json_texts(TEXTS(TEXT("open /"), TEXT("clock +10")));
    ok = ok && !result.findings.count && properties && properties->kind == JSON_ARRAY
         && properties->array.count == 1
         && session_verify_tests_exact_state_property_is(
             &properties->array.at[0], TEXT("false"), &expected_inputs);
    return session_verify_tests_exact_state_remove_tree(app.directory) && ok;
}

static bool session_verify_tests_exact_state_refused_timer_is_not_after_clock(void) {
    static const char source[] =
        "routes nav:\n"
        "  home \"/\"\n"
        "component Ticker:\n"
        "  state on = false\n"
        "  after clock \"turned on\":\n"
        "    expect on\n"
        "  action refused:\n"
        "    nav = push(nav, \"/?unread=1\")\n"
        "  task timeout mount:\n"
        "    after(10, refused)\n"
        "  view:\n"
        "    text \"Waiting\"\n";
    struct session_verify_tests_exact_state_app app = {};
    if (!session_verify_tests_exact_state_open(source, &app))
        return false;
    struct cli_outcome result =
        session_verify_tests_exact_state_run(&app, 1, 8, TEXT("exact-state"));
    const struct json *runtime =
        session_verify_tests_exact_state_claim(&result, TEXT("no-runtime-error"));
    const struct json *detail = runtime ? json_get(runtime, TEXT("detail")) : nullptr;
    const struct json *properties = json_get(&result.result, TEXT("properties"));
    bool ok = !result.findings.count && detail && detail->kind == JSON_STRING
              && slice_contains(detail->string, TEXT("CommitRefused"))
              && properties && properties->kind == JSON_ARRAY && properties->array.count == 1;
    if (ok) {
        const struct json *verdict = json_get(&properties->array.at[0], TEXT("verdict"));
        const struct json *obligation = json_get(&properties->array.at[0], TEXT("obligation"));
        ok = verdict && verdict->kind == JSON_STRING && slice_is(verdict->string, "unknown")
             && obligation && obligation->kind == JSON_STRING
             && slice_contains(obligation->string, TEXT("triggering transition"));
    }
    return session_verify_tests_exact_state_remove_tree(app.directory) && ok;
}

static bool session_verify_tests_exact_state_budget_keeps_destination(void) {
    static const char source[] =
        "component Toggle:\n"
        "  state on = false\n"
        "  after \"second\" \"still off\":\n"
        "    expect !on\n"
        "  action first:\n"
        "    on = !on\n"
        "  action second:\n"
        "    on = !on\n"
        "  view:\n"
        "    column:\n"
        "      button \"First\" press=first testId=\"first\"\n"
        "      button \"Second\" press=second testId=\"second\"\n";
    struct session_verify_tests_exact_state_app app = {};
    if (!session_verify_tests_exact_state_open(source, &app))
        return false;
    static const struct slice merges[] = {TEXT("key"), TEXT("exact-state")};
    struct json expected_inputs = json_texts(TEXTS(TEXT("open /"), TEXT("press second")));
    bool ok = true;
    for (uint32_t m = 0; ok && m < sizeof merges / sizeof merges[0]; m++) {
        for (uint32_t budget = 1; ok && budget <= 2; budget++) {
            struct cli_outcome run = session_verify_tests_exact_state_run(&app, 1, budget, merges[m]);
            const struct json *walk = session_verify_tests_exact_state_walk(&run, TEXT("controls"));
            struct json properties = json_member(&run.result, TEXT("properties"));
            bool cut = budget == 1;
            ok = !run.findings.count && walk
                 && json_equal(json_member(walk, TEXT("states")), json_u64(budget))
                 && json_equal(json_member(walk, TEXT("cut")), json_u64(cut ? 1 : 0))
                 && properties.kind == JSON_ARRAY && properties.array.count == 1
                 && session_verify_tests_exact_state_property_is(
                     &properties.array.at[0], cut ? TEXT("unknown") : TEXT("false"),
                     cut ? nullptr : &expected_inputs);
        }
    }
    return session_verify_tests_exact_state_remove_tree(app.directory) && ok;
}

static bool session_verify_tests_exact_state_nested_list_scroll(void) {
    static const char source[] =
        "component Scroller:\n"
        "  state items = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30]\n"
        "  view:\n"
        "    list virtualized=true height=64 width=120 estimated-item-height=32 testId=\"list\"\n"
        "      for item in items key=item\n"
        "        text `${item}`\n";
    struct session_verify_tests_exact_state_app app = {};
    if (!session_verify_tests_exact_state_open(source, &app))
        return false;
    struct cli_outcome result =
        session_verify_tests_exact_state_run(&app, 1, 8, TEXT("exact-state"));
    bool ok = session_verify_tests_exact_state_walk_is(
        &result, TEXT("controls"), TEXT("exact-state"), 2, 0,
        SESSION_VERIFY_EXACT_STATE_EVIDENCE);
    return session_verify_tests_exact_state_remove_tree(app.directory) && ok;
}

static bool session_verify_tests_exact_state_wide_color(void) {
    static const char source[] =
        "component WideColor:\n"
        "  state accent = false\n"
        "  action toggle:\n"
        "    accent = !accent\n"
        "  view:\n"
        "    column:\n"
        "      text \"Hi\" color=(accent ? \"oklch(0.65 0.25 250)\" : \"oklch(0.65 0.25 140)\")\n"
        "      button \"Toggle\" testId=\"toggle\" press=toggle\n";
    struct session_verify_tests_exact_state_app app = {};
    if (!session_verify_tests_exact_state_open(source, &app))
        return false;
    struct cli_outcome result =
        session_verify_tests_exact_state_run(&app, 4, 8, TEXT("exact-state"));
    bool ok = session_verify_tests_exact_state_walk_is(
        &result, TEXT("controls"), TEXT("exact-state"), 2, 0,
        SESSION_VERIFY_EXACT_STATE_EVIDENCE);
    return session_verify_tests_exact_state_remove_tree(app.directory) && ok;
}

static bool session_verify_tests_exact_state_refused_merge_name(void) {
    static const char source[] =
        "component App:\n"
        "  view:\n"
        "    text \"ready\"\n";
    struct session_verify_tests_exact_state_app app = {};
    if (!session_verify_tests_exact_state_open(source, &app))
        return false;
    struct cli_session_params params = {
        .cwd = app.directory,
        .args = OBJECT({TEXT("merge"), json_text(TEXT("bogus"))}),
    };
    struct cli_outcome result = verify_fixture_run(&params);
    bool ok = result.findings.count > 0;
    return session_verify_tests_exact_state_remove_tree(app.directory) && ok;
}

static struct slice session_verify_tests_exact_state_repo_root(void) {
    char cwd[4096];
    if (!getcwd(cwd, sizeof cwd))
        return (struct slice){};
    struct slice root = slice_of(cwd);
    for (;;) {
        struct slice probe = format("{}/engine/core/src", root);
        struct stat info = {};
        if (!stat(slice_c(probe), &info) && S_ISDIR(info.st_mode))
            return root;
        if (slice_is(root, "/"))
            return (struct slice){};
        uint32_t end = root.length;
        while (end > 1 && root.at[end - 1] != '/')
            end--;
        root = slice_range(root, 0, end > 1 ? end - 1 : 1);
    }
}

static bool session_verify_tests_exact_state_existing_app(struct slice app_path) {
    struct session_verify_tests_cli_app copy = session_verify_tests_cli_app_copy(app_path);
    if (!copy.live)
        return false;
    struct session_verify_tests_exact_state_app app = {.directory = copy.path};
    struct cli_outcome result =
        session_verify_tests_exact_state_run(&app, 8, 400, TEXT("exact-state"));
    if (!session_verify_tests_cli_remove(copy.path))
        return false;
    const struct json *walk =
        session_verify_tests_exact_state_walk(&result, TEXT("controls"));
    const struct json *merge = walk ? json_get(walk, TEXT("merge")) : nullptr;
    const struct json *cut = walk ? json_get(walk, TEXT("cut")) : nullptr;
    const struct json *claim = session_verify_tests_exact_state_claim(&result, TEXT("controls"));
    const struct json *evidence = claim ? json_get(claim, TEXT("evidence")) : nullptr;
    const struct json *kind = evidence ? json_get(evidence, TEXT("kind")) : nullptr;
    const struct json *projection = walk ? json_get(walk, TEXT("projection")) : nullptr;
    const struct json *status = projection ? json_get(projection, TEXT("status")) : nullptr;
    const struct json *opaque = projection ? json_get(projection, TEXT("opaque")) : nullptr;
    bool base = !result.findings.count && merge && merge->kind == JSON_STRING
                && slice_is(merge->string, "exact-state") && cut && cut->kind == JSON_UNSIGNED
                && cut->whole == 0 && kind && kind->kind == JSON_STRING
                && slice_equal(kind->string, SESSION_VERIFY_EXACT_STATE_EVIDENCE);
#if EXACT_NATIVE
    return base && status && status->kind == JSON_STRING && slice_is(status->string, "DEGRADED")
           && opaque && opaque->kind == JSON_ARRAY && opaque->array.count == 1
           && slice_is(opaque->array.at[0].string, "CoreEngine.native");
#else
    return base && status && status->kind == JSON_STRING && slice_is(status->string, "COMPLETE")
           && opaque && opaque->kind == JSON_ARRAY && opaque->array.count == 0;
#endif
}

static bool session_verify_tests_exact_state_existing_apps(void) {
    struct slice root = session_verify_tests_exact_state_repo_root();
    return root.length
           && session_verify_tests_exact_state_existing_app(path_join(root, TEXT("apps/hello")))
           && session_verify_tests_exact_state_existing_app(path_join(root, TEXT("apps/notes")));
}

static bool session_verify_tests_exact_state_measure(
    struct session_verify_tests_exact_state_app *app, uint32_t slots,
    uint64_t *work_items, uint64_t *work_bytes) {
    struct builder source = {};
    put(&source, TEXT("component Wide:\n"));
    for (uint32_t i = 0; i < slots; i++)
        put_format(&source, "  state s{} = {}\n", (uint64_t)i, (uint64_t)i);
    put(&source, TEXT("  view:\n    column:\n"));
    for (uint32_t i = 0; i < slots; i++)
        put_format(&source, "      text `${{s{}}}`\n", (uint64_t)i);
    if (!session_verify_tests_exact_state_open(slice_c(built(&source)), app))
        return false;

    struct verify_app prepared = {};
    struct slice error = {};
    if (!verify_prepare(app->directory, nullptr, false, &prepared, &error))
        return false;
    struct core_engine_core_engine *engine = nullptr;
    struct verify_collection_engine *collection = nullptr;
    if (!verify_make_engine(&prepared, &engine, &collection, &error) || collection)
        return false;
    struct slice opened = {};
    struct model_refusal refusal = {};
    if (!core_engine_core_engine_open(engine, TEXT("/"), &opened, &refusal))
        return false;

    struct builder canonical = {};
    struct verify_projection_result projection = verify_engine_state(engine, &canonical);
    struct verify_canonical_state state = verify_canonical_state_from_core(
        engine, projection, built(&canonical), false, (struct slice){}, false);
    if (state.status == VERIFY_PROJECTION_ERROR)
        return false;
    *work_items = state.work_items;
    *work_bytes = state.work_bytes;
    return true;
}

static bool session_verify_tests_exact_state_linear_cost_within_limit(
    uint64_t small, uint64_t large) {
    return small && (double)large / (double)small <= 12.0;
}

static bool session_verify_tests_exact_state_linear_work(void) {
    struct session_verify_tests_exact_state_app small = {}, large = {};
    uint64_t small_items = 0, small_bytes = 0, large_items = 0, large_bytes = 0;
    bool ok = session_verify_tests_exact_state_measure(&small, 32, &small_items, &small_bytes)
              && session_verify_tests_exact_state_measure(&large, 256, &large_items, &large_bytes)
              && session_verify_tests_exact_state_linear_cost_within_limit(small_items, large_items)
              && session_verify_tests_exact_state_linear_cost_within_limit(small_bytes, large_bytes);
    if (ok) {
        // Mutate the measured test data, not engine state: an injected 21x cost must fail
        // the same 8-to-1 scaling gate that accepts the real fixture pair.
        uint64_t quadratic_items = small_items * 21;
        uint64_t quadratic_bytes = small_bytes * 21;
        ok = !session_verify_tests_exact_state_linear_cost_within_limit(small_items, quadratic_items)
             && !session_verify_tests_exact_state_linear_cost_within_limit(small_bytes, quadratic_bytes);
    }
    if (small.directory.length)
        ok = session_verify_tests_exact_state_remove_tree(small.directory) && ok;
    if (large.directory.length)
        ok = session_verify_tests_exact_state_remove_tree(large.directory) && ok;
    return ok;
}

static bool session_verify_tests_exact_state_read_bytes(struct slice app_path, struct slice *bytes) {
    struct verify_app prepared = {};
    struct slice error = {};
    if (!verify_prepare(app_path, nullptr, false, &prepared, &error))
        return false;
    struct core_engine_core_engine *engine = nullptr;
    struct verify_collection_engine *collection = nullptr;
    if (!verify_make_engine(&prepared, &engine, &collection, &error) || collection)
        return false;
    struct slice opened = {};
    struct model_refusal refusal = {};
    if (!core_engine_core_engine_open(engine, TEXT("/"), &opened, &refusal))
        return false;
    struct builder core = {};
    struct verify_projection_result projection = verify_engine_state(engine, &core);
    struct verify_canonical_state state = verify_canonical_state_from_core(
        engine, projection, built(&core), false, (struct slice){}, false);
    if (state.status == VERIFY_PROJECTION_ERROR)
        return false;
    *bytes = state.bytes;
    return true;
}

static bool session_verify_tests_exact_state_unrelated_walk_replay(void) {
    static const char source[] =
        "component Cross:\n"
        "  state n = 0\n"
        "  action inc:\n"
        "    n = n + 1\n"
        "  view:\n"
        "    column:\n"
        "      text `${n}`\n"
        "      button \"Inc\" press=inc\n";
    struct session_verify_tests_exact_state_app app = {}, unrelated = {};
    static const char unrelated_source[] =
        "component Other:\n"
        "  state active = false\n"
        "  action toggle:\n"
        "    active = !active\n"
        "  view:\n"
        "    button \"Toggle\" press=toggle\n";
    if (!session_verify_tests_exact_state_open(source, &app)
        || !session_verify_tests_exact_state_open(unrelated_source, &unrelated))
        return false;
    struct slice before = {}, after = {};
    bool ok = session_verify_tests_exact_state_read_bytes(app.directory, &before);
    struct json args = OBJECT({TEXT("depth"), json_u64(1)},
                              {TEXT("merge"), json_text(TEXT("exact-state"))});
    struct cli_outcome walked = {};
    struct verify_run_options options = {};
    if (ok)
        ok = verify_run_hostless_cancellable_with_options(
            unrelated.directory, &args, &options, &walked, nullptr)
             && !walked.findings.count;
    if (ok)
        ok = session_verify_tests_exact_state_read_bytes(app.directory, &after)
             && slice_equal(before, after);
    ok = session_verify_tests_exact_state_remove_tree(app.directory) && ok;
    return session_verify_tests_exact_state_remove_tree(unrelated.directory) && ok;
}

struct session_verify_tests_exact_state_resource_answer {
    double code;
};

static struct api_reply session_verify_tests_exact_state_resource_reply(
    void *context, struct slice source, struct u8_list args) {
    (void)args;
    struct session_verify_tests_exact_state_resource_answer *answer = context;
    struct api_reply reply = {.kind = API_REPLY_CALLED};
    if (!slice_is(source, "loadSecret")) {
        reply.called.error =
            api_call_failure_new(API_CALL_FAILURE_KIND_UNKNOWN_SOURCE, source);
        return reply;
    }
    struct plan_value field = {.kind = PLAN_VALUE_NUMBER, .number = answer->code};
    struct plan_value value =
        plan_value_record((struct plan_value_list){.at = &field, .count = 1, .room = 1});
    reply.called.ok = true;
    reply.called.value = plan_value_to_bytes(&value);
    return reply;
}

static bool session_verify_tests_exact_state_hidden_resource_bytes(
    struct session_verify_tests_exact_state_app *app, double code, struct slice *bytes) {
    static const char source[] =
        "type Secret = {\n"
        "  code: number,\n"
        "}\n"
        "component HiddenRes:\n"
        "  resource secret = loadSecret() as shape Secret else empty()\n"
        "  state reveal = false\n"
        "  derive shown = reveal ? (pending(secret) ? \"wait\" : `${secret.code}`) : \"hidden\"\n"
        "  action show:\n"
        "    reveal = true\n"
        "  view:\n"
        "    column:\n"
        "      text shown\n"
        "      button \"Show\" press=show\n";
    if (!session_verify_tests_exact_state_open(source, app))
        return false;
    struct verify_app prepared = {};
    struct slice error = {};
    if (!verify_prepare(app->directory, nullptr, false, &prepared, &error))
        return false;
    prepared.exact_state = true;
    struct session_verify_tests_exact_state_resource_answer answer = {.code = code};
    struct verify_world_carrier carrier = {
        .context = &answer,
        .answer = session_verify_tests_exact_state_resource_reply,
    };
    struct verify_world *world = verify_world_new(&carrier);
    struct verify_input_list path = {};
    PUSH(&path, ((struct verify_input){.kind = VINPUT_OPEN, .url = TEXT("/")}));
    struct slice_list unanswered = {};
    struct verify_drive_result driven = {};
    bool ok = verify_drive(&prepared, world, &unanswered, &path, &driven, &error)
              && driven.ok && driven.exact.status != VERIFY_PROJECTION_ERROR;
    if (ok)
        *bytes = driven.exact.bytes;
    verify_world_drop(world);
    return ok;
}

static bool session_verify_tests_exact_state_hidden_resource(void) {
    struct session_verify_tests_exact_state_app first_app = {}, second_app = {};
    struct slice first = {}, second = {};
    bool ok = session_verify_tests_exact_state_hidden_resource_bytes(&first_app, 101, &first)
              && session_verify_tests_exact_state_hidden_resource_bytes(&second_app, 202, &second)
              && !slice_equal(first, second);
    if (first_app.directory.length)
        ok = session_verify_tests_exact_state_remove_tree(first_app.directory) && ok;
    if (second_app.directory.length)
        ok = session_verify_tests_exact_state_remove_tree(second_app.directory) && ok;
    return ok;
}

static bool session_verify_tests_exact_state_absolute_clock(void) {
    static const char source[] =
        "component Clocked:\n"
        "  state seen = 0\n"
        "  action tick:\n"
        "    seen = seen\n"
        "  task ticker mount:\n"
        "    every(10, tick)\n"
        "  view:\n"
        "    text `${seen}`\n";
    struct session_verify_tests_exact_state_app app = {};
    if (!session_verify_tests_exact_state_open(source, &app))
        return false;
    struct verify_app prepared = {};
    struct slice error = {};
    bool ok = verify_prepare(app.directory, nullptr, false, &prepared, &error);
    struct core_engine_core_engine *engine = nullptr;
    struct verify_collection_engine *collection = nullptr;
    if (ok) {
        prepared.exact_state = true;
        ok = verify_make_engine(&prepared, &engine, &collection, &error) && !collection;
    }
    struct slice opened = {};
    struct model_refusal refusal = {};
    if (ok)
        ok = core_engine_core_engine_open(engine, TEXT("/"), &opened, &refusal);
    struct builder before_bytes = {}, after_bytes = {};
    struct verify_projection_result before_projection = {};
    struct verify_projection_result after_projection = {};
    struct verify_canonical_state before = {}, after = {};
    if (ok) {
        before_projection = verify_engine_state(engine, &before_bytes);
        before = verify_canonical_state_from_core(
            engine, before_projection, built(&before_bytes), false, (struct slice){}, false);
        struct api_event event = {.kind = API_EVENT_CLOCK};
        event.clock.by_ms = (struct f64_option){true, 10.0};
        ok = core_engine_core_engine_post(engine, event) == VERDICT_QUEUED
             && core_engine_core_engine_run(engine) == VERDICT_ACCEPTED;
    }
    if (ok) {
        after_projection = verify_engine_state(engine, &after_bytes);
        after = verify_canonical_state_from_core(
            engine, after_projection, built(&after_bytes), false, (struct slice){}, false);
        ok = before.status != VERIFY_PROJECTION_ERROR
             && after.status != VERIFY_PROJECTION_ERROR
             && !slice_equal(before.bytes, after.bytes);
    }
    return session_verify_tests_exact_state_remove_tree(app.directory) && ok;
}

static bool session_verify_tests_exact_state_queued_boundary(void) {
    static const char source[] =
        "component App:\n"
        "  view:\n"
        "    text \"ready\"\n";
    struct session_verify_tests_exact_state_app app = {};
    if (!session_verify_tests_exact_state_open(source, &app))
        return false;
    struct verify_app prepared = {};
    struct slice error = {};
    bool ok = verify_prepare(app.directory, nullptr, false, &prepared, &error);
    struct core_engine_core_engine *engine = nullptr;
    struct verify_collection_engine *collection = nullptr;
    if (ok)
        ok = verify_make_engine(&prepared, &engine, &collection, &error) && !collection;
    struct slice opened = {};
    struct model_refusal refusal = {};
    if (ok)
        ok = core_engine_core_engine_open(engine, TEXT("/"), &opened, &refusal)
             && core_engine_core_engine_post(
                    engine, (struct api_event){.kind = API_EVENT_BACK}) == VERDICT_QUEUED
             && verify_canonical_engine_boundary_violations(engine) > 0;
    if (ok) {
        struct builder bytes = {};
        struct verify_projection_result projection = verify_engine_state(engine, &bytes);
        ok = projection.status == VERIFY_PROJECTION_ERROR
             && slice_contains(projection.error, TEXT("pending engine inputs"));
    }
    struct core_engine_core_engine *flight = nullptr;
    if (ok)
        ok = session_verify_tests_exact_state_engine(&prepared, &flight);
    struct scene_revision_option revision = {};
    if (ok)
        ok = core_engine_core_engine_take_revision(flight, &revision, &error)
             && revision.some
             && verify_canonical_engine_boundary_violations(flight) > 0;
    if (ok) {
        struct builder bytes = {};
        struct verify_projection_result projection = verify_engine_state(flight, &bytes);
        ok = projection.status == VERIFY_PROJECTION_ERROR
             && slice_contains(projection.error, TEXT("publication in flight"));
        const struct scene_header *header = &revision.value.header;
        struct acknowledgement ack =
            acknowledgement_new(header->session, header->revision, header->generation);
        ok = ok && core_engine_core_engine_acknowledge(flight, ack) == VERDICT_ACCEPTED
             && !verify_canonical_engine_boundary_violations(flight)
             && verify_engine_state(flight, &bytes).status != VERIFY_PROJECTION_ERROR;
    }
    if (flight)
        core_engine_core_engine_drop(flight);
    if (engine)
        core_engine_core_engine_drop(engine);
    return session_verify_tests_exact_state_remove_tree(app.directory) && ok;
}

bool verify_test_session_verify_tests_exact_state(void) {
    bool ok = true;
#define EXACT_STATE_CASE(name) \
    if (!session_verify_tests_exact_state_##name()) { \
        fprintf(stderr, "exact-state failed: %s\n", #name); \
        ok = false; \
    }
    EXACT_STATE_CASE(provider_bytes)
    EXACT_STATE_CASE(collision_index)
    EXACT_STATE_CASE(signed_zero)
    EXACT_STATE_CASE(replay)
    EXACT_STATE_CASE(toggle_cycle_and_cut)
    EXACT_STATE_CASE(lossy_slot)
    EXACT_STATE_CASE(after_properties)
    EXACT_STATE_CASE(radio_actions)
    EXACT_STATE_CASE(timer_reaches_after)
    EXACT_STATE_CASE(refused_timer_is_not_after_clock)
    EXACT_STATE_CASE(budget_keeps_destination)
    EXACT_STATE_CASE(nested_list_scroll)
    EXACT_STATE_CASE(wide_color)
    EXACT_STATE_CASE(refused_merge_name)
    EXACT_STATE_CASE(existing_apps)
    EXACT_STATE_CASE(linear_work)
    EXACT_STATE_CASE(unrelated_walk_replay)
    EXACT_STATE_CASE(hidden_resource)
    EXACT_STATE_CASE(absolute_clock)
    EXACT_STATE_CASE(queued_boundary)
#undef EXACT_STATE_CASE
    return verify_test_session_verify_src_canonical() && ok;
}
