// js/value/src/json.rs
#include "js-value.h"
#include "../base/file.h"

// json.rs:83-86
bool json_project(struct slice text, const struct js_value_shape *shape, struct plan_value *out,
                  struct slice *error) {
    struct js_value_json_json json = {};
    struct js_value_parse_error parse_error = {};
    if (!js_value_parse_parse(bytes_of_text(text), &json, &parse_error)) {
        *error = js_value_parse_error_text(&parse_error);
        return false;
    }
    return js_value_decode_tree_js_value_json_json(&json, shape, true, out, error);
}

// json.rs:188-190
struct slice_js_value_json_json_ref_pair_list object_iter(const struct object *self) {
    struct slice_js_value_json_json_ref_pair_list out = {};
    EACH (member, self->value)
        PUSH(&out, (struct slice_js_value_json_json_ref_pair){member->first, &member->second});
    return out;
}

// json.rs:299-303
struct slice js_value_json_json_text(const struct js_value_json_json *self) {
    struct builder out = {};
    js_value_json_json_write(self, &out);
    return built(&out);
}

// json.rs:306-336
void js_value_json_json_write(const struct js_value_json_json *self, struct builder *out) {
    switch (self->kind) {
    case JS_VALUE_JSON_JSON_NULL:
        put(out, TEXT("null"));
        break;
    case JS_VALUE_JSON_JSON_BOOL:
        put(out, self->bool_ ? TEXT("true") : TEXT("false"));
        break;
    case JS_VALUE_JSON_JSON_NUMBER:
        json_number_write(self->number, out);
        break;
    case JS_VALUE_JSON_JSON_STRING:
        json_write_str(self->string, out);
        break;
    case JS_VALUE_JSON_JSON_ARRAY:
        put_byte(out, '[');
        for (uint32_t i = 0; i < self->array.count; i++) {
            if (i > 0)
                put_byte(out, ',');
            js_value_json_json_write(&self->array.at[i], out);
        }
        put_byte(out, ']');
        break;
    case JS_VALUE_JSON_JSON_OBJECT:
        put_byte(out, '{');
        for (uint32_t i = 0; i < self->object.value.count; i++) {
            const struct slice_js_value_json_json_pair *member = &self->object.value.at[i];
            if (i > 0)
                put_byte(out, ',');
            json_write_str(member->first, out);
            put_byte(out, ':');
            js_value_json_json_write(&member->second, out);
        }
        put_byte(out, '}');
        break;
    }
}

// json.rs:340-356
void json_number_write(struct json_number self, struct builder *out) {
    if (self.kind == JSON_NUMBER_POS_INT) {
        u64_push_to(self.pos_int, out);
    } else if (self.kind == JSON_NUMBER_NEG_INT) {
        i64_push_to(self.neg_int, out);
    } else if (!isfinite(self.float_)) {
        // serde_json writes a non-finite float as `null`, as JSON.stringify does; none is ever made here.
        put(out, TEXT("null"));
    } else {
        uint32_t start = out->length;
        shortest_write((struct shortest){self.float_}, out);
        // A float stays a float read back, as serde_json writes one.
        struct slice written = slice_from(built(out), start);
        if (!slice_contains(written, TEXT(".")) && !slice_contains(written, TEXT("e")))
            put(out, TEXT(".0"));
    }
}

// json.rs:362-390
void json_write_str(struct slice s, struct builder *out) {
    static const char HEX[] = "0123456789abcdef";
    put(out, TEXT("\""));
    uint32_t start = 0;
    for (uint32_t i = 0; i < s.length; i++) {
        uint8_t b = s.at[i];
        struct slice escape = {};
        switch (b) {
        case '"':
            escape = TEXT("\\\"");
            break;
        case '\\':
            escape = TEXT("\\\\");
            break;
        case '\n':
            escape = TEXT("\\n");
            break;
        case '\r':
            escape = TEXT("\\r");
            break;
        case '\t':
            escape = TEXT("\\t");
            break;
        case 0x08:
            escape = TEXT("\\b");
            break;
        case 0x0c:
            escape = TEXT("\\f");
            break;
        default:
            if (b >= 0x20)
                continue;
            break;
        }
        put(out, slice_range(s, start, i));
        if (escape.length) {
            put(out, escape);
        } else {
            put(out, TEXT("\\u00"));
            put_byte(out, HEX[b >> 4]);
            put_byte(out, HEX[b & 0xf]);
        }
        start = i + 1;
    }
    put(out, slice_from(s, start));
    put(out, TEXT("\""));
}
