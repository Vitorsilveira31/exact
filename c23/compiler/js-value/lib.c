// js/value/src/lib.rs
#include "js-value.h"

// The pairs of shape nodes already found equal, so a shared node is compared once per pair.
struct pointer_pair {
    const void *first;
    const void *second;
};
static int pointer_pair_order(const void *a, const void *b) {
    const struct pointer_pair *x = a;
    const struct pointer_pair *y = b;
    if (x->first != y->first)
        return (uintptr_t)x->first < (uintptr_t)y->first ? -1 : 1;
    if (x->second != y->second)
        return (uintptr_t)x->second < (uintptr_t)y->second ? -1 : 1;
    return 0;
}
SET(pointer_pair_set, struct pointer_pair, pointer_pair_order);

static struct u8_list_option js_value_shape_default_bytes(const struct js_value_shape *self);
static bool plan_shapes_row(struct plan_shapes *self, const struct types_row *row, size_t depth,
                            struct js_value_shape *out, size_t *sub_depth, struct slice *error);
static bool shape_eq(const struct js_value_shape *a, const struct js_value_shape *b,
                     struct pointer_pair_set *seen);
static bool fields_eq(struct slice_js_value_shape_pair_list a, struct slice_js_value_shape_pair_list b,
                      struct pointer_pair_set *seen);
static bool record_has_field(void *context, struct slice key);
static struct slice tree_kind_text(enum js_value_kind_json_kind kind);

// lib.rs:41-43
const struct slice_js_value_shape_pair *record_fields_as_ptr(const struct record_fields *self) {
    return self->value.at;
}

// lib.rs:47-53
bool record_fields_equal(const struct record_fields *self, const struct record_fields *other) {
    if (self->value.at == other->value.at)
        return true;
    struct pointer_pair_set seen = {};
    return fields_eq(self->value, other->value, &seen);
}

// lib.rs:110-112
struct slice_js_value_shape_pair_list record_fields_deref(const struct record_fields *self) {
    return self->value;
}

// lib.rs:131-133
struct record_fields record_fields_from_slice_js_value_shape_pair_list(
    struct slice_js_value_shape_pair_list fields) {
    return (struct record_fields){fields};
}

// lib.rs:56-94 (the Rust helper shape_eq, with its memo of equal pairs)
static bool shape_eq(const struct js_value_shape *a, const struct js_value_shape *b,
                     struct pointer_pair_set *seen) {
    if (a->kind != b->kind)
        return false;
    switch (a->kind) {
    case JS_VALUE_SHAPE_NUMBER:
    case JS_VALUE_SHAPE_BOOL:
    case JS_VALUE_SHAPE_STRING:
    case JS_VALUE_SHAPE_UNIT:
        return true;
    case JS_VALUE_SHAPE_OPTION:
    case JS_VALUE_SHAPE_LIST: {
        // Both variants keep their child in the same member.
        if (a->option == b->option)
            return true;
        struct pointer_pair pair = {a->option, b->option};
        if (pointer_pair_set_has(*seen, pair))
            return true;
        bool eq = shape_eq(a->option, b->option, seen);
        if (eq)
            pointer_pair_set_add(seen, pair);
        return eq;
    }
    case JS_VALUE_SHAPE_RECORD: {
        if (a->record.value.at == b->record.value.at)
            return true;
        struct pointer_pair pair = {a->record.value.at, b->record.value.at};
        if (pointer_pair_set_has(*seen, pair))
            return true;
        bool eq = fields_eq(a->record.value, b->record.value, seen);
        if (eq)
            pointer_pair_set_add(seen, pair);
        return eq;
    }
    case JS_VALUE_SHAPE_DEFAULT:
        return default_value_equal(a->default_.second, b->default_.second)
               && shape_eq(a->default_.first, b->default_.first, seen);
    }
    return false;
}

