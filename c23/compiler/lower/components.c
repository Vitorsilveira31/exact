// contract/lower/src/components.rs
#include "lower.h"

// components.rs:34-41
struct slice context_key_suffix(struct context_key self) {
    if (self.popover_child)
        return self.a11y_merged ? TEXT("$pop$a11y") : TEXT("$pop");
    return self.a11y_merged ? TEXT("$a11y") : TEXT("");
}

// components.rs:43-45
struct slice context_key_def_name(struct context_key self, struct slice base) {
    return format("{}{}", base, context_key_suffix(self));
}

// components.rs:83-96
struct mappings mappings_new(const struct ast_component *root) {
    return (struct mappings){.root = root, .active = {0, {}, {}}};
}

// components.rs:117-120
struct ast_node_list_option compiled_view(const struct compiled *self, struct slice name) {
    EACH (def, self->defs)
        if (slice_equal(def->key.first, name))
            return (struct ast_node_list_option){true, def->value.component->view};
    return (struct ast_node_list_option){};
}

// components.rs:123-135
void components_expr_reads(const struct expr *value, struct slice_set *names, struct slice_list *bound) {
    if (value->kind == EXPR_IDENT && !slice_list_has(*bound, value->ident.name))
        slice_set_add(names, value->ident.name);
    EACH (operand, expr_scoped_operands(value)) {
        uint32_t start = bound->count;
        EXTEND(bound, binds_iter(operand->second));
        components_expr_reads(operand->first, names, bound);
        bound->count = start;
    }
}

// components.rs:138-145
bool components_declares(const struct ast_component *c, struct slice name) {
    EACH (p, components_component_inputs(c))
        if (slice_equal((*p)->name, name))
            return true;
    EACH (b, c->states)
        if (slice_equal(b->name, name))
            return true;
    EACH (b, c->derives)
        if (slice_equal(b->name, name))
            return true;
    EACH (r, c->resources)
        if (slice_equal(r->name, name))
            return true;
    EACH (m, c->mutations)
        if (slice_equal(m->name, name))
            return true;
    EACH (a, c->actions)
        if (slice_equal(a->name, name))
            return true;
    return false;
}

// components.rs:148-158
bool components_reads_outer(const struct ast_component *c, struct slice name) {
    if (components_declares(c, name))
        return false;
    struct slice_set names = {};
    struct slice_list bound = {};
    components_view_reads(c->view, true, &names, &bound);
    EACH (derive, c->derives) {
        struct slice_list derive_bound = {};
        components_expr_reads(&derive->expr, &names, &derive_bound);
    }
    return slice_set_has(names, name);
}

// components.rs:162-170
bool components_reads_own_name(const struct ast_component *c, struct slice_option router,
                               const struct expr *expr) {
    if (!c->resources.count && !router.some)
        return false;
    struct slice_set names = {};
    struct slice_list bound = {};
    components_expr_reads(expr, &names, &bound);
    if (router.some && slice_set_has(names, router.value))
        return true;
    EACH (r, c->resources)
        if (slice_set_has(names, r->name))
            return true;
    return false;
}

// components.rs:173-175
struct syntax_ast_param_ref_list components_component_inputs(const struct ast_component *c) {
    struct syntax_ast_param_ref_list inputs = {};
    EACH (p, c->props)
        PUSH(&inputs, p);
    EACH (p, c->injects)
        PUSH(&inputs, p);
    return inputs;
}

