// contract/types/src/refinements/eval.rs
#include "../types.h"
#include <float.h>

static struct interval refinements_checker_eval_length_interval(const struct refinements_checker *self,
                                                                const struct expr *obj,
                                                                struct slice_var_fact_map env,
                                                                const struct types_scope *scope);
static struct var_fact refinements_checker_eval_call_fact(const struct refinements_checker *self,
                                                          struct slice name, struct expr_list args,
                                                          struct slice_var_fact_map env,
                                                          const struct types_scope *scope);

// The sequence fact of `a + b` on text, and of `concat(a, b)`.
static enum seq_fact concat_seq(enum seq_fact a, enum seq_fact b) {
    if (a == SEQ_FACT_NON_EMPTY || b == SEQ_FACT_NON_EMPTY)
        return SEQ_FACT_NON_EMPTY;
    if (a == SEQ_FACT_EMPTY && b == SEQ_FACT_EMPTY)
        return SEQ_FACT_EMPTY;
    return SEQ_FACT_UNKNOWN;
}

// eval.rs:10-227
struct var_fact refinements_checker_eval_fact(const struct refinements_checker *self, const struct expr *expr,
                                              struct slice_var_fact_map env,
                                              const struct types_scope *scope) {
    expr = eval_strip_typed(expr);
    switch (expr->kind) {
    case EXPR_NUMBER:
        return (struct var_fact){.num = interval_point(expr->number.value), .seq = SEQ_FACT_UNKNOWN};
    case EXPR_STR:
        return (struct var_fact){.num = interval_top(),
                                 .seq = expr->str.text.length ? SEQ_FACT_NON_EMPTY : SEQ_FACT_EMPTY};
    case EXPR_LIST:
        return (struct var_fact){.num = interval_top(),
                                 .seq = expr->list.items.count ? SEQ_FACT_NON_EMPTY : SEQ_FACT_EMPTY};
    case EXPR_TEMPLATE: {
        bool any_non_empty = false;
        bool all_empty = true;
        EACH (p, expr->template.parts) {
            if (p->kind == TEMPLATE_PART_TEXT) {
                if (p->text.length) {
                    any_non_empty = true;
                    all_empty = false;
                }
                continue;
            }
            const struct expr *e = &p->expr;
            struct var_fact f = refinements_checker_eval_fact(self, e, env, scope);
            struct types_ty ty = {};
            struct type_error error = {};
            bool always_non_empty_ty = inference_infer(e, scope, &self->types->shapes, &ty, &error)
                                       && (ty.kind == TYPES_TY_NUMBER || ty.kind == TYPES_TY_BOOL);
            if (f.seq == SEQ_FACT_NON_EMPTY || always_non_empty_ty) {
                any_non_empty = true;
                all_empty = false;
            } else if (f.seq != SEQ_FACT_EMPTY) {
                all_empty = false;
            }
        }
        enum seq_fact seq = any_non_empty ? SEQ_FACT_NON_EMPTY
                            : all_empty   ? SEQ_FACT_EMPTY
                                          : SEQ_FACT_UNKNOWN;
        return (struct var_fact){.num = interval_top(), .seq = seq};
    }
    case EXPR_IDENT: {
        struct var_fact_option known = refinements_checker_fact(self, env, expr->ident.name);
        if (known.some)
            return known.value;
        const struct types_ty_u8_list_pair *data = types_shapes_data(&self->types->shapes, expr->ident.name);
        if (!data)
            return var_fact_default();
        struct plan_value val = {};
        struct plan_error error = {};
        if (!plan_value_from_bytes(data->second, &val, &error))
            return var_fact_from_ty(&data->first);
        if (val.kind == PLAN_VALUE_NUMBER && isfinite(val.number))
            return (struct var_fact){.num = interval_point(val.number), .seq = SEQ_FACT_UNKNOWN};
        struct slice_option text = plan_value_as_str(&val);
        if (text.some)
            return (struct var_fact){.num = interval_top(),
                                     .seq = text.value.length ? SEQ_FACT_NON_EMPTY : SEQ_FACT_EMPTY};
        if (val.kind == PLAN_VALUE_LIST)
            return (struct var_fact){.num = interval_top(),
                                     .seq = val.list.count ? SEQ_FACT_NON_EMPTY : SEQ_FACT_EMPTY};
        return var_fact_from_ty(&data->first);
    }
    case EXPR_UNARY:
        if (expr->unary.op != UN_OP_NEG)
            return var_fact_default();
        return (struct var_fact){
            .num = interval_neg(refinements_checker_eval_fact(self, expr->unary.operand, env, scope).num),
            .seq = SEQ_FACT_UNKNOWN};
    case EXPR_BINARY: {
        const struct expr *a = expr->binary.left;
        const struct expr *b = expr->binary.right;
        struct var_fact fa = refinements_checker_eval_fact(self, a, env, scope);
        struct var_fact fb = refinements_checker_eval_fact(self, b, env, scope);
        switch (expr->binary.op) {
        case BIN_OP_ADD: {
            struct types_ty ta = {};
            struct type_error error = {};
            const struct expr *sa = eval_strip_typed(a);
            const struct expr *sb = eval_strip_typed(b);
            bool is_str =
                (inference_infer(a, scope, &self->types->shapes, &ta, &error) && ta.kind == TYPES_TY_STRING)
                || sa->kind == EXPR_STR || sa->kind == EXPR_TEMPLATE || sb->kind == EXPR_STR
                || sb->kind == EXPR_TEMPLATE;
            if (is_str)
                return (struct var_fact){.num = interval_top(), .seq = concat_seq(fa.seq, fb.seq)};
            return (struct var_fact){.num = interval_add(fa.num, fb.num), .seq = SEQ_FACT_UNKNOWN};
        }
        case BIN_OP_SUB:
            return (struct var_fact){.num = interval_sub(fa.num, fb.num), .seq = SEQ_FACT_UNKNOWN};
        case BIN_OP_MUL:
            return (struct var_fact){.num = interval_mul(fa.num, fb.num), .seq = SEQ_FACT_UNKNOWN};
        case BIN_OP_DIV:
            return (struct var_fact){.num = interval_div(fa.num, fb.num), .seq = SEQ_FACT_UNKNOWN};
        case BIN_OP_REM:
            return (struct var_fact){.num = interval_rem(fa.num, fb.num), .seq = SEQ_FACT_UNKNOWN};
        default:
            return var_fact_default();
        }
    }
    case EXPR_TERNARY: {
        struct slice_var_fact_map then_env =
            refinements_checker_narrow_true(self, expr->ternary.condition, env, scope);
        struct slice_var_fact_map else_env =
            refinements_checker_narrow_false(self, expr->ternary.condition, env, scope);
        struct var_fact ft = refinements_checker_eval_fact(self, expr->ternary.yes, then_env, scope);
        struct var_fact fe = refinements_checker_eval_fact(self, expr->ternary.no, else_env, scope);
        return (struct var_fact){.num = interval_join(ft.num, fe.num), .seq = seq_fact_join(ft.seq, fe.seq)};
    }
    case EXPR_LET: {
        struct slice_var_fact_map inner = slice_var_fact_map_clone(env);
        slice_var_fact_map_put(&inner, expr->let.name,
                               refinements_checker_eval_fact(self, expr->let.value, env, scope));
        struct types_ty value_ty = {};
        struct type_error error = {};
        struct types_scope inner_scope;
        if (inference_infer(expr->let.value, scope, &self->types->shapes, &value_ty, &error))
            inner_scope = eval_scope_with(scope, expr->let.name, value_ty);
        else
            inner_scope = types_scope_clone(scope);
        return refinements_checker_eval_fact(self, expr->let.body, inner, &inner_scope);
    }
    case EXPR_MEMBER: {
        const struct expr *obj = expr->member.base;
        struct slice field = expr->member.field;
        if (slice_is(field, "length"))
            return (struct var_fact){.num = refinements_checker_eval_length_interval(self, obj, env, scope),
                                     .seq = SEQ_FACT_UNKNOWN};
        const struct expr *stripped = eval_strip_typed(obj);
        if (stripped->kind == EXPR_RECORD_UPDATE) {
            EACH_BACK (f, stripped->record_update.fields) {
                if (f->kind == EXPR_NAMED_ARG && slice_equal(f->named_arg.name, field))
                    return refinements_checker_eval_fact(self, f->named_arg.value, env, scope);
            }
        }
        struct slice_option shape = {};
        if (stripped->kind == EXPR_RECORD_UPDATE) {
            shape = types_shapes_record_update_shape(&self->types->shapes, stripped->record_update.span);
            if (!shape.some) {
                struct types_ty base_ty = {};
                struct type_error error = {};
                if (inference_infer(stripped->record_update.base, scope, &self->types->shapes, &base_ty,
                                    &error)
                    && base_ty.kind == TYPES_TY_RECORD)
                    shape = (struct slice_option){true, base_ty.record};
            }
        } else {
            struct types_ty obj_ty = {};
            struct type_error error = {};
            if (inference_infer(obj, scope, &self->types->shapes, &obj_ty, &error)
                && obj_ty.kind == TYPES_TY_RECORD)
                shape = (struct slice_option){true, obj_ty.record};
        }
        if (shape.some) {
            struct refinement_target key = {.kind = REFINEMENT_TARGET_SHAPE_FIELD,
                                            .shape_field = {shape.value, field}};
            const struct scalar_refinement **r =
                refinement_target_scalar_refinement_ref_map_get(self->by_target, key);
            if (r)
                return var_fact_from_kind(&(*r)->kind);
            struct slice_types_ty_pair_list *fields =
                slice_slice_types_ty_pair_list_map_get(self->types->shapes.map, shape.value);
            if (fields) {
                EACH (pair, *fields) {
                    if (slice_equal(pair->first, field))
                        return var_fact_from_ty(&pair->second);
                }
            }
        }
        return var_fact_default();
    }
    case EXPR_CALL:
        return refinements_checker_eval_call_fact(self, expr->call.name, expr->call.args, env, scope);
    case EXPR_NAMED_ARG:
        return refinements_checker_eval_fact(self, expr->named_arg.value, env, scope);
    case EXPR_PARSE_ID:
        return refinements_checker_eval_fact(self, expr->parse_id.expr, env, scope);
    default:
        return var_fact_default();
    }
}

