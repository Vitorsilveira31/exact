// contract/types/src/calls.rs
#include "types.h"

static struct slice_syntax_span_pair_option calls_action_head(const struct expr *e,
                                                              const struct types_scope *scope,
                                                              const struct types_shapes *shapes);
static bool calls_action_arg(struct slice callee, struct expr_list args, const struct types_scope *scope,
                             const struct types_shapes *shapes, struct type_error *error);
static bool calls_different_scalar_kinds(const struct types_ty *a, const struct types_ty *b);

// Whether a name is bound to an action or to an action prop: `Some((Ref::Action(_) | Ref::Prop(_), Ty::Action(_)))`.
static bool calls_names_action(const struct types_scope *scope, struct slice name) {
    struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, name);
    return found.some && (found.value.first.kind == REF_ACTION || found.value.first.kind == REF_PROP)
           && found.value.second->kind == TYPES_TY_ACTION;
}

// calls.rs:392-411
struct ref_types_ty_list_option_pair_option calls_action_binding(struct slice name, struct expr_list args,
                                                                 struct syntax_span span,
                                                                 const struct types_scope *scope,
                                                                 const struct types_shapes *shapes) {
    struct ref_types_ty_ref_pair_option found = types_scope_call_binding(scope, name, span, shapes);
    if (!found.some || (found.value.first.kind != REF_ACTION && found.value.first.kind != REF_PROP)
        || found.value.second->kind != TYPES_TY_ACTION)
        return (struct ref_types_ty_list_option_pair_option){};
    if (slice_types_ty_list_types_ty_pair_map_has(shapes->fns, name)
        || records_builds_record(name, args, span, scope, shapes)
        || routes_value_call(name, args, scope, shapes))
        return (struct ref_types_ty_list_option_pair_option){};
    return (struct ref_types_ty_list_option_pair_option){true,
                                                         {found.value.first, found.value.second->action}};
}

// calls.rs:413-419
static struct slice_syntax_span_pair_option calls_action_head(const struct expr *e,
                                                              const struct types_scope *scope,
                                                              const struct types_shapes *shapes) {
    if (e->kind != EXPR_CALL)
        return (struct slice_syntax_span_pair_option){};
    if (!calls_action_binding(e->call.name, e->call.args, e->call.span, scope, shapes).some)
        return (struct slice_syntax_span_pair_option){};
    return (struct slice_syntax_span_pair_option){true, {e->call.name, e->call.span}};
}

// calls.rs:422-424
struct slice_syntax_span_pair_option calls_inside(const struct expr *e, const struct types_scope *scope,
                                                  const struct types_shapes *shapes) {
    struct expr_ref_list walked = expr_walk(e);
    EACH (x, walked) {
        struct slice_syntax_span_pair_option head = calls_action_head(*x, scope, shapes);
        if (head.some)
            return head;
    }
    return (struct slice_syntax_span_pair_option){};
}

// Whether a name is bound to an action prop: `Some((Ref::Prop(_), Ty::Action(_)))`.
static bool calls_names_action_prop(const struct types_scope *scope, struct slice name) {
    struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, name);
    return found.some && found.value.first.kind == REF_PROP && found.value.second->kind == TYPES_TY_ACTION;
}

// A value of a call or a send: a reveal runs the named action later, so its arguments are values now.
static void calls_push_value(struct expr_ref_list *values, const struct expr *arg) {
    if (arg->kind == EXPR_NAMED_ARG && slice_is(arg->named_arg.name, "then")) {
        const struct expr *callee = arg->named_arg.value;
        if (callee->kind != EXPR_CALL) {
            PUSH(values, callee);
            return;
        }
        EACH (held, callee->call.args)
            PUSH(values, held);
        return;
    }
    PUSH(values, arg);
}

static void calls_push_values(struct expr_ref_list *values, struct expr_list args, const struct stmt *stmt) {
    EACH (arg, args)
        calls_push_value(values, arg);
    const struct expr *key = stmt_send_key(stmt);
    if (key)
        calls_push_value(values, key);
}

