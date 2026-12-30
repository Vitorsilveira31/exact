// js/value/src/json.rs
#include "js-value.h"

// json.rs:39-74
bool json_encode(const struct plan_value *v, const struct js_value_shape *shape,
                 struct js_value_json_json *out, struct slice *error) {
    const struct js_value_shape *declared = js_value_shape_without_default(shape);
    switch (declared->kind) {
    case JS_VALUE_SHAPE_NUMBER:
        if (v->kind != PLAN_VALUE_NUMBER)
            break;
        if (!isfinite(v->number)) {
            *error = TEXT("a non-finite number");
            return false;
        }
        *out = (struct js_value_json_json){.kind = JS_VALUE_JSON_JSON_NUMBER,
                                           .number = {.kind = JSON_NUMBER_FLOAT, .float_ = v->number}};
        return true;
    case JS_VALUE_SHAPE_BOOL:
        if (v->kind != PLAN_VALUE_BOOL)
            break;
        *out = (struct js_value_json_json){.kind = JS_VALUE_JSON_JSON_BOOL, .bool_ = v->bool_};
        return true;
    case JS_VALUE_SHAPE_STRING:
        if (v->kind != PLAN_VALUE_STR)
            break;
        *out = (struct js_value_json_json){.kind = JS_VALUE_JSON_JSON_STRING, .string = v->str};
        return true;
    case JS_VALUE_SHAPE_UNIT:
        if (v->kind != PLAN_VALUE_UNIT)
            break;
        *out = (struct js_value_json_json){.kind = JS_VALUE_JSON_JSON_NULL};
        return true;
    case JS_VALUE_SHAPE_OPTION:
        if (v->kind != PLAN_VALUE_OPTION)
            break;
        if (!v->option) {
            *out = (struct js_value_json_json){.kind = JS_VALUE_JSON_JSON_NULL};
            return true;
        }
        return json_encode(v->option, declared->option, out, error);
    case JS_VALUE_SHAPE_LIST: {
        if (v->kind != PLAN_VALUE_LIST)
            break;
        struct js_value_json_json_list items = {};
        EACH (value, v->list) {
            struct js_value_json_json item;
            TRY(json_encode(value, declared->list, &item, error));
            PUSH(&items, item);
        }
        *out = (struct js_value_json_json){.kind = JS_VALUE_JSON_JSON_ARRAY, .array = items};
        return true;
    }
    case JS_VALUE_SHAPE_RECORD: {
        if (v->kind != PLAN_VALUE_RECORD)
            break;
        struct slice_js_value_shape_pair_list fields = declared->record.value;
        if (v->record.count != fields.count) {
            *error = format("a record with {} fields where the shape has {}", v->record.count, fields.count);
            return false;
        }
        struct slice_js_value_json_json_pair_list members = {};
        for (uint32_t i = 0; i < fields.count; i++) {
            struct slice_js_value_json_json_pair member = {.first = fields.at[i].first};
            TRY(json_encode(&v->record.at[i], &fields.at[i].second, &member.second, error));
            PUSH(&members, member);
        }
        *out = (struct js_value_json_json){.kind = JS_VALUE_JSON_JSON_OBJECT, .object = object_of(members)};
        return true;
    }
    default:
        break;
    }
    *error = TEXT("a value outside its declared shape");
    return false;
}

// json.rs:129-131
struct object object_new(void) {
    return (struct object){};
}

// json.rs:133-135
bool object_find(const struct object *self, struct slice key, size_t *out, size_t *error) {
    size_t low = 0, high = self->value.count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        int order = slice_order(&self->value.at[mid].first, &key);
        if (order == 0) {
            *out = mid;
            return true;
        }
        if (order < 0)
            low = mid + 1;
        else
            high = mid;
    }
    *error = low;
    return false;
}

// json.rs:138-140
const struct js_value_json_json *object_get(const struct object *self, struct slice key) {
    size_t index, insert_at;
    if (!object_find(self, key, &index, &insert_at))
        return nullptr;
    return &self->value.at[index].second;
}

static int pair_key_order(const void *a, const void *b) {
    const struct slice_js_value_json_json_pair *x = a, *y = b;
    return slice_order(&x->first, &y->first);
}

