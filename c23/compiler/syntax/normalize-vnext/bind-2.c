// contract/syntax/src/normalize_vnext/bind.rs
#include "../syntax.h"

#define LIST_PRESS TEXT("@__list_press")

static bool bind_bindings_list_row(struct bind_bindings *self, const struct ast_attr *bind,
                                   struct ast_node_list *children, struct syntax_error *error);
static bool bind_refuse_explicit_pair(struct slice tag, struct ast_attr_list attrs, struct syntax_span span,
                                      struct syntax_error *error);
static bool bind_control_pair(struct slice tag, struct ast_attr_list attrs, struct syntax_span span,
                              struct slice_slice_slice_option_triple *out, struct syntax_error *error);

// The first attribute named `name` from index `from`, or none.
static struct size_option bind_position(struct ast_attr_list attrs, size_t from, struct slice name) {
    for (size_t i = from; i < attrs.count; i++)
        if (slice_equal(attrs.at[i].name, name))
            return (struct size_option){true, i};
    return (struct size_option){};
}

static bool bind_has_attr(struct ast_attr_list attrs, struct slice name) {
    EACH (attr, attrs)
        if (slice_equal(attr->name, name))
            return true;
    return false;
}

static struct ast_attr bind_list_attr(struct slice name, struct expr value, struct syntax_span span) {
    return (struct ast_attr){name, value, span, true};
}

// bind.rs:305-349
// The lowering turns the list's `bind` into its `change` action. Here each row gets the
// attributes that expose its selection.
static bool bind_bindings_list_row(struct bind_bindings *self, const struct ast_attr *bind,
                                   struct ast_node_list *children, struct syntax_error *error) {
    struct syntax_span span = bind->span;
    if (bind->value.kind != EXPR_IDENT || !slice_expr_ref_map_has(self->states, bind->value.ident.name)) {
        *error = bind_error(span, TEXT("List `bind` needs a state of this component. A field of that state "
                                       "cannot hold the selection"));
        return false;
    }
    struct ast_attr_list *row = nullptr;
    if (children->count == 1 && children->at[0].kind == AST_NODE_EACH) {
        struct ast_node_list *body = &children->at[0].each.body;
        if (body->count == 1 && body->at[0].kind == AST_NODE_ELEMENT)
            row = &body->at[0].element.attrs;
    }
    if (!row) {
        *error = bind_error(span, TEXT("List `bind` needs one keyed loop with one row element."));
        return false;
    }
    EACH (attr, *row)
        if (slice_is(attr->name, "aria-selected")) {
            *error = bind_error(attr->span, TEXT("List `bind` supplies the row's `aria-selected`. "
                                                 "Remove the explicit attribute."));
            return false;
        }
    // Reserve the accessibility column. Core fills it from the ordered key index.
    PUSH(row, bind_list_attr(TEXT("aria-selected"), (struct expr){EXPR_BOOL, .bool_ = {false, span}}, span));
    if (!bind_has_attr(*row, TEXT("role")))
        PUSH(row, bind_list_attr(TEXT("role"), (struct expr){EXPR_STR, .str = {TEXT("option"), span}}, span));
    // A row without a navigation handler still needs a press target. Its empty
    // action is shared. The list intercepts the press while selection is active.
    if (!bind_has_attr(*row, TEXT("press"))) {
        if (!self->list_press.some)
            self->list_press = (struct syntax_span_option){true, span};
        PUSH(row,
             bind_list_attr(TEXT("press"), (struct expr){EXPR_IDENT, .ident = {LIST_PRESS, span}}, span));
    }
    return true;
}

// bind.rs:351-363
bool bind_bindings_scoped(struct bind_bindings *self, struct slice_list names, struct ast_node_list *body,
                          struct syntax_error *error) {
    struct slice_expr_ref_pair_list hidden = {};
    EACH (name, names) {
        const struct expr *value;
        if (slice_expr_ref_map_remove(&self->states, *name, &value))
            PUSH(&hidden, {*name, value});
    }
    if (!bind_bindings_nodes(self, body, error))
        return false;
    EACH (pair, hidden)
        slice_expr_ref_map_put(&self->states, pair->first, pair->second);
    return true;
}