// eval.rs:229-245
static struct interval refinements_checker_eval_length_interval(const struct refinements_checker *self,
                                                                const struct expr *obj,
                                                                struct slice_var_fact_map env,
                                                                const struct types_scope *scope) {
    const struct expr *inner = eval_strip_typed(obj);
    if (inner->kind == EXPR_STR) {
        struct slice text = inner->str.text;
        uint32_t units = 0;
        for (uint32_t i = 0; i < text.length;) {
            uint32_t code = next_code_point(text, &i);
            units += code >= 0x10000 ? 2 : 1;
        }
        return interval_point((double)units);
    }
    if (inner->kind == EXPR_LIST)
        return interval_point((double)inner->list.items.count);
    struct types_ty ty = {};
    struct type_error error = {};
    double max_len = DBL_MAX;
    if (inference_infer(inner, scope, &self->types->shapes, &ty, &error) && ty.kind == TYPES_TY_BOUNDED_LIST)
        max_len = (double)ty.bounded_list.maximum;
    enum seq_fact seq = refinements_checker_eval_fact(self, inner, env, scope).seq;
    if (seq == SEQ_FACT_EMPTY)
        return interval_point(0.0);
    if (seq == SEQ_FACT_NON_EMPTY)
        return interval_from_range(1.0, max_len);
    return interval_from_range(0.0, max_len);
}

