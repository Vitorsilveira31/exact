// contract/types/src/refinements/mod.rs
#include "types.h"
#include <float.h>

static void refinements_checker_verify_target(struct refinements_checker *self, struct refinement_target key,
                                              const struct expr *value, struct slice_var_fact_map env,
                                              const struct types_scope *scope) {
    const struct scalar_refinement **found =
        refinement_target_scalar_refinement_ref_map_get(self->by_target, key);
    if (found)
        refinements_checker_verify_expr(self, value, *found, env, scope);
}

// `let`-style binding: `name` gets the type of `value` when it has one, else the scope is unchanged.
static struct types_scope refinements_scope_of_value(const struct types_shapes *shapes,
                                                     const struct types_scope *scope, struct slice name,
                                                     const struct expr *value) {
    struct types_ty ty = {};
    struct type_error error = {};
    if (inference_infer(value, scope, shapes, &ty, &error))
        return eval_scope_with(scope, name, ty);
    return types_scope_clone(scope);
}

// mod.rs:675-805
void refinements_checker_check_nodes(struct refinements_checker *self, struct ast_node_list nodes,
                                     struct slice_var_fact_map env, const struct types_scope *scope,
                                     const struct ast_component *c) {
    EACH (node, nodes) {
        switch (node->kind) {
        case AST_NODE_USE: {
            EACH (a, node->use.args) {
                refinements_checker_check_expr(self, &a->value, env, scope, c);
                refinements_checker_verify_target(
                    self,
                    (struct refinement_target){.kind = REFINEMENT_TARGET_PROP,
                                               .prop = {node->use.name, a->name}},
                    &a->value, env, scope);
            }
            refinements_checker_check_nodes(self, node->use.children, env, scope, c);
            break;
        }
        case AST_NODE_ELEMENT: {
            EACH (p, node->element.positional)
                refinements_checker_check_expr(self, p, env, scope, c);
            EACH (a, node->element.attrs)
                refinements_checker_check_expr(self, &a->value, env, scope, c);
            refinements_checker_check_nodes(self, node->element.children, env, scope, c);
            break;
        }
        case AST_NODE_WHEN: {
            refinements_checker_check_expr(self, &node->when.cond, env, scope, c);
            struct slice_var_fact_map then_env =
                refinements_checker_narrow_true(self, &node->when.cond, env, scope);
            refinements_checker_check_nodes(self, node->when.then, then_env, scope, c);
            if (node->when.otherwise.count) {
                struct slice_var_fact_map else_env =
                    refinements_checker_narrow_false(self, &node->when.cond, env, scope);
                refinements_checker_check_nodes(self, node->when.otherwise, else_env, scope, c);
            }
            break;
        }
        case AST_NODE_LET: {
            refinements_checker_check_expr(self, &node->let.value, env, scope, c);
            struct slice_var_fact_map inner = slice_var_fact_map_clone(env);
            slice_var_fact_map_put(&inner, node->let.name,
                                   refinements_checker_eval_fact(self, &node->let.value, env, scope));
            struct types_scope inner_scope =
                refinements_scope_of_value(&self->types->shapes, scope, node->let.name, &node->let.value);
            refinements_checker_check_nodes(self, node->let.body, inner, &inner_scope, c);
            break;
        }
        case AST_NODE_EACH: {
            refinements_checker_check_expr(self, &node->each.list, env, scope, c);
            refinements_checker_check_expr(self, &node->each.key, env, scope, c);
            struct slice_var_fact_map inner = slice_var_fact_map_clone(env);
            struct types_scope inner_scope = types_scope_clone(scope);
            struct types_ty list_ty = {};
            struct type_error error = {};
            if (inference_infer(&node->each.list, scope, &self->types->shapes, &list_ty, &error)
                && (list_ty.kind == TYPES_TY_LIST || list_ty.kind == TYPES_TY_BOUNDED_LIST)) {
                struct types_ty *elem =
                    list_ty.kind == TYPES_TY_LIST ? list_ty.list : list_ty.bounded_list.item;
                slice_var_fact_map_put(&inner, node->each.var, var_fact_from_ty(elem));
                inner_scope = eval_scope_with(&inner_scope, node->each.var, *elem);
            }
            if (node->each.index.some) {
                slice_var_fact_map_put(
                    &inner, node->each.index.value,
                    (struct var_fact){.num = interval_from_range(0.0, DBL_MAX), .seq = SEQ_FACT_UNKNOWN});
                inner_scope = eval_scope_with(&inner_scope, node->each.index.value,
                                              (struct types_ty){.kind = TYPES_TY_NUMBER});
            }
            refinements_checker_check_nodes(self, node->each.body, inner, &inner_scope, c);
            break;
        }
        case AST_NODE_MATCH: {
            refinements_checker_check_expr(self, &node->match.subject, env, scope, c);
            struct slice_var_fact_map inner = slice_var_fact_map_clone(env);
            struct types_scope inner_scope = types_scope_clone(scope);
            struct types_ty subject_ty = {};
            struct type_error error = {};
            if (inference_infer(&node->match.subject, scope, &self->types->shapes, &subject_ty, &error)
                && subject_ty.kind == TYPES_TY_OPTION) {
                struct types_ty *t = subject_ty.option;
                slice_var_fact_map_put(&inner, node->match.some.first, var_fact_from_ty(t));
                inner_scope = eval_scope_with(&inner_scope, node->match.some.first, *t);
            }
            refinements_checker_check_nodes(self, node->match.some.second, inner, &inner_scope, c);
            refinements_checker_check_nodes(self, node->match.none, env, scope, c);
            break;
        }
        case AST_NODE_MATCH_ARMS: {
            refinements_checker_check_expr(self, &node->match_arms.subject, env, scope, c);
            EACH (arm, node->match_arms.arms) {
                struct slice_var_fact_map arm_env = slice_var_fact_map_clone(env);
                struct types_scope arm_scope = types_scope_clone(scope);
                struct slice_list bindings = match_pattern_bindings(&arm->pattern);
                EACH (b, bindings) {
                    if (!slice_is(*b, "_")) {
                        slice_var_fact_map_put(&arm_env, *b, var_fact_default());
                        arm_scope =
                            eval_scope_with(&arm_scope, *b, (struct types_ty){.kind = TYPES_TY_UNKNOWN});
                    }
                }
                refinements_checker_check_nodes(self, arm->body, arm_env, &arm_scope, c);
            }
            break;
        }
        case AST_NODE_WITH_STYLE: {
            EACH (a, node->with_style.attrs)
                refinements_checker_check_expr(self, &a->value, env, scope, c);
            refinements_checker_check_nodes(self, node->with_style.body, env, scope, c);
            break;
        }
        case AST_NODE_SECTION: {
            EACH (a, node->section.attrs)
                refinements_checker_check_expr(self, &a->value, env, scope, c);
            refinements_checker_check_nodes(self, node->section.body, env, scope, c);
            break;
        }
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_SLOT:
        case AST_NODE_HOLE:
            break;
        }
    }
}

