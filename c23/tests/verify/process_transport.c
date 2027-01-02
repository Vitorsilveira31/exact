// Regression for the JSON byte-array transport in verify_process_transport_ask.
#include "../../compiler/base/common.h"
#include "../../compiler/base/thread.h"
#include "../../compiler/selection/verify/verify_process_transport.h"

#include <stdint.h>
#include <stdlib.h>

static bool process_stop_due(void *deadline) {
    return clock_monotonic() >= *(int64_t *)deadline;
}

bool verify_test_process_transport_args_json(void) {
    static const char *const arguments[] = {
        "-c",
        "IFS= read -r line || exit 1; "
        "printf 'exact-carrier {\"key\":37,\"reply\":%s}\\n' \"$line\"; "
        "while IFS= read -r line; do :; done",
    };
    static const uint8_t source[] = "process source";
    static const uint8_t args[] = {17, 255};
    static const char expected[] =
        "{\"key\":37,\"source\":\"process source\",\"args\":[17,255]}";

    const char *error = nullptr;
    struct verify_process_transport *process =
        verify_process_transport_spawn("/bin/sh", arguments, 2, &error);
    if (process == nullptr) {
        free((void *)error);
        return false;
    }

    uint64_t answered_key = 0;
    const uint8_t *reply_json = nullptr;
    size_t reply_json_count = 0;
    enum verify_carrier_event event = verify_process_transport_ask(
        process, 37, source, sizeof source - 1, args, sizeof args, 2000,
        nullptr, &answered_key, &reply_json, &reply_json_count, &error);
    struct json reply = {}, request = {};
    struct slice why = {};
    bool ok = event == VERIFY_CARRIER_ANSWERED && answered_key == 37
              && reply_json != nullptr && reply_json_count <= UINT32_MAX
              && json_parse((struct slice){(const char *)reply_json, (uint32_t)reply_json_count},
                            &reply, &why)
              && json_parse(slice_of(expected), &request, &why)
              && json_equal(reply, request);
    int64_t deadline = clock_monotonic() + 50000000;
    verify_process_transport_set_cancel(process, &deadline, process_stop_due);
    event = verify_process_transport_ask(process, 38, source, sizeof source - 1, args,
                                         sizeof args, 2000, nullptr, nullptr, nullptr, nullptr, &error);
    verify_process_transport_drop(process);
    return ok && event == VERIFY_CARRIER_CANCELLED;
}
