// contract/types/src/checks.rs
#include "types.h"

static void checks_check_view_element(struct slice tag, struct expr_list positional,
                                      struct ast_attr_list attrs, uint32_t instance,
                                      const struct types_scope *scope, const struct types_shapes *shapes,
                                      struct sink_sink *sink);
static void checks_check_view_cond(const struct expr *cond, const struct types_scope *scope,
                                   const struct types_shapes *shapes, struct sink_sink *sink);
static bool checks_check_surface(const struct ast_attr *a, const struct types_scope *scope,
                                 const struct types_shapes *shapes, struct types_ty_list *out,
                                 struct type_error *error);
static struct type_error checks_only_a_pan_takes_none(const struct ast_attr *a, struct type_error error);
static struct unit_type_error_result_option checks_handler_action(struct slice attr, const struct expr *value,
                                                                  const struct types_scope *scope,
                                                                  const struct types_shapes *shapes);

// The result of an infer, as the sink keeps it.
static struct types_ty_type_error_result checks_infer(const struct expr *e, const struct types_scope *scope,
                                                      const struct types_shapes *shapes) {
    struct types_ty ty = {};
    struct type_error error = {};
    if (inference_infer(e, scope, shapes, &ty, &error))
        return (struct types_ty_type_error_result){.ok = true, .value = ty};
    return (struct types_ty_type_error_result){.ok = false, .error = error};
}

// A unit result from a check that writes its error only when it fails.
static struct unit_type_error_result checks_unit(bool ok, struct type_error error) {
    if (ok)
        return (struct unit_type_error_result){.ok = true};
    return (struct unit_type_error_result){.ok = false, .error = error};
}

// Collects the conditions of a `class=` choice.
static void checks_push_condition(void *context, const struct expr *cond) {
    struct expr_ref_list *conds = context;
    PUSH(conds, cond);
}

// checks.rs:851-875
static void checks_check_view_element(struct slice tag, struct expr_list positional,
                                      struct ast_attr_list attrs, uint32_t instance,
                                      const struct types_scope *scope, const struct types_shapes *shapes,
                                      struct sink_sink *sink) {
    EACH (p, positional) {
        if (!controls_is_positional_keyword(tag, p))
            sink_sink_keep(sink, checks_infer(p, scope, shapes));
    }
    EACH (a, attrs) {
        if (slice_is(a->name, "surface")) {
            struct types_ty_list checked = {};
            struct type_error error = {};
            if (checks_check_surface(a, scope, shapes, &checked, &error))
                sink_sink_surface_arguments(sink, instance, a->span, checked);
            else
                sink_sink_push(sink, error);
        } else {
            struct type_error error = {};
            bool ok = checks_check_attr(a, scope, shapes, &error);
            sink_sink_keep_unit(sink, checks_unit(ok, error));
        }
    }
}

// checks.rs:878-887
static void checks_check_view_cond(const struct expr *cond, const struct types_scope *scope,
                                   const struct types_shapes *shapes, struct sink_sink *sink) {
    struct types_ty ty = {};
    struct type_error error = {};
    if (!inference_infer(cond, scope, shapes, &ty, &error)) {
        sink_sink_push(sink, error);
        return;
    }
    if (ty.kind == TYPES_TY_BOOL)
        return;
    sink_sink_push(sink, type_error_dependent_if(type_error_new(TEXT("type-condition"),
                                                                TEXT("`if` needs a bool"), expr_span(cond)),
                                                 ty.kind == TYPES_TY_UNKNOWN));
}