// lib.rs:96-104 (the Rust helper fields_eq)
static bool fields_eq(struct slice_js_value_shape_pair_list a, struct slice_js_value_shape_pair_list b,
                      struct pointer_pair_set *seen) {
    if (a.count != b.count)
        return false;
    for (uint32_t i = 0; i < a.count; i++) {
        if (!slice_equal(a.at[i].first, b.at[i].first) || !shape_eq(&a.at[i].second, &b.at[i].second, seen))
            return false;
    }
    return true;
}

// lib.rs:163-181
bool js_value_shape_equal(const struct js_value_shape *self, const struct js_value_shape *other) {
    struct pointer_pair_set seen = {};
    return shape_eq(self, other, &seen);
}

// lib.rs:199-207
struct plan_shapes plan_shapes_new(const struct plan *plan) {
    return (struct plan_shapes){.plan = plan};
}

// lib.rs:210-213
bool plan_shapes_shape(struct plan_shapes *self, uint32_t ty, struct js_value_shape *out,
                       struct slice *error) {
    struct js_value_shape_shared_size_pair built = {};
    if (!plan_shapes_build(self, ty, 0, &built, error))
        return false;
    *out = js_value_shape_clone(built.first);
    return true;
}

// lib.rs:220-309
bool plan_shapes_build(struct plan_shapes *self, uint32_t ty, size_t depth,
                       struct js_value_shape_shared_size_pair *out, struct slice *error) {
    if (depth > JS_VALUE_MAX_DEPTH) {
        *error = TEXT("a shape nests deeper than 64");
        return false;
    }
    size_t *known = u32_size_map_get(self->max_depth, ty);
    if (known) {
        if (depth + *known > JS_VALUE_MAX_DEPTH) {
            *error = TEXT("a shape nests deeper than 64");
            return false;
        }
        struct js_value_shape *shared = SHARE(*u32_js_value_shape_shared_map_get(self->built, ty));
        *out = (struct js_value_shape_shared_size_pair){shared, *known};
        return true;
    }
    EACH (visiting, self->visiting) {
        if (*visiting == ty) {
            *error = TEXT("a shape nests deeper than 64");
            return false;
        }
    }
    if (ty >= self->plan->types.count) {
        *error = format("no type row {}", ty);
        return false;
    }
    PUSH(&self->visiting, ty);
    struct js_value_shape shape = {};
    size_t sub_depth = 0;
    bool built = plan_shapes_row(self, &self->plan->types.at[ty], depth, &shape, &sub_depth, error);
    POP(&self->visiting);
    if (!built)
        return false;
    struct js_value_shape *shared = BOX(shape);
    self->constructions += 1;
    u32_js_value_shape_shared_map_put(&self->built, ty, SHARE(shared));
    u32_size_map_put(&self->max_depth, ty, sub_depth);
    *out = (struct js_value_shape_shared_size_pair){shared, sub_depth};
    return true;
}

