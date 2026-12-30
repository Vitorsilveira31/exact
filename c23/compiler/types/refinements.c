// contract/types/src/refinements/mod.rs
#include "types.h"

static bool refinements_kind_matches_ty(const struct refinement_kind *kind, const struct types_ty *ty);
static struct types_ty_option refinements_target_ty(const struct ast_file *file, const struct types *types,
                                                    const struct refinement_target *target);
static void refinements_check_untrusted_ingress(const struct ast_file *file, const struct types *types,
                                                struct refinement_target_scalar_refinement_ref_map by_target,
                                                struct sink_sink *sink);
static void refinements_walk_ingress_ty(const struct types_ty *ty, const struct types *types,
                                        struct slice_scalar_refinement_ref_list_map refined_shapes,
                                        struct slice_set *visited, struct slice_set *reported,
                                        struct slice label, struct syntax_span span, struct sink_sink *sink);
static void refinements_check_root(const struct types *types,
                                   struct slice_scalar_refinement_ref_list_map refined_shapes,
                                   struct slice label, const struct types_ty *ty, struct syntax_span span,
                                   struct sink_sink *sink);
static bool refinements_refused_at(const struct sink_sink *sink, const struct expr *e);
static void refinements_checker_check_fns(struct refinements_checker *self);

// mod.rs:20-136
void refinements_check(const struct ast_file *file, const struct types *types,
                       const struct expanded *expanded, struct scalar_refinement_list refinements,
                       struct sink_sink *sink) {
    // 1. Validate base types for every declared refinement (`type-refinement-type`).
    struct refinement_target_scalar_refinement_ref_map valid_targets = {};
    EACH (r, refinements) {
        struct types_ty_option ty = refinements_target_ty(file, types, &r->target);
        if (ty.some && !refinements_kind_matches_ty(&r->kind, &ty.value)) {
            sink_sink_push(sink,
                           type_error_new(TEXT("type-refinement-type"),
                                          format("`{}` has type `{}`, which does not admit `where {}`",
                                                 refinement_target_describe(&r->target),
                                                 types_ty_text(&ty.value), domain_describe_kind(&r->kind)),
                                          r->span));
            continue;
        }
        refinement_target_scalar_refinement_ref_map_put(&valid_targets, refinement_target_clone(&r->target),
                                                        r);
    }

    if (!valid_targets.count)
        return;

    // 2. Refuse refined fields transitively reachable in untrusted external ingress
    // (`source`, `resource`, `mutation`, `collection` — `type-refinement-untrusted-ingress`).
    refinements_check_untrusted_ingress(file, types, valid_targets, sink);

    struct refinements_checker checker = {
        .file = file,
        .types = types,
        .by_target = valid_targets,
        .sink = sink,
    };

    // 3. Check top-level `fn` bodies & compute acyclic `fn` summaries.
    refinements_checker_check_fns(&checker);

    // 4. Check top-level `assert` expressions.
    const struct v_next_syntax *vn = ast_file_vnext(file);
    if (vn) {
        struct slice_var_fact_map empty = {};
        struct types_scope scope = types_scope_default();
        EACH (a, vn->asserts) {
            refinements_checker_check_expr(&checker, &a->lhs, empty, &scope, nullptr);
            if (a->rhs.some)
                refinements_checker_check_expr(&checker, &a->rhs.value, empty, &scope, nullptr);
        }
        EACH (sc, vn->assert_scenarios) {
            EACH (attr, sc->args) {
                refinements_checker_check_expr(&checker, &attr->value, empty, &scope, nullptr);
                struct refinement_target key = {
                    .kind = REFINEMENT_TARGET_PROP,
                    .prop = {.component = sc->component, .prop = attr->name},
                };
                const struct scalar_refinement **r =
                    refinement_target_scalar_refinement_ref_map_get(checker.by_target, key);
                if (r)
                    refinements_checker_verify_expr(&checker, &attr->value, *r, empty, &scope);
            }
            const struct ast_component *comp = nullptr;
            EACH (c, file->components) {
                if (slice_equal(c->name, sc->component)) {
                    comp = c;
                    break;
                }
            }
            if (comp) {
                EACH (step, sc->steps) {
                    if (step->kind == ASSERT_STEP_DO) {
                        EACH (arg, step->do_.args)
                            refinements_checker_check_expr(&checker, arg, empty, &scope, nullptr);
                        refinements_checker_check_action_call_args(&checker, step->do_.action, step->do_.args,
                                                                   empty, &scope, comp);
                    }
                }
            }
        }
        EACH (fd, vn->field_defaults) {
            struct refinement_target key = {
                .kind = REFINEMENT_TARGET_SHAPE_FIELD,
                .shape_field = {.shape = fd->key.first, .field = fd->key.second},
            };
            const struct scalar_refinement **r =
                refinement_target_scalar_refinement_ref_map_get(checker.by_target, key);
            if (r) {
                struct expr value = field_default_expression(&fd->value);
                refinements_checker_verify_expr(&checker, &value, *r, empty, &scope);
            }
        }
        // Check prop defaults against `RefinementTarget::Prop`.
        EACH (pd, vn->prop_defaults) {
            // One already refused has no value to judge.
            bool refused = false;
            EACH (n, expr_walk(&pd->value))
                if (refinements_refused_at(sink, *n)) {
                    refused = true;
                    break;
                }
            if (refused)
                continue;
            struct refinement_target key = {
                .kind = REFINEMENT_TARGET_PROP,
                .prop = {.component = pd->key.first, .prop = pd->key.second},
            };
            refinements_checker_check_expr(&checker, &pd->value, empty, &scope, nullptr);
            const struct scalar_refinement **r =
                refinement_target_scalar_refinement_ref_map_get(checker.by_target, key);
            if (r)
                refinements_checker_verify_expr(&checker, &pd->value, *r, empty, &scope);
        }
    }

    // 5. Check every component's states, derives, actions, and views.
    for (uint32_t ci = 0; ci < file->components.count; ci++) {
        const struct ast_component *c = &file->components.at[ci];
        struct types_scope scope =
            ci == 0 ? types_component_scope(types, &expanded->root, &types->components.at[0])
                    : types_component_scope(types, c, &types->components.at[ci]);
        refinements_checker_check_component(&checker, ci, c, &scope);
    }
}

