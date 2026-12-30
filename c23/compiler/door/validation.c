// modules/door/src/validation.rs
#include "door.h"

static bool validation_validate_json_value_at(const struct module_schema *schema,
                                              const struct schema_index *index, struct field_path field,
                                              const struct type_ref *ty, const struct json *val,
                                              struct door_error *error);

// Writes an `InvalidArgument` error for `field` and gives false.
static bool validation_invalid(struct door_error *error, struct field_path field, struct slice reason) {
    *error = (struct door_error){.kind = DOOR_ERROR_INVALID_ARGUMENT,
                                 .invalid_argument = {field_path_text(field), reason}};
    return false;
}

// Whether a typed buffer of the call is given for the argument `name`.
static bool validation_has_bytes(struct slice_u8_list_pair_list bytes, struct slice name) {
    EACH (pair, bytes) {
        if (slice_equal(pair->first, name))
            return true;
    }
    return false;
}

// validation.rs:5-33
bool validation_validate_operation_args(const struct module_schema *schema, const struct schema_index *index,
                                        const struct operation_decl *op, struct slice_json_map args,
                                        struct slice_u8_list_pair_list bytes, struct door_error *error) {
    TRY(bytes_validate_byte_args(op, args, bytes, error));
    EACH (field, op->args) {
        if (validation_has_bytes(bytes, field->name))
            continue;
        struct json *val = slice_json_map_get(args, field->name);
        if (!val) {
            if (field->optional)
                continue;
            *error =
                (struct door_error){.kind = DOOR_ERROR_INVALID_ARGUMENT,
                                    .invalid_argument = {field->name, TEXT("missing required argument")}};
            return false;
        }
        if (val->kind == JSON_NULL && field->optional)
            continue;
        TRY(validation_validate_json_value_with_index(schema, index, field->name, &field->ty, val, error));
    }
    return true;
}

// validation.rs:42-47
void field_path_put(struct builder *b, struct field_path self) {
    if (self.kind == FIELD_PATH_ROOT) {
        put(b, self.root);
        return;
    }
    field_path_put(b, *self.nested.first);
    put(b, TEXT("."));
    put(b, self.nested.second);
}

// validation.rs:60-68
bool validation_validate_json_value_with_index(const struct module_schema *schema,
                                               const struct schema_index *index, struct slice field,
                                               const struct type_ref *ty, const struct json *val,
                                               struct door_error *error) {
    struct field_path root = {.kind = FIELD_PATH_ROOT, .root = field};
    return validation_validate_json_value_at(schema, index, root, ty, val, error);
}

