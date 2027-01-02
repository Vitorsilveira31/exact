// session/verify/src/walk_tests.rs
#include "src_walk_tests.h"

#include "../../compiler/selection/cli-verify.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdatomic.h>
#include <string.h>
#include <unistd.h>

struct src_walk_fixture {
    struct slice directory;
    struct slice app_path;
    char *root;
};

static bool src_walk_fixture_make(struct src_walk_fixture *fixture, struct slice source) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format("{}/exact-verify-walk-tests-XXXXXX", slice_of(tmp));
    fixture->root = mkdtemp((char *)pattern.at);
    if (!fixture->root)
        return false;
    fixture->directory = slice_of(fixture->root);
    fixture->app_path = path_join(fixture->directory, TEXT("app.contract"));
    FILE *file = fopen(slice_c(fixture->app_path), "wb");
    if (!file)
        return false;
    bool wrote = fwrite(source.at, 1, source.length, file) == source.length;
    return fclose(file) == 0 && wrote;
}

static bool src_walk_fixture_write(struct src_walk_fixture *fixture, struct slice source) {
    FILE *file = fopen(slice_c(fixture->app_path), "wb");
    if (!file)
        return false;
    bool wrote = fwrite(source.at, 1, source.length, file) == source.length;
    return fclose(file) == 0 && wrote;
}

static void src_walk_fixture_drop(struct src_walk_fixture *fixture) {
    if (!fixture->root)
        return;
    unlink(slice_c(fixture->app_path));
    rmdir(fixture->root);
}

struct src_walk_provider {
    uint8_t stage;
    bool cached;
    bool omit_key;
};

static struct api_reply src_walk_provider_answer(void *context, struct slice source,
                                                  struct u8_list args) {
    (void)args;
    struct src_walk_provider *provider = context;
    if (!slice_is(source, "check"))
        return (struct api_reply){.kind = API_REPLY_CALLED,
                                  .called = {.ok = false,
                                             .error = api_call_failure_new(
                                                 API_CALL_FAILURE_KIND_UNKNOWN_SOURCE,
                                                 source)}};
    provider->stage = provider->stage == UINT8_MAX ? UINT8_MAX : provider->stage + 1;
    struct plan_value label =
        plan_value_str(provider->stage >= 3 ? TEXT("settled") : TEXT("pending"));
    struct plan_value_list fields = {.at = &label, .count = 1, .room = 1};
    struct plan_value value = plan_value_record(fields);
    return (struct api_reply){.kind = API_REPLY_CALLED,
                              .called = {.ok = true, .value = plan_value_to_bytes(&value)}};
}

static bool src_walk_provider_stateful(void *context, struct slice source) {
    const struct src_walk_provider *provider = context;
    return !provider->cached && slice_is(source, "check");
}

static bool src_walk_provider_state_key(void *context, struct u8_list *out) {
    const struct src_walk_provider *provider = context;
    *out = (struct u8_list){};
    if (provider->omit_key)
        return false;
    out->at = allocate(1);
    out->at[0] = provider->stage;
    out->count = out->room = 1;
    return true;
}

static void src_walk_provider_reset(void *context) {
    struct src_walk_provider *provider = context;
    provider->stage = 0;
}

struct src_walk_engine_counter {
    uint32_t builds;
    atomic_bool *cancelled;
};

static bool src_walk_make_engine(void *context, struct verify_app *app,
                                 struct core_engine_core_engine **engine,
                                 struct verify_collection_engine **collection,
                                 struct slice *error) {
    struct src_walk_engine_counter *counter = context;
    counter->builds++;
    if (counter->cancelled && counter->builds == 3)
        atomic_store_explicit(counter->cancelled, true, memory_order_relaxed);
    return verify_make_engine_default(app, engine, collection, error);
}

struct src_walk_offer_seed {
    bool duplicate_deadline;
    uint32_t due_inputs;
};

static void src_walk_seed_offered(void *context, struct verify_input_list *offered) {
    struct src_walk_offer_seed *seed = context;
    for (uint32_t i = 0; i < offered->count; i++)
        if (offered->at[i].kind == VINPUT_TIMER) {
            seed->due_inputs++;
            if (seed->duplicate_deadline) {
                PUSH(offered, offered->at[i]);
                seed->due_inputs++;
            }
            break;
        }
}

struct src_walk_run {
    struct verify_app app;
    struct verify_world *world;
    struct verify_walk walk;
    struct verify_url_adapter adapter;
};

