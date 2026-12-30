// contract/syntax/src/normalize_vnext/bind.rs
#include "../syntax.h"

#define LIST_PRESS TEXT("@__list_press")

static void bind_writes(struct stmt_list *body, struct slice_slice_map dialogs);

static bool bind_fail(struct syntax_span span, struct slice message, struct syntax_error *error) {
    *error = bind_error(span, message);
    return false;
}

// The first attribute named `name`, or null.
static struct ast_attr *bind_attr(struct ast_attr_list *attrs, struct slice name) {
    EACH (a, *attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

static struct expr bind_ident(struct slice name, struct syntax_span span) {
    return (struct expr){.kind = EXPR_IDENT, .ident = {name, span}};
}

static struct expr bind_different(struct expr a, struct expr b, struct syntax_span span) {
    return (struct expr){.kind = EXPR_BINARY, .binary = {BIN_OP_NE, BOX(a), BOX(b), span}};
}

static struct stmt bind_when(struct expr cond, struct stmt_list then, struct syntax_span span) {
    return (struct stmt){.kind = STMT_IF, .if_ = {cond, then, {}, span}};
}

// Runs the command `name` with the item's text `id` when `item` is not none.
static struct stmt bind_present(struct expr item, struct slice name, struct slice id,
                                struct syntax_span span) {
    struct expr text = {.kind = EXPR_STR, .str = {id, span}};
    struct stmt command = {.kind = STMT_COMMAND, .command = {name, LIST_OF(struct expr_list, text), span}};
    struct expr none = {.kind = EXPR_NONE, .none = span};
    return bind_when(bind_different(item, none, span), LIST_OF(struct stmt_list, command), span);
}

static struct stmt bind_store(struct slice target, struct expr value, struct syntax_span span) {
    return (struct stmt){.kind = STMT_ASSIGN, .assign = {target, value, span}};
}

// bind.rs:13-44
// Lower a binding in the component that owns the state, before expansion (LLP 1259.003).
bool bind_desugar_binds(struct ast_component *c, struct slice_slice_slice_type_expr_triple_map pairs,
                        struct syntax_error *error) {
    struct bind_bindings bindings = {.pairs = pairs};
    EACH (p, c->persist)
        PUSH(&bindings.persist, p->name);
    EACH (s, c->states)
        slice_expr_ref_map_put(&bindings.states, s->name, &s->expr);
    TRY(bind_bindings_nodes(&bindings, &c->view, error));
    EACH (setter, bindings.setters)
        PUSH(&c->actions, setter->value);
    if (bindings.dialogs.count) {
        EACH (action, c->actions)
            bind_writes(&action->body, bindings.dialogs);
        EXTEND(&c->actions, bindings.generated);
    }
    if (bindings.list_press.some) {
        struct ast_action press = {.name = LIST_PRESS, .span = bindings.list_press.value};
        PUSH(&c->actions, press);
    }
    return true;
}

// bind.rs:58-88
// A write evaluates its argument once. The generated setter compares it with the
// opening item. The close action clears the slot itself, without another close command.
static void bind_writes(struct stmt_list *body, struct slice_slice_map dialogs) {
    EACH (stmt, *body) {
        switch (stmt->kind) {
        case STMT_ASSIGN: {
            const struct slice *name = slice_slice_map_get(dialogs, stmt->assign.target);
            if (name) {
                struct syntax_span span = stmt->assign.span;
                struct expr value = expr_clone(&stmt->assign.expr);
                *stmt = (struct stmt){.kind = STMT_COMMAND,
                                      .command = {*name, LIST_OF(struct expr_list, value), span}};
            }
            break;
        }
        case STMT_IF:
            bind_writes(&stmt->if_.then, dialogs);
            bind_writes(&stmt->if_.otherwise, dialogs);
            break;
        case STMT_MATCH:
            bind_writes(&stmt->match.some.second, dialogs);
            bind_writes(&stmt->match.none, dialogs);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, stmt->match_arms.arms)
                bind_writes(&arm->body, dialogs);
            break;
        default:
            break;
        }
    }
}

// bind.rs:91-208
bool bind_bindings_dialog(struct bind_bindings *self, struct ast_attr_list *attrs, size_t pos,
                          struct syntax_error *error) {
    struct syntax_span span = attrs->at[pos].span;
    if (attrs->at[pos].value.kind != EXPR_IDENT)
        return bind_fail(span,
                         TEXT("For dialog `bind`, declare an optional state in this component, such as "
                              "`state pending: string? = none`."),
                         error);
    struct slice slot = attrs->at[pos].value.ident.name;
    const struct expr **state = slice_expr_ref_map_get(self->states, slot);
    if (!state || (*state)->kind != EXPR_TYPED || (*state)->typed.type.kind != TYPE_EXPR_OPTION
        || (*state)->typed.value->kind != EXPR_NONE)
        return bind_fail(span,
                         TEXT("For dialog `bind`, declare an optional state in this component, such as "
                              "`state pending: string? = none`."),
                         error);
    const struct type_expr *ty = &(*state)->typed.type;
    // A restored item would sit behind a closed dialog.
    if (slice_list_has(self->persist, slot))
        return bind_fail(
            span, format("A dialog `bind` lasts for one opening. Remove `persist` from `{}`.", slot), error);
    const struct ast_attr *id_attr = bind_attr(attrs, TEXT("id"));
    if (!id_attr || id_attr->value.kind != EXPR_STR)
        return bind_fail(span, TEXT("Give the dialog with `bind` a literal `id`."), error);
    struct slice id = id_attr->value.str.text;
    if (!id.length || bind_attr(attrs, TEXT("popover")))
        return bind_fail(
            span, TEXT("Use dialog `bind` on a modal with a nonempty `id` and remove `popover`."), error);
    struct slice setter = format("{}{}", BOUND_DIALOG_SET, slot);
    bool fresh;
    struct slice *dialog = slice_slice_map_entry(&self->dialogs, slot, &fresh);
    *dialog = setter;
    if (!fresh)
        return bind_fail(span, TEXT("Use a separate state for each dialog `bind`."), error);
    struct expr current = bind_ident(slot, span);
    struct expr next = bind_ident(EXPR_BIND_PARAM, span);
    struct expr changed = bind_different(expr_clone(&current), expr_clone(&next), span);
    struct stmt_list swap =
        LIST_OF(struct stmt_list, bind_present(expr_clone(&current), TEXT("close"), id, span),
                bind_present(expr_clone(&next), TEXT("showModal"), id, span), bind_store(slot, next, span));
    struct ast_action present = {
        .name = setter,
        .params = LIST_OF(struct syntax_ast_param_list,
                          ((struct syntax_ast_param){
                              .name = EXPR_BIND_PARAM, .ty = {true, type_expr_clone(ty)}, .span = span})),
        .body = LIST_OF(struct stmt_list, bind_when(changed, swap, span)),
        .span = span,
    };
    PUSH(&self->generated, present);