// calls.rs:429-465
struct type_error_option calls_called_for_value(const struct stmt *stmt, const struct types_scope *scope,
                                                const struct types_shapes *shapes) {
    struct expr_ref_list exprs = {};
    switch (stmt->kind) {
    case STMT_LET:
        PUSH(&exprs, &stmt->let.expr);
        break;
    case STMT_ASSIGN:
        PUSH(&exprs, &stmt->assign.expr);
        break;
    // A call of an action prop holds its arguments to `action_arg`.
    case STMT_COMMAND:
        if (calls_names_action_prop(scope, stmt->command.name))
            break;
        calls_push_values(&exprs, stmt->command.args, stmt);
        break;
    case STMT_SEND:
        calls_push_values(&exprs, stmt->send.args, stmt);
        break;
    case STMT_IF:
        PUSH(&exprs, &stmt->if_.cond);
        break;
    case STMT_MATCH:
        PUSH(&exprs, &stmt->match.subject);
        break;
    case STMT_MATCH_ARMS:
        PUSH(&exprs, &stmt->match_arms.subject);
        break;
    case STMT_REFRESH:
    case STMT_MORE:
    case STMT_RETRY:
    case STMT_CALL:
        break;
    }
    EACH (e, exprs) {
        struct slice_syntax_span_pair_option found = calls_inside(*e, scope, shapes);
        if (found.some)
            return (struct type_error_option){
                true, type_error_new(TEXT("type-call-value"),
                                     format("`{}(…)` is a call of an action: a call is a statement and "
                                            "returns nothing; compute values with `fn`",
                                            found.value.first),
                                     found.value.second)};
    }
    return (struct type_error_option){};
}

// calls.rs:467-473
bool calls_contains_action(const struct types_ty *ty) {
    switch (ty->kind) {
    case TYPES_TY_ACTION:
        return true;
    case TYPES_TY_OPTION:
        return calls_contains_action(ty->option);
    case TYPES_TY_LIST:
        return calls_contains_action(ty->list);
    case TYPES_TY_BOUNDED_LIST:
        return calls_contains_action(ty->bounded_list.item);
    default:
        return false;
    }
}

// An argument that holds an action: a call's arguments are values, and an action is passed only
// where a view binds it (`type-call-action-arg`).
static bool calls_action_arg(struct slice callee, struct expr_list args, const struct types_scope *scope,
                             const struct types_shapes *shapes, struct type_error *error) {
    EACH (arg, args) {
        bool named;
        if (arg->kind == EXPR_IDENT)
            named = calls_names_action(scope, arg->ident.name);
        else
            named = calls_action_head(arg, scope, shapes).some;
        struct types_ty ty;
        struct type_error ignored;
        if (named || (inference_infer(arg, scope, shapes, &ty, &ignored) && calls_contains_action(&ty)))
            return sink_err(TEXT("type-call-action-arg"),
                            format("an argument of `{}` is an action: a call passes values; call the action "
                                   "itself, or bind it where the view passes it (`go=act`)",
                                   callee),
                            expr_span(arg), error);
    }
    return true;
}

// calls.rs:505-516
bool calls_arg_types(struct slice callee, struct expr_list args, struct types_ty_list params,
                     const struct types_scope *scope, const struct types_shapes *shapes,
                     struct type_error *error) {
    for (uint32_t i = 0; i < args.count && i < params.count; i++)
        TRY(calls_argument_type(callee, args.at + i, params.at + i, scope, shapes, false, error));
    return true;
}

// calls.rs:518-547
bool calls_argument_type(struct slice callee, const struct expr *arg, const struct types_ty *pt,
                         const struct types_scope *scope, const struct types_shapes *shapes, bool binding,
                         struct type_error *error) {
    struct types_ty t;
    TRY(inference_infer(arg, scope, shapes, &t, error));
    if (enums_accepts_expr(pt, arg, &t, scope, shapes))
        return true;
    struct slice note = {};
    if (binding)
        note = shadows_note(callee, (struct slice_option){true, types_scope_component(scope)}, shapes);
    struct slice hint = {};
    if (!scope->probing)
        hint = enums_rejection(pt, arg);
    return sink_err(TEXT("type-argument"),
                    format("`{}` expects `{}`, given `{}`{}{}", calls_shown(callee), types_ty_text(pt),
                           types_ty_text(&t), hint, note),
                    expr_span(arg), error);
}

// calls.rs:552-579
bool calls_prop_args(struct slice name, struct types_ty_list_option params, struct expr_list args,
                     const struct types_scope *scope, const struct types_shapes *shapes,
                     struct syntax_span span, struct type_error *error) {
    TRY(calls_action_arg(name, args, scope, shapes, error));
    EACH (arg, args) {
        struct types_ty ty;
        TRY(inference_infer(arg, scope, shapes, &ty, error));
    }
    if (!params.some)
        return true;
    if (args.count != params.value.count)
        return sink_err(TEXT("type-call-arity"),
                        format("`{}` takes {} argument(s), given {}", name, params.value.count, args.count),
                        span, error);
    return calls_arg_types(name, args, params.value, scope, shapes, error);
}