static bool src_walk_run_prepare(struct src_walk_run *run, struct src_walk_fixture *fixture,
                                 struct verify_world_carrier *carrier, uint32_t depth,
                                 uint32_t budget, int merge_kind, void *token) {
    struct slice error = {};
    if (!verify_prepare(fixture->directory, token, false, &run->app, &error))
        return false;
    run->world = verify_world_new(carrier);
    if (!run->world)
        return false;
    run->walk = (struct verify_walk){
        .depth = depth,
        .budget = budget,
        .merge_kind = merge_kind,
        .fixed = verify_fixed_base(),
        .varied = verify_varied_base(),
        .world = run->world,
    };
    run->adapter = (struct verify_url_adapter){
        .app = &run->app,
        .world = run->world,
        .unanswered = &run->walk.unanswered,
    };
    run->walk.url_context = &run->adapter;
    run->walk.url_ops = verify_url_adapter_engine_ops();
    return verify_walk_run(&run->app, run->app.expanded, &run->walk, &error)
           && !run->walk.cancelled;
}

static void src_walk_run_drop(struct src_walk_run *run) {
    verify_world_drop(run->world);
    run->world = nullptr;
}

static struct verify_world_carrier src_walk_carrier(struct src_walk_provider *provider) {
    return (struct verify_world_carrier){
        .context = provider,
        .answer = src_walk_provider_answer,
        .stateful = src_walk_provider_stateful,
        .state_key = src_walk_provider_state_key,
        .reset = src_walk_provider_reset,
    };
}

static bool src_walk_timer_law(void) {
    static const struct slice source = TEXT(
        "component Ticks\n"
        "  state count = 0\n"
        "  action tick\n"
        "    count = count + 1\n"
        "  task ticker mount\n"
        "    every(10, tick)\n"
        "  view\n"
        "    text `${count}`\n");
    struct src_walk_fixture fixture = {};
    if (!src_walk_fixture_make(&fixture, source))
        return false;
    bool ok = true;
    for (uint32_t budget = 1; budget <= 8; budget *= 8) {
        struct src_walk_run run = {};
        struct src_walk_offer_seed seed = {};
        struct slice error = {};
        ok = verify_prepare(fixture.directory, nullptr, false, &run.app, &error);
        if (ok) {
            run.world = verify_world_new(nullptr);
            run.walk = (struct verify_walk){
                .depth = 16,
                .budget = budget,
                .fixed = verify_fixed_base(),
                .varied = verify_varied_base(),
                .world = run.world,
                .offer_seed = src_walk_seed_offered,
                .offer_seed_context = &seed,
            };
            run.adapter = (struct verify_url_adapter){
                .app = &run.app,
                .world = run.world,
                .unanswered = &run.walk.unanswered,
            };
            run.walk.url_context = &run.adapter;
            run.walk.url_ops = verify_url_adapter_engine_ops();
            ok = verify_walk_run(&run.app, run.app.expanded, &run.walk, &error);
        }
        ok = ok && run.walk.states.count == budget && run.walk.events == budget * 2
             && seed.due_inputs == budget;
        src_walk_run_drop(&run);
        if (!ok)
            break;
    }
    src_walk_fixture_drop(&fixture);
    return ok;
}

bool verify_test_src_walk_timer(void) {
    return src_walk_timer_law();
}

static bool src_walk_seeded_extra_timer_is_refused(void) {
    static const struct slice source = TEXT(
        "component Ticks\n"
        "  state count = 0\n"
        "  action tick\n"
        "    count = count + 1\n"
        "  task ticker mount\n"
        "    every(10, tick)\n"
        "  view\n"
        "    text `${count}`\n");
    struct src_walk_fixture fixture = {};
    if (!src_walk_fixture_make(&fixture, source))
        return false;
    bool ok = true;
    for (uint32_t budget = 1; budget <= 8; budget *= 8) {
        struct src_walk_run run = {};
        struct src_walk_offer_seed seed = {.duplicate_deadline = true};
        struct slice error = {};
        ok = verify_prepare(fixture.directory, nullptr, false, &run.app, &error);
        if (ok) {
            run.world = verify_world_new(nullptr);
            run.walk = (struct verify_walk){
                .depth = 16,
                .budget = budget,
                .fixed = verify_fixed_base(),
                .varied = verify_varied_base(),
                .world = run.world,
                .offer_seed = src_walk_seed_offered,
                .offer_seed_context = &seed,
            };
            run.adapter = (struct verify_url_adapter){
                .app = &run.app,
                .world = run.world,
                .unanswered = &run.walk.unanswered,
            };
        }
        run.walk.url_context = &run.adapter;
        run.walk.url_ops = verify_url_adapter_engine_ops();
        ok = ok && verify_walk_run(&run.app, run.app.expanded, &run.walk, &error)
             && run.walk.states.count == budget && run.walk.events == budget * 3
             && seed.due_inputs == budget * 2;
        src_walk_run_drop(&run);
        if (!ok)
            break;
    }
    src_walk_fixture_drop(&fixture);
    return ok;
}

