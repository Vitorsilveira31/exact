// contract/types/src/refinements/eval.rs
#include "../types.h"

static void refinements_checker_apply_narrow(const struct refinements_checker *self, const struct expr *cond,
                                             bool truth, struct slice_var_fact_map *env,
                                             const struct types_scope *scope);
static void refinements_checker_narrow_seq(const struct refinements_checker *self,
                                           struct slice_var_fact_map *env, struct slice name, bool non_empty);
static void refinements_checker_narrow_comparison(const struct refinements_checker *self, enum bin_op op,
                                                  const struct expr *a, const struct expr *b, bool truth,
                                                  struct slice_var_fact_map *env,
                                                  const struct types_scope *scope);
static struct bin_op_option eval_flip_cmp(enum bin_op op);
static bool eval_is_empty_literal(const struct expr *e);
static struct slice_option eval_length_target_ident(const struct expr *e);
static struct f64_option eval_literal_number(const struct expr *e);
static struct slice_bool_pair_option eval_extract_seq_guard(enum bin_op op, const struct expr *a,
                                                            const struct expr *b, bool truth);

// eval.rs:353-357
struct slice_var_fact_map refinements_checker_narrow_true(const struct refinements_checker *self,
                                                          const struct expr *cond,
                                                          struct slice_var_fact_map env,
                                                          const struct types_scope *scope) {
    struct slice_var_fact_map out = slice_var_fact_map_clone(env);
    refinements_checker_apply_narrow(self, cond, true, &out, scope);
    return out;
}

// eval.rs:359-363
struct slice_var_fact_map refinements_checker_narrow_false(const struct refinements_checker *self,
                                                           const struct expr *cond,
                                                           struct slice_var_fact_map env,
                                                           const struct types_scope *scope) {
    struct slice_var_fact_map out = slice_var_fact_map_clone(env);
    refinements_checker_apply_narrow(self, cond, false, &out, scope);
    return out;
}

// eval.rs:365-389
static void refinements_checker_apply_narrow(const struct refinements_checker *self, const struct expr *cond,
                                             bool truth, struct slice_var_fact_map *env,
                                             const struct types_scope *scope) {
    cond = eval_strip_typed(cond);
    if (cond->kind == EXPR_UNARY && cond->unary.op == UN_OP_NOT) {
        refinements_checker_apply_narrow(self, cond->unary.operand, !truth, env, scope);
        return;
    }
    if (cond->kind == EXPR_BINARY && cond->binary.op == BIN_OP_AND && truth) {
        refinements_checker_apply_narrow(self, cond->binary.left, true, env, scope);
        refinements_checker_apply_narrow(self, cond->binary.right, true, env, scope);
        return;
    }
    if (cond->kind == EXPR_BINARY && cond->binary.op == BIN_OP_OR && !truth) {
        refinements_checker_apply_narrow(self, cond->binary.left, false, env, scope);
        refinements_checker_apply_narrow(self, cond->binary.right, false, env, scope);
        return;
    }
    if (cond->kind == EXPR_CALL && slice_is(cond->call.name, "isEmpty") && cond->call.args.count == 1) {
        const struct expr *arg = eval_strip_typed(&cond->call.args.at[0]);
        if (arg->kind == EXPR_IDENT)
            refinements_checker_narrow_seq(self, env, arg->ident.name, !truth);
        return;
    }
    if (cond->kind == EXPR_BINARY)
        refinements_checker_narrow_comparison(self, cond->binary.op, eval_strip_typed(cond->binary.left),
                                              eval_strip_typed(cond->binary.right), truth, env, scope);
}

// eval.rs:391-399
static void refinements_checker_narrow_seq(const struct refinements_checker *self,
                                           struct slice_var_fact_map *env, struct slice name,
                                           bool non_empty) {
    struct var_fact_option found = refinements_checker_fact(self, *env, name);
    struct var_fact value = found.some ? found.value : var_fact_default();
    value.seq = non_empty ? SEQ_FACT_NON_EMPTY : SEQ_FACT_EMPTY;
    slice_var_fact_map_put(env, name, value);
}

