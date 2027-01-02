static void verify_snapshot_literal_fonts(const struct expr *expr, struct slice_set *fonts) {
    switch (expr->kind) {
    case EXPR_STR:
        EACH (part, slice_split(expr->str.text, TEXT(",")))
            slice_set_add(fonts, slice_trim_of(slice_trim(*part), TEXT("\"'")));
        break;
    case EXPR_TERNARY:
        verify_snapshot_literal_fonts(expr->ternary.yes, fonts);
        verify_snapshot_literal_fonts(expr->ternary.no, fonts);
        break;
    case EXPR_MATCH:
        verify_snapshot_literal_fonts(expr->match.some, fonts);
        verify_snapshot_literal_fonts(expr->match.none, fonts);
        break;
    case EXPR_LET:
        verify_snapshot_literal_fonts(expr->let.body, fonts);
        break;
    default:
        break;
    }
}

static bool verify_snapshot_styles(struct ast_file *file, struct slice *error) {
    struct slice_set styles = {}, fonts = {};
    EACH (component, file->components)
        EACH (node, ast_node_walk(component->view))
            if ((*node)->kind == AST_NODE_ELEMENT)
                EACH (attr, (*node)->element.attrs)
                    if (slice_is(attr->name, "class")) {
                        struct slice_option_list alternatives = {};
                        struct class_error class_error = {};
                        if (!class_alternatives(&attr->value, &alternatives, &class_error)) {
                            *error = format("`class=`: {}", class_error_message(class_error));
                            return false;
                        }
                        EACH (alternative, alternatives)
                            if (alternative->some)
                                slice_set_add(&styles, alternative->value);
                    }

    uint32_t before;
    do {
        before = styles.count;
        EACH (style, file->styles)
            if (slice_set_has(styles, style->name) && style->base.some)
                slice_set_add(&styles, style->base.value);
    } while (before != styles.count);
    RETAIN(style, &file->styles, slice_set_has(styles, style->name));

    EACH (component, file->components)
        EACH (node, ast_node_walk(component->view))
            if ((*node)->kind == AST_NODE_ELEMENT)
                EACH (attr, (*node)->element.attrs)
                    if (slice_is(attr->name, "font-family"))
                        verify_snapshot_literal_fonts(&attr->value, &fonts);
    EACH (style, file->styles)
        EACH (attr, style->attrs)
            if (slice_is(attr->name, "font-family"))
                verify_snapshot_literal_fonts(&attr->value, &fonts);
    RETAIN(font, &file->fonts, slice_set_has(fonts, font->name));
    return true;
}
