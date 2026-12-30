// apple/src/share_handler.rs
#include "ibex-carrier.h"
#include "../base/host.h"

enum : uint8_t { SHARE_HANDLER_REFUSED = 0 };
enum : uint8_t { DONE = 1 };
enum : uint8_t { SHARE_HANDLER_SEND = 2 };
enum : size_t { LINE = 1024 };

#if APPLE_SESSION_SHARE_HANDLER
// share_handler.rs:16-18
bool share_handler_token(uint8_t byte) {
    if (is_ascii_alphanumeric(byte))
        return true;
    const char symbols[] = "!#$%&'*+-.^_`|~";
    for (size_t i = 0; i + 1 < sizeof symbols; i++)
        if ((uint8_t)symbols[i] == byte)
            return true;
    return false;
}
#endif

#if APPLE_SESSION_SHARE_HANDLER
// The text of a line: nonempty, with no control character (the `line` closure of share_handler.rs).
static bool share_line(const struct plan_value *value, struct slice *out) {
    struct slice_option text = plan_value_as_str(value);
    if (!text.some || !text.value.length)
        return false;
    for (uint32_t i = 0; i < text.value.length;)
        if (is_control(next_code_point(text.value, &i)))
            return false;
    *out = text.value;
    return true;
}

// share_handler.rs:21-50
struct slice_option share_handler_request(const struct plan_value *value) {
    if (value->kind != PLAN_VALUE_RECORD || value->record.count != 3)
        return (struct slice_option){};
    const struct plan_value *headers = &value->record.at[1];
    struct slice url_text = {};
    struct builder out = {};
    if (!share_line(&value->record.at[0], &url_text))
        return (struct slice_option){};
    put(&out, url_text);
    if (headers->kind == PLAN_VALUE_OPTION && headers->option) {
        const struct plan_value *list = headers->option;
        if (list->kind != PLAN_VALUE_LIST)
            return (struct slice_option){};
        for (uint32_t i = 0; i < list->list.count; i++) {
            const struct plan_value *pair = &list->list.at[i];
            if (pair->kind != PLAN_VALUE_RECORD || pair->record.count != 2)
                return (struct slice_option){};
            struct slice name_text = {}, value_text = {};
            if (!share_line(&pair->record.at[0], &name_text))
                return (struct slice_option){};
            for (uint32_t j = 0; j < name_text.length; j++)
                if (!share_handler_token((uint8_t)name_text.at[j]))
                    return (struct slice_option){};
            if (!share_line(&pair->record.at[1], &value_text))
                return (struct slice_option){};
            put(&out, TEXT("\n"));
            put(&out, name_text);
            put(&out, TEXT("\n"));
            put(&out, value_text);
        }
    }
    struct slice_option body = plan_value_as_str(&value->record.at[2]);
    if (!body.some)
        return (struct slice_option){};
    put(&out, TEXT("\n\n"));
    put(&out, body.value);
    return (struct slice_option){true, built(&out)};
}
#endif

#if APPLE_SESSION_SHARE_HANDLER
static struct js_value_shape record_shape(struct slice_js_value_shape_pair_list fields) {
    return (struct js_value_shape){.kind = JS_VALUE_SHAPE_RECORD, .record = {fields}};
}

static struct js_value_shape optional_shape(struct js_value_shape shape) {
    return (struct js_value_shape){.kind = JS_VALUE_SHAPE_OPTION, .option = BOX(shape)};
}

static struct u8_slice_pair_option share_outcome(const struct plan_value *reply) {
    if (reply->kind != PLAN_VALUE_RECORD || reply->record.count != 3)
        return (struct u8_slice_pair_option){};
    const struct plan_value *fields = reply->record.at;
    struct slice_option kind = plan_value_as_str(&fields[0]);
    if (!kind.some)
        return (struct u8_slice_pair_option){};
    if (fields[1].kind == PLAN_VALUE_OPTION && fields[1].option) {
        struct slice line = {};
        if (!share_line(fields[1].option, &line) || line.length > LINE || !slice_trim(line).length ||
            slice_contains(line, TEXT("\u2028")) || slice_contains(line, TEXT("\u2029")))
            return (struct u8_slice_pair_option){};
        if (slice_is(kind.value, "done"))
            return (struct u8_slice_pair_option){true, {DONE, line}};
        if (slice_is(kind.value, "refused"))
            return (struct u8_slice_pair_option){true, {SHARE_HANDLER_REFUSED, line}};
    } else if (slice_is(kind.value, "send") && fields[2].kind == PLAN_VALUE_OPTION && fields[2].option) {
        struct slice_option request = share_handler_request(fields[2].option);
        if (request.some)
            return (struct u8_slice_pair_option){true, {SHARE_HANDLER_SEND, request.value}};
    }
    return (struct u8_slice_pair_option){};
}