// lib.rs:239-300 (the row match of plan_shapes_build)
static bool plan_shapes_row(struct plan_shapes *self, const struct types_row *row, size_t depth,
                            struct js_value_shape *out, size_t *sub_depth, struct slice *error) {
    const struct plan *plan = self->plan;
    switch (row->kind) {
    case TYPE_KIND_NUMBER:
        *out = (struct js_value_shape){.kind = JS_VALUE_SHAPE_NUMBER};
        *sub_depth = 0;
        return true;
    case TYPE_KIND_BOOL:
        *out = (struct js_value_shape){.kind = JS_VALUE_SHAPE_BOOL};
        *sub_depth = 0;
        return true;
    case TYPE_KIND_STRING:
        *out = (struct js_value_shape){.kind = JS_VALUE_SHAPE_STRING};
        *sub_depth = 0;
        return true;
    case TYPE_KIND_UNIT:
        *out = (struct js_value_shape){.kind = JS_VALUE_SHAPE_UNIT};
        *sub_depth = 0;
        return true;
    case TYPE_KIND_OPTION:
    case TYPE_KIND_LIST: {
        if (!row->elem.some) {
            *error = TEXT("an option or list without an element type");
            return false;
        }
        struct js_value_shape_shared_size_pair inner = {};
        if (!plan_shapes_build(self, row->elem.value, depth + 1, &inner, error))
            return false;
        if (row->kind == TYPE_KIND_OPTION)
            *out = (struct js_value_shape){.kind = JS_VALUE_SHAPE_OPTION, .option = inner.first};
        else
            *out = (struct js_value_shape){.kind = JS_VALUE_SHAPE_LIST, .list = inner.first};
        *sub_depth = inner.second + 1;
        return true;
    }
    case TYPE_KIND_RECORD: {
        size_t start = row->fields.start;
        size_t end = start + row->fields.len;
        if (end > plan->fields.count) {
            *error = TEXT("a record's fields run past the table");
            return false;
        }
        struct slice_js_value_shape_pair_list fields = {};
        size_t max_child_depth = 0;
        for (size_t i = start; i < end; i++) {
            const struct fields_row *f = &plan->fields.at[i];
            struct js_value_shape_shared_size_pair field = {};
            if (!plan_shapes_build(self, f->ty, depth + 1, &field, error))
                return false;
            if (field.second + 1 > max_child_depth)
                max_child_depth = field.second + 1;
            if (f->name.value >= plan->strings.count) {
                *error = TEXT("a record's field name runs past the string table");
                return false;
            }
            struct slice name = plan->strings.at[f->name.value];
            // The field's id is its position in `fields`, which is `start + fields.len()` in the Rust.
            struct js_value_shape shape = {};
            const struct field_defaults_row *declared = plan_default_for(plan, (uint32_t)i);
            if (declared) {
                struct plan_value_option value = plan_default_value(plan, declared);
                if (!value.some) {
                    *error = TEXT("invalid field default");
                    return false;
                }
                struct slice_option number = {};
                if (declared->kind == TYPE_KIND_NUMBER)
                    number = (struct slice_option){true, plan_str(plan, declared->literal)};
                struct default_value literal = {plan_value_to_bytes(&value.value), number};
                struct default_value *boxed = BOX(literal);
                shape =
                    (struct js_value_shape){.kind = JS_VALUE_SHAPE_DEFAULT, .default_ = {field.first, boxed}};
            } else {
                shape = js_value_shape_clone(field.first);
            }
            PUSH(&fields, {name, shape});
        }
        *out = (struct js_value_shape){.kind = JS_VALUE_SHAPE_RECORD,
                                       .record = record_fields_from_slice_js_value_shape_pair_list(fields)};
        *sub_depth = max_child_depth;
        return true;
    }
    }
    UNREACHABLE("type kind");
}

// lib.rs:314-316
bool js_value_shape_from_plan(const struct plan *plan, uint32_t ty, struct js_value_shape *out,
                              struct slice *error) {
    struct plan_shapes shapes = plan_shapes_new(plan);
    return plan_shapes_shape(&shapes, ty, out, error);
}

// lib.rs:335-341
const struct js_value_shape *js_value_shape_without_default(const struct js_value_shape *self) {
    while (self->kind == JS_VALUE_SHAPE_DEFAULT)
        self = self->default_.first;
    return self;
}

// lib.rs:345-347
bool js_value_shape_has_default(const struct js_value_shape *self) {
    return js_value_shape_default_bytes(self).some;
}

// lib.rs:351-353
struct plan_value_option js_value_shape_default_value(const struct js_value_shape *self) {
    struct u8_list_option bytes = js_value_shape_default_bytes(self);
    if (!bytes.some)
        return (struct plan_value_option){};
    struct plan_value value = {};
    struct plan_error error = {};
    if (!plan_value_from_bytes(bytes.value, &value, &error))
        return (struct plan_value_option){};
    return (struct plan_value_option){true, value};
}