// eval.rs:401-487
static void refinements_checker_narrow_comparison(const struct refinements_checker *self, enum bin_op op,
                                                  const struct expr *a, const struct expr *b, bool truth,
                                                  struct slice_var_fact_map *env,
                                                  const struct types_scope *scope) {
    // 1. Sequence emptiness checks (`s != ""`, `s == ""`, `s.length > 0`, `length(s) >= 1`).
    struct slice_bool_pair_option guard = eval_extract_seq_guard(op, a, b, truth);
    if (guard.some) {
        refinements_checker_narrow_seq(self, env, guard.value.first, guard.value.second);
        return;
    }

    // 2. Numeric ordered comparison: `var <op> bound` or `bound <op> var`.
    struct slice var;
    enum bin_op eff_op;
    const struct expr *bound_expr;
    if (a->kind == EXPR_IDENT) {
        var = a->ident.name;
        eff_op = op;
        bound_expr = b;
    } else if (b->kind == EXPR_IDENT) {
        struct bin_op_option flipped = eval_flip_cmp(op);
        if (!flipped.some)
            return;
        var = b->ident.name;
        eff_op = flipped.value;
        bound_expr = a;
    } else {
        return;
    }

    struct interval bound = refinements_checker_eval_fact(self, bound_expr, *env, scope).num;
    if (!interval_is_finite(bound))
        return;
    struct var_fact_option found = refinements_checker_fact(self, *env, var);
    struct var_fact cur = found.some ? found.value : var_fact_default();

    if (truth) {
        struct interval iv = cur.num;
        switch (eff_op) {
        case BIN_OP_GE:
            iv.lo = fmax(iv.lo, bound.lo);
            iv.not_nan = true;
            break;
        case BIN_OP_GT:
            iv.lo = fmax(iv.lo, domain_round_up(bound.lo));
            iv.not_nan = true;
            break;
        case BIN_OP_LE:
            iv.hi = fmin(iv.hi, bound.hi);
            iv.not_nan = true;
            break;
        case BIN_OP_LT:
            iv.hi = fmin(iv.hi, domain_round_down(bound.hi));
            iv.not_nan = true;
            break;
        case BIN_OP_EQ:
            iv.lo = fmax(iv.lo, bound.lo);
            iv.hi = fmin(iv.hi, bound.hi);
            iv.not_nan = true;
            break;
        default:
            return;
        }
        slice_var_fact_map_put(env, var, (struct var_fact){.num = iv, .seq = cur.seq});
    } else {
        // NaN-safe dual narrowing in `else`: ONLY sound when `cur.num.not_nan` already holds!
        // If `var` could be `NaN`, `!(NaN >= lo)` is true while `var` is STILL `NaN`.
        if (!cur.num.not_nan)
            return;
        struct interval iv = cur.num;
        switch (eff_op) {
        case BIN_OP_GE:
            iv.hi = fmin(iv.hi, domain_round_down(bound.hi));
            break;
        case BIN_OP_GT:
            iv.hi = fmin(iv.hi, bound.hi);
            break;
        case BIN_OP_LE:
            iv.lo = fmax(iv.lo, domain_round_up(bound.lo));
            break;
        case BIN_OP_LT:
            iv.lo = fmax(iv.lo, bound.lo);
            break;
        default:
            return;
        }
        slice_var_fact_map_put(env, var, (struct var_fact){.num = iv, .seq = cur.seq});
    }
}

// eval.rs:490-494
struct types_scope eval_scope_with(const struct types_scope *scope, struct slice name, struct types_ty ty) {
    struct types_scope next = types_scope_clone(scope);
    struct slice_ref_types_ty_triple_list names = {};
    PUSH(&names, {name, {.kind = REF_LOCAL, .local = 0}, ty});
    types_scope_push(&next, names);
    return next;
}

// eval.rs:496-501
const struct expr *eval_strip_typed(const struct expr *e) {
    while (e->kind == EXPR_TYPED)
        e = e->typed.value;
    return e;
}

// eval.rs:503-507
bool eval_is_negation_pair(const struct expr *a, const struct expr *b) {
    a = eval_strip_typed(a);
    b = eval_strip_typed(b);
    return (a->kind == EXPR_UNARY && a->unary.op == UN_OP_NEG
            && expr_equal(eval_strip_typed(a->unary.operand), b))
           || (b->kind == EXPR_UNARY && b->unary.op == UN_OP_NEG
               && expr_equal(eval_strip_typed(b->unary.operand), a));
}

// eval.rs:509-519
static struct bin_op_option eval_flip_cmp(enum bin_op op) {
    switch (op) {
    case BIN_OP_LT:
        return (struct bin_op_option){true, BIN_OP_GT};
    case BIN_OP_LE:
        return (struct bin_op_option){true, BIN_OP_GE};
    case BIN_OP_GT:
        return (struct bin_op_option){true, BIN_OP_LT};
    case BIN_OP_GE:
        return (struct bin_op_option){true, BIN_OP_LE};
    case BIN_OP_EQ:
        return (struct bin_op_option){true, BIN_OP_EQ};
    case BIN_OP_NE:
        return (struct bin_op_option){true, BIN_OP_NE};
    default:
        return (struct bin_op_option){};
    }
}

