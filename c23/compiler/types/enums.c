// contract/types/src/enums.rs
#include "types.h"

static struct bool_option enums_list_call(const struct types_ty *want, const struct expr *expr,
                                          const struct types_scope *scope, const struct types_shapes *shapes);
static struct slice enums_literal_error(const struct types_ty *want, const struct expr *expr);

// The `fits` test of `enums_accepts`: a bounded list also needs its maximum to hold.
static bool enums_fits(const struct types_ty *want, const struct expr *expr, const struct types_ty *have,
                       const struct types_scope *scope, const struct types_shapes *shapes, bool writer) {
    if (want->kind != TYPES_TY_BOUNDED_LIST)
        return checks_can_unify(want, have);
    if (have->kind != TYPES_TY_LIST && have->kind != TYPES_TY_BOUNDED_LIST)
        return false;
    const struct types_ty *got = have->kind == TYPES_TY_LIST ? have->list : have->bounded_list.item;
    return checks_can_unify(want->bounded_list.item, got)
           && list_maximum_fits(want->bounded_list.maximum, expr, have, scope, shapes, writer);
}

// enums.rs:6-13
bool enums_contains(const struct types_ty *ty) {
    switch (ty->kind) {
    case TYPES_TY_ENUM:
        return true;
    case TYPES_TY_OPTION:
        return enums_contains(ty->option);
    case TYPES_TY_LIST:
        return enums_contains(ty->list);
    case TYPES_TY_BOUNDED_LIST:
        return enums_contains(ty->bounded_list.item);
    case TYPES_TY_ACTION:
        if (!ty->action.some)
            return false;
        EACH (param, ty->action.value)
            if (enums_contains(param))
                return true;
        return false;
    default:
        return false;
    }
}

// enums.rs:16-24
bool enums_accepts_expr(const struct types_ty *want, const struct expr *expr, const struct types_ty *have,
                        const struct types_scope *scope, const struct types_shapes *shapes) {
    return enums_accepts(want, expr, have, scope, shapes, false);
}

// enums.rs:26-34
bool enums_accepts_write(const struct types_ty *want, const struct expr *expr, const struct types_ty *have,
                         const struct types_scope *scope, const struct types_shapes *shapes) {
    return enums_accepts(want, expr, have, scope, shapes, true);
}

// enums.rs:36-124
bool enums_accepts(const struct types_ty *want, const struct expr *expr, const struct types_ty *have,
                   const struct types_scope *scope, const struct types_shapes *shapes, bool writer) {
    // A compatible inferred type already accounts for every child unless we
    // need a length proof. Mixed enum/literal lists can widen to strings.
    const bool bounded = types_ty_contains_list_maximum(want);
    if (!bounded && have && checks_can_unify(want, have))
        return true;
    // Check the original items before falling back to inference. Inferring
    // nested calls here multiplies the work at each enclosing argument.
    struct bool_option accepted = enums_list_call(want, expr, scope, shapes);
    if (accepted.some) {
        struct u32_option maximum = types_ty_list_maximum(want);
        return accepted.value
               && (!maximum.some || list_maximum_fits(maximum.value, expr, have, scope, shapes, writer));
    }
    const bool constrained = bounded || enums_contains(want);
    if (constrained && expr->kind == EXPR_TERNARY)
        return enums_accepts(want, expr->ternary.yes, NULL, scope, shapes, writer)
               && enums_accepts(want, expr->ternary.no, NULL, scope, shapes, writer);
    if (constrained && expr->kind == EXPR_MATCH) {
        struct types_ty subject = {};
        struct type_error error = {};
        if (!inference_infer(expr->match.subject, scope, shapes, &subject, &error)
            || subject.kind != TYPES_TY_OPTION)
            return false;
        struct types_scope inner = types_scope_clone(scope);
        struct slice_ref_types_ty_triple_list pushed = {};
        PUSH(&pushed, {expr->match.var, {.kind = REF_LOCAL, .local = 0}, *subject.option});
        types_scope_push(&inner, pushed);
        return enums_accepts(want, expr->match.some, NULL, &inner, shapes, writer)
               && enums_accepts(want, expr->match.none, NULL, scope, shapes, writer);
    }
    if (constrained && expr->kind == EXPR_LET) {
        struct types_ty value = {};
        struct type_error error = {};
        if (!inference_infer(expr->let.value, scope, shapes, &value, &error))
            return false;
        struct types_scope inner = types_scope_clone(scope);
        struct slice_ref_types_ty_triple_list pushed = {};
        PUSH(&pushed, {expr->let.name, {.kind = REF_LOCAL, .local = 0}, value});
        types_scope_push(&inner, pushed);
        return enums_accepts(want, expr->let.body, NULL, &inner, shapes, writer);
    }
    if (want->kind == TYPES_TY_ENUM && expr->kind == EXPR_STR
        && !syntax_span_types_ty_map_has(shapes->defaulted_inputs, expr->str.span))
        return slice_list_has(want->enum_, expr->str.text);
    if (want->kind == TYPES_TY_OPTION && expr->kind == EXPR_SOME
        && !optional_chain_is_option(expr->some.value, scope, shapes))
        return enums_accepts(want->option, expr->some.value, NULL, scope, shapes, writer);
    if (want->kind == TYPES_TY_OPTION && expr->kind == EXPR_CALL
        && slice_equal(expr->call.name, BUILTIN_SOME)) {
        // Inference checked the arguments. A `some` argument is held by the option's item, or else judged as the option.
        EACH (arg, expr->call.args)
            if (!enums_accepts(want->option, arg, NULL, scope, shapes, writer)
                && !enums_accepts(want, arg, NULL, scope, shapes, writer))
                return false;
        return true;
    }
    if (want->kind == TYPES_TY_BOUNDED_LIST && expr->kind == EXPR_LIST
        && expr->list.items.count > want->bounded_list.maximum)
        return false;
    if ((want->kind == TYPES_TY_LIST || want->kind == TYPES_TY_BOUNDED_LIST) && expr->kind == EXPR_LIST) {
        const struct types_ty *item = want->kind == TYPES_TY_LIST ? want->list : want->bounded_list.item;
        EACH (x, expr->list.items)
            if (!enums_accepts(item, x, NULL, scope, shapes, false))
                return false;
        return true;
    }
    if (have)
        return enums_fits(want, expr, have, scope, shapes, writer);
    // Inference checked the arguments. Resource status reads take precedence over a fn.
    if (expr->kind == EXPR_CALL && slice_types_ty_list_types_ty_pair_map_has(shapes->fns, expr->call.name)
        && !failure_check(expr->call.name, expr->call.args, expr->call.span, scope, shapes).some) {
        const struct types_ty_list_types_ty_pair *fn =
            slice_types_ty_list_types_ty_pair_map_get(shapes->fns, expr->call.name);
        return enums_fits(want, expr, &fn->second, scope, shapes, writer);
    }
    struct types_ty inferred = {};
    struct type_error error = {};
    return inference_infer(expr, scope, shapes, &inferred, &error)
           && enums_fits(want, expr, &inferred, scope, shapes, writer);
}

