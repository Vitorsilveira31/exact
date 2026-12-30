// contract/types/src/checks/values.rs
#include "../types.h"

// values.rs:10-38
bool values_glass_group_value(const struct expr *e, const struct types_scope *scope,
                              const struct types_shapes *shapes, struct types_ty *out,
                              struct type_error *error) {
    switch (e->kind) {
    case EXPR_STR:
        if (slice_is(e->str.text, "auto")) {
            *out = (struct types_ty){TYPES_TY_NUMBER};
            return true;
        }
        break;
    case EXPR_TERNARY:
    case EXPR_MATCH: {
        struct types_ty_types_ty_pair arms;
        if (!inference_arms(e, scope, shapes, values_glass_group_value, &arms, error))
            return false;
        const struct types_ty *a = &arms.first, *b = &arms.second;
        struct types_ty_option unified = types_ty_unify(a, b);
        if (unified.some) {
            *out = unified.value;
            return true;
        }
        bool either = (a->kind == TYPES_TY_NUMBER && types_ty_is_string(b))
                      || (types_ty_is_string(a) && b->kind == TYPES_TY_NUMBER);
        if (either) {
            *out = (struct types_ty){TYPES_TY_UNKNOWN};
            return true;
        }
        *error = inference_disagree(e, a, b);
        return false;
    }
    case EXPR_LET: {
        struct types_ty t;
        bool typed = checks_values_spacing_tree(e->let.value)
                         ? values_glass_group_value(e->let.value, scope, shapes, &t, error)
                         : inference_infer(e->let.value, scope, shapes, &t, error);
        if (!typed)
            return false;
        struct types_scope inner = types_scope_clone(scope);
        struct slice_ref_types_ty_triple_list names = {};
        PUSH(&names, {e->let.name, {REF_LOCAL, .local = 0}, t});
        types_scope_push(&inner, names);
        return values_glass_group_value(e->let.body, &inner, shapes, out, error);
    }
    default:
        break;
    }
    return inference_infer(e, scope, shapes, out, error);
}

// values.rs:43-52
// Whether a value is a spacing as written: `"auto"`, a number, or a choice
// of them — so a `let` binding one is rewritten and one binding a condition
// is not.
bool checks_values_spacing_tree(const struct expr *e) {
    switch (e->kind) {
    case EXPR_STR:
        return slice_is(e->str.text, "auto");
    case EXPR_NUMBER:
        return true;
    case EXPR_UNARY:
        return e->unary.operand->kind == EXPR_NUMBER;
    case EXPR_TERNARY:
        return checks_values_spacing_tree(e->ternary.yes) && checks_values_spacing_tree(e->ternary.no);
    case EXPR_MATCH:
        return checks_values_spacing_tree(e->match.some) && checks_values_spacing_tree(e->match.none);
    default:
        return false;
    }
}

// values.rs:61-84
// A style row is one CSS value space — a length or a keyword — so a style
// attribute's ternary or `match` may put a number in one arm and a string
// in the other; lowering checks each literal against the row and the
// runner converts each value; `none` clears a row, as a one-sided class does.
// Arms that disagree otherwise are refused as
// any expression's are. A `let` around the choice (a shared derive's or
// prop's) leaves its arms the value's.
bool checks_values_style_value(const struct expr *e, const struct types_scope *scope,
                               const struct types_shapes *shapes, struct types_ty *out,
                               struct type_error *error) {
    if (e->kind == EXPR_NONE) {
        *out = (struct types_ty){TYPES_TY_UNKNOWN};
        return true;
    }
    if (e->kind == EXPR_LET) {
        struct types_ty t;
        if (!inference_infer(e->let.value, scope, shapes, &t, error))
            return false;
        struct types_scope inner = types_scope_clone(scope);
        struct slice_ref_types_ty_triple_list names = {};
        PUSH(&names, {e->let.name, {REF_LOCAL, .local = 0}, t});
        types_scope_push(&inner, names);
        return checks_values_style_value(e->let.body, &inner, shapes, out, error);
    }
    if (e->kind != EXPR_TERNARY && e->kind != EXPR_MATCH)
        return inference_infer(e, scope, shapes, out, error);
    struct types_ty_types_ty_pair arms;
    if (!inference_arms(e, scope, shapes, checks_values_style_value, &arms, error))
        return false;
    const struct types_ty *a = &arms.first, *b = &arms.second;
    struct types_ty_option unified = types_ty_unify(a, b);
    if (unified.some) {
        *out = unified.value;
        return true;
    }
    bool dimension_a = a->kind == TYPES_TY_NUMBER || types_ty_is_string(a);
    bool dimension_b = b->kind == TYPES_TY_NUMBER || types_ty_is_string(b);
    if (dimension_a && dimension_b) {
        *out = (struct types_ty){TYPES_TY_UNKNOWN};
        return true;
    }
    *error = inference_disagree(e, a, b);
    return false;
}
