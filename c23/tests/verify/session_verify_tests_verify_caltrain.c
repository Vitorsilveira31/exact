// session/verify/tests/verify.rs: Caltrain's real app fixture through a boundary answer double.
#include "session_verify_tests_verify_caltrain.h"

#include "../../compiler/selection/verify/served.h"
#include "../../compiler/api/api.h"
#include "../../compiler/plan/plan.h"

static struct api_reply session_verify_tests_verify_caltrain_answer(
    void *context, struct slice source, struct u8_list encoded_args) {
    (void)context;
    struct plan_value args = {};
    struct plan_error error = {};
    if (!plan_value_from_bytes(encoded_args, &args, &error) || args.kind != PLAN_VALUE_LIST)
        return (struct api_reply){
            .kind = API_REPLY_CALLED,
            .called = {.ok = false,
                       .error = api_call_failure_new(API_CALL_FAILURE_KIND_BAD_ARGUMENTS,
                                                     source)},
        };

    struct plan_value fields[4] = {
        plan_value_str(TEXT("mv")),
        plan_value_str(TEXT("Mountain View")),
        {.kind = PLAN_VALUE_NUMBER, .number = 4},
        {.kind = PLAN_VALUE_NUMBER, .number = 0},
    };
    struct plan_value station = plan_value_record((struct plan_value_list){
        .at = fields, .count = 4, .room = 4,
    });
    struct plan_value result = {};
    if (slice_is(source, "defaultLocation")) {
        struct plan_value location_fields[2] = {
            {.kind = PLAN_VALUE_NUMBER, .number = 37.3947},
            {.kind = PLAN_VALUE_NUMBER, .number = -122.0763},
        };
        result = plan_value_record((struct plan_value_list){
            .at = location_fields, .count = 2, .room = 2,
        });
    } else if (slice_is(source, "station")) {
        result = station;
    } else if (slice_is(source, "board")) {
        result = plan_value_list((struct plan_value_list){});
    } else if (slice_is(source, "nextTrains")) {
        result = plan_value_list((struct plan_value_list){});
    } else if (slice_is(source, "stations") || slice_is(source, "nearest")
               || slice_is(source, "search")) {
        result = plan_value_list((struct plan_value_list){
            .at = &station, .count = 1, .room = 1,
        });
    } else {
        return (struct api_reply){
            .kind = API_REPLY_CALLED,
            .called = {.ok = false,
                       .error = api_call_failure_new(API_CALL_FAILURE_KIND_UNKNOWN_SOURCE,
                                                     source)},
        };
    }
    return (struct api_reply){
        .kind = API_REPLY_CALLED,
        .called = {.ok = true, .value = plan_value_to_bytes(&result)},
    };
}

static const struct json *session_verify_tests_verify_caltrain_claim(
    const struct cli_outcome *out, const char *fact) {
    const struct json *claims = json_get(&out->result, TEXT("claims"));
    if (!claims || claims->kind != JSON_ARRAY)
        return nullptr;
    for (uint32_t i = 0; i < claims->array.count; i++) {
        const struct json *name = json_get(&claims->array.at[i], TEXT("fact"));
        if (name && name->kind == JSON_STRING && slice_is(name->string, fact))
            return &claims->array.at[i];
    }
    return nullptr;
}

static bool session_verify_tests_verify_caltrain_claim_text(
    const struct cli_outcome *out, const char *fact, const char *verdict, const char *text) {
    const struct json *claim = session_verify_tests_verify_caltrain_claim(out, fact);
    if (!claim)
        return false;
    const struct json *actual = json_get(claim, TEXT("verdict"));
    return actual && actual->kind == JSON_STRING && slice_is(actual->string, verdict)
           && slice_contains(json_print(*claim), slice_of(text));
}

bool verify_test_session_verify_tests_verify_caltrain(void) {
    struct verify_world_carrier answers = {
        .answer = session_verify_tests_verify_caltrain_answer,
    };
    struct verify_run_options options = {.answers = &answers};
    struct json args = OBJECT({TEXT("depth"), json_u64(0)});
    struct cli_outcome out = {};
    if (!verify_run_hostless_cancellable_with_options(
            TEXT("apps/caltrain"), &args, &options, &out, nullptr))
        return false;

    struct slice receipt = json_print(out.result);
    const struct json *requests = session_verify_tests_verify_caltrain_claim(&out, "requests");
    return session_verify_tests_verify_caltrain_claim_text(
               &out, "reachability", "held", "`open /`")
           && session_verify_tests_verify_caltrain_claim_text(
               &out, "reachability", "held", "`open /stations`")
           && session_verify_tests_verify_caltrain_claim_text(
               &out, "reachability", "held", "`open /web-deck`")
           && session_verify_tests_verify_caltrain_claim_text(
               &out, "controls", "held", "controls")
           && requests
           && slice_contains(json_print(*requests),
                             TEXT("needs a replayable failure-presentation test"))
           && slice_contains(json_print(*requests), TEXT("no active failure presentation"))
           && slice_contains(receipt, TEXT("no active failure presentation"));
}