// mod.rs:138-145
static bool refinements_kind_matches_ty(const struct refinement_kind *kind, const struct types_ty *ty) {
    if (kind->kind == REFINEMENT_KIND_RANGE)
        return ty->kind == TYPES_TY_NUMBER;
    return ty->kind == TYPES_TY_STRING || ty->kind == TYPES_TY_LIST || ty->kind == TYPES_TY_BOUNDED_LIST;
}

// mod.rs:147-197
static struct types_ty_option refinements_target_ty(const struct ast_file *file, const struct types *types,
                                                    const struct refinement_target *target) {
    switch (target->kind) {
    case REFINEMENT_TARGET_SHAPE_FIELD: {
        const struct slice_types_ty_pair_list *fields =
            slice_slice_types_ty_pair_list_map_get(types->shapes.map, target->shape_field.shape);
        if (!fields)
            return (struct types_ty_option){};
        EACH (field, *fields)
            if (slice_equal(field->first, target->shape_field.field))
                return (struct types_ty_option){true, types_ty_clone(&field->second)};
        return (struct types_ty_option){};
    }
    case REFINEMENT_TARGET_PROP: {
        uint32_t ci = 0, pi = 0;
        while (ci < file->components.count
               && !slice_equal(file->components.at[ci].name, target->prop.component))
            ci++;
        if (ci == file->components.count)
            return (struct types_ty_option){};
        const struct syntax_ast_param_list props = file->components.at[ci].props;
        while (pi < props.count && !slice_equal(props.at[pi].name, target->prop.prop))
            pi++;
        if (pi == props.count || ci >= types->components.count || pi >= types->components.at[ci].props.count)
            return (struct types_ty_option){};
        return (struct types_ty_option){true, types_ty_clone(&types->components.at[ci].props.at[pi])};
    }
    case REFINEMENT_TARGET_STATE: {
        uint32_t ci = 0, si = 0;
        while (ci < file->components.count
               && !slice_equal(file->components.at[ci].name, target->state.component))
            ci++;
        if (ci == file->components.count)
            return (struct types_ty_option){};
        const struct ast_binding_list states = file->components.at[ci].states;
        while (si < states.count && !slice_equal(states.at[si].name, target->state.state))
            si++;
        if (si == states.count || ci >= types->components.count || si >= types->components.at[ci].slots.count)
            return (struct types_ty_option){};
        return (struct types_ty_option){true, types_ty_clone(&types->components.at[ci].slots.at[si])};
    }
    case REFINEMENT_TARGET_FN_PARAM: {
        uint32_t fi = 0, pi = 0;
        while (fi < file->fns.count && !slice_equal(file->fns.at[fi].name, target->fn_param.func))
            fi++;
        if (fi == file->fns.count)
            return (struct types_ty_option){};
        const struct syntax_ast_param_list params = file->fns.at[fi].params;
        while (pi < params.count && !slice_equal(params.at[pi].name, target->fn_param.param))
            pi++;
        const struct types_ty_list_types_ty_pair *sig =
            slice_types_ty_list_types_ty_pair_map_get(types->shapes.fns, target->fn_param.func);
        if (pi == params.count || !sig || pi >= sig->first.count)
            return (struct types_ty_option){};
        return (struct types_ty_option){true, types_ty_clone(&sig->first.at[pi])};
    }
    case REFINEMENT_TARGET_FN_RET: {
        const struct types_ty_list_types_ty_pair *sig =
            slice_types_ty_list_types_ty_pair_map_get(types->shapes.fns, target->fn_ret.func);
        if (!sig)
            return (struct types_ty_option){};
        return (struct types_ty_option){true, types_ty_clone(&sig->second)};
    }
    case REFINEMENT_TARGET_ACTION_PARAM: {
        uint32_t ci = 0, ai = 0, pi = 0;
        while (ci < file->components.count
               && !slice_equal(file->components.at[ci].name, target->action_param.component))
            ci++;
        if (ci == file->components.count)
            return (struct types_ty_option){};
        const struct ast_action_list actions = file->components.at[ci].actions;
        while (ai < actions.count && !slice_equal(actions.at[ai].name, target->action_param.action))
            ai++;
        if (ai == actions.count)
            return (struct types_ty_option){};
        const struct syntax_ast_param_list params = actions.at[ai].params;
        while (pi < params.count && !slice_equal(params.at[pi].name, target->action_param.param))
            pi++;
        if (pi == params.count || ci >= types->components.count)
            return (struct types_ty_option){};
        const struct types_ty_list_list *param_types = &types->components.at[ci].actions;
        if (ai >= param_types->count || pi >= param_types->at[ai].count)
            return (struct types_ty_option){};
        return (struct types_ty_option){true, types_ty_clone(&param_types->at[ai].at[pi])};
    }
    case REFINEMENT_TARGET_DATA: {
        const struct types_ty_u8_list_pair *data =
            slice_types_ty_u8_list_pair_map_get(types->shapes.static_data, target->data.name);
        if (!data)
            return (struct types_ty_option){};
        return (struct types_ty_option){true, types_ty_clone(&data->first)};
    }
    }
    UNREACHABLE("refinement target kind");
}