bool verify_test_src_walk_seeded_timer(void) {
    return src_walk_seeded_extra_timer_is_refused();
}

static bool src_walk_stateful_provider_law(bool cached, bool omit_key) {
    static const struct slice source = TEXT(
        "type Status = {\n"
        "  label: string,\n"
        "}\n"
        "\n"
        "component Probe:\n"
        "  mutation status as shape Status\n"
        "  derive shown = match status { case some(s) => s.label, case none => \"idle\" }\n"
        "  action step:\n"
        "    send status = check()\n"
        "  view:\n"
        "    column:\n"
        "      text shown\n"
        "      button \"Step\" press=step\n");
    struct src_walk_fixture fixture = {};
    if (!src_walk_fixture_make(&fixture, source))
        return false;
    struct src_walk_provider provider = {.cached = cached, .omit_key = omit_key};
    struct verify_world_carrier carrier = src_walk_carrier(&provider);
    struct src_walk_run run = {};
    bool ok = src_walk_run_prepare(&run, &fixture, &carrier, 4, 16, 0, nullptr);
    if (ok) {
        bool saw_settled = false;
        for (uint32_t i = 0; i < run.walk.states.count; i++)
            for (uint32_t j = 0; j < run.walk.states.at[i].observed.writes.count; j++)
                saw_settled |= slice_contains(run.walk.states.at[i].observed.writes.at[j].value,
                                              TEXT("settled"));
        ok = run.walk.states.count >= 4 && saw_settled;
    }
    src_walk_run_drop(&run);
    src_walk_fixture_drop(&fixture);
    return ok;
}

bool verify_test_src_walk_stateful_provider(void) {
    return src_walk_stateful_provider_law(false, false);
}

bool verify_test_src_walk_seeded_stateful_provider(void) {
    return !src_walk_stateful_provider_law(true, false)
           && !src_walk_stateful_provider_law(false, true);
}

static bool src_walk_cancelled_walk_builds_no_fourth_engine(void) {
    static const struct slice source = TEXT(
        "component Count:\n"
        "  state count = 0\n"
        "  action add:\n"
        "    count = count + 1\n"
        "  view:\n"
        "    button `Add ${count}` press=add\n");
    struct src_walk_fixture fixture = {};
    if (!src_walk_fixture_make(&fixture, source))
        return false;
    atomic_bool cancelled = false;
    struct src_walk_engine_counter counter = {.cancelled = &cancelled};
    struct src_walk_run run = {};
    struct slice error = {};
    bool ok = verify_prepare(fixture.directory, &cancelled, false, &run.app, &error);
    if (ok) {
        run.app.engine_factory = src_walk_make_engine;
        run.app.engine_factory_context = &counter;
        run.world = verify_world_new(nullptr);
        run.walk = (struct verify_walk){
            .depth = 16,
            .budget = 100,
            .fixed = verify_fixed_base(),
            .varied = verify_varied_base(),
            .world = run.world,
        };
        run.adapter = (struct verify_url_adapter){
            .app = &run.app,
            .world = run.world,
            .unanswered = &run.walk.unanswered,
        };
        run.walk.url_context = &run.adapter;
        run.walk.url_ops = verify_url_adapter_engine_ops();
        ok = !verify_walk_run(&run.app, run.app.expanded, &run.walk, &error)
             && run.walk.cancelled && counter.builds == 3
             && slice_is(error, "the walk was cancelled");
    }
    src_walk_run_drop(&run);
    src_walk_fixture_drop(&fixture);
    return ok;
}

static const struct slice src_walk_after_source = TEXT(
    "component App:\n"
    "  state n = 0\n"
    "  action flip:\n"
    "    n = n + 2\n"
    "  after \"flip\" \"the app adds two\":\n"
    "    expect n == old(n) + 2\n"
    "  view:\n"
    "    column:\n"
    "      Child(step=1)\n"
    "      button \"App\" testId=\"app\" press=flip\n"
    "component Child(step: number):\n"
    "  state n = 0\n"
    "  action flip:\n"
    "    n = n + step\n"
    "  after \"flip\" \"a child adds one\":\n"
    "    expect n == old(n) + 1\n"
    "  view:\n"
    "    button \"Child\" testId=\"child\" press=flip\n");