// lib.rs:373-379
// Canonical bytes of the validated literal, if any.
static struct u8_list_option js_value_shape_default_bytes(const struct js_value_shape *self) {
    if (self->kind == JS_VALUE_SHAPE_DEFAULT)
        return (struct u8_list_option){true, self->default_.second->bytes};
    return (struct u8_list_option){};
}

// lib.rs:383-385
bool js_value_to_json(const struct plan_value *v, const struct js_value_shape *shape, struct json *out,
                      struct slice *error) {
    struct js_value_json_json encoded = {};
    if (!json_encode(v, shape, &encoded, error))
        return false;
    *out = json_from_js_value_json_json(encoded);
    return true;
}

// lib.rs:388-390
bool js_value_from_json(const struct json *j, const struct js_value_shape *shape, struct plan_value *out,
                        struct slice *error) {
    return js_value_decode_tree_json(j, shape, false, out, error);
}

// lib.rs:395-397
bool js_value_project_json(const struct json *j, const struct js_value_shape *shape, struct plan_value *out,
                           struct slice *error) {
    return js_value_decode_tree_json(j, shape, true, out, error);
}

// lib.rs:399-401
bool js_value_from_lean(const struct js_value_json_json *j, const struct js_value_shape *shape,
                        struct plan_value *out, struct slice *error) {
    return js_value_decode_tree_js_value_json_json(j, shape, false, out, error);
}

// lib.rs:425-434
struct js_value_kind_js_value_json_json js_value_json_json_kind(const struct js_value_json_json *self) {
    switch (self->kind) {
    case JS_VALUE_JSON_JSON_NULL:
        return (struct js_value_kind_js_value_json_json){.kind = JS_VALUE_KIND_JS_VALUE_JSON_JSON_NULL};
    case JS_VALUE_JSON_JSON_BOOL:
        return (struct js_value_kind_js_value_json_json){.kind = JS_VALUE_KIND_JS_VALUE_JSON_JSON_BOOL,
                                                         .bool_ = self->bool_};
    case JS_VALUE_JSON_JSON_NUMBER:
        return (struct js_value_kind_js_value_json_json){.kind = JS_VALUE_KIND_JS_VALUE_JSON_JSON_NUMBER,
                                                         .number = js_value_json_json_as_f64(self)};
    case JS_VALUE_JSON_JSON_STRING:
        return (struct js_value_kind_js_value_json_json){.kind = JS_VALUE_KIND_JS_VALUE_JSON_JSON_STRING,
                                                         .string = self->string};
    case JS_VALUE_JSON_JSON_ARRAY:
        return (struct js_value_kind_js_value_json_json){.kind = JS_VALUE_KIND_JS_VALUE_JSON_JSON_ARRAY,
                                                         .array = self->array};
    case JS_VALUE_JSON_JSON_OBJECT:
        return (struct js_value_kind_js_value_json_json){.kind = JS_VALUE_KIND_JS_VALUE_JSON_JSON_OBJECT};
    }
    UNREACHABLE("json kind");
}

// lib.rs:435-437
const struct js_value_json_json *js_value_json_json_member(const struct js_value_json_json *self,
                                                           struct slice name) {
    return js_value_json_json_get(self, name);
}

// lib.rs:438-440
size_t js_value_json_json_members(const struct js_value_json_json *self) {
    return self->kind == JS_VALUE_JSON_JSON_OBJECT ? object_len(&self->object) : 0;
}

// lib.rs:441-443
struct slice_option js_value_json_json_first_key(const struct js_value_json_json *self,
                                                 bool (*keep)(void *context, struct slice), void *context) {
    if (self->kind != JS_VALUE_JSON_JSON_OBJECT)
        return (struct slice_option){};
    EACH (member, self->object.value) {
        if (!keep(context, member->first))
            return (struct slice_option){true, member->first};
    }
    return (struct slice_option){};
}