// checks.rs:892-999
void checks_check_view(struct ast_node_list nodes, const struct types_scope *scope,
                       const struct types_shapes *shapes, struct sink_sink *sink) {
    EACH (n, nodes) {
        switch (n->kind) {
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        case AST_NODE_ELEMENT:
            checks_check_view_element(n->element.tag, n->element.positional, n->element.attrs,
                                      n->element.instance, scope, shapes, sink);
            if (slice_is(n->element.tag, "select")) {
                ids_check_select(n->element.attrs, n->element.children, scope, shapes, sink);
            } else if (slice_is(n->element.tag, "option")) {
                struct type_error error = {};
                bool ok = ids_check_option(n->element.attrs, n->element.span, scope, shapes, &error);
                sink_sink_keep_unit(sink, checks_unit(ok, error));
                checks_check_view(n->element.children, scope, shapes, sink);
            } else {
                checks_check_view(n->element.children, scope, shapes, sink);
            }
            break;
        case AST_NODE_USE:
            checks_check_view(n->use.children, scope, shapes, sink);
            EACH (a, n->use.args)
                sink_sink_keep(sink, checks_infer(&a->value, scope, shapes));
            break;
        case AST_NODE_WHEN:
            checks_check_view_cond(&n->when.cond, scope, shapes, sink);
            checks_check_view(n->when.then, scope, shapes, sink);
            checks_check_view(n->when.otherwise, scope, shapes, sink);
            break;
        case AST_NODE_EACH:
            match_arms_check_view_each(n->each.var, n->each.index, &n->each.list, &n->each.key, n->each.body,
                                       scope, shapes, sink);
            break;
        case AST_NODE_MATCH: {
            struct types_scope_option_types_scope_pair scopes = match_arms_prepare_view_option_match(
                &n->match.subject, n->match.some.first, scope, shapes, sink);
            if (scopes.first.some)
                checks_check_view(n->match.some.second, &scopes.first.value, shapes, sink);
            checks_check_view(n->match.none, &scopes.second, shapes, sink);
            break;
        }
        case AST_NODE_MATCH_ARMS:
            match_arms_check_view_match(&n->match_arms.subject, n->match_arms.outcome, n->match_arms.arms,
                                        n->match_arms.span, scope, shapes, sink);
            break;
        case AST_NODE_LET:
            match_arms_check_view_let(n->let.name, &n->let.value, n->let.body, n->let.span, scope, shapes,
                                      sink);
            break;
        case AST_NODE_WITH_STYLE:
            match_arms_check_view_with_style(n->with_style.attrs, n->with_style.body, scope, shapes, sink);
            break;
        case AST_NODE_SECTION:
            match_arms_check_view_section(n->section.attrs,
                                          n->section.when.some ? &n->section.when.value : nullptr,
                                          n->section.body, scope, shapes, sink);
            break;
        }
    }
}

// checks.rs:1002-1040
// The surface name belongs to the drawer; only its arguments are expressions.
static bool checks_check_surface(const struct ast_attr *a, const struct types_scope *scope,
                                 const struct types_shapes *shapes, struct types_ty_list *out,
                                 struct type_error *error) {
    struct types_ty_list checked = {};
    if (a->value.kind == EXPR_CALL) {
        struct expr_list args = a->value.call.args;
        bool named = false;
        struct slice first_named = {};
        EACH (arg, args) {
            if (arg->kind == EXPR_NAMED_ARG) {
                named = true;
                first_named = arg->named_arg.name;
                break;
            }
        }
        struct slice_set names = {};
        EACH (arg, args) {
            const struct expr *value = arg;
            if (arg->kind == EXPR_NAMED_ARG) {
                if (!slice_set_add(&names, arg->named_arg.name))
                    return sink_err(TEXT("type-surface-argument"),
                                    format("duplicate surface argument `{}`", arg->named_arg.name),
                                    arg->named_arg.span, error);
                value = arg->named_arg.value;
            } else if (named) {
                return sink_err(
                    TEXT("type-surface-argument"),
                    format("use either named or positional surface arguments (`{}` is named)", first_named),
                    expr_span(arg), error);
            }
            struct types_ty ty = {};
            if (!inference_infer(value, scope, shapes, &ty, error))
                return false;
            PUSH(&checked, ty);
        }
    }
    *out = checked;
    return true;
}