static bool src_walk_properties(struct src_walk_fixture *fixture, struct json *properties) {
    struct verify_app app = {};
    struct slice error = {};
    if (!verify_prepare(fixture->directory, nullptr, false, &app, &error))
        return false;
    struct verify_world *world = verify_world_new(nullptr);
    struct verify_walk walk = {
        .depth = 2,
        .budget = 100,
        .fixed = verify_fixed_base(),
        .varied = verify_varied_base(),
        .world = world,
    };
    struct verify_url_adapter adapter = {
        .app = &app,
        .world = world,
        .unanswered = &walk.unanswered,
    };
    walk.url_context = &adapter;
    walk.url_ops = verify_url_adapter_engine_ops();
    *properties = json_array((struct json_list){});
    bool ok = verify_walk_run(&app, app.expanded, &walk, &error)
              && verify_properties_receipt(&app, &walk, properties, &error);
    if (!ok)
        print_error(format("component properties: {}\n", error));
    verify_world_drop(world);
    return ok;
}

static bool src_walk_property_verdicts(struct json *properties, const char *first,
                                       const char *second) {
    if (properties->kind != JSON_ARRAY || properties->array.count != 2)
        return false;
    const struct json *a = json_get(&properties->array.at[0], TEXT("verdict"));
    const struct json *b = json_get(&properties->array.at[1], TEXT("verdict"));
    bool ok = a && a->kind == JSON_STRING && slice_is(a->string, first)
              && b && b->kind == JSON_STRING && slice_is(b->string, second);
    if (!ok)
        print_error(format("expected {} and {}, got {}\n", slice_of(first), slice_of(second),
                           json_print(*properties)));
    return ok;
}

bool verify_test_src_walk_after_components(void) {
    struct src_walk_fixture fixture = {};
    if (!src_walk_fixture_make(&fixture, src_walk_after_source))
        return false;
    struct slice cases[] = {
        src_walk_after_source,
        slice_replace(src_walk_after_source, TEXT("Child(step=1)"),
                      TEXT("Child(step=1)\n      Child(step=1)")),
        slice_replace(src_walk_after_source, TEXT("Child(step=1)"), TEXT("Child(step=3)")),
        slice_replace(src_walk_after_source, TEXT("n = n + 2\n  after"),
                      TEXT("n = n + 1\n  after")),
    };
    const char *const expected[][2] = {
        {"held", "held"},
        {"held", "unknown"},
        {"held", "false"},
        {"false", "held"},
    };
    bool ok = true;
    for (uint32_t i = 0; i < sizeof cases / sizeof cases[0] && ok; i++) {
        struct json properties = {};
        ok = src_walk_fixture_write(&fixture, cases[i]) && src_walk_properties(&fixture, &properties)
             && src_walk_property_verdicts(&properties, expected[i][0], expected[i][1]);
        if (ok && i == 1) {
            const struct json *detail = json_get(&properties.array.at[1], TEXT("detail"));
            ok = detail && detail->kind == JSON_STRING
                 && slice_contains(detail->string, TEXT("`a child adds one`"));
        }
    }
    src_walk_fixture_drop(&fixture);
    return ok;
}

bool verify_test_src_walk_always_components(void) {
    static const struct slice source = TEXT(
        "component App:\n"
        "  state on = false\n"
        "  action toggle:\n"
        "    on = !on\n"
        "  always \"app never on\":\n"
        "    expect !on\n"
        "  view:\n"
        "    column:\n"
        "      Child()\n"
        "      button \"Toggle parent\" testId=\"parent\" press=toggle\n"
        "component Child:\n"
        "  state on = false\n"
        "  action flip:\n"
        "    on = !on\n"
        "  always \"child never on\":\n"
        "    expect !on\n"
        "  view:\n"
        "    button \"Toggle child\" testId=\"child\" press=flip\n");
    struct src_walk_fixture fixture = {};
    if (!src_walk_fixture_make(&fixture, source))
        return false;
    struct slice cases[] = {
        slice_replace(source, TEXT("action toggle:\n    on = !on"),
                      TEXT("action toggle:\n    on = false")),
        slice_replace(source, TEXT("action flip:\n    on = !on"),
                      TEXT("action flip:\n    on = false")),
    };
    const char *const expected[][2] = {{"held", "false"}, {"false", "held"}};
    bool ok = true;
    for (uint32_t i = 0; i < sizeof cases / sizeof cases[0] && ok; i++) {
        struct json properties = {};
        ok = src_walk_fixture_write(&fixture, cases[i]) && src_walk_properties(&fixture, &properties)
             && src_walk_property_verdicts(&properties, expected[i][0], expected[i][1]);
    }
    src_walk_fixture_drop(&fixture);
    return ok;
}

bool verify_test_src_walk_cancelled(void) {
    return src_walk_cancelled_walk_builds_no_fourth_engine();
}