// lib.rs:447-456
struct js_value_kind_json json_kind(const struct json *self) {
    switch (self->kind) {
    case JSON_NULL:
        return (struct js_value_kind_json){.kind = JS_VALUE_KIND_JSON_NULL};
    case JSON_BOOL:
        return (struct js_value_kind_json){.kind = JS_VALUE_KIND_JSON_BOOL, .bool_ = self->boolean};
    case JSON_UNSIGNED:
        return (struct js_value_kind_json){.kind = JS_VALUE_KIND_JSON_NUMBER,
                                           .number = {true, (double)self->whole}};
    case JSON_SIGNED:
        return (struct js_value_kind_json){.kind = JS_VALUE_KIND_JSON_NUMBER,
                                           .number = {true, (double)self->negative}};
    case JSON_DOUBLE:
        return (struct js_value_kind_json){.kind = JS_VALUE_KIND_JSON_NUMBER, .number = {true, self->number}};
    case JSON_STRING:
        return (struct js_value_kind_json){.kind = JS_VALUE_KIND_JSON_STRING, .string = self->string};
    case JSON_ARRAY:
        return (struct js_value_kind_json){.kind = JS_VALUE_KIND_JSON_ARRAY, .array = self->array};
    case JSON_OBJECT:
        return (struct js_value_kind_json){.kind = JS_VALUE_KIND_JSON_OBJECT};
    }
    UNREACHABLE("json kind");
}

// lib.rs:457-459
const struct json *json_tree_member(const struct json *self, struct slice name) {
    if (self->kind != JSON_OBJECT)
        return nullptr;
    return slice_json_map_get(self->object, name);
}

// lib.rs:460-462
size_t json_tree_members(const struct json *self) {
    return self->kind == JSON_OBJECT ? self->object.count : 0;
}

// lib.rs:463-465
struct slice_option json_first_key(const struct json *self, bool (*keep)(void *context, struct slice),
                                   void *context) {
    if (self->kind != JSON_OBJECT)
        return (struct slice_option){};
    EACH (member, self->object) {
        if (!keep(context, member->key))
            return (struct slice_option){true, member->key};
    }
    return (struct slice_option){};
}