// validation.rs:70-260
static bool validation_validate_json_value_at(const struct module_schema *schema,
                                              const struct schema_index *index, struct field_path field,
                                              const struct type_ref *ty, const struct json *val,
                                              struct door_error *error) {
    switch (ty->kind) {
    case TYPE_REF_UNIT:
        return true;
    case TYPE_REF_BOOL: {
        bool b;
        if (!json_is_bool(val, &b))
            return validation_invalid(error, field, TEXT("expected bool"));
        return true;
    }
    case TYPE_REF_INT: {
        int64_t n;
        if (!json_is_i64(val, &n))
            return validation_invalid(error, field, TEXT("expected integer"));
        if (ty->int_.min.some && n < ty->int_.min.value)
            return validation_invalid(error, field, format("{} is below minimum {}", n, ty->int_.min.value));
        if (ty->int_.max.some && n > ty->int_.max.value)
            return validation_invalid(error, field, format("{} is above maximum {}", n, ty->int_.max.value));
        return true;
    }
    case TYPE_REF_FLOAT: {
        double n;
        if (!json_is_f64(val, &n))
            return validation_invalid(error, field, TEXT("expected finite number"));
        if (!isfinite(n))
            return validation_invalid(error, field, TEXT("must be finite"));
        if (ty->float_.min.some && n < ty->float_.min.value)
            return validation_invalid(error, field,
                                      format("{} is below minimum {}", n, ty->float_.min.value));
        if (ty->float_.max.some && n > ty->float_.max.value)
            return validation_invalid(error, field,
                                      format("{} is above maximum {}", n, ty->float_.max.value));
        return true;
    }
    case TYPE_REF_ID: {
        struct slice text = {};
        if (!json_is_text(val, &text))
            return validation_invalid(error, field, TEXT("expected string identifier"));
        return true;
    }
    case TYPE_REF_STRING: {
        struct slice s = {};
        if (!json_is_text(val, &s))
            return validation_invalid(error, field, TEXT("expected string"));
        if (ty->string.max_bytes.some && s.length > ty->string.max_bytes.value)
            return validation_invalid(
                error, field,
                format("string length {} exceeds max_bytes {}", s.length, ty->string.max_bytes.value));
        return true;
    }
    case TYPE_REF_OPTION:
        if (val->kind == JSON_NULL)
            return true;
        return validation_validate_json_value_at(schema, index, field, ty->option.inner, val, error);
    case TYPE_REF_LIST: {
        struct json_list *arr = json_is_array(val);
        if (!arr)
            return validation_invalid(error, field, TEXT("expected list"));
        if (ty->list.max_len.some && arr->count > ty->list.max_len.value)
            return validation_invalid(
                error, field,
                format("list length {} exceeds max_len {}", arr->count, ty->list.max_len.value));
        EACH (elem, *arr) {
            TRY(validation_validate_json_value_at(schema, index, field, ty->list.item, elem, error));
        }
        return true;
    }
    case TYPE_REF_NAMED: {
        struct slice name = ty->named.name;
        const struct modules_enum_decl *enum_decl = nullptr;
        if (index) {
            size_t *i = slice_size_map_get(index->enums, name);
            if (i)
                enum_decl = &schema->enums.at[*i];
        } else {
            EACH (e, schema->enums) {
                if (slice_equal(e->name, name)) {
                    enum_decl = e;
                    break;
                }
            }
        }
        if (enum_decl) {
            struct slice s = {};
            if (!json_is_text(val, &s))
                return validation_invalid(error, field, format("expected enum {} string", name));
            if (!slice_list_has(enum_decl->members, s))
                return validation_invalid(error, field, format("{:?} is not a member of enum {}", s, name));
            return true;
        }
        const struct modules_shape_decl *shape_decl = nullptr;
        if (index) {
            size_t *i = slice_size_map_get(index->shapes, name);
            if (i)
                shape_decl = &schema->shapes.at[*i];
        } else {
            EACH (s, schema->shapes) {
                if (slice_equal(s->name, name)) {
                    shape_decl = s;
                    break;
                }
            }
        }
        if (shape_decl) {
            const struct slice_json_map *obj = json_is_object(val);
            if (!obj)
                return validation_invalid(error, field, format("expected object for shape {}", name));
            EACH (f, shape_decl->fields) {
                struct field_path nested = {.kind = FIELD_PATH_NESTED,
                                            .nested = {.first = &field, .second = f->name}};
                struct json *v = slice_json_map_get(*obj, f->name);
                if (v && !(v->kind == JSON_NULL && f->optional)) {
                    TRY(validation_validate_json_value_at(schema, index, nested, &f->ty, v, error));
                } else if (!v && !f->optional) {
                    return validation_invalid(error, nested, TEXT("missing required field"));
                }
            }
            return true;
        }
        return true;
    }
    case TYPE_REF_BYTES: {
        struct json_list *arr = json_is_array(val);
        if (!arr)
            return validation_invalid(error, field, TEXT("expected byte array"));
        if (ty->bytes.max_bytes.some && arr->count > ty->bytes.max_bytes.value)
            return validation_invalid(
                error, field,
                format("byte length {} exceeds max_bytes {}", arr->count, ty->bytes.max_bytes.value));
        return true;
    }
    case TYPE_REF_HANDLE: {
        uint64_t id;
        if (!json_is_u64(val, &id))
            return validation_invalid(error, field, TEXT("expected handle id"));
        return true;
    }
    }
    UNREACHABLE("type_ref kind");
}