// mod.rs:199-251
static void refinements_check_untrusted_ingress(const struct ast_file *file, const struct types *types,
                                                struct refinement_target_scalar_refinement_ref_map by_target,
                                                struct sink_sink *sink) {
    struct slice_scalar_refinement_ref_list_map refined_shapes = {};
    EACH (target, by_target)
        if (target->key.kind == REFINEMENT_TARGET_SHAPE_FIELD)
            PUSH(slice_scalar_refinement_ref_list_map_entry(&refined_shapes, target->key.shape_field.shape,
                                                            nullptr),
                 target->value);
    if (!refined_shapes.count)
        return;

    EACH (src, file->sources) {
        struct types_ty ty = {};
        struct type_error error = {};
        if (types_shapes_resolve(&types->shapes, &src->shape, &ty, &error))
            refinements_check_root(types, refined_shapes, format("source `{}`", src->name), &ty, src->span,
                                   sink);
    }
    EACH (col, ast_file_collections(file)) {
        struct types_ty ty = {.kind = TYPES_TY_RECORD, .record = col->shape};
        refinements_check_root(types, refined_shapes, format("collection `{}`", col->name), &ty, col->span,
                               sink);
    }
    EACH (c, file->components) {
        EACH (r, c->resources) {
            struct types_ty ty = {};
            struct type_error error = {};
            if (types_shapes_resolve(&types->shapes, &r->shape, &ty, &error))
                refinements_check_root(types, refined_shapes, format("resource `{}.{}`", c->name, r->name),
                                       &ty, r->span, sink);
        }
        EACH (m, c->mutations) {
            struct types_ty ty = {};
            struct type_error error = {};
            if (types_shapes_resolve(&types->shapes, &m->shape, &ty, &error))
                refinements_check_root(types, refined_shapes, format("mutation `{}.{}`", c->name, m->name),
                                       &ty, m->span, sink);
        }
    }
}

// Each root starts with its own visited and reported sets.
static void refinements_check_root(const struct types *types,
                                   struct slice_scalar_refinement_ref_list_map refined_shapes,
                                   struct slice label, const struct types_ty *ty, struct syntax_span span,
                                   struct sink_sink *sink) {
    struct slice_set visited = {};
    struct slice_set reported = {};
    refinements_walk_ingress_ty(ty, types, refined_shapes, &visited, &reported, label, span, sink);
}

// Whether the sink already refused the expression `e`.
static bool refinements_refused_at(const struct sink_sink *sink, const struct expr *e) {
    EACH (error, sink->errors)
        if (syntax_span_equal(error->span, expr_span(e)))
            return true;
    return false;
}