// lib.rs:468-529
bool js_value_decode_tree_js_value_json_json(const struct js_value_json_json *j,
                                             const struct js_value_shape *shape, bool project,
                                             struct plan_value *out, struct slice *error) {
    shape = js_value_shape_without_default(shape);
    struct js_value_kind_js_value_json_json kind = js_value_json_json_kind(j);
    if (shape->kind == JS_VALUE_SHAPE_NUMBER && kind.kind == JS_VALUE_KIND_JS_VALUE_JSON_JSON_NUMBER) {
        if (!kind.number.some) {
            *error = TEXT("a number out of range");
            return false;
        }
        if (!isfinite(kind.number.value)) {
            *error = TEXT("a non-finite number");
            return false;
        }
        *out = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = kind.number.value};
        return true;
    }
    if (shape->kind == JS_VALUE_SHAPE_BOOL && kind.kind == JS_VALUE_KIND_JS_VALUE_JSON_JSON_BOOL) {
        *out = (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = kind.bool_};
        return true;
    }
    if (shape->kind == JS_VALUE_SHAPE_STRING && kind.kind == JS_VALUE_KIND_JS_VALUE_JSON_JSON_STRING) {
        *out = plan_value_str(kind.string);
        return true;
    }
    if (shape->kind == JS_VALUE_SHAPE_UNIT && kind.kind == JS_VALUE_KIND_JS_VALUE_JSON_JSON_NULL) {
        *out = plan_value_default();
        return true;
    }
    if (shape->kind == JS_VALUE_SHAPE_OPTION && kind.kind == JS_VALUE_KIND_JS_VALUE_JSON_JSON_NULL) {
        *out = PLAN_VALUE_NONE;
        return true;
    }
    if (shape->kind == JS_VALUE_SHAPE_OPTION) {
        struct plan_value inner = {};
        if (!js_value_decode_tree_js_value_json_json(j, shape->option, project, &inner, error))
            return false;
        *out = plan_value_some(inner);
        return true;
    }
    if (shape->kind == JS_VALUE_SHAPE_LIST && kind.kind == JS_VALUE_KIND_JS_VALUE_JSON_JSON_ARRAY) {
        struct plan_value_list values = {};
        EACH (item, kind.array) {
            struct plan_value value = {};
            if (!js_value_decode_tree_js_value_json_json(item, shape->list, project, &value, error))
                return false;
            PUSH(&values, value);
        }
        *out = plan_value_list(values);
        return true;
    }
    if (shape->kind == JS_VALUE_SHAPE_RECORD && kind.kind == JS_VALUE_KIND_JS_VALUE_JSON_JSON_OBJECT) {
        const struct record_fields *fields = &shape->record;
        struct plan_value_list values = {};
        size_t omitted = 0;
        EACH (field, fields->value) {
            struct plan_value value = {};
            struct slice reason = {};
            bool ok = false;
            const struct js_value_json_json *member = js_value_json_json_member(j, field->first);
            if (member) {
                ok =
                    js_value_decode_tree_js_value_json_json(member, &field->second, project, &value, &reason);
            } else if (js_value_shape_has_default(&field->second)) {
                omitted++;
                struct plan_value_option declared = js_value_shape_default_value(&field->second);
                ok = declared.some;
                value = declared.value;
                if (!ok)
                    reason = TEXT("invalid field default");
            } else if (project && field->second.kind == JS_VALUE_SHAPE_OPTION) {
                value = PLAN_VALUE_NONE;
                ok = true;
            } else {
                *error = format("field `{}` is missing", field->first);
                return false;
            }
            if (!ok) {
                *error = format("field `{}`: {}", field->first, reason);
                return false;
            }
            PUSH(&values, value);
        }
        if (!project && js_value_json_json_members(j) != (size_t)fields->value.count - omitted) {
            struct slice_option extra = js_value_json_json_first_key(j, record_has_field, (void *)fields);
            *error = format("field `{}` is not in the shape", extra.some ? extra.value : (struct slice){});
            return false;
        }
        *out = plan_value_record(values);
        return true;
    }
    *error = format("expected {}, got {}", js_value_describe(shape),
                    tree_kind_text((enum js_value_kind_json_kind)kind.kind));
    return false;
}

