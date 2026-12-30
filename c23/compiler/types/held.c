// contract/types/src/held.rs
#include "types.h"

static struct slice held_holder_text(void *context) {
    return *(struct slice *)context;
}

static struct syntax_span_option types_shapes_action_in(const struct types_shapes *self,
                                                        const struct type_expr *t);

// held.rs:12-14
bool types_shapes_resolve_value(const struct types_shapes *self, const struct type_expr *t,
                                struct slice holder, struct types_ty *out, struct type_error *error) {
    return types_shapes_resolve_value_with(self, t, held_holder_text, &holder, out, error);
}

// held.rs:16-28
bool types_shapes_resolve_value_with(const struct types_shapes *self, const struct type_expr *t,
                                     struct slice (*holder)(void *context), void *context,
                                     struct types_ty *out, struct type_error *error) {
    struct syntax_span_option action = types_shapes_action_in(self, t);
    if (action.some) {
        *error = held_refusal(format("{} cannot hold an action", holder(context)), action.value);
        return false;
    }
    return types_shapes_resolve(self, t, out, error);
}

// held.rs:30-46
static struct syntax_span_option types_shapes_action_in(const struct types_shapes *self,
                                                        const struct type_expr *t) {
    for (;;) {
        switch (t->kind) {
        case TYPE_EXPR_NAMED:
            if (slice_is(t->named.name, "action")
                && !slice_slice_types_ty_pair_list_map_has(self->map, t->named.name))
                return (struct syntax_span_option){true, t->named.span};
            return (struct syntax_span_option){};
        case TYPE_EXPR_ACTION:
            if (t->action.params.some || !slice_slice_types_ty_pair_list_map_has(self->map, TEXT("action")))
                return (struct syntax_span_option){true, t->action.span};
            return (struct syntax_span_option){};
        case TYPE_EXPR_OPTION:
            t = t->option.item;
            break;
        case TYPE_EXPR_LIST:
            t = t->list.item;
            break;
        case TYPE_EXPR_BOUNDED_LIST:
            t = t->bounded_list.item;
            break;
        case TYPE_EXPR_ENUM:
        case TYPE_EXPR_ID:
        case TYPE_EXPR_INFER:
            return (struct syntax_span_option){};
        }
    }
}

// held.rs:51-63
bool held_value(const struct types_ty *t, const struct expr *x, struct slice holder,
                struct type_error *error) {
    if (t->kind != TYPES_TY_ACTION)
        return true;
    if (x->kind == EXPR_IDENT)
        *error = held_refusal(format("`{}` is an action, which {} cannot hold", x->ident.name, holder),
                              x->ident.span);
    else
        *error = held_refusal(format("{} cannot hold an action", holder), expr_span(x));
    return false;
}

// held.rs:69-73
void held_root_derives(const struct ast_component *root, const struct component_types *types,
                       struct sink_sink *sink) {
    for (size_t i = 0; i < root->derives.count && i < types->derives.count; i++) {
        struct unit_type_error_result result = {};
        result.ok = held_value(&types->derives.at[i], &root->derives.at[i].expr, TEXT("a derive of the root"),
                               &result.error);
        sink_sink_keep_unit(sink, result);
    }
}

// held.rs:76-86
bool held_compared(const struct types_ty *ta, const struct types_ty *tb, struct syntax_span span,
                   struct type_error *error) {
    if (ta->kind != TYPES_TY_ACTION && tb->kind != TYPES_TY_ACTION)
        return true;
    struct slice message;
    if (ta->kind == TYPES_TY_UNKNOWN || tb->kind == TYPES_TY_UNKNOWN)
        message = TEXT("an action has no equality and cannot be compared");
    else
        message = format("cannot compare `{}` with `{}`: an action has no equality", types_ty_text(ta),
                         types_ty_text(tb));
    *error = type_error_new(TEXT("type-operand"), message, span);
    return false;
}

// held.rs:88-92
struct type_error held_refusal(struct slice lead, struct syntax_span span) {
    return type_error_new(
        TEXT("type-action-held"),
        format("{}: an action is passed to a component only as a prop or an inject (`run: action` "
               "under `props`) and bound by a handler (`press=run`); to act on a row, write one "
               "action that takes the row's id (`press=open(item.id)`)",
               lead),
        span);
}