// share_handler.rs:52-126
struct u8_slice_pair_option share_handler_handle(struct u8_list bytes, struct slice name, struct slice field,
                                                 struct slice text, uint64_t timeout,
                                                 struct u16_slice_pair_option answer) {
    typedef struct slice_js_value_shape_pair_list fields;
    struct js_value_shape string = {.kind = JS_VALUE_SHAPE_STRING};
    struct js_value_shape number = {.kind = JS_VALUE_SHAPE_NUMBER};
    struct js_value_shape header =
        record_shape(LIST_OF(fields, {TEXT("name"), string}, {TEXT("value"), string}));
    struct js_value_shape headers = {.kind = JS_VALUE_SHAPE_LIST, .list = BOX(header)};
    struct js_value_shape sent = record_shape(LIST_OF(fields, {TEXT("url"), string},
                                                      {TEXT("headers"), optional_shape(headers)},
                                                      {TEXT("body"), string}));
    struct js_value_shape answered =
        record_shape(LIST_OF(fields, {TEXT("status"), number}, {TEXT("body"), string}));
    struct js_value_shape args[] = {
        record_shape(LIST_OF(fields, {field, string})),
        optional_shape(answered),
    };
    struct js_value_shape result =
        record_shape(LIST_OF(fields, {TEXT("outcome"), string}, {TEXT("message"), optional_shape(string)},
                             {TEXT("request"), optional_shape(sent)}));
    struct plan_value response = PLAN_VALUE_NONE;
    if (answer.some) {
        struct plan_value status = {.kind = PLAN_VALUE_NUMBER, .number = answer.value.first};
        struct plan_value body = plan_value_str(answer.value.second);
        response = plan_value_some(plan_value_record(LIST_OF(struct plan_value_list, status, body)));
    }
    struct plan_value input = plan_value_record(LIST_OF(struct plan_value_list, plan_value_str(text)));
    struct ibex_stateless_call call = {
        .module = TEXT("share.ibc"),
        .name = name,
        .bytecode = bytes,
        .arguments = args,
        .result = result,
        .values = LIST_OF(struct plan_value_list, input, response),
        .memory_limit_bytes = 8 << 20,
        .max_stack_bytes = 1 << 20,
        .runaway_timeout_ms = timeout,
        .disable_eval = true,
        .freeze_intrinsics = true,
        .allow_clock = false,
        .allow_crypto_random = false,
    };
    struct plan_value reply = {};
    if (!ibex_stateless_call(&call, &reply))
        return (struct u8_slice_pair_option){};
    return share_outcome(&reply);
}
#endif

#if APPLE_SESSION_SHARE_HANDLER
// share_handler.rs:135-175
size_t exact_share_handle(const uint8_t *ibc, size_t len, const char *name, const char *field,
                          const uint8_t *text, size_t count, uint64_t timeout_ms, uint16_t status,
                          const uint8_t *body, size_t size, uint8_t *reply, size_t capacity,
                          uint8_t *outcome) {
    HOST_CALL;
    if (!ibc || !name || !field || !text || !reply || !outcome || len > UINT32_MAX ||
        count > UINT32_MAX || (status && size && (!body || size > UINT32_MAX)))
        return 0;
    struct u16_slice_pair_option answer = {};
    if (status && size) {
        struct slice body_text = {(const char *)body, (uint32_t)size};
        if (!text_is_utf8(body_text))
            return 0;
        answer = (struct u16_slice_pair_option){true, {status, body_text}};
    } else if (status) {
        answer = (struct u16_slice_pair_option){true, {status, TEXT("")}};
    }
    struct slice name_text = slice_of(name);
    struct slice field_text = slice_of(field);
    struct slice input = {(const char *)text, (uint32_t)count};
    if (!text_is_utf8(name_text) || !text_is_utf8(field_text) || !text_is_utf8(input))
        return 0;
    struct u8_slice_pair_option result = share_handler_handle(
        (struct u8_list){(uint8_t *)ibc, (uint32_t)len, 0}, name_text, field_text, input, timeout_ms, answer);
    if (!result.some || result.value.second.length > capacity)
        return 0;
    *outcome = result.value.first;
    memcpy(reply, result.value.second.at, result.value.second.length);
    return result.value.second.length;
}
#endif