// lib.rs:468-529
bool js_value_decode_tree_json(const struct json *j, const struct js_value_shape *shape, bool project,
                               struct plan_value *out, struct slice *error) {
    shape = js_value_shape_without_default(shape);
    struct js_value_kind_json kind = json_kind(j);
    if (shape->kind == JS_VALUE_SHAPE_NUMBER && kind.kind == JS_VALUE_KIND_JSON_NUMBER) {
        if (!kind.number.some) {
            *error = TEXT("a number out of range");
            return false;
        }
        if (!isfinite(kind.number.value)) {
            *error = TEXT("a non-finite number");
            return false;
        }
        *out = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = kind.number.value};
        return true;
    }
    if (shape->kind == JS_VALUE_SHAPE_BOOL && kind.kind == JS_VALUE_KIND_JSON_BOOL) {
        *out = (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = kind.bool_};
        return true;
    }
    if (shape->kind == JS_VALUE_SHAPE_STRING && kind.kind == JS_VALUE_KIND_JSON_STRING) {
        *out = plan_value_str(kind.string);
        return true;
    }
    if (shape->kind == JS_VALUE_SHAPE_UNIT && kind.kind == JS_VALUE_KIND_JSON_NULL) {
        *out = plan_value_default();
        return true;
    }
    if (shape->kind == JS_VALUE_SHAPE_OPTION && kind.kind == JS_VALUE_KIND_JSON_NULL) {
        *out = PLAN_VALUE_NONE;
        return true;
    }
    if (shape->kind == JS_VALUE_SHAPE_OPTION) {
        struct plan_value inner = {};
        if (!js_value_decode_tree_json(j, shape->option, project, &inner, error))
            return false;
        *out = plan_value_some(inner);
        return true;
    }
    if (shape->kind == JS_VALUE_SHAPE_LIST && kind.kind == JS_VALUE_KIND_JSON_ARRAY) {
        struct plan_value_list values = {};
        EACH (item, kind.array) {
            struct plan_value value = {};
            if (!js_value_decode_tree_json(item, shape->list, project, &value, error))
                return false;
            PUSH(&values, value);
        }
        *out = plan_value_list(values);
        return true;
    }
    if (shape->kind == JS_VALUE_SHAPE_RECORD && kind.kind == JS_VALUE_KIND_JSON_OBJECT) {
        const struct record_fields *fields = &shape->record;
        struct plan_value_list values = {};
        size_t omitted = 0;
        EACH (field, fields->value) {
            struct plan_value value = {};
            struct slice reason = {};
            bool ok = false;
            const struct json *member = json_tree_member(j, field->first);
            if (member) {
                ok = js_value_decode_tree_json(member, &field->second, project, &value, &reason);
            } else if (js_value_shape_has_default(&field->second)) {
                omitted++;
                struct plan_value_option declared = js_value_shape_default_value(&field->second);
                ok = declared.some;
                value = declared.value;
                if (!ok)
                    reason = TEXT("invalid field default");
            } else if (project && field->second.kind == JS_VALUE_SHAPE_OPTION) {
                value = PLAN_VALUE_NONE;
                ok = true;
            } else {
                *error = format("field `{}` is missing", field->first);
                return false;
            }
            if (!ok) {
                *error = format("field `{}`: {}", field->first, reason);
                return false;
            }
            PUSH(&values, value);
        }
        if (!project && json_tree_members(j) != (size_t)fields->value.count - omitted) {
            struct slice_option extra = json_first_key(j, record_has_field, (void *)fields);
            *error = format("field `{}` is not in the shape", extra.some ? extra.value : (struct slice){});
            return false;
        }
        *out = plan_value_record(values);
        return true;
    }
    *error = format("expected {}, got {}", js_value_describe(shape), tree_kind_text(kind.kind));
    return false;
}

// The `keep` of a record's decode: whether `key` is one of the declared fields.
static bool record_has_field(void *context, struct slice key) {
    const struct record_fields *fields = context;
    EACH (field, fields->value) {
        if (slice_equal(field->first, key))
            return true;
    }
    return false;
}

// The kind as a decode error names it. The lean and serde kinds number their kinds alike.
static struct slice tree_kind_text(enum js_value_kind_json_kind kind) {
    switch (kind) {
    case JS_VALUE_KIND_JSON_NULL:
        return TEXT("null");
    case JS_VALUE_KIND_JSON_BOOL:
        return TEXT("a bool");
    case JS_VALUE_KIND_JSON_NUMBER:
        return TEXT("a number");
    case JS_VALUE_KIND_JSON_STRING:
        return TEXT("a string");
    case JS_VALUE_KIND_JSON_ARRAY:
        return TEXT("an array");
    case JS_VALUE_KIND_JSON_OBJECT:
        return TEXT("an object");
    }
    UNREACHABLE("json kind");
}

// lib.rs:531-543
struct slice js_value_describe(const struct js_value_shape *shape) {
    switch (shape->kind) {
    case JS_VALUE_SHAPE_NUMBER:
        return TEXT("a number");
    case JS_VALUE_SHAPE_BOOL:
        return TEXT("a bool");
    case JS_VALUE_SHAPE_STRING:
        return TEXT("a string");
    case JS_VALUE_SHAPE_UNIT:
        return TEXT("null");
    case JS_VALUE_SHAPE_OPTION:
        return format("null or {}", js_value_describe(shape->option));
    case JS_VALUE_SHAPE_LIST:
        return TEXT("an array");
    case JS_VALUE_SHAPE_RECORD:
        return TEXT("an object");
    case JS_VALUE_SHAPE_DEFAULT:
        return js_value_describe(shape->default_.first);
    }
    UNREACHABLE("shape kind");
}
