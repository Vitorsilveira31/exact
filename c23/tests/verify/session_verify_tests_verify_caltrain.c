#include "session_verify_tests_verify_caltrain.h"
#include "session_verify_tests_cli_support.h"
#include "../../compiler/apps/source.h"
#include "../../compiler/selection/verify/served.h"

static struct api_reply caltrain_answer(void *, struct slice source, struct u8_list args) {
    return (struct api_reply){
        .kind = API_REPLY_CALLED,
        .called = app_source_answer(caltrain_query, source, args),
    };
}

static bool caltrain_frame(const struct cli_outcome *out, struct slice name) {
    const struct json *claim = session_verify_tests_cli_claim(out, name);
    if (!claim)
        return false;
    struct json evidence = json_member(claim, TEXT("evidence"));
    struct json walk = json_member(&evidence, TEXT("walk"));
    return json_equal(json_member(claim, TEXT("verdict")), json_text(TEXT("held")))
           && json_equal(json_member(&evidence, TEXT("kind")), json_text(TEXT("checked")))
           && json_equal(json_member(&walk, TEXT("validator")),
                         json_text(TEXT("contract-effect-footprint-frame")));
}

bool verify_test_session_verify_tests_verify_caltrain(void) {
    struct verify_world_carrier answers = {.answer = caltrain_answer};
    struct verify_run_options options = {.answers = &answers};
    struct json args = OBJECT({TEXT("depth"), json_u64(0)});
    struct cli_outcome out = {};
    if (!verify_run_hostless_cancellable_with_options(
            TEXT("apps/caltrain"), &args, &options, &out, nullptr))
        return false;
    struct json claims = json_member(&out.result, TEXT("claims"));
    struct slice_list facts = TEXTS(TEXT("no-runtime-error"), TEXT("termination"), TEXT("urls"),
                                   TEXT("reachability"), TEXT("controls"), TEXT("requests"),
                                   TEXT("single-results"));
    if (claims.kind != JSON_ARRAY || claims.array.count != facts.count) {
        print_error(format("Caltrain: {}\n", json_print(json_array(out.findings))));
        return false;
    }
    for (uint32_t i = 0; i < facts.count; i++)
        if (!json_equal(json_member(&claims.array.at[i], TEXT("fact")), json_text(facts.at[i])))
            return false;
    struct slice receipt = json_print(out.result);
    struct slice reachability = json_print(claims.array.at[3]);
    struct json obligation = json_member(&claims.array.at[5], TEXT("obligation"));
    struct json detail = json_member(&claims.array.at[5], TEXT("detail"));
    return json_equal(json_member(&out.result, TEXT("scope")), json_text(TEXT("hostless")))
           && slice_contains(receipt, TEXT("(hostless)"))
           && slice_contains(receipt, TEXT("app call answers ("))
           && json_equal(json_member(&claims.array.at[3], TEXT("verdict")), json_text(TEXT("held")))
           && slice_contains(reachability, TEXT("`open /`"))
           && slice_contains(reachability, TEXT("`open /stations`"))
           && slice_contains(reachability, TEXT("`open /web-deck`"))
           && slice_contains(reachability, TEXT("`open /no-declared-route/x`"))
           && json_equal(json_member(&claims.array.at[4], TEXT("verdict")), json_text(TEXT("held")))
           && slice_contains(json_print(claims.array.at[4]), TEXT("34 controls across 4 states"))
           && session_verify_tests_cli_contains(&obligation, TEXT("a replayable failure-presentation test"))
           && session_verify_tests_cli_contains(&detail, TEXT("no active failure presentation"))
           && !slice_contains(receipt, TEXT("unread scene"))
           && !slice_contains(receipt, TEXT("vm-lowering: unknown"))
           && caltrain_frame(&out, TEXT("chooseScheme writes only none"))
           && caltrain_frame(&out, TEXT("the clock writes only alertStarted following nowMs"));
}