// eval.rs:521-523
static bool eval_is_empty_literal(const struct expr *e) {
    return (e->kind == EXPR_STR && e->str.text.length == 0)
           || (e->kind == EXPR_LIST && e->list.items.count == 0);
}

// eval.rs:525-543
static struct slice_option eval_length_target_ident(const struct expr *e) {
    e = eval_strip_typed(e);
    if (e->kind == EXPR_MEMBER && slice_is(e->member.field, "length")) {
        const struct expr *obj = eval_strip_typed(e->member.base);
        if (obj->kind == EXPR_IDENT)
            return (struct slice_option){true, obj->ident.name};
        return (struct slice_option){};
    }
    if (e->kind == EXPR_CALL && slice_is(e->call.name, "length") && e->call.args.count == 1) {
        const struct expr *arg = eval_strip_typed(&e->call.args.at[0]);
        if (arg->kind == EXPR_IDENT)
            return (struct slice_option){true, arg->ident.name};
    }
    return (struct slice_option){};
}

// eval.rs:545-550
static struct f64_option eval_literal_number(const struct expr *e) {
    e = eval_strip_typed(e);
    if (e->kind == EXPR_NUMBER)
        return (struct f64_option){true, e->number.value};
    return (struct f64_option){};
}

// eval.rs:552-608
static struct slice_bool_pair_option eval_extract_seq_guard(enum bin_op op, const struct expr *a,
                                                            const struct expr *b, bool truth) {
    // `s != ""` / `s == ""` / `xs != []` / `xs == []`
    if (op == BIN_OP_NE) {
        if (a->kind == EXPR_IDENT && eval_is_empty_literal(b))
            return (struct slice_bool_pair_option){true, {a->ident.name, truth}};
        if (b->kind == EXPR_IDENT && eval_is_empty_literal(a))
            return (struct slice_bool_pair_option){true, {b->ident.name, truth}};
    }
    if (op == BIN_OP_EQ) {
        if (a->kind == EXPR_IDENT && eval_is_empty_literal(b))
            return (struct slice_bool_pair_option){true, {a->ident.name, !truth}};
        if (b->kind == EXPR_IDENT && eval_is_empty_literal(a))
            return (struct slice_bool_pair_option){true, {b->ident.name, !truth}};
    }

    // `s.length > 0`, `s.length >= 1`, `s.length != 0`, `s.length == 0`, `s.length <= 0`
    struct slice var;
    enum bin_op eff_op;
    double n;
    struct slice_option target = eval_length_target_ident(a);
    struct f64_option number = eval_literal_number(b);
    if (target.some && number.some) {
        var = target.value;
        eff_op = op;
        n = number.value;
    } else {
        struct f64_option literal = eval_literal_number(a);
        struct slice_option length = eval_length_target_ident(b);
        struct bin_op_option flipped = eval_flip_cmp(op);
        if (!(literal.some && length.some && flipped.some))
            return (struct slice_bool_pair_option){};
        var = length.value;
        eff_op = flipped.value;
        n = literal.value;
    }

    switch (eff_op) {
    case BIN_OP_GT:
        if (!(n >= 0.0))
            return (struct slice_bool_pair_option){};
        if (truth)
            return (struct slice_bool_pair_option){true, {var, true}};
        if (n == 0.0)
            return (struct slice_bool_pair_option){true, {var, false}};
        return (struct slice_bool_pair_option){};
    case BIN_OP_GE:
        if (!(n >= 1.0))
            return (struct slice_bool_pair_option){};
        if (truth)
            return (struct slice_bool_pair_option){true, {var, true}};
        if (n == 1.0)
            return (struct slice_bool_pair_option){true, {var, false}};
        return (struct slice_bool_pair_option){};
    case BIN_OP_NE:
        if (n == 0.0)
            return (struct slice_bool_pair_option){true, {var, truth}};
        return (struct slice_bool_pair_option){};
    case BIN_OP_EQ:
        if (n == 0.0)
            return (struct slice_bool_pair_option){true, {var, !truth}};
        return (struct slice_bool_pair_option){};
    case BIN_OP_LE:
        if (n <= 0.0)
            return (struct slice_bool_pair_option){true, {var, !truth}};
        return (struct slice_bool_pair_option){};
    default:
        return (struct slice_bool_pair_option){};
    }
}
