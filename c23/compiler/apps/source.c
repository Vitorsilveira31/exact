// engine/carrier/src/lib.rs, Adapter::answer
#include "../base/flags.h"
#if EXACT_RUST_SOURCES
#include "source.h"

static struct u8_list_api_call_failure_result failed(enum api_call_failure_kind kind, struct slice name,
                                                     struct slice why) {
    return (struct u8_list_api_call_failure_result){
        .error = api_call_failure_new(kind, format("{}: {}", name, why))};
}

struct u8_list_api_call_failure_result app_source_answer(app_query *query, struct slice source,
                                                         struct u8_list args) {
    struct plan_value input, output;
    struct plan_error decode_error;
    if (!plan_value_from_bytes(args, &input, &decode_error) || input.kind != PLAN_VALUE_LIST)
        return failed(API_CALL_FAILURE_KIND_BAD_ARGUMENTS, source,
                      TEXT("the arguments are not one list value"));

    struct data_error error;
    if (query(source, input.list, &output, &error))
        return (struct u8_list_api_call_failure_result){.ok = true, .value = plan_value_to_bytes(&output)};

    struct slice message;
    switch (error.kind) {
    case DATA_ERROR_UNKNOWN_SOURCE:
        return failed(API_CALL_FAILURE_KIND_UNKNOWN_SOURCE, source,
                      format("unknown source: {}", error.unknown_source));
    case DATA_ERROR_BAD_ARGUMENTS:
        return failed(API_CALL_FAILURE_KIND_BAD_ARGUMENTS, source, error.bad_arguments);
    case DATA_ERROR_UNAVAILABLE:
        message = error.unavailable;
        break;
    case DATA_ERROR_DEFERRED_AT_BAKE:
        message = error.deferred_at_bake.message;
        break;
    case DATA_ERROR_INTERFACE:
        message = error.interface;
        break;
    case DATA_ERROR_FAILED:
        message = error.failed.second;
        break;
    case DATA_ERROR_OVERRUN:
        message = error.overrun;
        break;
    }
    return failed(API_CALL_FAILURE_KIND_UNAVAILABLE, source, message);
}
#endif
