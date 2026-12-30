// contract/types/src/static_data.rs
#include "types.h"

static bool static_data_validate_one(const struct data_decl *decl, struct types_shapes *shapes,
                                     struct slice_slice_pair_scalar_refinement_ref_map field_refinements,
                                     struct slice_scalar_refinement_ref_map data_refinements,
                                     struct slice_slice_pair_json_val_map defaults, struct type_error *error);
static bool static_data_has_nested_option(const struct types_ty *ty);

// static_data.rs:36-86
bool static_data_declare(const struct ast_file *file, struct types_shapes *shapes, struct type_error *error) {
    struct data_decl_list decls = ast_file_data_decls(file);
    if (!decls.count)
        return true;
    const struct v_next_syntax *vn = ast_file_vnext(file);
    struct scalar_refinement_list refinements = vn ? vn->refinements : (struct scalar_refinement_list){};

    // Index shape-field refinements and top-level data refinements.
    struct slice_slice_pair_scalar_refinement_ref_map field_refinements = {};
    struct slice_scalar_refinement_ref_map data_refinements = {};
    EACH (r, refinements) {
        switch (r->target.kind) {
        case REFINEMENT_TARGET_SHAPE_FIELD:
            slice_slice_pair_scalar_refinement_ref_map_put(
                &field_refinements,
                (struct slice_slice_pair){r->target.shape_field.shape, r->target.shape_field.field}, r);
            break;
        case REFINEMENT_TARGET_DATA:
            slice_scalar_refinement_ref_map_put(&data_refinements, r->target.data.name, r);
            break;
        default:
            break;
        }
    }

    struct slice_slice_pair_json_val_map defaults = {};
    if (vn) {
        EACH (e, vn->field_defaults) {
            const struct field_literal *literal = &e->value.literal;
            struct json_val json = {};
            switch (literal->kind) {
            case FIELD_LITERAL_BOOL:
                json = (struct json_val){.kind = JSON_VAL_BOOL, .bool_ = literal->bool_};
                break;
            case FIELD_LITERAL_NUMBER:
                json = (struct json_val){.kind = JSON_VAL_NUM, .num = literal->number.first};
                break;
            case FIELD_LITERAL_STRING:
                json = (struct json_val){.kind = JSON_VAL_STR, .str = literal->string};
                break;
            case FIELD_LITERAL_NONE:
                json = (struct json_val){.kind = JSON_VAL_NULL};
                break;
            case FIELD_LITERAL_EMPTY_LIST:
                json = (struct json_val){.kind = JSON_VAL_ARR};
                break;
            }
            slice_slice_pair_json_val_map_put(&defaults, e->key, json);
        }
    }

    EACH (decl, decls) {
        TRY(static_data_validate_one(decl, shapes, field_refinements, data_refinements, defaults, error));
    }
    return true;
}