// enums.rs:128-150
// Check the inputs of a call that only keeps existing items. Other calls need their inferred
// result type, even when they take the same inputs.
static struct bool_option enums_list_call(const struct types_ty *want, const struct expr *expr,
                                          const struct types_scope *scope,
                                          const struct types_shapes *shapes) {
    if (expr->kind != EXPR_CALL || !enums_contains(want)
        || slice_types_ty_list_types_ty_pair_map_has(shapes->fns, expr->call.name))
        return (struct bool_option){};
    // A slice can fit even when its input is longer than the destination.
    struct types_ty as_list = {};
    if (want->kind == TYPES_TY_BOUNDED_LIST) {
        as_list = (struct types_ty){.kind = TYPES_TY_LIST, .list = want->bounded_list.item};
        want = &as_list;
    }
    struct stdlib_option stdlib = stdlib_from_name(expr->call.name);
    if (!stdlib.some)
        return (struct bool_option){};
    const struct expr *args = expr->call.args.at;
    const uint32_t count = expr->call.args.count;
    if (want->kind == TYPES_TY_LIST) {
        if (stdlib.value == STDLIB_CONCAT && count == 2)
            return (struct bool_option){true,
                                        enums_accepts(want, &args[0], NULL, scope, shapes, false)
                                            && enums_accepts(want, &args[1], NULL, scope, shapes, false)};
        if ((stdlib.value == STDLIB_SLICE || stdlib.value == STDLIB_FILTER || stdlib.value == STDLIB_SORT_BY)
            && count >= 1)
            return (struct bool_option){true, enums_accepts(want, &args[0], NULL, scope, shapes, false)};
        if (stdlib.value == STDLIB_FLAT && count == 1) {
            struct types_ty nested = {.kind = TYPES_TY_LIST, .list = BOX(types_ty_clone(want))};
            return (struct bool_option){true, enums_accepts(&nested, &args[0], NULL, scope, shapes, false)};
        }
    }
    if (want->kind == TYPES_TY_OPTION && (stdlib.value == STDLIB_FIRST || stdlib.value == STDLIB_AT)
        && count >= 1) {
        struct types_ty items = {.kind = TYPES_TY_LIST, .list = want->option};
        return (struct bool_option){true, enums_accepts(&items, &args[0], NULL, scope, shapes, false)};
    }
    return (struct bool_option){};
}

// The items of a list literal compared with another, judged item by item.
struct enums_operand_items {
    struct expr_list others;
    const struct types_scope *scope;
    const struct types_shapes *shapes;
};