// mod.rs:807-988
void refinements_checker_check_expr(struct refinements_checker *self, const struct expr *expr,
                                    struct slice_var_fact_map env, const struct types_scope *scope,
                                    const struct ast_component *comp) {
    switch (expr->kind) {
    case EXPR_TYPED:
        refinements_checker_check_expr(self, expr->typed.value, env, scope, comp);
        break;
    case EXPR_PARSE_ID:
        refinements_checker_check_expr(self, expr->parse_id.expr, env, scope, comp);
        break;
    case EXPR_SOME:
        refinements_checker_check_expr(self, expr->some.value, env, scope, comp);
        break;
    case EXPR_UNARY:
        refinements_checker_check_expr(self, expr->unary.operand, env, scope, comp);
        break;
    case EXPR_MEMBER:
        refinements_checker_check_expr(self, expr->member.base, env, scope, comp);
        break;
    case EXPR_NAMED_ARG:
        refinements_checker_check_expr(self, expr->named_arg.value, env, scope, comp);
        break;
    case EXPR_OUTCOME_IS:
        refinements_checker_check_expr(self, expr->outcome_is.subject, env, scope, comp);
        break;
    case EXPR_BINARY:
        refinements_checker_check_expr(self, expr->binary.left, env, scope, comp);
        refinements_checker_check_expr(self, expr->binary.right, env, scope, comp);
        break;
    case EXPR_LIST:
        EACH (item, expr->list.items)
            refinements_checker_check_expr(self, item, env, scope, comp);
        break;
    case EXPR_ENUM_VARIANT:
        EACH (item, expr->enum_variant.args)
            refinements_checker_check_expr(self, item, env, scope, comp);
        break;
    case EXPR_TEMPLATE:
        EACH (part, expr->template.parts) {
            if (part->kind == TEMPLATE_PART_EXPR)
                refinements_checker_check_expr(self, &part->expr, env, scope, comp);
        }
        break;
    case EXPR_TERNARY: {
        refinements_checker_check_expr(self, expr->ternary.condition, env, scope, comp);
        struct slice_var_fact_map then_env =
            refinements_checker_narrow_true(self, expr->ternary.condition, env, scope);
        refinements_checker_check_expr(self, expr->ternary.yes, then_env, scope, comp);
        struct slice_var_fact_map else_env =
            refinements_checker_narrow_false(self, expr->ternary.condition, env, scope);
        refinements_checker_check_expr(self, expr->ternary.no, else_env, scope, comp);
        break;
    }
    case EXPR_LET: {
        refinements_checker_check_expr(self, expr->let.value, env, scope, comp);
        struct slice_var_fact_map inner = slice_var_fact_map_clone(env);
        slice_var_fact_map_put(&inner, expr->let.name,
                               refinements_checker_eval_fact(self, expr->let.value, env, scope));
        struct types_scope inner_scope =
            refinements_scope_of_value(&self->types->shapes, scope, expr->let.name, expr->let.value);
        refinements_checker_check_expr(self, expr->let.body, inner, &inner_scope, comp);
        break;
    }
    case EXPR_MATCH: {
        refinements_checker_check_expr(self, expr->match.subject, env, scope, comp);
        struct slice_var_fact_map inner = slice_var_fact_map_clone(env);
        struct types_scope inner_scope = types_scope_clone(scope);
        struct types_ty subject_ty = {};
        struct type_error error = {};
        if (inference_infer(expr->match.subject, scope, &self->types->shapes, &subject_ty, &error)
            && subject_ty.kind == TYPES_TY_OPTION) {
            struct types_ty *t = subject_ty.option;
            slice_var_fact_map_put(&inner, expr->match.var, var_fact_from_ty(t));
            inner_scope = eval_scope_with(&inner_scope, expr->match.var, *t);
        }
        refinements_checker_check_expr(self, expr->match.some, inner, &inner_scope, comp);
        refinements_checker_check_expr(self, expr->match.none, env, scope, comp);
        break;
    }
    case EXPR_ENUM_MATCH:
        refinements_checker_check_expr(self, expr->enum_match.subject, env, scope, comp);
        EACH (arm, expr->enum_match.arms) {
            struct slice_var_fact_map arm_env = slice_var_fact_map_clone(env);
            struct types_scope arm_scope = types_scope_clone(scope);
            struct slice_list bindings = match_pattern_bindings(&arm->pattern);
            EACH (b, bindings) {
                if (!slice_is(*b, "_")) {
                    slice_var_fact_map_put(&arm_env, *b, var_fact_default());
                    arm_scope = eval_scope_with(&arm_scope, *b, (struct types_ty){.kind = TYPES_TY_UNKNOWN});
                }
            }
            refinements_checker_check_expr(self, &arm->body, arm_env, &arm_scope, comp);
        }
        break;
    case EXPR_ARROW: {
        struct slice_var_fact_map arrow_env = slice_var_fact_map_clone(env);
        struct types_scope arrow_scope = types_scope_clone(scope);
        EACH (p, expr->arrow.params) {
            slice_var_fact_map_put(&arrow_env, *p, var_fact_default());
            arrow_scope = eval_scope_with(&arrow_scope, *p, (struct types_ty){.kind = TYPES_TY_UNKNOWN});
        }
        refinements_checker_check_expr(self, expr->arrow.body, arrow_env, &arrow_scope, comp);
        break;
    }
    case EXPR_CALL: {
        EACH (a, expr->call.args)
            refinements_checker_check_expr(self, a, env, scope, comp);
        // 1. Shape constructor (positional or named).
        struct slice_types_ty_pair_list *fields =
            slice_slice_types_ty_pair_list_map_get(self->types->shapes.map, expr->call.name);
        if (fields) {
            bool has_named = false;
            EACH (a, expr->call.args) {
                if (a->kind == EXPR_NAMED_ARG) {
                    has_named = true;
                    break;
                }
            }
            if (has_named) {
                EACH (a, expr->call.args) {
                    if (a->kind == EXPR_NAMED_ARG) {
                        refinements_checker_verify_target(
                            self,
                            (struct refinement_target){.kind = REFINEMENT_TARGET_SHAPE_FIELD,
                                                       .shape_field = {expr->call.name, a->named_arg.name}},
                            a->named_arg.value, env, scope);
                    }
                }
            } else {
                for (uint32_t i = 0; i < expr->call.args.count && i < fields->count; i++) {
                    refinements_checker_verify_target(
                        self,
                        (struct refinement_target){.kind = REFINEMENT_TARGET_SHAPE_FIELD,
                                                   .shape_field = {expr->call.name, fields->at[i].first}},
                        &expr->call.args.at[i], env, scope);
                }
            }
            break;
        }
        // 2. Top-level `fn` call arguments.
        const struct fn_decl *decl = nullptr;
        EACH (f, self->file->fns) {
            if (slice_equal(f->name, expr->call.name)) {
                decl = f;
                break;
            }
        }
        if (decl) {
            for (uint32_t i = 0; i < expr->call.args.count && i < decl->params.count; i++) {
                refinements_checker_verify_target(
                    self,
                    (struct refinement_target){.kind = REFINEMENT_TARGET_FN_PARAM,
                                               .fn_param = {expr->call.name, decl->params.at[i].name}},
                    &expr->call.args.at[i], env, scope);
            }
            break;
        }
        // 3. Component action call (e.g. in a handler `press=setAge(x)`).
        if (comp)
            refinements_checker_check_action_call_args(self, expr->call.name, expr->call.args, env, scope,
                                                       comp);
        break;
    }
    case EXPR_RECORD_UPDATE: {
        refinements_checker_check_expr(self, expr->record_update.base, env, scope, comp);
        EACH (f, expr->record_update.fields)
            refinements_checker_check_expr(self, f, env, scope, comp);
        struct slice_option shape =
            types_shapes_record_update_shape(&self->types->shapes, expr->record_update.span);
        if (!shape.some) {
            struct types_ty base_ty = {};
            struct type_error error = {};
            if (inference_infer(expr->record_update.base, scope, &self->types->shapes, &base_ty, &error)
                && base_ty.kind == TYPES_TY_RECORD)
                shape = (struct slice_option){.some = true, .value = base_ty.record};
        }
        if (!shape.some) {
            // Fail closed if any refined shape field exists and this update's shape could not be resolved
            // (LLP 1249 D2.3).
            bool any_shape_field = false;
            EACH (e, self->by_target) {
                if (e->key.kind == REFINEMENT_TARGET_SHAPE_FIELD) {
                    any_shape_field = true;
                    break;
                }
            }
            if (any_shape_field)
                sink_sink_push(
                    self->sink,
                    type_error_new(TEXT("type-refinement-unproved"),
                                   TEXT("cannot resolve record shape for `with { … }` refinement check"),
                                   expr->record_update.span));
            break;
        }
        EACH (f, expr->record_update.fields) {
            if (f->kind == EXPR_NAMED_ARG) {
                refinements_checker_verify_target(
                    self,
                    (struct refinement_target){.kind = REFINEMENT_TARGET_SHAPE_FIELD,
                                               .shape_field = {shape.value, f->named_arg.name}},
                    f->named_arg.value, env, scope);
            }
        }
        break;
    }
    case EXPR_NUMBER:
    case EXPR_STR:
    case EXPR_BOOL:
    case EXPR_IDENT:
    case EXPR_NONE:
    case EXPR_HOLE:
        break;
    }
}