// mod.rs:254-330
static void refinements_walk_ingress_ty(const struct types_ty *ty, const struct types *types,
                                        struct slice_scalar_refinement_ref_list_map refined_shapes,
                                        struct slice_set *visited, struct slice_set *reported,
                                        struct slice label, struct syntax_span span, struct sink_sink *sink) {
    switch (ty->kind) {
    case TYPES_TY_RECORD: {
        if (!slice_set_add(visited, format("shape:{}", ty->record)))
            return;
        const struct scalar_refinement_ref_list *refs =
            slice_scalar_refinement_ref_list_map_get(refined_shapes, ty->record);
        if (refs)
            EACH (r, *refs) {
                const struct scalar_refinement *refined = *r;
                struct slice desc = refinement_target_describe(&refined->target);
                if (slice_set_add(reported, desc))
                    sink_sink_push(
                        sink,
                        type_error_new(TEXT("type-refinement-untrusted-ingress"),
                                       format("{} decodes `{}` (`where {}`) from untrusted external data, "
                                              "which is not validated against `where` refinements: decode "
                                              "into an unrefined wire shape and validate or clamp at the "
                                              "boundary",
                                              label, desc, domain_describe_kind(&refined->kind)),
                                       span));
            }
        const struct slice_types_ty_pair_list *fields =
            slice_slice_types_ty_pair_list_map_get(types->shapes.map, ty->record);
        if (fields)
            EACH (field, *fields)
                refinements_walk_ingress_ty(&field->second, types, refined_shapes, visited, reported, label,
                                            span, sink);
        return;
    }
    case TYPES_TY_OPTION:
        refinements_walk_ingress_ty(ty->option, types, refined_shapes, visited, reported, label, span, sink);
        return;
    case TYPES_TY_LIST:
        refinements_walk_ingress_ty(ty->list, types, refined_shapes, visited, reported, label, span, sink);
        return;
    case TYPES_TY_BOUNDED_LIST:
        refinements_walk_ingress_ty(ty->bounded_list.item, types, refined_shapes, visited, reported, label,
                                    span, sink);
        return;
    case TYPES_TY_TAGGED_ENUM: {
        if (!slice_set_add(visited, format("enum:{}", ty->tagged_enum)))
            return;
        const struct slice_slice_types_ty_pair_list_pair_list *variants =
            slice_slice_slice_types_ty_pair_list_pair_list_map_get(types->shapes.tagged_enums,
                                                                   ty->tagged_enum);
        if (variants)
            EACH (variant, *variants)
                EACH (field, variant->second)
                    refinements_walk_ingress_ty(&field->second, types, refined_shapes, visited, reported,
                                                label, span, sink);
        return;
    }
    default:
        return;
    }
}

// mod.rs:343-378
static void refinements_checker_check_fns(struct refinements_checker *self) {
    // Compute summaries to fixed point (bounded by `fns.len()`, max 64) so arbitrary-depth
    // acyclic helper chains resolve in topological order regardless of declaration order.
    uint32_t max_passes = self->file->fns.count;
    if (max_passes < 1)
        max_passes = 1;
    if (max_passes > 64)
        max_passes = 64;
    for (uint32_t pass = 0; pass < max_passes; pass++) {
        bool changed = false;
        EACH (f, self->file->fns) {
            struct slice_var_fact_map_types_scope_pair param = refinements_checker_fn_param_env(self, f);
            struct refinement_target ret_target = {.kind = REFINEMENT_TARGET_FN_RET,
                                                   .fn_ret = {.func = f->name}};
            const struct scalar_refinement **r =
                refinement_target_scalar_refinement_ref_map_get(self->by_target, ret_target);
            struct var_fact summary =
                r ? var_fact_from_kind(&(*r)->kind)
                  : refinements_checker_eval_fact(self, &f->body, param.first, &param.second);
            struct var_fact *previous = slice_var_fact_map_get(self->fn_summaries, f->name);
            if (!previous || !var_fact_equal(*previous, summary)) {
                slice_var_fact_map_put(&self->fn_summaries, f->name, summary);
                changed = true;
            }
        }
        if (!changed)
            break;
    }
    // Check every `fn` body and return refinement once summaries have converged.
    EACH (f, self->file->fns) {
        struct slice_var_fact_map_types_scope_pair param = refinements_checker_fn_param_env(self, f);
        refinements_checker_check_expr(self, &f->body, param.first, &param.second, nullptr);
        struct refinement_target ret_target = {.kind = REFINEMENT_TARGET_FN_RET, .fn_ret = {.func = f->name}};
        const struct scalar_refinement **r =
            refinement_target_scalar_refinement_ref_map_get(self->by_target, ret_target);
        if (r)
            refinements_checker_verify_expr(self, &f->body, *r, param.first, &param.second);
    }
}
