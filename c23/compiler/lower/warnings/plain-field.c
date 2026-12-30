// contract/lower/src/warnings/plain_field.rs
#include "../lower.h"

static const struct slice ARRANGED_1[] = {TEXT("position"), TEXT("opacity"), TEXT("display"),
                                          TEXT("visibility"), TEXT("hatch")};
static const struct slice_list ARRANGED = {(void *)ARRANGED_1, 5, 0};

static bool plain_field_starts_empty(struct ast_attr_list attrs, const struct ast_component *root);
static bool plain_field_shows_box(struct ast_attr_list attrs, const struct lower_control_roles_rows *rows,
                                  struct plain_field_around around);
static bool plain_field_fills_page(struct ast_attr_list attrs, const struct lower_control_roles_rows *rows,
                                   struct plain_field_around around);

// plain_field.rs:26-33
void plain_field_check(const struct ast_component *root, struct style_decl_list styles,
                       struct lower_error_list *out) {
    struct plain_field_around around = {true, false, false};
    plain_field_walk(root->view, around, (struct ast_component_ref_style_decl_list_pair){root, styles}, out);
}

// plain_field.rs:35-73
void plain_field_walk(struct ast_node_list nodes, struct plain_field_around around,
                      struct ast_component_ref_style_decl_list_pair app, struct lower_error_list *out) {
    for (uint32_t i = 0; i < nodes.count; i++) {
        const struct ast_node *node = &nodes.at[i];
        if (node->kind != AST_NODE_ELEMENT) {
            EACH (list, ast_node_child_lists(node))
                plain_field_walk(*list, around, app, out);
            continue;
        }
        if (around.boxed || (i + 1 < nodes.count && plain_field_line(&nodes.at[i + 1], app.second))
            || (i > 0 && plain_field_line(&nodes.at[i - 1], app.second)))
            continue;
        struct lower_control_roles_rows rows = lower_control_roles_rows_of(node->element.attrs, app.second);
        if (fields_field(node->element.tag, node->element.attrs)) {
            if (plain_field_blank(node->element.attrs, &rows, app.first))
                PUSH(out, plain_field_warning(node->element.tag, node->element.attrs, node->element.span));
            continue;
        }
        struct plain_field_around inside = {
            .root = false,
            .row = slice_is(node->element.tag, "row"),
            .boxed = plain_field_shows_box(node->element.attrs, &rows, around),
        };
        plain_field_walk(node->element.children, inside, app, out);
    }
}

// plain_field.rs:76-79
bool plain_field_line(const struct ast_node *node, struct style_decl_list styles) {
    if (node->kind != AST_NODE_ELEMENT)
        return false;
    if (slice_is(node->element.tag, "hr"))
        return true;
    if (node->element.children.count)
        return false;
    struct lower_control_roles_rows rows = lower_control_roles_rows_of(node->element.attrs, styles);
    EACH (a, lower_control_roles_rows_all(&rows))
        if (plain_field_paints(*a))
            return true;
    return false;
}

// plain_field.rs:81-91
bool plain_field_blank(struct ast_attr_list attrs, const struct lower_control_roles_rows *rows,
                       const struct ast_component *root) {
    struct slice_option placeholder = warnings_literal(attrs, TEXT("placeholder"));
    bool unlabelled =
        !warnings_has(attrs, TEXT("placeholder")) || (placeholder.some && !placeholder.value.length);
    // UIKit draws a search field's own rounded box.
    bool search =
        warnings_has(attrs, TEXT("type"))
        && (warnings_computed(attrs, TEXT("type")) || plain_field_is(attrs, TEXT("type"), TEXT("search")));
    if (!unlabelled || search)
        return false;
    EACH (a, lower_control_roles_rows_all(rows))
        if (plain_field_paints(*a) || slice_list_has(ARRANGED, (*a)->name))
            return false;
    return plain_field_starts_empty(attrs, root);
}

// plain_field.rs:93-95
bool plain_field_is(struct ast_attr_list attrs, struct slice name, struct slice value) {
    struct slice_option text = warnings_literal(attrs, name);
    return text.some && slice_equal_ignore_case(text.value, value);
}

// Whether an attribute binds the action `name`: its value is the action itself or a call of it.
static bool plain_field_binds(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if ((a->value.kind == EXPR_IDENT && slice_equal(a->value.ident.name, name))
            || (a->value.kind == EXPR_CALL && slice_equal(a->value.call.name, name)))
            return true;
    return false;
}