// bind.rs:365-447
bool bind_bindings_nodes(struct bind_bindings *self, struct ast_node_list *nodes,
                         struct syntax_error *error) {
    EACH (node, *nodes) {
        switch (node->kind) {
        case AST_NODE_ELEMENT: {
            struct slice tag = node->element.tag;
            struct ast_attr_list *attrs = &node->element.attrs;
            struct size_option at = bind_position(*attrs, 0, TEXT("bind"));
            if (at.some) {
                struct syntax_span span = attrs->at[at.value].span;
                if (!bind_refuse_explicit_pair(tag, *attrs, span, error))
                    return false;
                if (slice_is(tag, "dialog")) {
                    if (!bind_bindings_dialog(self, attrs, at.value, error))
                        return false;
                } else if (slice_is(tag, "list")) {
                    if (!bind_bindings_list_row(self, &attrs->at[at.value], &node->element.children, error))
                        return false;
                } else {
                    struct slice_slice_slice_option_triple pair;
                    if (!bind_control_pair(tag, *attrs, span, &pair, error))
                        return false;
                    struct type_expr ty_value;
                    const struct type_expr *ty = nullptr;
                    if (pair.third.some) {
                        ty_value = (struct type_expr){TYPE_EXPR_NAMED, .named = {pair.third.value, span}};
                        ty = &ty_value;
                    }
                    if (!bind_bindings_expand(self, attrs, at.value, pair.first, pair.second, ty, error))
                        return false;
                }
            }
            if (!bind_bindings_nodes(self, &node->element.children, error))
                return false;
            break;
        }
        case AST_NODE_USE: {
            struct slice_slice_type_expr_triple *found =
                slice_slice_slice_type_expr_triple_map_get(self->pairs, node->use.name);
            if (found) {
                const struct slice_slice_type_expr_triple pair = *found;
                struct ast_attr_list *args = &node->use.args;
                struct size_option at = bind_position(*args, 0, TEXT("bind"));
                if (at.some) {
                    size_t pos = at.value;
                    struct size_option second = bind_position(*args, pos + 1, TEXT("bind"));
                    if (second.some) {
                        *error = (struct syntax_error){
                            TEXT("syntax-duplicate-attr"),
                            format("Remove the second `bind` argument to `{}`", node->use.name),
                            args->at[second.value].span,
                        };
                        return false;
                    }
                    EACH (arg, *args)
                        if (slice_equal(arg->name, pair.first) || slice_equal(arg->name, pair.second)) {
                            *error = bind_error(
                                arg->span, format("`bind=` supplies both `{}` and `{}`. Remove `{}` or pass "
                                                  "both props explicitly",
                                                  pair.first, pair.second, arg->name));
                            return false;
                        }
                    if (!bind_bindings_expand(self, args, pos, pair.first, pair.second, &pair.third, error))
                        return false;
                    if (pos + 1 >= args->count)
                        UNREACHABLE("a `bind` argument has no following argument");
                    args->at[pos].written = false;
                    args->at[pos + 1].written = false;
                }
            }
            if (!bind_bindings_nodes(self, &node->use.children, error))
                return false;
            break;
        }
        case AST_NODE_WHEN:
            if (!bind_bindings_nodes(self, &node->when.then, error))
                return false;
            if (!bind_bindings_nodes(self, &node->when.otherwise, error))
                return false;
            break;
        case AST_NODE_EACH: {
            struct slice_list names = {};
            PUSH(&names, node->each.var);
            if (node->each.index.some)
                PUSH(&names, node->each.index.value);
            if (!bind_bindings_scoped(self, names, &node->each.body, error))
                return false;
            break;
        }
        case AST_NODE_LET:
            if (!bind_bindings_scoped(self, LIST_OF(struct slice_list, node->let.name), &node->let.body,
                                      error))
                return false;
            break;
        case AST_NODE_WITH_STYLE:
            if (!bind_bindings_nodes(self, &node->with_style.body, error))
                return false;
            break;
        case AST_NODE_SECTION:
            if (!bind_bindings_nodes(self, &node->section.body, error))
                return false;
            break;
        case AST_NODE_MATCH:
            if (!bind_bindings_scoped(self, LIST_OF(struct slice_list, node->match.some.first),
                                      &node->match.some.second, error))
                return false;
            if (!bind_bindings_nodes(self, &node->match.none, error))
                return false;
            break;
        case AST_NODE_MATCH_ARMS:
            EACH (arm, node->match_arms.arms)
                if (!bind_bindings_scoped(self, match_pattern_bindings(&arm->pattern), &arm->body, error))
                    return false;
            break;
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }
    return true;
}

// bind.rs:450-456
struct syntax_error bind_error(struct syntax_span span, struct slice message) {
    return (struct syntax_error){TEXT("syntax-expected"), message, span};
}

// bind.rs:459-473
// `bind=` supplies the value and its event, so neither may also be written.
static bool bind_refuse_explicit_pair(struct slice tag, struct ast_attr_list attrs, struct syntax_span span,
                                      struct syntax_error *error) {
    EACH (attr, attrs)
        if (slice_in(attr->name, "value", "checked", "input", "change")) {
            *error = bind_error(span, format("Remove `{}` from `{}` or replace `bind=` with the value and an "
                                             "explicit setter",
                                             attr->name, tag));
            return false;
        }
    return true;
}

// bind.rs:477-517
// The value attribute, its event and the setter's parameter type. A `select` leaves the type to
// inference: its options carry a string or the state's `Id<T>` (LLP 1196 D2a).
static bool bind_control_pair(struct slice tag, struct ast_attr_list attrs, struct syntax_span span,
                              struct slice_slice_slice_option_triple *out, struct syntax_error *error) {
    if (slice_is(tag, "textarea")) {
        *out = (struct slice_slice_slice_option_triple){TEXT("value"), TEXT("input"), {true, TEXT("string")}};
        return true;
    }
    if (slice_is(tag, "select") && controls_select_multiple(tag, attrs)) {
        *error =
            bind_error(span, TEXT("`bind=` holds one value. On `select multiple`, write `change=` with an "
                                  "action that takes a `string[]`, and `selected=` on each `option`"));
        return false;
    }
    if (slice_is(tag, "select")) {
        *out = (struct slice_slice_slice_option_triple){TEXT("value"), TEXT("change"), {}};
        return true;
    }
    if (slice_is(tag, "input")) {
        struct slice kind = TEXT("text");
        EACH (attr, attrs)
            if (slice_is(attr->name, "type")) {
                if (attr->value.kind != EXPR_STR) {
                    *error = bind_error(span, TEXT("`bind=` on `input` requires a literal `type` attribute"));
                    return false;
                }
                kind = attr->value.str.text;
                break;
            }
        struct slice lower = slice_ascii_lower(kind);
        if (slice_is(lower, "checkbox")) {
            *out = (struct slice_slice_slice_option_triple){
                TEXT("checked"), TEXT("change"), {true, TEXT("bool")}};
        } else if (slice_is(lower, "range")) {
            *out = (struct slice_slice_slice_option_triple){
                TEXT("value"), TEXT("input"), {true, TEXT("number")}};
        } else if (slice_in(lower, "date", "time", "datetime-local")) {
            *out = (struct slice_slice_slice_option_triple){
                TEXT("value"), TEXT("change"), {true, TEXT("string")}};
        } else if (slice_in(lower, "text", "search", "email", "url", "tel", "password")) {
            *out = (struct slice_slice_slice_option_triple){
                TEXT("value"), TEXT("input"), {true, TEXT("string")}};
        } else {
            *error = bind_error(span, format("`bind=` does not support `input type=\"{}\"`. Use `value` or "
                                             "`checked` and an explicit setter",
                                             kind));
            return false;
        }
        return true;
    }
    *error = bind_error(span, format("`bind=` on `{}` requires an `input`, `textarea`, `select`, virtualized "
                                     "`list` or `dialog`",
                                     tag));
    return false;
}