// components.rs:177-219
void components_view_reads(struct ast_node_list nodes, bool web_target, struct slice_set *names,
                           struct slice_list *bound) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_EACH) {
            components_expr_reads(&node->each.list, names, bound);
            uint32_t start = bound->count;
            struct ast_node_list_binds_pair_list lists = ast_node_scoped_child_lists(node);
            if (lists.count)
                EXTEND(bound, binds_iter(lists.at[0].second));
            components_expr_reads(&node->each.key, names, bound);
            bound->count = start;
        } else if (node->kind == AST_NODE_ELEMENT) {
            EACH (value, node->element.positional)
                components_expr_reads(value, names, bound);
            EACH (attr, node->element.attrs) {
                if (!web_target && dataset_custom(node->element.tag, attr->name))
                    continue;
                EACH (value, rename_attribute_values(attr))
                    components_expr_reads(*value, names, bound);
            }
        } else {
            EACH (value, ast_node_exprs(node))
                components_expr_reads(*value, names, bound);
        }
        EACH (child, ast_node_scoped_child_lists(node)) {
            uint32_t start = bound->count;
            EXTEND(bound, binds_iter(child->second));
            components_view_reads(child->first, web_target, names, bound);
            bound->count = start;
        }
    }
}

// components.rs:221-233
struct slice_set_size_list_pair components_component_reads(const struct ast_component *component,
                                                           bool web_target) {
    if (!component->props.count && !component->injects.count && !component->derives.count)
        return (struct slice_set_size_list_pair){};
    struct slice_set names = {};
    struct slice_list bound = {};
    components_view_reads(component->view, web_target, &names, &bound);
    components_frames_extra_framed_reads(component, web_target, &names);
    struct size_list order = components_derive_order(component, &names);
    return (struct slice_set_size_list_pair){names, order};
}

// Visits derive `i` after the derives it reads, each once, and appends it to `out`.
static void derive_order_visit(size_t i, const struct ast_component *c, struct slice_size_map names,
                               struct slice_set *reads, struct bool_list *vis, struct size_list *out) {
    if (vis->at[i])
        return;
    vis->at[i] = true;
    struct slice_set dependencies = {};
    struct slice_list bound = {};
    components_expr_reads(&c->derives.at[i].expr, &dependencies, &bound);
    EACH (name, dependencies) {
        size_t *dependency = slice_size_map_get(names, *name);
        if (dependency)
            derive_order_visit(*dependency, c, names, reads, vis, out);
    }
    EACH (name, dependencies)
        slice_set_add(reads, *name);
    PUSH(out, i);
}

// components.rs:235-273
struct size_list components_derive_order(const struct ast_component *c, struct slice_set *reads) {
    struct slice_size_map names = {};
    for (size_t i = 0; i < c->derives.count; i++)
        slice_size_map_put(&names, c->derives.at[i].name, i);
    struct bool_list vis = {};
    struct size_list order = {};
    for (size_t i = 0; i < c->derives.count; i++)
        PUSH(&vis, false);
    for (size_t i = 0; i < c->derives.count; i++)
        if (slice_set_has(*reads, c->derives.at[i].name))
            derive_order_visit(i, c, names, reads, &vis, &order);
    return order;
}