// plain_field.rs:99-121
// Whether the field has no text until someone types in it: no `value`, or a state that starts as
// `""` and that only this field's own handlers fill.
static bool plain_field_starts_empty(struct ast_attr_list attrs, const struct ast_component *root) {
    const struct ast_attr *value = NULL;
    EACH_BACK (a, attrs)
        if (slice_is(a->name, "value")) {
            value = a;
            break;
        }
    if (!value)
        return true;
    if (value->value.kind == EXPR_STR)
        return !value->value.str.text.length;
    if (value->value.kind != EXPR_IDENT)
        return false;
    struct slice state = value->value.ident.name;
    bool starts_empty = false;
    EACH (s, root->states)
        if (slice_equal(s->name, state) && s->expr.kind == EXPR_STR && !s->expr.str.text.length)
            starts_empty = true;
    if (!starts_empty || ast_component_persists(root, state))
        return false;
    EACH (action, root->actions)
        if (!plain_field_binds(attrs, action->name) && plain_field_fills(action->body, state))
            return false;
    return true;
}

// plain_field.rs:124-137
bool plain_field_fills(struct stmt_list body, struct slice state) {
    EACH (stmt, body) {
        switch (stmt->kind) {
        case STMT_ASSIGN:
            if (slice_equal(stmt->assign.target, state)
                && !(stmt->assign.expr.kind == EXPR_STR && !stmt->assign.expr.str.text.length))
                return true;
            break;
        case STMT_IF:
            if (plain_field_fills(stmt->if_.then, state) || plain_field_fills(stmt->if_.otherwise, state))
                return true;
            break;
        case STMT_MATCH:
            if (plain_field_fills(stmt->match.some.second, state)
                || plain_field_fills(stmt->match.none, state))
                return true;
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, stmt->match_arms.arms)
                if (plain_field_fills(arm->body, state))
                    return true;
            break;
        case STMT_CALL:
            if (plain_field_fills(stmt->call.body, state))
                return true;
            break;
        default:
            break;
        }
    }
    return false;
}

// plain_field.rs:141-164
bool plain_field_paints(const struct ast_attr *a) {
    bool border = slice_starts(a->name, TEXT("border")) && !slice_ends(a->name, TEXT("-width"))
                  && !slice_ends(a->name, TEXT("-color")) && !slice_ends(a->name, TEXT("-radius"));
    if (!border
        && !slice_in(a->name, "background-color", "background-image", "backgroundMaterial", "box-shadow"))
        return false;
    if (a->value.kind != EXPR_STR)
        return true;
    struct slice_list words = slice_split_ascii_whitespace(slice_ascii_lower(a->value.str.text));
    EACH (word, words)
        if (slice_in(*word, "none", "hidden", "transparent") || (border && slice_in(*word, "0", "0px")))
            return false;
    return true;
}

// plain_field.rs:168-178
// Whether an element around a field shows where the field is: a card, a bar, a grouped list, an
// alert, or a view a hatch styles. A page's background does not.
static bool plain_field_shows_box(struct ast_attr_list attrs, const struct lower_control_roles_rows *rows,
                                  struct plain_field_around around) {
    bool native =
        warnings_has(attrs, TEXT("hatch"))
        || (warnings_has(attrs, TEXT("listStyle")) && !plain_field_is(attrs, TEXT("listStyle"), TEXT("none")))
        || plain_field_is(attrs, TEXT("role"), TEXT("alertdialog"))
        || warnings_has(attrs, TEXT("toolbarPlacement"));
    bool painted = false;
    bool background_only = true;
    EACH (a, lower_control_roles_rows_all(rows))
        if (plain_field_paints(*a)) {
            painted = true;
            if (!slice_starts((*a)->name, TEXT("background-")))
                background_only = false;
        }
    return native || (painted && !(background_only && plain_field_fills_page(attrs, rows, around)));
}

// plain_field.rs:180-191
static bool plain_field_fills_page(struct ast_attr_list attrs, const struct lower_control_roles_rows *rows,
                                   struct plain_field_around around) {
    if (around.root || warnings_has(attrs, TEXT("navigationKey")))
        return true;
    EACH (a, lower_control_roles_rows_all(rows)) {
        const struct slice name = (*a)->name;
        if (slice_in(name, "flex", "flex-grow") && !around.row)
            return true;
        if (slice_is(name, "inset"))
            return true;
        if (slice_in(name, "height", "min-height") && (*a)->value.kind == EXPR_STR
            && slice_starts((*a)->value.str.text, TEXT("100")))
            return true;
    }
    return false;
}

// plain_field.rs:193-206
struct lower_error plain_field_warning(struct slice tag, struct ast_attr_list attrs,
                                       struct syntax_span span) {
    struct slice_option name = warnings_literal(attrs, TEXT("aria-label"));
    if (name.some && !name.value.length)
        name.some = false;
    struct slice field = name.some ? format("the `{}` \"{}\"", tag, name.value) : format("this `{}`", tag);
    struct slice placeholder = name.some ? slice_replace(name.value, TEXT("\""), TEXT("\\\"")) : TEXT("Name");
    return (struct lower_error){
        .id = TEXT("lower-field-invisible"),
        .message =
            format("on iOS, nothing shows where {} is until it has focus or text: UIKit draws no border, "
                   "background or label for a plain text field. Add `placeholder=\"{}\"`, or draw its box "
                   "with a background, border or shadow",
                   field, placeholder),
        .span = span,
    };
}
