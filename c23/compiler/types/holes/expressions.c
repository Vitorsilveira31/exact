// contract/types/src/holes/expressions.rs
#include "../types.h"

static struct expected expected_ty_of(enum types_ty_kind kind) {
    return (struct expected){EXPECTED_TY, .ty = {kind}};
}

// The type of `e` when it is known: a hole, an error and an unknown type have none.
static struct types_ty_option expr_known_ty(const struct expr *e, const struct types_scope *scope,
                                            const struct types_shapes *shapes) {
    struct types_ty ty;
    struct type_error ignored;
    if (e->kind == EXPR_HOLE || !inference_infer(e, scope, shapes, &ty, &ignored)
        || ty.kind == TYPES_TY_UNKNOWN)
        return (struct types_ty_option){};
    return (struct types_ty_option){true, ty};
}

// The expectation of a known type, or `otherwise` when there is none.
static struct expected expected_from_ty(struct types_ty_option ty, struct expected otherwise) {
    return ty.some ? (struct expected){EXPECTED_TY, .ty = ty.value} : otherwise;
}

// Each operand of a pair expects the type of the other one when it is known, else `fallback`.
static void check_pair_fallback(struct hole_walker *self, const struct expr *a, const struct expr *b,
                                struct slice context, const struct types_scope *scope,
                                const struct ast_component *comp, struct expected fallback) {
    const struct types_shapes *shapes = &self->types->shapes;
    struct types_ty_option ta = expr_known_ty(a, scope, shapes);
    struct types_ty_option tb = expr_known_ty(b, scope, shapes);
    struct expected exp_a = expected_from_ty(tb, fallback);
    struct expected exp_b = expected_from_ty(ta, fallback);
    hole_walker_check_expr(self, a, &exp_a, context, scope, comp);
    hole_walker_check_expr(self, b, &exp_b, context, scope, comp);
}

// expressions.rs:5-31
void hole_walker_check_pair(struct hole_walker *self, const struct expr *a, const struct expr *b,
                            struct slice context, const struct types_scope *scope,
                            const struct ast_component *comp) {
    check_pair_fallback(self, a, b, context, scope, comp, (struct expected){EXPECTED_ANY});
}