// eval.rs:247-351
static struct var_fact refinements_checker_eval_call_fact(const struct refinements_checker *self,
                                                          struct slice name, struct expr_list args,
                                                          struct slice_var_fact_map env,
                                                          const struct types_scope *scope) {
    // An app's own `fn` of a standard name is the one that this calls.
    bool own = slice_types_ty_list_types_ty_pair_map_has(self->types->shapes.fns, name);
    struct slice standard = own ? (struct slice){} : name;
    if (args.count == 1 && slice_is(standard, "floor"))
        return (struct var_fact){
            .num = interval_floor(refinements_checker_eval_fact(self, &args.at[0], env, scope).num),
            .seq = SEQ_FACT_UNKNOWN};
    if (args.count == 1 && slice_is(standard, "ceil"))
        return (struct var_fact){
            .num = interval_ceil(refinements_checker_eval_fact(self, &args.at[0], env, scope).num),
            .seq = SEQ_FACT_UNKNOWN};
    if (args.count == 1 && slice_is(standard, "round"))
        return (struct var_fact){
            .num = interval_round(refinements_checker_eval_fact(self, &args.at[0], env, scope).num),
            .seq = SEQ_FACT_UNKNOWN};
    if (args.count == 2 && slice_is(standard, "min")) {
        struct interval a = refinements_checker_eval_fact(self, &args.at[0], env, scope).num;
        struct interval b = refinements_checker_eval_fact(self, &args.at[1], env, scope).num;
        return (struct var_fact){.num = interval_js_min(a, b), .seq = SEQ_FACT_UNKNOWN};
    }
    if (args.count == 2 && slice_is(standard, "max")) {
        const struct expr *a = &args.at[0];
        const struct expr *b = &args.at[1];
        struct interval num;
        if (eval_is_negation_pair(a, b)) {
            const struct expr *sa = eval_strip_typed(a);
            const struct expr *base = sa->kind == EXPR_UNARY && sa->unary.op == UN_OP_NEG ? b : a;
            num = interval_abs_of(refinements_checker_eval_fact(self, base, env, scope).num);
        } else {
            struct interval fa = refinements_checker_eval_fact(self, a, env, scope).num;
            struct interval fb = refinements_checker_eval_fact(self, b, env, scope).num;
            num = interval_js_max(fa, fb);
        }
        return (struct var_fact){.num = num, .seq = SEQ_FACT_UNKNOWN};
    }
    if (args.count == 1 && slice_is(standard, "length"))
        return (struct var_fact){.num =
                                     refinements_checker_eval_length_interval(self, &args.at[0], env, scope),
                                 .seq = SEQ_FACT_UNKNOWN};
    if (args.count == 2 && slice_is(standard, "concat")) {
        enum seq_fact fa = refinements_checker_eval_fact(self, &args.at[0], env, scope).seq;
        enum seq_fact fb = refinements_checker_eval_fact(self, &args.at[1], env, scope).seq;
        return (struct var_fact){.num = interval_top(), .seq = concat_seq(fa, fb)};
    }
    if ((args.count == 1 && slice_in(standard, "toLowerCase", "toUpperCase"))
        || (args.count >= 1 && slice_is(standard, "normalize")))
        return (struct var_fact){.num = interval_top(),
                                 .seq = refinements_checker_eval_fact(self, &args.at[0], env, scope).seq};
    if ((args.count == 2 && slice_is(standard, "map")) || (args.count >= 1 && slice_is(standard, "sortBy")))
        return (struct var_fact){.num = interval_top(),
                                 .seq = refinements_checker_eval_fact(self, &args.at[0], env, scope).seq};
    if (slice_in(standard, "trim", "filter", "slice", "replaceAll", "escapeHtml", "split"))
        return var_fact_default();
    if (slice_is(standard, "toFixed"))
        return (struct var_fact){.num = interval_top(), .seq = SEQ_FACT_NON_EMPTY};
    if (args.count == 1 && slice_is(standard, "toString")) {
        struct types_ty ty = {};
        struct type_error error = {};
        enum seq_fact seq;
        if (inference_infer(&args.at[0], scope, &self->types->shapes, &ty, &error)
            && (ty.kind == TYPES_TY_NUMBER || ty.kind == TYPES_TY_BOOL))
            seq = SEQ_FACT_NON_EMPTY;
        else
            seq = refinements_checker_eval_fact(self, &args.at[0], env, scope).seq;
        return (struct var_fact){.num = interval_top(), .seq = seq};
    }
    struct var_fact *summary = slice_var_fact_map_get(self->fn_summaries, name);
    if (!summary)
        return var_fact_default();
    // Soundness guard: fn summaries assume finite numeric parameters.
    // If a caller passes a potentially-NaN/infinite numeric argument, widen to Top.
    struct types_ty_list_types_ty_pair *sig =
        slice_types_ty_list_types_ty_pair_map_get(self->types->shapes.fns, name);
    bool all_num_finite = true;
    for (uint32_t i = 0; sig && i < args.count && i < sig->first.count; i++) {
        if (sig->first.at[i].kind == TYPES_TY_NUMBER
            && !interval_is_finite(refinements_checker_eval_fact(self, &args.at[i], env, scope).num)) {
            all_num_finite = false;
            break;
        }
    }
    return all_num_finite ? *summary : var_fact_default();
}