// components.rs:277-472
bool lower_lowerer_declare_component_defs(struct lower_lowerer *self, struct ast_component_list called_comps,
                                          struct slice_context_key_pair_set defs,
                                          struct slice_syntax_span_bool_triple_context_key_map site_contexts,
                                          struct slice_instance_list_map body_instances,
                                          struct lower_error *error) {
    struct plan_code unit = plan_builder_constant(&self->b, &(struct plan_value){.kind = PLAN_VALUE_UNIT});
    self->components.site_contexts = slice_syntax_span_bool_triple_context_key_map_clone(site_contexts);
    struct slice_size_ast_component_ref_pair_map comp_by_name = {};
    for (uint32_t ci = 1; ci < called_comps.count; ci++)
        slice_size_ast_component_ref_pair_map_put(
            &comp_by_name, called_comps.at[ci].name,
            (struct size_ast_component_ref_pair){ci, &called_comps.at[ci]});
    struct slice_set grouped =
        components_frames_grouped_calls(self->root, comp_by_name, self->cx.native_scene);
    struct slice_u32_map roots = {};
    EACH (def, defs) {
        struct slice name = def->first;
        struct size_ast_component_ref_pair *found =
            slice_size_ast_component_ref_pair_map_get(comp_by_name, name);
        if (!found)
            continue;
        size_t ci = found->first;
        const struct ast_component *c = found->second;
        const struct component_types *ct = &self->types->components.at[ci];
        uint32_t arm = plan_builder_region(&self->b, REGION_KIND_WHEN, (struct u32_option){},
                                           (struct u32_option){}, 0, unit, unit, 2)
                           .second.at[0];
        uint32_t instance = 0;
        if (self->sites) {
            bool fresh;
            uint32_t *root = slice_u32_map_entry(&roots, name, &fresh);
            if (fresh) {
                struct instance_list *bodies = slice_instance_list_map_get(body_instances, name);
                *root = sites_shared_body(self->sites, c,
                                          bodies ? (struct instance_list_option){true, *bodies}
                                                 : (struct instance_list_option){});
            }
            sites_region(self->sites, 0, c->span, (struct u32_option){true, *root});
            instance = *root;
        }
        uint32_t start = plan_builder_plan(&self->b)->derives.count;
        struct slice_set_size_list_pair reads = components_component_reads(c, self->cx.web_target);
        struct u32_option_list props = {};
        struct slice def_name = context_key_def_name(def->second, c->name);
        struct syntax_ast_param_ref_list inputs = components_component_inputs(c);
        for (uint32_t pi = 0; pi < inputs.count; pi++) {
            const struct syntax_ast_param *p = inputs.at[pi];
            const struct types_ty *pty = &ct->props.at[pi];
            struct u32_option prop_id = {};
            if (pty->kind != TYPES_TY_ACTION && slice_set_has(reads.first, p->name)) {
                uint32_t ty;
                TRY(lower_lowerer_ty_id(self, pty, &ty, error));
                struct slice prop = format("{}::{}", def_name, p->name);
                prop_id = (struct u32_option){true, plan_builder_derive(&self->b, prop, ty, unit)};
                plan_builder_set_derive_unsettled(&self->b, prop_id.value, (struct u32_option){true, arm});
                lower_lowerer_derive_site(self, prop, p->span, instance);
            }
            PUSH(&props, prop_id);
        }
        struct u32_option group = {};
        if (slice_set_has(grouped, name)) {
            uint32_t ty;
            TRY(lower_lowerer_ty_id(self, &(struct types_ty){.kind = TYPES_TY_BOOL}, &ty, error));
            struct slice group_name = format("{}::{}", def_name, GROUP);
            group = (struct u32_option){true, plan_builder_derive(&self->b, group_name, ty, unit)};
            plan_builder_set_derive_unsettled(&self->b, group.value, (struct u32_option){true, arm});
            lower_lowerer_derive_site(self, group_name, c->span, instance);
        }
        struct derives_range range = {start, plan_builder_plan(&self->b)->derives.count - start};
        uint32_t def_id = plan_builder_component_def(&self->b, def_name, arm, range);

        // Slice-B framed declarations: local slots (owned by `arm`), local actions, and
        // action-prop placeholders. Emits a `component_def_frames` row only when needed
        // so Slice-A pure-display plans remain on `COMPONENTS_FORMAT_DIGEST`.
        bool has_action_props = false;
        EACH (t, ct->props)
            if (t->kind == TYPES_TY_ACTION) {
                has_action_props = true;
                break;
            }
        bool has_slot = components_frames_has_children_slot(c);
        bool has_nested = components_frames_direct_use_targets(c).count != 0;
        bool framed = c->states.count || c->actions.count || has_action_props || has_slot || has_nested;

        uint32_t slots_start = plan_builder_plan(&self->b)->slots.count;
        struct u32_list slots = {};
        for (uint32_t si = 0; si < c->states.count; si++) {
            const struct ast_binding *s = &c->states.at[si];
            uint32_t ty;
            TRY(lower_lowerer_ty_id(self, &ct->slots.at[si], &ty, error));
            struct slice slot_name = format("{}::{}", def_name, s->name);
            uint32_t sid = plan_builder_slot(&self->b, slot_name, ty, unit);
            plan_builder_set_slot_owner(&self->b, sid, arm);
            if (self->sites)
                PUSH(&self->sites->slots, {slot_name, s->span, instance, {}});
            PUSH(&slots, sid);
        }
        struct slots_range slots_range = {slots_start,
                                          plan_builder_plan(&self->b)->slots.count - slots_start};

        struct u32_list local_actions = {};
        for (uint32_t ai = 0; ai < c->actions.count; ai++) {
            const struct ast_action *a = &c->actions.at[ai];
            struct slice_u32_pair_list params = {};
            for (uint32_t pi = 0; pi < a->params.count; pi++) {
                uint32_t ty;
                TRY(lower_lowerer_ty_id(self, &ct->actions.at[ai].at[pi], &ty, error));
                PUSH(&params, {a->params.at[pi].name, ty});
            }
            struct u32_list writes = {};
            EACH (e, ast_action_effects(a))
                for (uint32_t si = 0; si < c->states.count; si++)
                    if (slice_equal(c->states.at[si].name, e->target)) {
                        PUSH(&writes, slots.at[si]);
                        break;
                    }
            lower_lowerer_local_write(self, a, instance, &writes);
            TRY(lower_lowerer_pane_writes(self, a->body, &writes, error));
            SORT(&writes, u32_order);
            DEDUP(&writes, u32_order);
            struct slice action_name = format("{}::{}", def_name, a->name);
            uint32_t aid = plan_builder_action(&self->b, action_name, params, writes, unit);
            if (self->sites)
                PUSH(&self->sites->actions, {action_name, a->span, instance, {}});
            PUSH(&local_actions, aid);
        }

        uint32_t action_props_start = plan_builder_plan(&self->b)->actions.count;
        struct u32_option_list action_props = {};
        for (uint32_t pi = 0; pi < inputs.count; pi++) {
            const struct syntax_ast_param *p = inputs.at[pi];
            struct u32_option aid = {};
            struct types_ty_list_option param_tys = components_frames_action_prop_params(&ct->props.at[pi]);
            if (param_tys.some) {
                struct slice_u32_pair_list params = {};
                for (uint32_t idx = 0; idx < param_tys.value.count; idx++) {
                    uint32_t ty;
                    TRY(lower_lowerer_ty_id(self, &param_tys.value.at[idx], &ty, error));
                    PUSH(&params, {format("arg{}", idx), ty});
                }
                aid = (struct u32_option){
                    true, plan_builder_action(&self->b, format("{}::action::{}", def_name, p->name), params,
                                              (struct u32_list){}, unit)};
            }
            PUSH(&action_props, aid);
        }
        struct actions_range action_props_range = {
            action_props_start, plan_builder_plan(&self->b)->actions.count - action_props_start};

        if (framed)
            plan_builder_component_def_frame(&self->b, def_id, slots_range, action_props_range);

        slice_context_key_pair_compiled_def_map_put(&self->components.defs,
                                                    (struct slice_context_key_pair){c->name, def->second},
                                                    (struct compiled_def){.id = def_id,
                                                                          .ci = ci,
                                                                          .arm = arm,
                                                                          .instance = instance,
                                                                          .context = def->second,
                                                                          .group = group,
                                                                          .props = props,
                                                                          .action_props = action_props,
                                                                          .slots = slots,
                                                                          .local_actions = local_actions,
                                                                          .framed = framed,
                                                                          .derives = reads.second,
                                                                          .component = c});
    }
    return true;
}

// components.rs:475-484
void lower_lowerer_derive_site(struct lower_lowerer *self, struct slice name, struct syntax_span span,
                               uint32_t instance) {
    if (self->sites)
        PUSH(&self->sites->derives, {name, span, instance, {}});
}