// mod.rs:990-1010
void refinements_checker_check_action_call_args(struct refinements_checker *self, struct slice name,
                                                struct expr_list args, struct slice_var_fact_map env,
                                                const struct types_scope *scope,
                                                const struct ast_component *c) {
    EACH (act, c->actions) {
        if (slice_equal(act->name, name)) {
            for (uint32_t i = 0; i < args.count && i < act->params.count; i++) {
                refinements_checker_verify_target(
                    self,
                    (struct refinement_target){.kind = REFINEMENT_TARGET_ACTION_PARAM,
                                               .action_param = {c->name, act->name, act->params.at[i].name}},
                    &args.at[i], env, scope);
            }
            break;
        }
    }
}

// mod.rs:1013-1069
void refinements_checker_verify_expr(struct refinements_checker *self, const struct expr *expr,
                                     const struct scalar_refinement *r, struct slice_var_fact_map env,
                                     const struct types_scope *scope) {
    const struct expr *inner = eval_strip_typed(expr);
    if (inner->kind == EXPR_HOLE)
        return;
    struct var_fact fact = refinements_checker_eval_fact(self, inner, env, scope);
    switch (r->kind.kind) {
    case REFINEMENT_KIND_RANGE: {
        double min = r->kind.range.min, max = r->kind.range.max;
        struct interval iv = fact.num;
        if (interval_is_finite(iv) && iv.lo >= min && iv.hi <= max)
            return; // Proved!
        if (iv.not_nan && (iv.hi < min || iv.lo > max)) {
            sink_sink_push(
                self->sink,
                type_error_new(TEXT("type-refinement-violated"),
                               format("`{}` requires `{}`, got `{}`", refinement_target_describe(&r->target),
                                      domain_describe_kind(&r->kind), interval_describe(iv)),
                               expr_span(inner)));
        } else {
            sink_sink_push(
                self->sink,
                type_error_new(TEXT("type-refinement-unproved"),
                               format("cannot prove `{}` satisfies `{}` (inferred `{}`): clamp with "
                                      "`max({}, min({}, …))` or guard with `if x >= {} && x <= {}`",
                                      refinement_target_describe(&r->target), domain_describe_kind(&r->kind),
                                      interval_describe(iv), js(min), js(max), js(min), js(max)),
                               expr_span(inner)));
        }
        break;
    }
    case REFINEMENT_KIND_NON_EMPTY:
        switch (fact.seq) {
        case SEQ_FACT_NON_EMPTY:
            break; // Proved!
        case SEQ_FACT_EMPTY:
            sink_sink_push(self->sink, type_error_new(TEXT("type-refinement-violated"),
                                                      format("`{}` requires `!isEmpty`, got empty value",
                                                             refinement_target_describe(&r->target)),
                                                      expr_span(inner)));
            break;
        case SEQ_FACT_UNKNOWN:
            sink_sink_push(
                self->sink,
                type_error_new(TEXT("type-refinement-unproved"),
                               format("cannot prove `{}` is `!isEmpty`: guard with `if !x.isEmpty()` "
                                      "before passing",
                                      refinement_target_describe(&r->target)),
                               expr_span(inner)));
            break;
        }
        break;
    }
}
