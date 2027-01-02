#include "script-values.h"

static struct slice script_runtime_error(struct slice source, struct slice message) {
    return format("[js:runtime] {}: {}", source, message);
}

static const struct sources_row *script_source(const struct plan *plan, struct slice name) {
    for (size_t i = 0; i < plan->sources.count; i++) {
        const struct sources_row *row = plan_source(plan, (uint32_t)i);
        if (slice_equal(plan_str(plan, row->name), name))
            return row;
    }
    return nullptr;
}

bool script_arguments(const struct plan *plan, struct slice source, struct u8_list args, struct json *out,
                      struct slice *error) {
    const struct sources_row *row = script_source(plan, source);
    if (!row) {
        *error = script_runtime_error(source, TEXT("unknown app source"));
        return false;
    }

    struct plan_value encoded = {};
    struct plan_error decode_error = {};
    if (!plan_value_from_bytes(args, &encoded, &decode_error) || encoded.kind != PLAN_VALUE_LIST) {
        *error = script_runtime_error(source, TEXT("invalid binary argument list"));
        return false;
    }
    struct plan_value_list values = encoded.list;
    if (values.count != row->params.len) {
        *error = script_runtime_error(source, TEXT("argument count does not match the plan"));
        return false;
    }

    struct json_list converted = {};
    for (size_t i = 0; i < values.count; i++) {
        const struct source_params_row *param = plan_source_param(plan, row->params.start + (uint32_t)i);
        struct js_value_shape shape = {};
        struct slice shape_error = {};
        if (!js_value_shape_from_plan(plan, param->ty, &shape, &shape_error)) {
            *error = script_runtime_error(source, shape_error);
            return false;
        }
        struct json value = {};
        struct slice conversion_error = {};
        if (!js_value_to_json(&values.at[i], &shape, &value, &conversion_error)) {
            *error = script_runtime_error(source, conversion_error);
            return false;
        }
        PUSH(&converted, value);
    }
    *out = json_array(converted);
    return true;
}

bool script_reply(const struct plan *plan, struct slice source, const struct json *result, struct api_reply *out,
                  struct slice *error) {
    const struct sources_row *row = script_source(plan, source);
    if (!row) {
        *error = script_runtime_error(source, TEXT("unknown app source"));
        return false;
    }
    if (!result || result->kind != JSON_OBJECT) {
        *error = script_runtime_error(source, TEXT("source result must be an object"));
        return false;
    }

    struct json *ok_value = json_get(result, TEXT("ok"));
    bool ok = false;
    if (!ok_value || !json_is_bool(ok_value, &ok)) {
        *error = script_runtime_error(source, TEXT("source result requires a boolean ok field"));
        return false;
    }

    if (ok) {
        struct json *value = json_get(result, TEXT("value"));
        if (!value) {
            *error = script_runtime_error(source, TEXT("successful source result requires value"));
            return false;
        }
        struct js_value_shape shape = {};
        struct slice shape_error = {};
        struct plan_value converted = {};
        struct slice conversion_error = {};
        if (!js_value_shape_from_plan(plan, row->ty, &shape, &shape_error) ||
            !js_value_from_json(value, &shape, &converted, &conversion_error)) {
            *error = script_runtime_error(source, shape_error.length ? shape_error : conversion_error);
            return false;
        }
        *out = (struct api_reply){
            .kind = API_REPLY_CALLED,
            .called = {.ok = true, .value = plan_value_to_bytes(&converted)},
        };
        return true;
    }

    struct json *message_value = json_get(result, TEXT("message"));
    struct slice message = {};
    if (!message_value || !json_is_text(message_value, &message) || !message.length) {
        *error = script_runtime_error(source, TEXT("failed source result requires a nonempty message"));
        return false;
    }
    struct json *code_value = json_get(result, TEXT("code"));
    struct slice code = {};
    if (code_value)
        json_is_text(code_value, &code);
    struct slice runtime = script_runtime_error(source, message);
    *out = (struct api_reply){
        .kind = API_REPLY_CALLED,
        .called = {
            .ok = false,
            .error = api_call_failure_with_source_code(API_CALL_FAILURE_KIND_UNAVAILABLE, runtime,
                                                       (struct slice_option){true, code}),
        },
    };
    return true;
}
