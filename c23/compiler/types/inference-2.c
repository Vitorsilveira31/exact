// contract/types/src/inference.rs
#include "types.h"

// inference.rs:340-407
bool inference_infer_recording_ternaries(const struct expr *e, const struct types_scope *scope,
                                         const struct types_shapes *shapes,
                                         struct expr_ref_types_ty_option_map *memo, struct types_ty *out,
                                         struct type_error *error) {
    switch (e->kind) {
    case EXPR_TERNARY: {
        struct types_ty tc;
        TRY(inference_infer(e->ternary.condition, scope, shapes, &tc, error));
        if (tc.kind != TYPES_TY_BOOL) {
            expr_ref_types_ty_option_map_put(memo, e, (struct types_ty_option){});
            return sink_err_for_type(&tc, TEXT("type-condition"),
                                     format("a condition must be a bool, given `{}`", types_ty_text(&tc)),
                                     expr_span(e->ternary.condition), error);
        }
        struct types_ty ta, tb;
        TRY(inference_infer_recording_ternaries(e->ternary.yes, scope, shapes, memo, &ta, error));
        TRY(inference_infer_recording_ternaries(e->ternary.no, scope, shapes, memo, &tb, error));
        struct types_ty_option unified = types_ty_unify(&ta, &tb);
        if (!unified.some) {
            expr_ref_types_ty_option_map_put(memo, e, (struct types_ty_option){});
            *error = inference_disagree(e, &ta, &tb);
            return false;
        }
        expr_ref_types_ty_option_map_put(memo, e,
                                         (struct types_ty_option){true, types_ty_clone(&unified.value)});
        *out = unified.value;
        return true;
    }
    case EXPR_MATCH: {
        struct types_ty ts;
        TRY(inference_infer(e->match.subject, scope, shapes, &ts, error));
        if (ts.kind != TYPES_TY_OPTION)
            return sink_err_for_type(&ts, TEXT("type-match-subject"),
                                     format("`match` needs an option, given `{}`", types_ty_text(&ts)),
                                     expr_span(e->match.subject), error);
        struct types_scope inner_scope = types_scope_clone(scope);
        types_scope_push(&inner_scope,
                         LIST_OF(struct slice_ref_types_ty_triple_list,
                                 {e->match.var, {REF_LOCAL, .local = 0}, types_ty_clone(ts.option)}));
        struct types_ty ta, tb;
        TRY(inference_infer_recording_ternaries(e->match.some, &inner_scope, shapes, memo, &ta, error));
        TRY(inference_infer_recording_ternaries(e->match.none, scope, shapes, memo, &tb, error));
        struct types_ty_option unified = types_ty_unify(&ta, &tb);
        if (!unified.some) {
            *error = inference_disagree(e, &ta, &tb);
            return false;
        }
        *out = unified.value;
        return true;
    }
    case EXPR_LET: {
        struct types_ty t;
        TRY(inference_infer_recording_ternaries(e->let.value, scope, shapes, memo, &t, error));
        struct types_scope inner = types_scope_clone(scope);
        types_scope_push(&inner, LIST_OF(struct slice_ref_types_ty_triple_list,
                                         {e->let.name, {REF_LOCAL, .local = 0}, t}));
        return inference_infer_recording_ternaries(e->let.body, &inner, shapes, memo, out, error);
    }
    case EXPR_TYPED: {
        struct types_ty t;
        TRY(inference_infer_recording_ternaries(e->typed.value, scope, shapes, memo, &t, error));
        return types_ascribe(&t, e->typed.value, &e->typed.type, shapes, e->typed.span, scope, out, error);
    }
    default:
        return inference_infer(e, scope, shapes, out, error);
    }
}

// inference.rs:411-458
bool inference_arms(const struct expr *e, const struct types_scope *scope, const struct types_shapes *shapes,
                    bool (*leaf)(const struct expr *, const struct types_scope *, const struct types_shapes *,
                                 struct types_ty *out, struct type_error *error),
                    struct types_ty_types_ty_pair *out, struct type_error *error) {
    switch (e->kind) {
    case EXPR_TERNARY: {
        // Naming the type defers a condition still `?` (a derive the fixpoint has
        // not settled) the way `Binary` does: the message carries `?`, the
        // round skips it, and the strict pass reports what never types.
        struct types_ty tc;
        TRY(inference_infer(e->ternary.condition, scope, shapes, &tc, error));
        if (tc.kind != TYPES_TY_BOOL)
            return sink_err_for_type(&tc, TEXT("type-condition"),
                                     format("a condition must be a bool, given `{}`", types_ty_text(&tc)),
                                     expr_span(e->ternary.condition), error);
        TRY(leaf(e->ternary.yes, scope, shapes, &out->first, error));
        TRY(leaf(e->ternary.no, scope, shapes, &out->second, error));
        return true;
    }
    case EXPR_MATCH: {
        struct types_ty ts;
        TRY(inference_infer(e->match.subject, scope, shapes, &ts, error));
        if (ts.kind != TYPES_TY_OPTION)
            return sink_err_for_type(&ts, TEXT("type-match-subject"),
                                     format("`match` needs an option, given `{}`", types_ty_text(&ts)),
                                     expr_span(e->match.subject), error);
        struct types_scope inner_scope = types_scope_clone(scope);
        types_scope_push(&inner_scope,
                         LIST_OF(struct slice_ref_types_ty_triple_list,
                                 {e->match.var, {REF_LOCAL, .local = 0}, types_ty_clone(ts.option)}));
        TRY(leaf(e->match.some, &inner_scope, shapes, &out->first, error));
        TRY(leaf(e->match.none, scope, shapes, &out->second, error));
        return true;
    }
    default:
        UNREACHABLE("a ternary or a `match`");
    }
}

// inference.rs:461-471
struct type_error inference_disagree(const struct expr *e, const struct types_ty *ta,
                                     const struct types_ty *tb) {
    struct slice what = e->kind == EXPR_MATCH ? TEXT("`match` arms disagree") : TEXT("branches disagree");
    return type_error_new(TEXT("type-branches"),
                          format("{}: `{}` and `{}`", what, types_ty_text(ta), types_ty_text(tb)),
                          expr_span(e));
}
