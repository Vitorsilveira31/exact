// session/verify/src/{urls,replay}.rs; independent URL replay uses the session protocol.
#include "../../core-route/core-route.h"
#include "../contract-test.h"
#include "../cli-verify-collection.h"
#include <math.h>

void json_put_string(struct builder *builder, struct slice text);

struct verify_url_adapter {
    struct verify_app *app;
    struct verify_world *world;
    struct slice_list *unanswered;
    struct verify_collection_engine *cold_collection;
};


static void verify_url_adapter_put_u64(struct builder *out, uint64_t value) {
    uint8_t bytes[8];
    for (uint32_t i = 0; i < sizeof bytes; i++)
        bytes[i] = (uint8_t)(value >> (i * 8));
    put(out, (struct slice){(const char *)bytes, sizeof bytes});
}

static bool verify_url_adapter_take_u64(struct slice bytes, size_t *at, uint64_t *out) {
    if (*at > bytes.length || bytes.length - *at < 8)
        return false;
    uint64_t value = 0;
    for (uint32_t i = 0; i < 8; i++)
        value |= (uint64_t)(uint8_t)bytes.at[(*at)++] << (i * 8);
    *out = value;
    return true;
}

static struct slice verify_url_adapter_pack(const struct verify_input_list *path) {
    struct builder out = {};
    put(&out, TEXT("urls-path-v1"));
    verify_url_adapter_put_u64(&out, path->count);
    for (uint32_t i = 0; i < path->count; i++) {
        const struct verify_input *input = &path->at[i];
        put_byte(&out, (uint8_t)input->kind);
        if (input->kind == VINPUT_OPEN) {
            verify_url_adapter_put_u64(&out, input->url.length);
            put(&out, input->url);
        } else if (input->kind == VINPUT_PRESS || input->kind == VINPUT_SCROLL) {
            verify_url_adapter_put_u64(&out, input->node);
        } else if (input->kind == VINPUT_TIMER) {
            uint64_t bits = 0;
            memcpy(&bits, &input->by_ms, sizeof bits);
            verify_url_adapter_put_u64(&out, bits);
        }
    }
    return built(&out);
}

#include "urls-replay.inc"

static bool verify_url_adapter_unpack(struct slice bytes, struct verify_input_list *path,
                                      struct slice *error) {
    static const struct slice magic = TEXT("urls-path-v1");
    if (!slice_starts(bytes, magic)) {
        *error = TEXT("URL replay path has an unknown encoding");
        return false;
    }
    size_t at = magic.length;
    uint64_t count = 0;
    if (!verify_url_adapter_take_u64(bytes, &at, &count) || count > UINT32_MAX
        || count > bytes.length - at) {
        *error = TEXT("URL replay path has an invalid input count");
        return false;
    }
    struct verify_input *items = count ? allocate((size_t)count * sizeof *items) : nullptr;
    for (uint32_t i = 0; i < (uint32_t)count; i++) {
        if (at >= bytes.length) {
            *error = TEXT("URL replay path ends inside an input");
            return false;
        }
        struct verify_input input = {.kind = (enum verify_input_kind)(uint8_t)bytes.at[at++]};
        uint64_t value = 0;
        if (input.kind == VINPUT_OPEN) {
            if (!verify_url_adapter_take_u64(bytes, &at, &value) || value > bytes.length - at) {
                *error = TEXT("URL replay path has an invalid URL length");
                return false;
            }
            input.url = (struct slice){bytes.at + at, (size_t)value};
            at += (size_t)value;
        } else if (input.kind == VINPUT_PRESS || input.kind == VINPUT_SCROLL) {
            if (!verify_url_adapter_take_u64(bytes, &at, &value) || value > UINT32_MAX) {
                *error = TEXT("URL replay path has an invalid node");
                return false;
            }
            input.node = (uint32_t)value;
        } else if (input.kind == VINPUT_TIMER) {
            if (!verify_url_adapter_take_u64(bytes, &at, &value)) {
                *error = TEXT("URL replay path has an invalid clock step");
                return false;
            }
            memcpy(&input.by_ms, &value, sizeof input.by_ms);
        } else if (input.kind != VINPUT_BACK) {
            *error = TEXT("URL replay path has an unknown input kind");
            return false;
        }
        items[i] = input;
    }
    if (at != bytes.length) {
        *error = TEXT("URL replay path has trailing bytes");
        return false;
    }
    *path = (struct verify_input_list){items, (uint32_t)count, (uint32_t)count};
    return true;
}

static bool verify_url_adapter_make(void *context, void **out, struct slice *error) {
    struct verify_url_adapter *adapter = context;
    struct core_engine_core_engine *engine = nullptr;
    struct verify_collection_engine *collection = nullptr;
    if (!verify_make_engine(adapter->app, &engine, &collection, error))
        return false;
    adapter->cold_collection = collection;
    *out = engine;
    return true;
}