// checks.rs:1043-1092
bool checks_check_attr(const struct ast_attr *a, const struct types_scope *scope,
                       const struct types_shapes *shapes, struct type_error *error) {
    if (slice_in(a->name, "swipeLeading", "swipeTrailing") && a->value.kind == EXPR_CALL
        && slice_is(a->value.call.name, "SwipeActions"))
        return true;
    if (slice_is(a->name, "dataTransfer") && a->value.kind == EXPR_CALL
        && slice_is(a->value.call.name, "DataTransfer")) {
        EACH (field, a->value.call.args) {
            if (field->kind == EXPR_NAMED_ARG) {
                struct types_ty ty = {};
                if (!inference_infer(field->named_arg.value, scope, shapes, &ty, error))
                    return false;
            }
        }
        return true;
    }
    if (slice_is(a->name, "class")) {
        struct class_error cerror = {};
        if (!class_validate(&a->value, &cerror)) {
            struct slice id =
                cerror.kind == CLASS_ERROR_INVALID ? TEXT("type-class-name") : TEXT("type-class-limit");
            return sink_err(id, class_error_message(cerror), class_error_span(cerror), error);
        }
        struct expr_ref_list conds = {};
        class_for_each_cond(&a->value, checks_push_condition, &conds);
        EACH (cond, conds) {
            if (!checks_condition(*cond, scope, shapes, error))
                return false;
        }
        return true;
    }
    if (shapes->style_attr && shapes->style_attr(a->name)) {
        struct types_ty ty = {};
        return checks_values_style_value(&a->value, scope, shapes, &ty, error);
    }
    // @ref LLP 1053.000.000.000 D1 — `glassGroup` alone may put the literal
    // `"auto"` beside numbers in a choice; lowering rewrites it to `-1`.
    if (slice_is(a->name, "glassGroup")) {
        struct types_ty ty = {};
        return values_glass_group_value(&a->value, scope, shapes, &ty, error);
    }
    if (component_handler_attr(a->name)) {
        struct expr_ref_handler_switch_option_pair switched = syntax_switched_handler(a->name, &a->value);
        if (switched.second.some && !checks_condition(switched.second.value.condition, scope, shapes, error))
            return false;
        struct unit_type_error_result checked = {};
        struct unit_type_error_result_option handled =
            checks_handler_action(a->name, switched.first, scope, shapes);
        if (handled.some) {
            checked = handled.value;
        } else {
            struct types_ty ty = {};
            struct type_error e = {};
            bool ok = inference_infer(switched.first, scope, shapes, &ty, &e);
            checked = checks_unit(ok, e);
        }
        if (checked.ok)
            return true;
        *error = checks_only_a_pan_takes_none(a, checked.error);
        return false;
    }
    struct types_ty ty = {};
    return inference_infer(&a->value, scope, shapes, &ty, error);
}

// checks.rs:1095-1106
// `press=(off ? none : tap)`, which only `pan=` can have (LLP 1215.003 D1).
static struct type_error checks_only_a_pan_takes_none(const struct ast_attr *a, struct type_error error) {
    if (!slice_is(a->name, "pan") && a->value.kind == EXPR_TERNARY) {
        const struct expr *yes = a->value.ternary.yes;
        const struct expr *no = a->value.ternary.no;
        if (slice_is(error.id, "type-branches") && syntax_span_equal(error.span, expr_span(&a->value))
            && (yes->kind == EXPR_NONE) != (no->kind == EXPR_NONE))
            error.message = format(
                "Only `pan=` takes `none`. Write one action that checks the condition, and name it in `{}=`",
                a->name);
    }
    return error;
}

// checks.rs:1108-1119
bool checks_condition(const struct expr *cond, const struct types_scope *scope,
                      const struct types_shapes *shapes, struct type_error *error) {
    struct types_ty tc = {};
    if (!inference_infer(cond, scope, shapes, &tc, error))
        return false;
    if (tc.kind == TYPES_TY_BOOL)
        return true;
    return sink_err_for_type(&tc, TEXT("type-condition"),
                             format("a condition must be a bool, given `{}`", types_ty_text(&tc)),
                             expr_span(cond), error);
}

