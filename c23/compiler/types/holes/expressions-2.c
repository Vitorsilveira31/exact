// contract/types/src/holes/expressions.rs
#include "../types.h"

// expressions.rs:299-479
void hole_walker_check_call_expr(struct hole_walker *self, struct slice name, struct expr_list args,
                                 const struct expected *expected, const struct types_scope *scope,
                                 const struct ast_component *comp) {
    // Shape record constructor (positional, named, or copy-update).
    struct slice_types_ty_pair_list *fields =
        slice_slice_types_ty_pair_list_map_get(self->types->shapes.map, name);
    if (fields) {
        bool has_named = false;
        EACH (arg, args)
            has_named |= arg->kind == EXPR_NAMED_ARG;
        if (has_named) {
            EACH (arg, args) {
                if (arg->kind == EXPR_NAMED_ARG) {
                    struct expected exp = {EXPECTED_ANY};
                    for (uint32_t f = 0; f < fields->count; f++) {
                        if (slice_equal(fields->at[f].first, arg->named_arg.name)) {
                            exp = (struct expected){EXPECTED_TY, .ty = types_ty_clone(&fields->at[f].second)};
                            break;
                        }
                    }
                    hole_walker_check_expr(self, arg->named_arg.value, &exp,
                                           format("{}.{}", name, arg->named_arg.name), scope, comp);
                } else {
                    struct expected exp = {EXPECTED_TY, .ty = {TYPES_TY_RECORD, .record = name}};
                    hole_walker_check_expr(self, arg, &exp, format("{} base", name), scope, comp);
                }
            }
        } else {
            for (uint32_t i = 0; i < args.count; i++) {
                struct slice fname = TEXT("arg");
                struct expected exp = {EXPECTED_ANY};
                if (i < fields->count) {
                    fname = fields->at[i].first;
                    exp = (struct expected){EXPECTED_TY, .ty = types_ty_clone(&fields->at[i].second)};
                }
                hole_walker_check_expr(self, &args.at[i], &exp, format("{}.{}", name, fname), scope, comp);
            }
        }
        return;
    }

    // Top-level `fn` call.
    struct types_ty_list_types_ty_pair *sig =
        slice_types_ty_list_types_ty_pair_map_get(self->types->shapes.fns, name);
    if (sig) {
        for (uint32_t i = 0; i < args.count; i++) {
            struct expected exp = {EXPECTED_ANY};
            if (i < sig->first.count && sig->first.at[i].kind != TYPES_TY_UNKNOWN)
                exp = (struct expected){EXPECTED_TY, .ty = types_ty_clone(&sig->first.at[i])};
            hole_walker_check_expr(self, &args.at[i], &exp, format("fn {} arg", name), scope, comp);
        }
        return;
    }

    // Higher-order list callbacks (`map`, `filter`, `find`, `some`, `every`, `sortBy`).
    if (slice_in(name, "map", "filter", "find", "some", "every", "sortBy") && args.count >= 2) {
        struct expected list_of = {EXPECTED_LIST_OF};
        hole_walker_check_expr(self, &args.at[0], &list_of, format("{} list", name), scope, comp);
        struct types_ty elem_ty = {TYPES_TY_UNKNOWN};
        struct types_ty list_ty = {};
        struct type_error refusal;
        if (inference_infer(&args.at[0], scope, &self->types->shapes, &list_ty, &refusal)
            && (list_ty.kind == TYPES_TY_LIST || list_ty.kind == TYPES_TY_BOUNDED_LIST))
            elem_ty = list_ty.kind == TYPES_TY_LIST ? *list_ty.list : *list_ty.bounded_list.item;
        struct expr *callback = &args.at[1];
        if (callback->kind == EXPR_ARROW) {
            struct types_scope cb_scope = types_scope_clone(scope);
            if (callback->arrow.params.count)
                cb_scope = holes_scope_with(&cb_scope, callback->arrow.params.at[0],
                                            (struct ref){REF_ITEM, .item = 0}, elem_ty);
            if (callback->arrow.params.count > 1)
                cb_scope =
                    holes_scope_with(&cb_scope, callback->arrow.params.at[1],
                                     (struct ref){REF_INDEX, .index = 0}, (struct types_ty){TYPES_TY_NUMBER});
            struct expected cb_exp = {EXPECTED_ANY};
            if (slice_in(name, "filter", "find", "some", "every"))
                cb_exp = (struct expected){EXPECTED_TY, .ty = {TYPES_TY_BOOL}};
            else if (slice_is(name, "sortBy"))
                cb_exp = (struct expected){EXPECTED_NUMERIC_OR_STRING};
            else if (slice_is(name, "map")) {
                const struct types_ty *concrete = expected_concrete_ty(expected);
                if (concrete && concrete->kind == TYPES_TY_LIST)
                    cb_exp = (struct expected){EXPECTED_TY, .ty = types_ty_clone(concrete->list)};
                else if (concrete && concrete->kind == TYPES_TY_BOUNDED_LIST)
                    cb_exp =
                        (struct expected){EXPECTED_TY, .ty = types_ty_clone(concrete->bounded_list.item)};
            }
            hole_walker_check_expr(self, callback->arrow.body, &cb_exp, format("{} callback", name),
                                   &cb_scope, comp);
        } else {
            struct expected any = {EXPECTED_ANY};
            hole_walker_check_expr(self, &args.at[1], &any, format("{} callback", name), scope, comp);
        }
        for (uint32_t i = 2; i < args.count; i++) {
            struct expected text = {EXPECTED_TY, .ty = {TYPES_TY_STRING}};
            hole_walker_check_expr(self, &args.at[i], &text, format("{} arg", name), scope, comp);
        }
        return;
    }

    // First-order stdlib functions with known parameter types.
    if (slice_in(name, "min", "max", "floor", "ceil", "round", "toFixed")) {
        struct expected number = {EXPECTED_TY, .ty = {TYPES_TY_NUMBER}};
        EACH (arg, args)
            hole_walker_check_expr(self, arg, &number, format("{} arg", name), scope, comp);
        return;
    }
    if (slice_in(name, "trim", "toLowerCase", "toUpperCase", "parseNumber", "startsWith", "endsWith", "split",
                 "replaceAll", "normalize", "foldAccents", "graphemes", "isIdeographic", "canonicalLocale",
                 "langOf")) {
        struct expected text = {EXPECTED_TY, .ty = {TYPES_TY_STRING}};
        EACH (arg, args)
            hole_walker_check_expr(self, arg, &text, format("{} arg", name), scope, comp);
        return;
    }
    if (slice_is(name, "firstGraphemes") && args.count == 2) {
        struct expected text = {EXPECTED_TY, .ty = {TYPES_TY_STRING}};
        struct expected count = {EXPECTED_TY, .ty = {TYPES_TY_NUMBER}};
        hole_walker_check_expr(self, &args.at[0], &text, TEXT("firstGraphemes text"), scope, comp);
        hole_walker_check_expr(self, &args.at[1], &count, TEXT("firstGraphemes count"), scope, comp);
        return;
    }
    if (slice_is(name, "at") && args.count == 2) {
        struct expected list_of = {EXPECTED_LIST_OF};
        struct expected index = {EXPECTED_TY, .ty = {TYPES_TY_NUMBER}};
        hole_walker_check_expr(self, &args.at[0], &list_of, TEXT("at list"), scope, comp);
        hole_walker_check_expr(self, &args.at[1], &index, TEXT("at index"), scope, comp);
        return;
    }
    if (slice_is(name, "includes") && args.count == 2) {
        struct expected recv_exp = {EXPECTED_ANY};
        struct types_ty inferred = {};
        struct type_error refusal;
        if (inference_infer(&args.at[1], scope, &self->types->shapes, &inferred, &refusal)
            && inferred.kind != TYPES_TY_UNKNOWN && args.at[0].kind == EXPR_CALL
            && slice_is(args.at[0].call.name, "map"))
            recv_exp = (struct expected){EXPECTED_TY, .ty = {TYPES_TY_LIST, .list = BOX(inferred)}};
        hole_walker_check_expr(self, &args.at[0], &recv_exp, TEXT("includes receiver"), scope, comp);
        struct expected needle_exp = {EXPECTED_ANY};
        struct types_ty receiver = {};
        if (inference_infer(&args.at[0], scope, &self->types->shapes, &receiver, &refusal)) {
            if (receiver.kind == TYPES_TY_LIST)
                needle_exp = (struct expected){EXPECTED_TY, .ty = *receiver.list};
            else if (receiver.kind == TYPES_TY_BOUNDED_LIST)
                needle_exp = (struct expected){EXPECTED_TY, .ty = *receiver.bounded_list.item};
            else if (receiver.kind == TYPES_TY_STRING)
                needle_exp = (struct expected){EXPECTED_TY, .ty = {TYPES_TY_STRING}};
        }
        hole_walker_check_expr(self, &args.at[1], &needle_exp, TEXT("includes value"), scope, comp);
        return;
    }

    // Component action / action prop call (e.g. handler `press=setAge(?)`).
    hole_walker_check_action_or_cmd_args(self, name, args, scope, comp);
}