static bool enums_operand_item(void *context, size_t i, const struct expr *item, struct types_ty *out,
                               struct type_error *error) {
    const struct enums_operand_items *items = context;
    if (i < items->others.count)
        return enums_operand(item, &items->others.at[i], items->scope, items->shapes, out, error);
    return inference_infer(item, items->scope, items->shapes, out, error);
}

// enums.rs:155-182
bool enums_operand(const struct expr *e, const struct expr *opposite, const struct types_scope *scope,
                   const struct types_shapes *shapes, struct types_ty *out, struct type_error *error) {
    struct types_ty ty = {};
    if (e->kind == EXPR_LIST && opposite->kind == EXPR_LIST) {
        struct enums_operand_items items = {opposite->list.items, scope, shapes};
        struct types_ty item = {};
        TRY(lists_literal(e->list.items, enums_operand_item, &items, &item, error));
        ty = (struct types_ty){.kind = TYPES_TY_LIST, .list = BOX(item)};
    } else if (e->kind == EXPR_SOME && opposite->kind == EXPR_SOME) {
        struct types_ty item = {};
        TRY(enums_operand(e->some.value, opposite->some.value, scope, shapes, &item, error));
        TRY(held_value(&item, e->some.value, TEXT("`some(…)`"), error));
        ty = (struct types_ty){.kind = TYPES_TY_OPTION, .option = BOX(item)};
    } else {
        TRY(inference_infer(e, scope, shapes, &ty, error));
        TRY(enums_compare_literal(&ty, opposite, scope, shapes, error));
        *out = ty;
        return true;
    }
    TRY(types_shapes_bounded(shapes, &ty, expr_span(e), error));
    *out = ty;
    return true;
}

// enums.rs:187-224
bool enums_compare_literal(const struct types_ty *ty, const struct expr *expr,
                           const struct types_scope *scope, const struct types_shapes *shapes,
                           struct type_error *error) {
    if (ty->kind == TYPES_TY_OPTION && expr->kind == EXPR_SOME)
        return enums_compare_literal(ty->option, expr->some.value, scope, shapes, error);
    if ((ty->kind == TYPES_TY_LIST || ty->kind == TYPES_TY_BOUNDED_LIST) && expr->kind == EXPR_LIST) {
        const struct types_ty *item = ty->kind == TYPES_TY_LIST ? ty->list : ty->bounded_list.item;
        if (types_ty_contains_enum(item)) {
            EACH (value, expr->list.items)
                if (!enums_compare_literal(item, value, scope, shapes, error))
                    return false;
            return true;
        }
    }
    if (ty->kind == TYPES_TY_ENUM && expr->kind == EXPR_STR && !slice_list_has(ty->enum_, expr->str.text)
        && !syntax_span_types_ty_map_has(shapes->defaulted_inputs, expr->str.span)) {
        // In the expanded root a child's body reads its props as the
        // use passed them: the comparison is judged where it was written.
        if (shapes->expanded_comparison) {
            *shapes->expanded_comparison = true;
            return true;
        }
        struct slice suffix = scope->probing ? (struct slice){} : enums_meant(expr->str.text, ty->enum_);
        return sink_err(
            TEXT("type-enum-comparison"),
            format("{:?} is not a declared member of `{}`{}", expr->str.text, types_ty_text(ty), suffix),
            expr->str.span, error);
    }
    return true;
}

// enums.rs:232-267
void enums_check_authored_root(const struct ast_file *file, const struct expanded *expanded,
                               struct types *types, struct sink_sink *sink) {
    bool *candidate = TAKE(&types->shapes.expanded_comparison);
    if (!candidate)
        return;
    if (*candidate) {
        struct ast_component root = ast_component_clone(&file->components.at[0]);
        if (file->routes.some)
            INSERT(&root.states, 0, ast_binding_clone(&expanded->root.states.at[0]));
        struct sink_sink authored = {};
        struct inline_owner_list_option owners = {};
        if (root.states.count <= expanded->owners.count)
            owners = (struct inline_owner_list_option){true, SUBLIST(expanded->owners, 0, root.states.count)};
        component_check_component_with(&root, types, owners, types->components.at[0].actions, &authored);
        struct types_scope scope = types_component_scope(types, &expanded->root, &types->components.at[0]);
        struct slice_size_map index = uses_component_index(file);
        uses_walk_uses(root.view, &scope, types, file, index, true, &authored);
        struct ast_binding_ref_list bindings = ast_component_provider_bindings(&root);
        EACH (binding, bindings) {
            struct types_ty ty = {};
            struct type_error error = {};
            struct types_ty_type_error_result result = {};
            if (inference_infer(&(*binding)->expr, &scope, &types->shapes, &ty, &error))
                result = (struct types_ty_type_error_result){.ok = true, .value = ty};
            else
                result = (struct types_ty_type_error_result){.ok = false, .error = error};
            sink_sink_keep(&authored, result);
        }
        EACH (error, authored.errors)
            if (slice_equal(error->id, TEXT("type-enum-comparison")))
                sink_sink_push(sink, *error);
    }
    types->shapes.expanded_comparison = candidate;
}

