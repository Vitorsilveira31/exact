// web/src/build_record.rs. Receipt fields accepted before matching an app and a destination.
#include "build-record.h"
#include "../base/json-reader.h"

static bool string_map(const struct json *map) {
    if (!map)
        return true;
    if (map->kind != JSON_OBJECT)
        return false;
    EACH (item, map->object)
        if (item->value.kind != JSON_STRING)
            return false;
    return true;
}

static bool step_inputs(struct json inputs) {
    if (inputs.kind != JSON_ARRAY)
        return false;
    EACH (input, inputs.array) {
        if (json_member(input, TEXT("file")).kind != JSON_STRING)
            return false;
        struct json range = json_member(input, TEXT("range"));
        if (range.kind == JSON_NULL)
            continue;
        if (range.kind != JSON_ARRAY || range.array.count != 4)
            return false;
        EACH (value, range.array)
            if (value->kind != JSON_UNSIGNED || value->whole > UINT32_MAX)
                return false;
    }
    return true;
}

// Serde refuses duplicate struct fields. In particular, two owners or two file
// maps cannot be collapsed to the last value when deciding what may be replaced.
static bool read_receipt_object(struct json_reader *reader, bool root, struct json *object) {
    if (json_skip(reader) != '{')
        return false;
    ++reader->at;
    *object = json_object();
    for (bool first = true; json_skip(reader) != '}'; first = false) {
        if (!first) {
            if (json_peek(reader) != ',')
                return false;
            ++reader->at;
        }
        if (json_skip(reader) != '"')
            return false;
        ++reader->at;
        struct slice key;
        TRY(json_read_string(reader, &key));
        if (json_get(object, key) || json_skip(reader) != ':')
            return false;
        ++reader->at;
        if (root && !slice_in(key, "toolchain", "app", "directory", "build", "inputs", "input_digests",
                              "app_data_wasm_sha256", "enumerated_urls", "files"))
            return false;
        struct json value = json_null();
        if (root && slice_is(key, "inputs"))
            TRY(json_skip_value(reader));
        else if (root && slice_is(key, "build"))
            TRY(read_receipt_object(reader, false, &value));
        else
            TRY(json_read_value(reader, &value));
        json_set(object, key, value);
    }
    ++reader->at;
    return !root || json_skip(reader) == -1;
}

static bool valid_receipt(const struct json *receipt, struct web_asset_stamp *stamp) {
    struct json tuple = json_member(receipt, TEXT("directory"));
    if (tuple.kind != JSON_ARRAY || tuple.array.count != 4
        || !json_is_u64(&tuple.array.at[0], &stamp->device) || !json_is_u64(&tuple.array.at[1], &stamp->node)
        || !json_is_i64(&tuple.array.at[2], &stamp->seconds) || !json_is_i64(&tuple.array.at[3], &stamp->nanos))
        return false;
    struct json urls = json_member(receipt, TEXT("enumerated_urls"));
    if (json_get(receipt, TEXT("enumerated_urls"))) {
        if (urls.kind != JSON_ARRAY)
            return false;
        EACH (url, urls.array)
            if (url->kind != JSON_STRING)
                return false;
    }
    struct json wasm = json_member(receipt, TEXT("app_data_wasm_sha256"));
    struct json build = json_member(receipt, TEXT("build"));
    struct json previous = json_member(&build, TEXT("previous_key"));
    return json_member(receipt, TEXT("toolchain")).kind == JSON_STRING
           && json_member(receipt, TEXT("app")).kind == JSON_STRING
           && (wasm.kind == JSON_STRING || wasm.kind == JSON_NULL)
           && string_map(json_get(receipt, TEXT("input_digests")))
           && string_map(json_get(receipt, TEXT("files")))
           && json_member(&build, TEXT("target")).kind == JSON_STRING
           && json_member(&build, TEXT("key")).kind == JSON_STRING
           && (previous.kind == JSON_STRING || previous.kind == JSON_NULL);
}

bool web_read_build_record(struct slice bytes, struct json *receipt, struct web_asset_stamp *stamp,
                           struct slice *error) {
    struct json_reader reader = {.text = bytes, .depth = JSON_DEPTH, .error = error};
    if (!text_is_utf8(bytes) || !read_receipt_object(&reader, true, receipt) || !valid_receipt(receipt, stamp)) {
        *error = TEXT("The build record is truncated or invalid");
        return false;
    }
    struct json build = json_member(receipt, TEXT("build"));
    struct json steps = json_member(&build, TEXT("steps"));
    if (steps.kind != JSON_ARRAY || steps.array.count != 1
        || !json_equal(json_member(steps.array.at, TEXT("name")), json_text(TEXT("publication")))
        || !json_equal(json_member(steps.array.at, TEXT("status")), json_text(TEXT("rebuilt")))
        || !step_inputs(json_member(steps.array.at, TEXT("inputs")))) {
        *error = TEXT("The build record must mark the standalone publication step rebuilt");
        return false;
    }
    struct json reason = json_member(steps.array.at, TEXT("reason"));
    struct json elapsed = json_member(steps.array.at, TEXT("elapsed_ms"));
    if ((reason.kind != JSON_NULL && reason.kind != JSON_STRING)
        || (elapsed.kind != JSON_NULL && elapsed.kind != JSON_UNSIGNED)) {
        *error = TEXT("The build record is truncated or invalid");
        return false;
    }
    return true;
}