static bool verify_url_adapter_open(void *context, void *raw, struct slice url,
                                    struct slice *error) {
    struct verify_url_adapter *adapter = context;
    if (!adapter->world) {
        *error = TEXT("URL cold open has no walk session world");
        return false;
    }
    struct verify_input input = {.kind = VINPUT_OPEN, .url = url};
    struct verify_input_list path = {&input, 1, 1};
    struct verify_release released = {};
    struct verify_drive_result result = {};
    if (!verify_drive_engine_opts(adapter->app, adapter->world, raw, adapter->cold_collection,
                                  adapter->unanswered, &path, &released, false,
                                  (struct verify_settle_opts){}, false, &result, error))
        return false;
    if (!result.ok) {
        *error = result.error.length ? result.error : TEXT("cold open was refused");
        return false;
    }
    return true;
}

static bool verify_url_adapter_url(void *context, void *raw, struct slice *url,
                                   struct slice *error) {
    (void)context;
    (void)error;
    *url = core_engine_core_engine_url(raw);
    return true;
}

static bool verify_url_adapter_state(void *context, void *raw, struct slice name,
                                     const struct plan **value_plan,
                                     const struct plan_value **value, struct slice *error) {
    (void)context;
    struct core_engine_core_engine *engine = raw;
    if (!engine || !engine->session.some) {
        *error = TEXT("the engine has no committed state session");
        return false;
    }
    const struct plan *plan = engine->plan;
    for (uint32_t i = 0; i < plan->slots.count; i++) {
        if (!slice_equal(plan_str(plan, plan->slots.at[i].name), name))
            continue;
        *value = state_session_slot(&engine->session.value, i);
        if (!*value) {
            *error = TEXT("the committed router slot was not readable");
            return false;
        }
        *value_plan = plan;
        return true;
    }
    *error = TEXT("the router slot is absent from the engine plan");
    return false;
}

static bool verify_url_adapter_decode_router(void *context, const struct plan *plan,
                                             const struct plan_value *value,
                                             struct router *out, struct slice *error) {
    struct verify_url_adapter *adapter = context;
    if (plan != adapter->app->plan) {
        *error = TEXT("the committed router belongs to a different plan");
        return false;
    }
    if (!plan->router.some || plan->router.value >= plan->slots.count
        || !plan_value_conforms(value, plan, plan->slots.at[plan->router.value].ty)) {
        *error = TEXT("the committed router has no readable value of its declared type");
        return false;
    }
    struct core_route_routes *routes = NEW(struct core_route_routes);
    if (!core_route_routes_new(plan, routes, error))
        return false;
    struct router_option router = core_route_routes_router(routes, value);
    if (!router.some) {
        *error = TEXT("the engine's committed router is refused");
        return false;
    }
    *out = router.value;
    (void)adapter;
    return true;
}

static void verify_url_adapter_drop(void *context, void *raw) {
    struct verify_url_adapter *adapter = context;
    struct core_engine_core_engine *engine = raw;
    if (engine)
        core_engine_core_engine_drop(engine);
    if (adapter->cold_collection && adapter->cold_collection->engine == engine)
        adapter->cold_collection = nullptr;
}

static const struct verify_url_engine_ops *verify_url_adapter_engine_ops(void) {
    static const struct verify_url_engine_ops ops = {
        .make = verify_url_adapter_make,
        .open = verify_url_adapter_open,
        .url = verify_url_adapter_url,
        .state = verify_url_adapter_state,
        .decode_router = verify_url_adapter_decode_router,
        .drop = verify_url_adapter_drop,
    };
    return &ops;
}

bool verify_url_adapter_check(struct verify_url_checks *checks, struct verify_app *app,
                              struct verify_world *world, struct slice_list *unanswered,
                              const struct verify_input_list *path,
                              const struct verify_observed *observed, void *live_engine) {
    if (!world || !live_engine) {
        verify_url_checks_gap(checks, TEXT("URL check has no live walk engine or session world"));
        return false;
    }
    struct verify_url_adapter adapter = {
        .app = app,
        .world = world,
        .unanswered = unanswered,
    };
    struct slice packed = verify_url_adapter_pack(path);
    return verify_url_checks_check(checks, app->plan, observed->url, observed->key, packed,
                                   live_engine, &adapter, verify_url_adapter_engine_ops());
}

static bool verify_url_adapter_replay(void *context, struct slice inputs, uint64_t expected_key,
                                      struct u64_option *actual_key, struct slice *actual_inputs,
                                      struct slice *checkpoint, struct slice *error) {
    struct verify_url_adapter *adapter = context;
    struct verify_input_list path = {};
    if (!verify_url_adapter_unpack(inputs, &path, error))
        return false;
    return verify_url_replay_independently(adapter, &path, expected_key, actual_key,
                                           actual_inputs, checkpoint, error);
}