// checks.rs:1128-1174
// A handler's value where `infer` would read it as something else. A handler names an action of
// its own component or an action prop, as lowering binds it (and analyze's `check_handler` holds
// it to): a call is the action's even where an app `fn` shares the name, which a call in an
// expression reaches first; a name that is only a `fn`, or another component's action, is refused
// as a handler's, not typed as the fn or left to the roster's refusal. `None` leaves the value to
// `infer`.
static struct unit_type_error_result_option checks_handler_action(struct slice attr, const struct expr *value,
                                                                  const struct types_scope *scope,
                                                                  const struct types_shapes *shapes) {
    struct slice name = {};
    struct expr_list args = {};
    struct syntax_span span = {};
    switch (value->kind) {
    case EXPR_IDENT:
        name = value->ident.name;
        span = value->ident.span;
        break;
    case EXPR_CALL:
        name = value->call.name;
        args = value->call.args;
        span = value->call.span;
        break;
    default:
        return (struct unit_type_error_result_option){};
    }
    struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, name);
    if (found.some) {
        struct ref target = found.value.first;
        const struct types_ty *ty = found.value.second;
        // A call with any count of arguments, `pick()` too: `infer` would type it as the fn.
        if ((target.kind == REF_ACTION || target.kind == REF_PROP) && ty->kind == TYPES_TY_ACTION
            && value->kind == EXPR_CALL && slice_types_ty_list_types_ty_pair_map_has(shapes->fns, name)) {
            struct types_ty out = {};
            struct type_error error = {};
            bool ok =
                component_action_call(name, target, ty->action, args, span, scope, shapes, &out, &error);
            return (struct unit_type_error_result_option){true, checks_unit(ok, error)};
        }
        return (struct unit_type_error_result_option){};
    }
    struct slice names = format("`{}=` names an action of its own component or an `action` prop", attr);
    struct slice *owner = slice_slice_map_get(shapes->actions, name);
    struct slice message = {};
    if (owner) {
        message = format(
            "`{}` is an action of `{}`, not in `{}`'s scope: {}; pass it as one (`{}: action` under `props`, "
            "`{}={}` at the use) or `provide` it",
            name, *owner, types_scope_component(scope), names, name, name, name);
    } else if (slice_types_ty_list_types_ty_pair_map_has(shapes->fns, name)) {
        message = format("`{}` is a `fn`, not an action: {}", name, names);
    } else {
        return (struct unit_type_error_result_option){};
    }
    struct type_error error = type_error_new(TEXT("type-handler-action"), message, span);
    return (struct unit_type_error_result_option){true, checks_unit(false, error)};
}

// checks.rs:1185-1203
struct type_error checks_option_field_error(const struct types_ty *opt_ty, const struct types_ty *inner,
                                            struct slice field, const struct types_shapes *shapes,
                                            struct syntax_span span) {
    struct slice fix = {};
    if (inner->kind == TYPES_TY_RECORD && types_shapes_field(shapes, inner->record, field).some)
        fix = format(
            "; read it with `<expr>?.{}`, which gives an option, or unwrap the optional value first with "
            "`match <expr>:` / `case some(v): v.{}` / `case none:` (or `match` on a mutation reply)",
            field, field);
    return type_error_new(TEXT("type-not-a-record"),
                          format("`{}` has no fields{}", types_ty_text(opt_ty), fix), span);
}

// checks.rs:1205-1220
struct type_error checks_option_compare_error(const struct types_ty *ta, const struct types_ty *tb,
                                              struct syntax_span span) {
    struct slice hint = {};
    if (ta->kind == TYPES_TY_OPTION && types_ty_unify(ta->option, tb).some)
        hint = TEXT("; compare as options (`opt == some(val)`) or handle absence explicitly with `match "
                    "opt:` / `case some(v): ...` / `case none: ...`");
    else if (tb->kind == TYPES_TY_OPTION && types_ty_unify(tb->option, ta).some)
        hint = TEXT("; compare as options (`some(val) == opt`) or handle absence explicitly with `match "
                    "opt:` / `case some(v): ...` / `case none: ...`");
    return type_error_new(
        TEXT("type-operand"),
        format("cannot compare `{}` with `{}`{}", types_ty_text(ta), types_ty_text(tb), hint), span);
}