// Whether two types of the same `option` and `list` structure end in different scalar kinds:
// `number`, `bool`, or a string (`string` and every enum share one kind so enum narrowing through
// a `string` prop stays valid).
static bool calls_different_scalar_kinds(const struct types_ty *a, const struct types_ty *b) {
    if (a->kind == TYPES_TY_OPTION && b->kind == TYPES_TY_OPTION)
        return calls_different_scalar_kinds(a->option, b->option);
    bool list_a = a->kind == TYPES_TY_LIST || a->kind == TYPES_TY_BOUNDED_LIST;
    bool list_b = b->kind == TYPES_TY_LIST || b->kind == TYPES_TY_BOUNDED_LIST;
    if (list_a && list_b) {
        const struct types_ty *item_a = a->kind == TYPES_TY_LIST ? a->list : a->bounded_list.item;
        const struct types_ty *item_b = b->kind == TYPES_TY_LIST ? b->list : b->bounded_list.item;
        return calls_different_scalar_kinds(item_a, item_b);
    }
    if ((a->kind == TYPES_TY_NUMBER && b->kind == TYPES_TY_BOOL)
        || (a->kind == TYPES_TY_BOOL && b->kind == TYPES_TY_NUMBER))
        return true;
    if (a->kind == TYPES_TY_NUMBER || a->kind == TYPES_TY_BOOL)
        return types_ty_is_string(b);
    if (b->kind == TYPES_TY_NUMBER || b->kind == TYPES_TY_BOOL)
        return types_ty_is_string(a);
    return false;
}

// calls.rs:638-723
bool calls_check(const struct stmt *stmt, bool lifted, const struct actions_names *names,
                 const struct component_types *ct, const struct types_scope *scope,
                 const struct types_shapes *shapes, const struct calls_bindings *bindings,
                 struct type_error *error) {
    if (stmt->kind != STMT_CALL)
        return true;
    struct slice action = stmt->call.action;
    struct expr_list args = stmt->call.args;
    size_t authored = stmt->call.authored;
    size_t curried = stmt->call.curried;
    struct syntax_span span = stmt->call.span;
    // Expansion could not resolve it, and said why.
    if (slice_starts(action, CALLS_MARK))
        return true;
    bool lifted_own = lifted && !stmt->call.binding.some;
    // Look up the callee action directly rather than through `scope.lookup`:
    // before `calls::hygiene` renames locals apart, a lifted child action's
    // own `let`, parameter, or `match` binding may share a root action's name.
    size_t *found = slice_size_map_get(names->actions, action);
    if (!found) {
        if (lifted_own)
            return true;
        return sink_err_dependent(slice_is(action, "?"), TEXT("syntax-call-target"),
                                  format("`{}` is not an action", calls_shown(action)), span, error);
    }
    size_t ci = *found;
    const struct types_ty_list *types = &ct->actions.at[ci];
    size_t captures =
        types_scope_action_captures(scope, (struct ref){.kind = REF_ACTION, .action = (uint32_t)ci});
    size_t start = captures < types->count ? captures : types->count;
    struct types_ty_list own = {types->at + start, types->count - start, 0};
    struct slice name = calls_shown(action);
    size_t given_start = args.count > authored ? args.count - authored : 0;
    struct expr_list given = {args.at + given_start, args.count - given_start, 0};
    if (lifted_own) {
        if (own.count == authored && ci < bindings->component_params.count
            && bindings->component_params.at[ci].some) {
            struct types_ty_list params = bindings->component_params.at[ci].value;
            for (uint32_t i = 0; i < given.count && i < own.count && i < params.count; i++) {
                const struct expr *arg = given.at + i;
                // An argument that does not type is its component's to
                // refuse, in the scope its author wrote it in.
                struct syntax_span at = expr_span(arg);
                struct types_ty inferred;
                struct type_error ignored;
                if (at.source_id == span.source_id && at.line == span.line
                    && calls_different_scalar_kinds(&params.at[i], &own.at[i])
                    && inference_infer(arg, scope, shapes, &inferred, &ignored))
                    TRY(calls_argument_type(name, arg, &own.at[i], scope, shapes, false, error));
            }
        }
        return true;
    }
    TRY(calls_action_arg(name, given, scope, shapes, error));
    size_t open = own.count > curried ? own.count - curried : 0;
    if (own.count != curried + authored) {
        struct slice message;
        if (stmt->call.binding.some && curried > 0)
            message = format("`{}` takes {} argument(s) after the {} curried at line {}, given {}", name,
                             open, curried, stmt->call.binding.value.line, authored);
        else
            message = format("`{}` takes {} argument(s), given {}", name, open, authored);
        return sink_err(TEXT("type-call-arity"), message, span, error);
    }
    struct types_ty_list rest = {own.at + curried, own.count - curried, 0};
    TRY(calls_arg_types(name, given, rest, scope, shapes, error));
    for (size_t i = 0; i < curried && i < own.count && captures + i < args.count; i++) {
        const struct expr *arg = args.at + captures + i;
        if (arg->kind != EXPR_IDENT)
            continue;
        const struct expr_ref_types_scope_ref_pair *bound =
            slice_expr_ref_types_scope_ref_pair_map_get(bindings->curried, arg->ident.name);
        if (bound)
            TRY(calls_argument_type(action, bound->first, &own.at[i], bound->second, shapes, true, error));
    }
    return true;
}