// static_data.rs:88-203
static bool static_data_validate_one(const struct data_decl *decl, struct types_shapes *shapes,
                                     struct slice_slice_pair_scalar_refinement_ref_map field_refinements,
                                     struct slice_scalar_refinement_ref_map data_refinements,
                                     struct slice_slice_pair_json_val_map defaults,
                                     struct type_error *error) {
    if (slice_set_has(shapes->declared, decl->name)
        || slice_slice_types_ty_pair_list_map_has(shapes->map, decl->name)
        || slice_slice_slice_types_ty_pair_list_pair_list_map_has(shapes->tagged_enums, decl->name)
        || slice_types_ty_list_types_ty_pair_map_has(shapes->fns, decl->name)
        || slice_types_ty_u8_list_pair_map_has(shapes->static_data, decl->name))
        return sink_err(
            TEXT("type-duplicate-data"),
            format("`data {}` collides with an existing shape, enum, fn, or data binding", decl->name),
            decl->span, error);

    struct types_ty ty;
    TRY(types_shapes_resolve_value(shapes, &decl->ty, format("data `{}`", decl->name), &ty, error));
    // Explicitly check for nested option in case any path bypassed `bounded`.
    if (static_data_has_nested_option(&ty))
        return sink_err(TEXT("data-nested-option"),
                        format("`data {}` declares nested option `{}`, which is not permitted in static data",
                               decl->name, types_ty_text(&ty)),
                        type_expr_span(&decl->ty), error);

    if (decl->inline_expr.some) {
        struct slice display = format("data {}", decl->name);
        struct inline_eval eval = {shapes, field_refinements, display, 0};
        struct plan_value value;
        TRY(inline_eval_eval(&eval, &decl->inline_expr.value, &ty, TEXT(""), &value, error));
        const struct scalar_refinement **r =
            slice_scalar_refinement_ref_map_get(data_refinements, decl->name);
        if (r)
            TRY(static_data_check_refinement_value(&value, &(*r)->kind, TEXT(""), display, decl->span,
                                                   error));
        slice_types_ty_u8_list_pair_map_put(&shapes->static_data, decl->name,
                                            (struct types_ty_u8_list_pair){ty, plan_value_to_bytes(&value)});
        return true;
    }

    if (!decl->loaded.some)
        return sink_err(
            TEXT("data-unresolved-path"),
            format("`data {} from \"{}\"` has no loaded file contents: compile by file path (`compile_path`)",
                   decl->name, decl->path),
            decl->path_span, error);

    const struct loaded_data_file *loaded = &decl->loaded.value;
    struct slice display = loaded->display_path;
    struct plan_value value;
    switch (loaded->format) {
    case STATIC_DATA_FORMAT_TEXT: {
        if (ty.kind != TYPES_TY_STRING)
            return sink_err(
                TEXT("data-text-type"),
                format("`data {}` from `{}` is a text/Markdown file and must have type `string`, not `{}`",
                       decl->name, display, types_ty_text(&ty)),
                type_expr_span(&decl->ty), error);
        if (loaded->text.length > STATIC_DATA_MAX_STRING_BYTES)
            return sink_err(TEXT("data-file-too-large"),
                            format("`data {}` from `{}` exceeds the maximum string length ({} bytes)",
                                   decl->name, display, STATIC_DATA_MAX_STRING_BYTES),
                            decl->path_span, error);
        value = plan_value_str(loaded->text);
        const struct scalar_refinement **r =
            slice_scalar_refinement_ref_map_get(data_refinements, decl->name);
        if (r)
            TRY(static_data_check_refinement_value(&value, &(*r)->kind, TEXT(""), display, decl->span,
                                                   error));
        break;
    }
    case STATIC_DATA_FORMAT_JSON: {
        struct json_parser parser = json_parser_new(loaded->text, display, decl->path_span);
        struct json_val parsed;
        TRY(json_parser_parse_root(&parser, &parsed, error));
        struct static_data_validator validator = {defaults, shapes,     field_refinements,
                                                  display,  decl->span, 0};
        TRY(static_data_validator_validate(&validator, &parsed, &ty, TEXT(""), &value, error));
        const struct scalar_refinement **r =
            slice_scalar_refinement_ref_map_get(data_refinements, decl->name);
        if (r)
            TRY(static_data_check_refinement_value(&value, &(*r)->kind, TEXT(""), display, decl->span,
                                                   error));
        break;
    }
    }

    slice_types_ty_u8_list_pair_map_put(&shapes->static_data, decl->name,
                                        (struct types_ty_u8_list_pair){ty, plan_value_to_bytes(&value)});
    return true;
}

// static_data.rs:205-211
static bool static_data_has_nested_option(const struct types_ty *ty) {
    switch (ty->kind) {
    case TYPES_TY_OPTION:
        return ty->option->kind == TYPES_TY_OPTION || static_data_has_nested_option(ty->option);
    case TYPES_TY_LIST:
        return static_data_has_nested_option(ty->list);
    case TYPES_TY_BOUNDED_LIST:
        return static_data_has_nested_option(ty->bounded_list.item);
    default:
        return false;
    }
}

// static_data.rs:223-237
bool static_data_validator_bump(struct static_data_validator *self, struct slice ptr,
                                struct type_error *error) {
    self->nodes += 1;
    if (self->nodes > STATIC_DATA_MAX_VALUE_NODES)
        return sink_err(TEXT("data-too-large"),
                        format("`{}` at `{}`: static data exceeds the maximum node count ({})", self->display,
                               static_data_shown_ptr(ptr), STATIC_DATA_MAX_VALUE_NODES),
                        self->span, error);
    return true;
}