// enums.rs:272-277
void enums_as_written(struct types *types, void (*check)(void *context, const struct types *),
                      void *context) {
    bool *deferred = TAKE(&types->shapes.expanded_comparison);
    check(context, types);
    types->shapes.expanded_comparison = deferred;
}

// enums.rs:282-287
struct slice enums_meant(struct slice value, struct slice_list members) {
    struct slice_option suggestion = spelling_suggestion(value, members);
    if (!suggestion.some)
        return (struct slice){};
    return format("; did you mean {:?}?", suggestion.value);
}

// enums.rs:291-293
struct slice enums_rejection(const struct types_ty *want, const struct expr *expr) {
    struct slice_option rejected = enums_rejected(want, expr);
    return rejected.some ? rejected.value : (struct slice){};
}

// enums.rs:296-315
struct slice enums_assignment_error(struct slice target, const struct types_ty *want, const struct expr *expr,
                                    const struct types_ty *have) {
    struct slice message =
        format("`{}` is `{}`, cannot assign `{}`", target, types_ty_text(want), types_ty_text(have));
    message = format("{}{}{}", message, ids_mismatch_hint(want, have), enums_literal_error(want, expr));
    if (want->kind == TYPES_TY_BOUNDED_LIST) {
        const uint32_t max = want->bounded_list.maximum;
        if (expr->kind == EXPR_LIST)
            return message;
        struct u32_option have_max = types_ty_list_maximum(have);
        if (have_max.some && have_max.value > max)
            return format("{}; cap the result to at most {} items with `.slice(0, {})` for the first or "
                          "`.slice(-{})` for the last (or `.prepend(item, {})` / `.toggle(item, {})`), or "
                          "raise the declared bound on `{}`",
                          message, max, max, max, max, max, target);
        if (have->kind == TYPES_TY_LIST)
            return format("{}; cap the list to at most {} items with `.slice(0, {})` for the first or "
                          "`.slice(-{})` for the last, so it fits `{}`",
                          message, max, max, max, types_ty_text(want));
    }
    return message;
}

// enums.rs:319-322
struct slice enums_initializer_error(struct slice state, const struct types_ty *want, const struct expr *expr,
                                     const struct types_ty *have) {
    struct slice hint = enums_literal_error(want, expr);
    return format("state `{}` is declared `{}`, and its initializer is `{}`{}: start it from a value of the "
                  "declared type, or declare the type it holds",
                  state, types_ty_text(want), types_ty_text(have), hint);
}

// enums.rs:324-333
static struct slice enums_literal_error(const struct types_ty *want, const struct expr *expr) {
    struct slice hint = enums_rejection(want, expr);
    if (want->kind == TYPES_TY_BOUNDED_LIST && expr->kind == EXPR_LIST
        && expr->list.items.count > want->bounded_list.maximum)
        return format("{}; list length {} exceeds the declared maximum {}", hint, expr->list.items.count,
                      want->bounded_list.maximum);
    return hint;
}

// enums.rs:335-351
struct slice_option enums_rejected(const struct types_ty *want, const struct expr *expr) {
    if (want->kind == TYPES_TY_ENUM && expr->kind == EXPR_STR && !slice_list_has(want->enum_, expr->str.text))
        return (struct slice_option){true, format("; {:?} is not a declared member{}", expr->str.text,
                                                  enums_meant(expr->str.text, want->enum_))};
    if (want->kind == TYPES_TY_OPTION && expr->kind == EXPR_SOME)
        return enums_rejected(want->option, expr->some.value);
    if ((want->kind == TYPES_TY_LIST || want->kind == TYPES_TY_BOUNDED_LIST) && expr->kind == EXPR_LIST) {
        const struct types_ty *inner = want->kind == TYPES_TY_LIST ? want->list : want->bounded_list.item;
        EACH (value, expr->list.items) {
            struct slice_option found = enums_rejected(inner, value);
            if (found.some)
                return found;
        }
        return (struct slice_option){};
    }
    if (expr->kind == EXPR_TERNARY) {
        struct slice_option first = enums_rejected(want, expr->ternary.yes);
        return first.some ? first : enums_rejected(want, expr->ternary.no);
    }
    if (expr->kind == EXPR_MATCH) {
        struct slice_option first = enums_rejected(want, expr->match.some);
        return first.some ? first : enums_rejected(want, expr->match.none);
    }
    if (expr->kind == EXPR_LET)
        return enums_rejected(want, expr->let.body);
    return (struct slice_option){};
}