// calls.rs:737-741
void handlers_skip(struct handlers *self, struct ast_node_list body) {
    struct ast_node_ref_list nodes = ast_node_walk(body);
    EACH (node, nodes) {
        if ((*node)->kind == AST_NODE_ELEMENT && slice_is((*node)->element.tag, "select")) {
            self->late_select = true;
            return;
        }
    }
}

// calls.rs:743-766
struct handlers handlers_new(const struct ast_component *c, const struct expanded *expanded) {
    struct handlers out = {};
    const struct expanded *inputs = expanded && expanded->sibling_captures.count ? expanded : nullptr;
    for (uint32_t ai = 0; ai < c->actions.count; ai++) {
        const struct ast_action *action = c->actions.at + ai;
        bool fresh;
        size_t *index = slice_size_map_entry(&out.actions, action->name, &fresh);
        if (fresh)
            *index = ai;
        if (!inputs)
            continue;
        for (uint32_t i = 0; i < action->params.count; i++) {
            const struct expr *arg = slice_expr_map_get(inputs->sibling_captures, action->params.at[i].name);
            if (!arg)
                continue;
            struct size_size_expr_ref_triple_list *group = u32_size_size_expr_ref_triple_list_map_entry(
                &out.siblings, inputs->action_instances.at[ai], nullptr);
            PUSH(group, ((struct size_size_expr_ref_triple){ai, i, arg}));
        }
    }
    out.instances = inputs ? inputs->action_instances : (struct u32_list){};
    return out;
}

// The state of one refinement pass: the callee's siblings are supplied with the types of their
// arguments as the action `ai` is refined.
struct supply_context {
    const struct handlers *self;
    size_t ai;
    const struct types_scope *scope;
    const struct types_shapes *shapes;
    struct component_types *ct;
};

static void handlers_supply(struct supply_context *context, size_t index) {
    const struct handlers *self = context->self;
    struct size_size_expr_ref_triple_list *inputs =
        u32_size_size_expr_ref_triple_list_map_get(self->siblings, self->instances.at[index]);
    if (!inputs)
        return;
    for (uint32_t k = 0; k < inputs->count; k++) {
        struct size_size_expr_ref_triple *input = inputs->at + k;
        struct types_ty *ty = &context->ct->actions.at[input->first].at[input->second];
        if (input->first != context->ai && !types_ty_is_complete(ty)) {
            struct types_ty t;
            struct type_error ignored;
            if (inference_infer(input->third, context->scope, context->shapes, &t, &ignored))
                *ty = t;
        }
    }
}

static bool handlers_supply_call(void *context, struct slice name) {
    struct supply_context *supply = context;
    size_t *ci = slice_size_map_get(supply->self->actions, name);
    if (ci)
        handlers_supply(supply, *ci);
    return false;
}

// calls.rs:768-800
void handlers_refine_siblings(struct handlers *self, size_t ai, struct stmt_list body,
                              const struct types_scope *scope, const struct types_shapes *shapes,
                              struct component_types *ct) {
    if (!self->siblings.count)
        return;
    struct supply_context context = {self, ai, scope, shapes, ct};
    handlers_supply(&context, ai);
    // An action prop can reach a sibling through several forwarding
    // components. Its expanded body already contains all those calls.
    (void)types_calls_any_call(body, handlers_supply_call, &context);
}