// static_data.rs:239-331
bool static_data_validator_validate(struct static_data_validator *self, const struct json_val *json,
                                    const struct types_ty *ty, struct slice ptr, struct plan_value *out,
                                    struct type_error *error) {
    TRY(static_data_validator_bump(self, ptr, error));
    switch (ty->kind) {
    case TYPES_TY_NUMBER:
        if (json->kind == JSON_VAL_NUM && isfinite(json->num)) {
            *out = (struct plan_value){PLAN_VALUE_NUMBER, .number = json->num};
            return true;
        }
        return static_data_validator_mismatch(self, ptr, TEXT("number"), json, out, error);
    case TYPES_TY_STRING:
        if (json->kind != JSON_VAL_STR)
            return static_data_validator_mismatch(self, ptr, TEXT("string"), json, out, error);
        if (json->str.length > STATIC_DATA_MAX_STRING_BYTES)
            return sink_err(TEXT("data-too-large"),
                            format("`{}` at `{}`: string exceeds maximum length ({} bytes)", self->display,
                                   static_data_shown_ptr(ptr), STATIC_DATA_MAX_STRING_BYTES),
                            self->span, error);
        *out = plan_value_str(json->str);
        return true;
    case TYPES_TY_BOOL:
        if (json->kind != JSON_VAL_BOOL)
            return static_data_validator_mismatch(self, ptr, TEXT("bool"), json, out, error);
        *out = (struct plan_value){PLAN_VALUE_BOOL, .bool_ = json->bool_};
        return true;
    case TYPES_TY_UNIT:
        if (json->kind != JSON_VAL_NULL)
            return static_data_validator_mismatch(self, ptr, TEXT("unit (null)"), json, out, error);
        *out = (struct plan_value){PLAN_VALUE_UNIT};
        return true;
    case TYPES_TY_ENUM:
        if (json->kind != JSON_VAL_STR)
            return static_data_validator_mismatch(self, ptr, TEXT("enum string"), json, out, error);
        if (slice_list_has(ty->enum_, json->str)) {
            *out = plan_value_str(json->str);
            return true;
        }
        struct slice_list choices = {};
        EACH (a, ty->enum_)
            PUSH(&choices, format("\"{}\"", *a));
        return sink_err(TEXT("data-enum-value"),
                        format("`{}` at `{}`: invalid enum value \"{}\"; expected one of {}", self->display,
                               static_data_shown_ptr(ptr), json->str, slice_join(choices, TEXT(", "))),
                        self->span, error);
    case TYPES_TY_ID:
        if (ty->id.carrier == ID_CARRIER_STRING) {
            if (json->kind == JSON_VAL_STR) {
                *out = plan_value_str(json->str);
                return true;
            }
            return static_data_validator_mismatch(self, ptr, TEXT("string Id"), json, out, error);
        }
        if (json->kind == JSON_VAL_NUM && isfinite(json->num)) {
            *out = (struct plan_value){PLAN_VALUE_NUMBER, .number = json->num};
            return true;
        }
        return static_data_validator_mismatch(self, ptr, TEXT("number Id"), json, out, error);
    case TYPES_TY_OPTION:
        if (ty->option->kind == TYPES_TY_OPTION)
            return sink_err(TEXT("data-nested-option"),
                            format("`{}` at `{}`: nested option `{}` is not permitted", self->display,
                                   static_data_shown_ptr(ptr), types_ty_text(ty)),
                            self->span, error);
        if (json->kind == JSON_VAL_NULL) {
            *out = PLAN_VALUE_NONE;
            return true;
        }
        struct plan_value inner;
        TRY(static_data_validator_validate(self, json, ty->option, ptr, &inner, error));
        *out = plan_value_some(inner);
        return true;
    case TYPES_TY_LIST:
        return static_data_validator_validate_list(self, json, ty->list, (struct u32_option){}, ptr, out,
                                                   error);
    case TYPES_TY_BOUNDED_LIST:
        return static_data_validator_validate_list(self, json, ty->bounded_list.item,
                                                   (struct u32_option){true, ty->bounded_list.maximum}, ptr,
                                                   out, error);
    case TYPES_TY_RECORD:
        return static_data_validator_validate_record(self, json, ty->record, ptr, out, error);
    case TYPES_TY_TAGGED_ENUM:
        return static_data_validator_validate_tagged_enum(self, json, ty->tagged_enum, ptr, out, error);
    case TYPES_TY_ACTION:
    case TYPES_TY_UNKNOWN:
        return sink_err(TEXT("data-unsupported-type"),
                        format("`{}` at `{}`: type `{}` cannot be loaded from static data", self->display,
                               static_data_shown_ptr(ptr), types_ty_text(ty)),
                        self->span, error);
    }
    UNREACHABLE("static_data_validator_validate: unknown type kind");
}

// static_data.rs:333-363
bool static_data_validator_validate_list(struct static_data_validator *self, const struct json_val *json,
                                         const struct types_ty *elem, struct u32_option max, struct slice ptr,
                                         struct plan_value *out, struct type_error *error) {
    if (json->kind != JSON_VAL_ARR)
        return static_data_validator_mismatch(self, ptr, TEXT("array"), json, out, error);
    if (max.some && json->arr.count > max.value)
        return sink_err(TEXT("data-list-maximum"),
                        format("`{}` at `{}`: array has {} items, exceeding maximum `{}`", self->display,
                               static_data_shown_ptr(ptr), json->arr.count, max.value),
                        self->span, error);
    struct plan_value_list items = {};
    for (uint32_t i = 0; i < json->arr.count; i++) {
        struct slice child_ptr = format("{}/{}", ptr, i);
        struct plan_value item;
        TRY(static_data_validator_validate(self, &json->arr.at[i], elem, child_ptr, &item, error));
        PUSH(&items, item);
    }
    *out = plan_value_list(items);
    return true;
}
