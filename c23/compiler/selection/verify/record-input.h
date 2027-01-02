// Shared conversion of a recorded session input to its Rust Display text.
#ifndef EXACT_C23_VERIFY_RECORD_INPUT_H
#define EXACT_C23_VERIFY_RECORD_INPUT_H
#include "../cli-session-internal.h"

static bool verify_record_input_text(const struct json *input, struct slice *text) {
    if (input && input->kind == JSON_STRING) {
        *text = input->string;
        return true;
    }
    if (!input || input->kind != JSON_OBJECT || input->object.count != 1)
        return false;
    struct slice kind = input->object.at[0].key;
    const struct json *body = &input->object.at[0].value;
    if (slice_is(kind, "back")) {
        *text = TEXT("back");
        return true;
    }
    if (slice_is(kind, "open")) {
        const struct json *url = json_get(body, TEXT("url"));
        if (url && url->kind == JSON_STRING) {
            *text = format("open {}", url->string);
            return true;
        }
        return false;
    }
    if (slice_is(kind, "press") || slice_is(kind, "scroll")) {
        const struct json *target = json_get(body, TEXT("target"));
        if (!target || target->kind != JSON_STRING)
            return false;
        if (slice_is(kind, "press")) {
            *text = format("press {}", target->string);
            return true;
        }
        const struct json *offset = json_get(body, TEXT("offset"));
        struct slice position = offset && offset->kind == JSON_STRING
                                    ? offset->string
                                    : TEXT("refused");
        *text = format("scroll {} to {}", target->string, position);
        return true;
    }
    if (slice_is(kind, "clock")) {
        const struct json *by_ms = json_get(body, TEXT("by_ms"));
        struct slice delta = by_ms && by_ms->kind == JSON_STRING ? by_ms->string : TEXT("settle");
        *text = format("clock +{}", delta);
        return true;
    }
    if (slice_is(kind, "deliver")) {
        uint64_t ticket = 0;
        const struct json *reply = json_get(body, TEXT("reply"));
        if (!cli_session_member_u64(body, TEXT("ticket"), &ticket)
            || !reply || reply->kind != JSON_STRING)
            return false;
        *text = format("deliver {} {}", ticket, reply->string);
        return true;
    }
    return false;
}

#endif