// expressions.rs:33-297
void hole_walker_check_expr(struct hole_walker *self, const struct expr *expr,
                            const struct expected *expected, struct slice context,
                            const struct types_scope *scope, const struct ast_component *comp) {
    const struct types_shapes *shapes = &self->types->shapes;
    const struct types_ty *concrete = expected_concrete_ty(expected);
    switch (expr->kind) {
    case EXPR_HOLE:
        hole_walker_record(self, expr->hole, expected, context, scope);
        break;
    case EXPR_TYPED: {
        struct types_ty resolved;
        struct type_error ignored;
        struct expected exp = types_shapes_resolve(shapes, &expr->typed.type, &resolved, &ignored)
                                  ? (struct expected){EXPECTED_TY, .ty = resolved}
                                  : expected_clone(expected);
        hole_walker_check_expr(self, expr->typed.value, &exp, context, scope, comp);
        break;
    }
    case EXPR_SOME: {
        struct expected inner_exp = {EXPECTED_ANY};
        if (concrete && concrete->kind == TYPES_TY_OPTION)
            inner_exp = (struct expected){EXPECTED_TY, .ty = types_ty_clone(concrete->option)};
        hole_walker_check_expr(self, expr->some.value, &inner_exp, context, scope, comp);
        break;
    }
    case EXPR_LIST: {
        struct expected elem_exp = {EXPECTED_ANY};
        if (concrete && concrete->kind == TYPES_TY_LIST)
            elem_exp = (struct expected){EXPECTED_TY, .ty = types_ty_clone(concrete->list)};
        else if (concrete && concrete->kind == TYPES_TY_BOUNDED_LIST)
            elem_exp = (struct expected){EXPECTED_TY, .ty = types_ty_clone(concrete->bounded_list.item)};
        else {
            struct types_ty_option found = {};
            EACH (element, expr->list.items) {
                found = expr_known_ty(element, scope, shapes);
                if (found.some)
                    break;
            }
            elem_exp = expected_from_ty(found, elem_exp);
        }
        EACH (item, expr->list.items)
            hole_walker_check_expr(self, item, &elem_exp, TEXT("list element"), scope, comp);
        break;
    }
    case EXPR_UNARY: {
        struct expected inner_exp =
            expected_ty_of(expr->unary.op == UN_OP_NEG ? TYPES_TY_NUMBER : TYPES_TY_BOOL);
        hole_walker_check_expr(self, expr->unary.operand, &inner_exp, context, scope, comp);
        break;
    }
    case EXPR_BINARY: {
        const struct expr *a = expr->binary.left;
        const struct expr *b = expr->binary.right;
        switch (expr->binary.op) {
        case BIN_OP_AND:
        case BIN_OP_OR: {
            struct expected boolean = expected_ty_of(TYPES_TY_BOOL);
            hole_walker_check_expr(self, a, &boolean, context, scope, comp);
            hole_walker_check_expr(self, b, &boolean, context, scope, comp);
            break;
        }
        case BIN_OP_SUB:
        case BIN_OP_MUL:
        case BIN_OP_DIV:
        case BIN_OP_REM: {
            struct expected number = expected_ty_of(TYPES_TY_NUMBER);
            hole_walker_check_expr(self, a, &number, context, scope, comp);
            hole_walker_check_expr(self, b, &number, context, scope, comp);
            break;
        }
        case BIN_OP_ADD:
            if (concrete && (concrete->kind == TYPES_TY_NUMBER || concrete->kind == TYPES_TY_STRING)) {
                struct expected same = {EXPECTED_TY, .ty = types_ty_clone(concrete)};
                hole_walker_check_expr(self, a, &same, context, scope, comp);
                hole_walker_check_expr(self, b, &same, context, scope, comp);
            } else {
                check_pair_fallback(self, a, b, context, scope, comp,
                                    (struct expected){EXPECTED_NUMERIC_OR_STRING});
            }
            break;
        case BIN_OP_EQ:
        case BIN_OP_NE:
            hole_walker_check_pair(self, a, b, context, scope, comp);
            break;
        case BIN_OP_LT:
        case BIN_OP_LE:
        case BIN_OP_GT:
        case BIN_OP_GE:
            check_pair_fallback(self, a, b, context, scope, comp,
                                (struct expected){EXPECTED_NUMERIC_OR_STRING});
            break;
        }
        break;
    }
    case EXPR_TERNARY: {
        struct expected boolean = expected_ty_of(TYPES_TY_BOOL);
        hole_walker_check_expr(self, expr->ternary.condition, &boolean, TEXT("condition"), scope, comp);
        if (concrete) {
            hole_walker_check_expr(self, expr->ternary.yes, expected, context, scope, comp);
            hole_walker_check_expr(self, expr->ternary.no, expected, context, scope, comp);
        } else {
            hole_walker_check_pair(self, expr->ternary.yes, expr->ternary.no, context, scope, comp);
        }
        break;
    }
    case EXPR_LET: {
        struct expected any = {EXPECTED_ANY};
        hole_walker_check_expr(self, expr->let.value, &any, format("let {}", expr->let.name), scope, comp);
        struct types_ty ty = {TYPES_TY_UNKNOWN};
        struct types_ty inferred;
        struct type_error ignored;
        if (inference_infer(expr->let.value, scope, shapes, &inferred, &ignored))
            ty = inferred;
        struct types_scope inner =
            holes_scope_with(scope, expr->let.name, (struct ref){REF_LOCAL, .local = 0}, ty);
        hole_walker_check_expr(self, expr->let.body, expected, context, &inner, comp);
        break;
    }
    case EXPR_MATCH: {
        struct expected option_of = {EXPECTED_OPTION_OF};
        hole_walker_check_expr(self, expr->match.subject, &option_of, TEXT("match subject"), scope, comp);
        struct types_ty subject_ty;
        struct type_error ignored;
        struct types_ty inner_ty = {TYPES_TY_UNKNOWN};
        if (inference_infer(expr->match.subject, scope, shapes, &subject_ty, &ignored)
            && subject_ty.kind == TYPES_TY_OPTION)
            inner_ty = *subject_ty.option;
        struct types_scope some_scope =
            holes_scope_with(scope, expr->match.var, (struct ref){REF_BOUND, .bound = 0}, inner_ty);
        struct expected arm_exp = expected_clone(expected);
        if (!concrete) {
            struct types_ty_option ts = expr_known_ty(expr->match.some, &some_scope, shapes);
            struct types_ty_option tn = expr_known_ty(expr->match.none, scope, shapes);
            arm_exp = expected_from_ty(ts.some ? ts : tn, arm_exp);
        }
        hole_walker_check_expr(self, expr->match.some, &arm_exp, context, &some_scope, comp);
        hole_walker_check_expr(self, expr->match.none, &arm_exp, context, scope, comp);
        break;
    }
    case EXPR_ENUM_MATCH: {
        struct expected any = {EXPECTED_ANY};
        hole_walker_check_expr(self, expr->enum_match.subject, &any, TEXT("match subject"), scope, comp);
        struct types_ty subj_ty = {};
        struct type_error ignored;
        bool subj_known = inference_infer(expr->enum_match.subject, scope, shapes, &subj_ty, &ignored);
        const struct types_ty *subject_type = subj_known ? &subj_ty : nullptr;
        struct expected arm_exp = expected_clone(expected);
        if (!concrete) {
            struct types_ty_option found = {};
            EACH (arm, expr->enum_match.arms) {
                if (arm->body.kind == EXPR_HOLE)
                    continue;
                struct types_scope s = hole_walker_bind_match_arm_scope(
                    self, scope, subject_type, expr->enum_match.outcome, &arm->pattern);
                found = expr_known_ty(&arm->body, &s, shapes);
                if (found.some)
                    break;
            }
            arm_exp = expected_from_ty(found, arm_exp);
        }
        EACH (arm, expr->enum_match.arms) {
            struct types_scope s = hole_walker_bind_match_arm_scope(self, scope, subject_type,
                                                                    expr->enum_match.outcome, &arm->pattern);
            hole_walker_check_expr(self, &arm->body, &arm_exp, context, &s, comp);
        }
        break;
    }
    case EXPR_TEMPLATE: {
        struct expected numeric_or_string = {EXPECTED_NUMERIC_OR_STRING};
        EACH (part, expr->template.parts)
            if (part->kind == TEMPLATE_PART_EXPR)
                hole_walker_check_expr(self, &part->expr, &numeric_or_string, TEXT("template interpolation"),
                                       scope, comp);
        break;
    }
    case EXPR_ENUM_VARIANT: {
        struct slice_types_ty_pair_list fields = {};
        const struct slice_slice_types_ty_pair_list_pair_list *variants =
            slice_slice_slice_types_ty_pair_list_pair_list_map_get(self->types->shapes.tagged_enums,
                                                                   expr->enum_variant.enum_name);
        if (variants)
            EACH (pair, *variants)
                if (slice_equal(pair->first, expr->enum_variant.variant)) {
                    fields = pair->second;
                    break;
                }
        for (uint32_t i = 0; i < expr->enum_variant.args.count; i++) {
            struct expected exp = {EXPECTED_ANY};
            if (i < fields.count)
                exp = (struct expected){EXPECTED_TY, .ty = types_ty_clone(&fields.at[i].second)};
            hole_walker_check_expr(
                self, &expr->enum_variant.args.at[i], &exp,
                format("{}.{} arg", expr->enum_variant.enum_name, expr->enum_variant.variant), scope, comp);
        }
        break;
    }
    case EXPR_CALL:
        hole_walker_check_call_expr(self, expr->call.name, expr->call.args, expected, scope, comp);
        break;
    case EXPR_RECORD_UPDATE: {
        hole_walker_check_expr(self, expr->record_update.base, expected, TEXT("record update base"), scope,
                               comp);
        struct types_ty base_ty;
        struct type_error ignored;
        struct slice_option shape = {};
        if (inference_infer(expr->record_update.base, scope, shapes, &base_ty, &ignored)
            && base_ty.kind == TYPES_TY_RECORD)
            shape = (struct slice_option){true, base_ty.record};
        else
            shape = types_shapes_record_update_shape(shapes, expr->record_update.span);
        const struct slice_types_ty_pair_list *shape_fields = nullptr;
        if (shape.some)
            shape_fields = slice_slice_types_ty_pair_list_map_get(self->types->shapes.map, shape.value);
        EACH (arg, expr->record_update.fields) {
            if (arg->kind != EXPR_NAMED_ARG)
                continue;
            struct expected exp = {EXPECTED_ANY};
            if (shape_fields)
                EACH (field, *shape_fields)
                    if (slice_equal(field->first, arg->named_arg.name)) {
                        exp = (struct expected){EXPECTED_TY, .ty = types_ty_clone(&field->second)};
                        break;
                    }
            struct slice ctx = shape.some ? format("{}.{}", shape.value, arg->named_arg.name)
                                          : format("with.{}", arg->named_arg.name);
            hole_walker_check_expr(self, arg->named_arg.value, &exp, ctx, scope, comp);
        }
        break;
    }
    case EXPR_MEMBER: {
        struct expected any = {EXPECTED_ANY};
        hole_walker_check_expr(self, expr->member.base, &any, context, scope, comp);
        break;
    }
    case EXPR_OUTCOME_IS: {
        struct expected any = {EXPECTED_ANY};
        hole_walker_check_expr(self, expr->outcome_is.subject, &any, context, scope, comp);
        break;
    }
    case EXPR_NAMED_ARG:
        hole_walker_check_expr(self, expr->named_arg.value, expected, context, scope, comp);
        break;
    case EXPR_PARSE_ID:
        hole_walker_check_expr(self, expr->parse_id.expr, expected, context, scope, comp);
        break;
    case EXPR_ARROW:
        hole_walker_check_expr(self, expr->arrow.body, expected, context, scope, comp);
        break;
    case EXPR_NUMBER:
    case EXPR_STR:
    case EXPR_BOOL:
    case EXPR_IDENT:
    case EXPR_NONE:
        break;
    }
}