// json.rs:157-170
struct object object_of(struct slice_js_value_json_json_pair_list members) {
    SORT(&members, pair_key_order);
    uint32_t kept = 0;
    for (uint32_t i = 0; i < members.count; i++) {
        if (kept && slice_equal(members.at[kept - 1].first, members.at[i].first))
            members.at[kept - 1].second = members.at[i].second;
        else
            members.at[kept++] = members.at[i];
    }
    members.count = kept;
    return (struct object){members};
}

// json.rs:178-180
size_t object_len(const struct object *self) {
    return self->value.count;
}

// json.rs:193-195
struct slice_list object_keys(const struct object *self) {
    struct slice_list keys = {};
    EACH (member, self->value)
        PUSH(&keys, member->first);
    return keys;
}

// json.rs:227-232
const struct js_value_json_json *js_value_json_json_get(const struct js_value_json_json *self,
                                                        struct slice key) {
    if (self->kind != JS_VALUE_JSON_JSON_OBJECT)
        return nullptr;
    return object_get(&self->object, key);
}

// json.rs:252-259
struct f64_option js_value_json_json_as_f64(const struct js_value_json_json *self) {
    if (self->kind != JS_VALUE_JSON_JSON_NUMBER)
        return (struct f64_option){};
    if (self->number.kind == JSON_NUMBER_POS_INT)
        return (struct f64_option){true, (double)self->number.pos_int};
    if (self->number.kind == JSON_NUMBER_NEG_INT)
        return (struct f64_option){true, (double)self->number.neg_int};
    return (struct f64_option){true, self->number.float_};
}

// json.rs:286-291
const struct object *js_value_json_json_as_object(const struct js_value_json_json *self) {
    return self->kind == JS_VALUE_JSON_JSON_OBJECT ? &self->object : nullptr;
}

// json.rs:439-441
bool js_value_json_json_equal_bool(const struct js_value_json_json *self, bool other) {
    return self->kind == JS_VALUE_JSON_JSON_BOOL && self->bool_ == other;
}

// json.rs:445-447
bool js_value_json_json_equal_i32(const struct js_value_json_json *self, int32_t other) {
    if (self->kind != JS_VALUE_JSON_JSON_NUMBER)
        return false;
    if (self->number.kind == JSON_NUMBER_POS_INT)
        return self->number.pos_int <= INT64_MAX && (int64_t)self->number.pos_int == other;
    return self->number.kind == JSON_NUMBER_NEG_INT && self->number.neg_int == other;
}

// json.rs:451-453
bool js_value_json_json_equal_u64(const struct js_value_json_json *self, uint64_t other) {
    return self->kind == JS_VALUE_JSON_JSON_NUMBER && self->number.kind == JSON_NUMBER_POS_INT
           && self->number.pos_int == other;
}

// json.rs:457-459 (str), 463-465 (&str), 469-471 (String): the three impls compare the same text
bool js_value_js_value_json_json_equal_slice(const struct js_value_json_json *self, struct slice other) {
    return self->kind == JS_VALUE_JSON_JSON_STRING && slice_equal(self->string, other);
}

// json.rs:540-563
struct json json_from_js_value_json_json(struct js_value_json_json json) {
    switch (json.kind) {
    case JS_VALUE_JSON_JSON_NULL:
        return json_null();
    case JS_VALUE_JSON_JSON_BOOL:
        return json_bool(json.bool_);
    case JS_VALUE_JSON_JSON_NUMBER:
        if (json.number.kind == JSON_NUMBER_POS_INT)
            return json_u64(json.number.pos_int);
        if (json.number.kind == JSON_NUMBER_NEG_INT)
            return json_i64(json.number.neg_int);
        return json_f64(json.number.float_);
    case JS_VALUE_JSON_JSON_STRING:
        return json_text(json.string);
    case JS_VALUE_JSON_JSON_ARRAY: {
        struct json_list items = {};
        EACH (item, json.array)
            PUSH(&items, json_from_js_value_json_json(*item));
        return json_array(items);
    }
    case JS_VALUE_JSON_JSON_OBJECT: {
        struct json out = json_object();
        EACH (member, json.object.value)
            slice_json_map_put(&out.object, member->first, json_from_js_value_json_json(member->second));
        return out;
    }
    }
    UNREACHABLE("a JSON value of no kind");
}
