static bool verify_snapshot_viewport(const struct ast_file *file, const struct type_expr *ty,
                                     struct slice *error) {
    if (ty->kind != TYPE_EXPR_NAMED) {
        *error = TEXT("`snapshot_viewport` needs a declared shape of the viewport's fields");
        return false;
    }
    const struct ast_shape_decl *shape = verify_snapshot_shape(file, ty->named.name);
    if (!shape) {
        *error = format("`snapshot_viewport` needs a declared shape of the viewport's fields; declare `type {} = {{ width: number, height: number }}`",
                        ty->named.name);
        return false;
    }

    EACH (field, shape->fields) {
        struct slice expected = {};
        if (slice_is(field->name, "segments") || slice_is(field->name, "visualViewport")) {
            bool segments = slice_is(field->name, "segments");
            const struct type_expr *record_type = nullptr;
            if (segments && field->ty.kind == TYPE_EXPR_LIST)
                record_type = field->ty.list.item;
            else if (!segments)
                record_type = &field->ty;
            const struct ast_shape_decl *record =
                record_type && record_type->kind == TYPE_EXPR_NAMED
                    ? verify_snapshot_shape(file, record_type->named.name)
                    : nullptr;
            if (!record) {
                *error = format("`snapshot_viewport.{}` needs {}", field->name,
                                segments ? TEXT("a list of a declared rectangle record") : TEXT("a declared record"));
                return false;
            }
            EACH (part, record->fields) {
                bool allowed = segments ? slice_in(part->name, "x", "y", "width", "height")
                                        : slice_in(part->name, "width", "height", "offsetLeft", "offsetTop", "scale");
                if (!allowed) {
                    *error = format("`snapshot_viewport.{}`: `{}` has a field `{}` the viewport fact does not supply",
                                    field->name, record->name, part->name);
                    return false;
                }
                if (part->ty.kind != TYPE_EXPR_NAMED || !slice_is(part->ty.named.name, "number")) {
                    *error = format("`snapshot_viewport.{}`: `{}.{}` is `number` in the viewport fact; declare it `{}: number`",
                                    field->name, record->name, part->name, part->name);
                    return false;
                }
            }
            continue;
        }

        if (slice_in(field->name, "width", "height", "safeAreaTop", "safeAreaRight", "safeAreaBottom",
                     "safeAreaLeft", "horizontalViewportSegments", "verticalViewportSegments", "keyboardHeight")) {
            expected = TEXT("number");
        } else if (slice_in(field->name, "fullscreen", "prefersReducedMotion", "prefersReducedTransparency",
                            "differentiateWithoutColor", "showBorders", "accessibilityTextSize", "arrangementAvailable")) {
            expected = TEXT("bool");
        } else if (slice_is(field->name, "devicePixelRatio")) {
            if (field->ty.kind == TYPE_EXPR_OPTION
                && field->ty.option.item->kind == TYPE_EXPR_NAMED
                && slice_is(field->ty.option.item->named.name, "number"))
                continue;
            expected = TEXT("option<number>");
        } else if (slice_is(field->name, "anyPointer")) {
            if (field->ty.kind == TYPE_EXPR_LIST && field->ty.list.item->kind == TYPE_EXPR_NAMED
                && slice_is(field->ty.list.item->named.name, "string"))
                continue;
            expected = TEXT("string[]");
        } else if (slice_list_has(VIEWPORT_FIELDS, field->name)) {
            expected = TEXT("string");
        } else {
            *error = format("`snapshot_viewport`: `{}` has a field `{}` the viewport fact does not supply",
                            shape->name, field->name);
            return false;
        }
        if (field->ty.kind != TYPE_EXPR_NAMED || !slice_equal(field->ty.named.name, expected)) {
            *error = format("`snapshot_viewport`: `{}.{}` is `{}` in the viewport fact; declare it `{}: {}`",
                            shape->name, field->name, expected, field->name, expected);
            return false;
        }
    }
    return true;
}