    struct slice name = format("{}{}", BOUND_DIALOG_CLOSE, slot);
    // Clear first, so that an item assigned by the authored close action stays.
    struct stmt_list finish =
        LIST_OF(struct stmt_list, bind_store(slot, (struct expr){.kind = EXPR_NONE, .none = span}, span));
    struct ast_attr *close = bind_attr(attrs, TEXT("close"));
    if (close) {
        if (close->value.kind != EXPR_IDENT)
            return bind_fail(close->span,
                             TEXT("For dialog `bind`, use a named close action such as `close=finish`."),
                             error);
        struct stmt call = {.kind = STMT_COMMAND, .command = {close->value.ident.name, {}, close->span}};
        PUSH(&finish, call);
        close->value = bind_ident(name, span);
    } else {
        struct ast_attr added = {.name = TEXT("close"), .value = bind_ident(name, span), .span = span};
        PUSH(attrs, added);
    }
    struct ast_action clear = {
        .name = name,
        .body =
            LIST_OF(struct stmt_list,
                    bind_when(bind_different(current, (struct expr){.kind = EXPR_NONE, .none = span}, span),
                              finish, span)),
        .span = span,
    };
    PUSH(&self->generated, clear);
    return true;
}

// bind.rs:210-301
bool bind_bindings_expand(struct bind_bindings *self, struct ast_attr_list *attrs, size_t pos,
                          struct slice prop, struct slice event, const struct type_expr *ty,
                          struct syntax_error *error) {
    struct ast_attr *bind = &attrs->at[pos];
    struct syntax_span span = bind->span;
    const struct expr *base = &bind->value;
    bool member = bind->value.kind == EXPR_MEMBER;
    struct slice field = {};
    if (member) {
        base = bind->value.member.base;
        field = bind->value.member.field;
    }
    if (base->kind != EXPR_IDENT || !slice_expr_ref_map_has(self->states, base->ident.name))
        return bind_fail(span,
                         TEXT("`bind=` needs a state of this component or a field of that state. "
                              "For other values, pass the value and an explicit setter"),
                         error);
    struct slice slot = base->ident.name;
    struct slice path = member ? format("{}.{}", slot, field) : slot;
    size_t next = self->setters.count;
    struct slice type_name = ty ? type_expr_text(ty) : TEXT("string");
    struct slice_slice_pair key = {path, type_name};
    bool fresh;
    struct ast_action *setter = slice_slice_pair_ast_action_map_entry(&self->setters, key, &fresh);
    if (fresh) {
        // The update reads its base on dispatch. Its parameter must never hide that base.
        struct slice param = member ? EXPR_BIND_PARAM : TEXT("v");
        struct expr value = bind_ident(param, span);
        struct expr value_expr = value;
        if (member) {
            struct expr update = {.kind = EXPR_NAMED_ARG, .named_arg = {field, BOX(value), span}};
            value_expr = (struct expr){
                .kind = EXPR_RECORD_UPDATE,
                .record_update = {BOX(expr_clone(base)), LIST_OF(struct expr_list, update), span}};
        }
        struct slice action_name;
        if (!ty)
            action_name = format("@__bind_{}_string", path);
        else if (ty->kind == TYPE_EXPR_NAMED && slice_in(ty->named.name, "string", "number", "bool"))
            action_name = format("@__bind_{}_{}", path, ty->named.name);
        else
            action_name = format("@__bind_{}@{}", path, next);
        *setter = (struct ast_action){
            .name = action_name,
            .params = LIST_OF(
                struct syntax_ast_param_list,
                ((struct syntax_ast_param){.name = param,
                                           .ty = ty ? (struct type_expr_option){true, type_expr_clone(ty)}
                                                    : (struct type_expr_option){},
                                           .span = span})),
            .body = LIST_OF(struct stmt_list, bind_store(slot, value_expr, span)),
            .span = span,
        };
    }
    // A text control and a `select` on one state share its setter, which then takes a string.
    if (ty && setter->params.count == 1) {
        struct syntax_ast_param *only = &setter->params.at[0];
        if (!only->ty.some)
            only->ty = (struct type_expr_option){true, type_expr_clone(ty)};
    }
    bind->name = prop;
    struct ast_attr event_attr = {
        .name = event, .value = bind_ident(setter->name, span), .span = span, .written = true};
    INSERT(attrs, pos + 1, event_attr);
    return true;
}
