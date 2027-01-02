// session/verify/tests/apps/call-data/src/lib.rs
#include "tests_apps_call_data_src_lib.h"

#include "../../compiler/api/api.h"
#include "../../compiler/plan/plan.h"

static struct api_reply tests_apps_call_data_src_lib_failure(
    enum api_call_failure_kind kind, struct slice source) {
    return (struct api_reply){
        .kind = API_REPLY_CALLED,
        .called = {
            .ok = false,
            .error = api_call_failure_new(kind, source),
        },
    };
}

static struct api_reply tests_apps_call_data_src_lib_answer(
    void *context, struct slice source, struct u8_list encoded_args) {
    (void)context;

    if (!slice_equal(source, TEXT("load")))
        return tests_apps_call_data_src_lib_failure(
            API_CALL_FAILURE_KIND_UNKNOWN_SOURCE, source);

    struct plan_value args = {};
    struct plan_error decode_error = {};
    if (!plan_value_from_bytes(encoded_args, &args, &decode_error)
        || args.kind != PLAN_VALUE_LIST)
        return tests_apps_call_data_src_lib_failure(
            API_CALL_FAILURE_KIND_BAD_ARGUMENTS, source);

    if (args.list.count > 1
        || (args.list.count == 1 && args.list.at[0].kind != PLAN_VALUE_STR))
        return tests_apps_call_data_src_lib_failure(
            API_CALL_FAILURE_KIND_BAD_ARGUMENTS, source);

    struct plan_value fields[1] = {
        args.list.count == 0 ? plan_value_str(TEXT("Loaded")) : args.list.at[0],
    };
    struct plan_value result = plan_value_record(
        (struct plan_value_list){fields, 1, 1});
    return (struct api_reply){
        .kind = API_REPLY_CALLED,
        .called = {
            .ok = true,
            .value = plan_value_to_bytes(&result),
        },
    };
}

struct verify_world_carrier tests_apps_call_data_src_lib_carrier(void) {
    return (struct verify_world_carrier){
        .answer = tests_apps_call_data_src_lib_answer,
    };
}
