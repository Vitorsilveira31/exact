static bool verify_snapshot_preview_bad(const struct type_expr *ty, const struct json *value,
                                        struct slice *error) {
    *error = format("{} does not match {}; supply preview props of the declared shape",
                    json_print(*value), type_expr_text(ty));
    return false;
}

static bool verify_snapshot_preview_number(const struct json *value, double *out) {
    switch (value->kind) {
    case JSON_UNSIGNED:
        *out = (double)value->whole;
        return true;
    case JSON_SIGNED:
        *out = (double)value->negative;
        return true;
    case JSON_DOUBLE:
        *out = value->number;
        return true;
    default:
        return false;
    }
}

static bool verify_snapshot_preview(const struct ast_file *file, const struct type_expr *ty,
                                    const struct json *value, uint32_t depth, struct expr *out,
                                    struct slice *error) {
    if (depth > 64) {
        *error = TEXT("props nest more than 64 levels");
        return false;
    }

    struct syntax_span span = type_expr_span(ty);
    switch (ty->kind) {
    case TYPE_EXPR_NAMED:
        if (slice_is(ty->named.name, "number")) {
            double number;
            if (!verify_snapshot_preview_number(value, &number))
                return verify_snapshot_preview_bad(ty, value, error);
            *out = (struct expr){.kind = EXPR_NUMBER, .number = {.value = number, .span = span}};
            return true;
        }
        if (slice_is(ty->named.name, "string")) {
            if (value->kind != JSON_STRING)
                return verify_snapshot_preview_bad(ty, value, error);
            *out = (struct expr){.kind = EXPR_STR, .str = {.text = value->string, .span = span}};
            return true;
        }
        if (slice_is(ty->named.name, "bool")) {
            if (value->kind != JSON_BOOL)
                return verify_snapshot_preview_bad(ty, value, error);
            *out = (struct expr){.kind = EXPR_BOOL, .bool_ = {.value = value->boolean, .span = span}};
            return true;
        }
        for (uint32_t i = 0; i < file->shapes.count; i++) {
            const struct ast_shape_decl *shape = &file->shapes.at[i];
            if (!slice_equal(shape->name, ty->named.name))
                continue;
            if (value->kind != JSON_OBJECT)
                return verify_snapshot_preview_bad(ty, value, error);
            struct expr_list args = {};
            for (uint32_t j = 0; j < shape->fields.count; j++) {
                const struct ast_field *field = &shape->fields.at[j];
                const struct json *field_value = json_get(value, field->name);
                if (!field_value) {
                    *error = format("missing `{}`; add it to preview", field->name);
                    return false;
                }
                struct expr converted = {};
                if (!verify_snapshot_preview(file, &field->ty, field_value, depth + 1, &converted,
                                             error)) {
                    *error = format("`{}`: {}", field->name, *error);
                    return false;
                }
                PUSH(&args, (struct expr){.kind = EXPR_NAMED_ARG,
                                          .named_arg = {.name = field->name,
                                                        .value = BOX(converted),
                                                        .span = span}});
            }
            if (value->object.count != shape->fields.count)
                return verify_snapshot_preview_bad(ty, value, error);
            *out = (struct expr){.kind = EXPR_CALL,
                                 .call = {.name = ty->named.name, .args = args, .span = span}};
            return true;
        }
        return verify_snapshot_preview_bad(ty, value, error);

    case TYPE_EXPR_ID: {
        struct expr raw = {};
        if (ty->id.carrier == ID_CARRIER_NUMBER) {
            double number;
            if (!verify_snapshot_preview_number(value, &number))
                return verify_snapshot_preview_bad(ty, value, error);
            raw = (struct expr){.kind = EXPR_NUMBER, .number = {.value = number, .span = span}};
        } else {
            if (value->kind != JSON_STRING)
                return verify_snapshot_preview_bad(ty, value, error);
            raw = (struct expr){.kind = EXPR_STR, .str = {.text = value->string, .span = span}};
        }
        *out = (struct expr){.kind = EXPR_PARSE_ID,
                             .parse_id = {.entity = ty->id.entity,
                                          .carrier = ty->id.carrier,
                                          .expr = BOX(raw),
                                          .span = span}};
        return true;
    }

    case TYPE_EXPR_ENUM:
        if (value->kind == JSON_STRING) {
            for (uint32_t i = 0; i < ty->enum_.values.count; i++) {
                if (slice_equal(ty->enum_.values.at[i], value->string)) {
                    *out = (struct expr){.kind = EXPR_STR,
                                         .str = {.text = value->string, .span = span}};
                    return true;
                }
            }
        }
        return verify_snapshot_preview_bad(ty, value, error);

    case TYPE_EXPR_ACTION:
        *error = TEXT("action props cannot be previewed from JSON");
        return false;

    case TYPE_EXPR_LIST:
    case TYPE_EXPR_BOUNDED_LIST: {
        if (value->kind != JSON_ARRAY)
            return verify_snapshot_preview_bad(ty, value, error);
        const struct type_expr *item_type =
            ty->kind == TYPE_EXPR_LIST ? ty->list.item : ty->bounded_list.item;
        if (ty->kind == TYPE_EXPR_BOUNDED_LIST
            && value->array.count > ty->bounded_list.maximum) {
            *error = format("list length {} exceeds the declared maximum {}", value->array.count,
                            ty->bounded_list.maximum);
            return false;
        }
        struct expr_list items = {};
        for (uint32_t i = 0; i < value->array.count; i++) {
            struct expr item = {};
            if (!verify_snapshot_preview(file, item_type, &value->array.at[i], depth + 1, &item,
                                         error))
                return false;
            PUSH(&items, item);
        }
        struct expr list = {.kind = EXPR_LIST, .list = {.items = items, .span = span}};
        *out = (struct expr){.kind = EXPR_TYPED,
                             .typed = {.value = BOX(list), .type = *ty, .span = span}};
        return true;
    }

    case TYPE_EXPR_OPTION: {
        struct expr inner = {};
        if (value->kind == JSON_NULL) {
            inner = (struct expr){.kind = EXPR_NONE, .none = span};
        } else {
            if (!verify_snapshot_preview(file, ty->option.item, value, depth + 1, &inner, error))
                return false;
            inner = (struct expr){.kind = EXPR_SOME,
                                  .some = {.value = BOX(inner), .span = span}};
        }
        *out = (struct expr){.kind = EXPR_TYPED,
                             .typed = {.value = BOX(inner), .type = *ty, .span = span}};
        return true;
    }

    case TYPE_EXPR_INFER:
        *error = TEXT("inferred types cannot be previewed from JSON");
        return false;
    }
    return verify_snapshot_preview_bad(ty, value, error);
}