static bool verify_url_adapter_write_test_steps(struct builder *source,
                                                const struct verify_input_list *path,
                                                struct slice *error) {
    bool before_data = false;
    for (uint32_t i = 0; i < path->count; i++) {
        const struct verify_input *input = &path->at[i];
        if (i == 1)
            put(source, TEXT("  before data\n"));
        switch (input->kind) {
        case VINPUT_OPEN:
            put(source, TEXT("  at "));
            json_put_string(source, input->url);
            put_byte(source, '\n');
            break;
        case VINPUT_BACK:
            put(source, TEXT("  back\n"));
            break;
        case VINPUT_TIMER:
            if (!isfinite(input->by_ms)) {
                *error = TEXT("Contract test cannot express a non-finite clock step");
                return false;
            }
            put_format(source, "  clock +{}\n", input->by_ms);
            break;
        case VINPUT_PRESS:
        case VINPUT_SCROLL:
            *error = TEXT("Contract test needs a named testId for this walk input");
            return false;
        }
        before_data = true;
    }
    if (before_data && path->count == 1)
        put(source, TEXT("  before data\n"));
    return before_data;
}

static struct slice verify_url_adapter_pack_slices(struct slice_list inputs) {
    struct builder out = {};
    put(&out, TEXT("urls-test-inputs-v1"));
    verify_url_adapter_put_u64(&out, inputs.count);
    EACH (input, inputs) {
        verify_url_adapter_put_u64(&out, input->length);
        put(&out, *input);
    }
    return built(&out);
}

static bool verify_url_adapter_contract_test(void *context, struct slice inputs,
                                             struct slice assertion_path, struct slice expected,
                                             struct slice *test_inputs, struct slice *checkpoint,
                                             bool *assertion_held, struct slice *error) {
    struct verify_url_adapter *adapter = context;
    struct verify_input_list path = {};
    if (!verify_url_adapter_unpack(inputs, &path, error))
        return false;
    struct builder source = {};
    put(&source, TEXT("test \"the URL restores its declared location\"\n"));
    if (!verify_url_adapter_write_test_steps(&source, &path, error)) {
        if (!error->length)
            *error = TEXT("the replay path has no Contract test steps");
        return false;
    }
    put_format(&source, "  expect state {} == ", assertion_path);
    json_put_string(&source, expected);
    put_byte(&source, '\n');
    struct ast_file file = {};
    struct syntax_error syntax = {};
    struct slice source_text = built(&source);
    if (!parser_parse(source_text, &file, &syntax)) {
        *error = format("generated Contract test: {}", syntax.message);
        return false;
    }
    if (file.tests.count != 1 || !file.tests.at[0].steps.count) {
        *error = TEXT("generated exactly one Contract test");
        return false;
    }
    struct test_decl *test = &file.tests.at[0];
    struct test_steps_step *last = &test->steps.at[test->steps.count - 1];
    if (last->kind != TEST_STEPS_STEP_EXPECT_STATE
        || last->expect_state.comparison != STATE_COMPARISON_EQUAL
        || last->expect_state.value.kind != EXPR_STR
        || !slice_equal(last->expect_state.name, assertion_path)
        || !slice_equal(last->expect_state.value.str.text, expected)) {
        *error = TEXT("generated Contract test changed its router assertion");
        return false;
    }
    struct contract_test_result result = {.report = true};
    struct syntax_span span = {};
    if (!contract_test_run(adapter->app->plan, adapter->app->map, adapter->app->collection,
                           (struct slice){}, &file, test, &result, &span, error))
        return false;
    if (result.unknown.length) {
        *error = format("generated Contract test is unknown: {}", result.unknown);
        return false;
    }
    if (result.assertions.count > 1
        || (result.assertions.count
            && !syntax_span_equal(result.assertions.at[0].first, last->expect_state.span))) {
        *error = TEXT("generated Contract test failed outside its final router assertion");
        return false;
    }
    if (!result.inputs.count || !result.checkpoint.length) {
        *error = TEXT("generated Contract test did not record replay inputs and a checkpoint");
        return false;
    }
    *assertion_held = result.assertions.count == 0;
    *test_inputs = verify_url_adapter_pack_slices(result.inputs);
    *checkpoint = result.checkpoint;
    return true;
}

struct verify_url_claim verify_url_adapter_claim(struct verify_url_checks *checks,
                                                 struct verify_app *app,
                                                 struct verify_world *world,
                                                 struct slice_list *unanswered) {
    struct verify_url_claim claim = verify_url_checks_claim(checks);
    struct verify_url_adapter adapter = {
        .app = app,
        .world = world,
        .unanswered = unanswered,
    };
    return verify_url_claim_replay(&claim, &adapter, verify_url_adapter_replay,
                                   verify_url_adapter_contract_test);
}
