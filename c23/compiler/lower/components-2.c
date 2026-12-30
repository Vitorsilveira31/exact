// contract/lower/src/components.rs
#include "lower.h"

static bool lower_lowerer_lower_bodies(struct lower_lowerer *self, struct u32_list root_resources,
                                       struct lower_error *error);
static void lower_lowerer_swap_mappings(struct lower_lowerer *self, struct mappings *m);

struct action_parameter_operand {
    struct slice parameter, action;
    uint32_t index;
};

static struct slice action_parameter_operand_what(void *context, uint64_t most) {
    const struct action_parameter_operand *c = context;
    return format("parameter `{}` is number {} of action `{}`, past {}", c->parameter, c->index, c->action,
                  most);
}

// components.rs:488-497
bool lower_lowerer_lower_component_bodies(struct lower_lowerer *self, struct lower_error *error) {
    struct mappings root = mappings_new(self->root);
    lower_lowerer_swap_mappings(self, &root);
    struct menu_rows_parent_option menu_parent = self->menu_parent;
    struct slice_option button_context = self->button_context;
    bool lowered = lower_lowerer_lower_bodies(self, root.resources, error);
    self->menu_parent = menu_parent;
    self->button_context = button_context;
    self->components.active_def = (struct u32_option){};
    lower_lowerer_swap_mappings(self, &root);
    return lowered;
}

// components.rs:499-655
static bool lower_lowerer_lower_bodies(struct lower_lowerer *self, struct u32_list root_resources,
                                       struct lower_error *error) {
    struct plan_code unit = plan_builder_constant(&self->b, &(struct plan_value){.kind = PLAN_VALUE_UNIT});
    struct slice_expr_option_map_option child_templates = {};
    // The declarations are read from a copy, as the Rust clones them before the loop.
    struct slice_context_key_pair_compiled_def_map defs = COPY(self->components.defs);
    EACH (entry, defs) {
        const struct compiled_def *def = &entry->value;
        const struct ast_component *c = def->component;
        const struct component_types *ct = &self->types->components.at[def->ci];
        struct types_scope scope = types_component_scope(self->types, c, ct);
        struct mappings tables = mappings_new(c);
        tables.slots = u32_list_clone(def->slots);
        tables.slot_names = root_names_slots(c);
        // Local actions first (matching `c.actions` indices), followed by action-prop placeholders.
        struct u32_list actions = u32_list_clone(def->local_actions);
        struct slice_list action_name_list = {};
        EACH (a, c->actions)
            PUSH(&action_name_list, a->name);
        struct slice_size_map action_names = root_names_first(action_name_list);
        struct size_size_map action_prop_types = {};
        struct syntax_ast_param_ref_list inputs = components_component_inputs(c);
        for (size_t pi = 0; pi < inputs.count && pi < def->action_props.count; pi++) {
            struct u32_option aid = def->action_props.at[pi];
            if (!aid.some)
                continue;
            size_t idx = actions.count;
            PUSH(&actions, aid.value);
            slice_size_map_put(&action_names, inputs.at[pi]->name, idx);
            size_size_map_put(&action_prop_types, idx, pi);
        }
        tables.actions = actions;
        tables.action_names = action_names;
        tables.action_prop_types = action_prop_types;
        tables.active = (struct size_u32_option_list_u32_option_triple){
            def->ci, def->props, (struct u32_option){true, def->instance}};
        EACH (r, c->resources) {
            struct slice name = inline_hoisted(c->name, r->name);
            struct ref_types_ty_ref_pair_option found = types_scope_lookup(&self->sharing.root_scope, name);
            if (!found.some || found.value.first.kind != REF_RESOURCE)
                return error_err(TEXT("lower-uninlined-use"),
                                 format("missing hoisted device fact `{}`", name), r->span, error);
            PUSH(&tables.resources, root_resources.at[found.value.first.resource]);
        }
        // Only the root owns the media-query viewport: `component_scope` gives every other
        // component an unbound `@exact_rm`, so bind the root's resource here.
        struct ref_types_ty_ref_pair_option local_rm = types_scope_lookup(&scope, EXACT_RM_RESOURCE);
        struct ref_types_ty_ref_pair_option root_rm =
            types_scope_lookup(&self->sharing.root_scope, EXACT_RM_RESOURCE);
        if (local_rm.some && local_rm.value.first.kind == REF_RESOURCE
            && local_rm.value.first.resource == UINT32_MAX && root_rm.some
            && root_rm.value.first.kind == REF_RESOURCE) {
            struct ref bound = {.kind = REF_RESOURCE, .resource = tables.resources.count};
            struct slice_ref_types_ty_triple_list frame = {};
            PUSH(&frame, ((struct slice_ref_types_ty_triple){EXACT_RM_RESOURCE, bound,
                                                             types_ty_clone(local_rm.value.second)}));
            PUSH(&tables.resources, root_resources.at[root_rm.value.first.resource]);
            types_scope_push(&scope, frame);
        }
        // The router is the root's too. A component that a route names can read it, and so can a copy
        // of one in this body.
        struct slice_option route_slot = self->types->shapes.route_slot;
        struct u32_option router = plan_builder_plan(&self->b)->router;
        if (route_slot.some && router.some && !components_declares(c, route_slot.value)) {
            struct ref bound = {.kind = REF_SLOT, .slot = tables.slots.count};
            PUSH(&tables.slots, router.value);
            struct slice_ref_types_ty_triple_list names = {};
            PUSH(&names, ((struct slice_ref_types_ty_triple){
                             route_slot.value, bound,
                             (struct types_ty){.kind = TYPES_TY_RECORD, .record = TEXT("Router")}}));
            types_scope_push(&scope, names);
        }
        lower_lowerer_swap_mappings(self, &tables);
        self->derives = (struct u32_list){};
        for (uint32_t k = 0; k < c->derives.count; k++)
            PUSH(&self->derives, 0);
        for (size_t k = 0; k < def->derives.count; k++) {
            size_t di = def->derives.at[k];
            uint32_t ty;
            TRY(lower_lowerer_ty_id(self, &ct->derives.at[di], &ty, error));
            const struct ast_binding *d = &c->derives.at[di];
            uint32_t id = plan_builder_derive(&self->b, d->name, ty, unit);
            plan_builder_set_derive_unsettled(&self->b, id, (struct u32_option){true, def->arm});
            lower_lowerer_derive_site(self, d->name, d->span, def->instance);
            self->derives.at[di] = id;
        }
        if (def->group.some) {
            uint32_t i = self->derives.count;
            PUSH(&self->derives, def->group.value);
            struct slice_ref_types_ty_triple_list names = {};
            PUSH(&names,
                 ((struct slice_ref_types_ty_triple){GROUP, (struct ref){.kind = REF_DERIVE, .derive = i},
                                                     (struct types_ty){.kind = TYPES_TY_BOOL}}));
            types_scope_push(&scope, names);
        }
        self->components.active_def = (struct u32_option){true, def->id};
        self->menu_parent = def->context.popover_child
                                ? (struct menu_rows_parent_option){true, MENU_ROWS_PARENT_MENU}
                                : (struct menu_rows_parent_option){};
        self->button_context = (struct slice_option){};
        // Compile local state initializers (evaluated in the def's frame upon instance creation).
        for (uint32_t si = 0; si < c->states.count; si++) {
            struct plan_code code;
            TRY(lower_lowerer_expr_code(self, &c->states.at[si].expr, &scope, 0, &code, error));
            plan_builder_set_slot_init(&self->b, def->slots.at[si], code);
        }
        // Compile def-local derives.
        for (size_t k = 0; k < def->derives.count; k++) {
            struct plan_code code;
            TRY(lower_lowerer_expr_code(self, &c->derives.at[def->derives.at[k]].expr, &scope, 0, &code,
                                        error));
            plan_builder_set_derive_body(&self->b, self->derives.at[def->derives.at[k]], code);
        }
        // Compile def-local actions.
        for (uint32_t ai = 0; ai < c->actions.count; ai++) {
            const struct ast_action *a = &c->actions.at[ai];
            struct types_scope inner = types_scope_clone(&scope);
            struct slice_ref_types_ty_triple_list params = {};
            for (uint32_t pi = 0; pi < a->params.count; pi++) {
                const struct syntax_ast_param *p = &a->params.at[pi];
                struct action_parameter_operand context = {p->name, a->name, pi};
                if (pi > UINT16_MAX)
                    return error_err(OPERAND_LIMIT, action_parameter_operand_what(&context, UINT16_MAX),
                                     p->span, error);
                uint16_t at = pi;
                struct types_ty ty = types_ty_clone(&ct->actions.at[ai].at[pi]);
                PUSH(&params, ((struct slice_ref_types_ty_triple){
                                  p->name, (struct ref){.kind = REF_PARAM, .param = at}, ty}));
            }
            types_scope_push(&inner, params);
            TRY(lower_lowerer_action_body(self, def->local_actions.at[ai], a->body, &inner, error));
        }
        if (c->tasks.count) {
            struct lower_error_list errors = {};
            if (!lower_lowerer_def_timers(self, def->id, c->tasks, &scope, &errors)) {
                *error = *FIRST(errors);
                return false;
            }
        }
        // The view is shared with the component until one of the passes below changes it.
        struct ast_node_list view = c->view;
        if (def->context.a11y_merged) {
            view = ast_node_list_clone(view);
            TRY(a11y_merge_mark_merged_view(&view, c->span, error));
        } else if (a11y_merge_needs_pass(view)) {
            if (!child_templates.some) {
                struct slice_expr_option_map templates = {};
                EACH (child, self->components.defs) {
                    if (child->value.framed || slice_expr_option_map_has(templates, child->key.first))
                        continue;
                    struct expr_option template = {};
                    struct lower_error ignored = {};
                    if (a11y_merge_component_template(self->file, child->value.component, &template,
                                                      &ignored))
                        slice_expr_option_map_put(&templates, child->key.first, template);
                }
                child_templates = (struct slice_expr_option_map_option){true, templates};
            }
            view = ast_node_list_clone(view);
            struct lower_error_list errs = {};
            if (!a11y_merge_lower_a11y_merge_with_templates(&view, child_templates, &errs)) {
                *error = *FIRST(errs);
                return false;
            }
        }
        struct u32_set outer_arm_owners = TAKE(&self->sharing.svg_arm_owners);
        struct ast_node_list scene = lower_lowerer_scene_view(self, view);
        lower_lowerer_nodes(self, scene, (struct u32_option){}, (struct u32_option){true, def->arm}, &scope,
                            0, (struct slice_option){});
        self->sharing.svg_arm_owners = outer_arm_owners;
        lower_lowerer_swap_mappings(self, &tables);
        u32_mappings_map_put(&self->components.mappings, def->id, tables);
    }
    return true;
}

// components.rs:657-671
static void lower_lowerer_swap_mappings(struct lower_lowerer *self, struct mappings *m) {
    SWAP(&self->root, &m->root);
    SWAP(&self->slots, &m->slots);
    SWAP(&self->derives, &m->derives);
    SWAP(&self->actions, &m->actions);
    SWAP(&self->resources, &m->resources);
    SWAP(&self->slot_names, &m->slot_names);
    SWAP(&self->action_names, &m->action_names);
    struct compiled *c = &self->components;
    SWAP(&c->active_component, &m->active.first);
    SWAP(&c->active_props, &m->active.second);
    SWAP(&c->active_action_prop_types, &m->action_prop_types);
    SWAP(&c->active_instance, &m->active.third);
}

// components.rs:674-688
bool lower_lowerer_in_declaration(struct lower_lowerer *self, struct u32_option def,
                                  bool (*f)(void *context, struct lower_lowerer *, struct selection *out,
                                            struct lower_error *error),
                                  void *context, struct selection *out, struct lower_error *error) {
    struct mappings tables;
    if (!def.some || !u32_mappings_map_remove(&self->components.mappings, def.value, &tables))
        return f(context, self, out, error);
    lower_lowerer_swap_mappings(self, &tables);
    bool ok = f(context, self, out, error);
    lower_lowerer_swap_mappings(self, &tables);
    u32_mappings_map_put(&self->components.mappings, def.value, tables);
    return ok;
}

static const struct ast_attr *attr_named(struct ast_attr_list args, struct slice name) {
    EACH (a, args)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

// components.rs:690-844
bool lower_lowerer_lower_component_use(struct lower_lowerer *self, struct slice name,
                                       struct ast_attr_list args, struct ast_node_list children,
                                       struct syntax_span span, struct u32_option parent,
                                       struct u32_option arm, uint32_t order, const struct types_scope *scope,
                                       uint16_t locals, struct slice_option parent_tag,
                                       struct lower_error *error) {
    bool popover = self->menu_parent.some && menu_rows_parent_popover(self->menu_parent.value);
    struct context_key *site = slice_syntax_span_bool_triple_context_key_map_get(
        self->components.site_contexts, (struct slice_syntax_span_bool_triple){name, span, popover});
    struct compiled_def *def = site ? slice_context_key_pair_compiled_def_map_get(
                                          self->components.defs, (struct slice_context_key_pair){name, *site})
                                    : nullptr;
    if (!def)
        return error_err(TEXT("lower-uninlined-use"), format("component `{}` was not inlined", name), span,
                         error);
    bool grouped = def->group.some;
    uint32_t id = def->id;
    const struct ast_component *component = def->component;
    struct u32_option_list props = def->props;
    struct u32_option_list action_props = def->action_props;
    struct plan_code_list codes = {};
    struct syntax_ast_param_ref_list inputs = components_component_inputs(component);
    for (uint32_t i = 0; i < inputs.count && i < props.count; i++) {
        if (!props.at[i].some)
            continue;
        const struct syntax_ast_param *prop = inputs.at[i];
        const struct ast_attr *arg = attr_named(args, prop->name);
        if (!arg)
            return error_err(TEXT("lower-missing-prop"),
                             format("missing prop `{}` on `{}`", prop->name, name), span, error);
        struct plan_code code;
        TRY(lower_lowerer_expr_code(self, &arg->value, scope, locals, &code, error));
        PUSH(&codes, code);
    }
    if (grouped) {
        struct expr_option condition = fieldset_condition(scope, span);
        struct expr group =
            condition.some ? condition.value : (struct expr){.kind = EXPR_BOOL, .bool_ = {false, span}};
        struct plan_code code;
        TRY(lower_lowerer_expr_code(self, &group, scope, locals, &code, error));
        PUSH(&codes, code);
    }
    uint32_t use_id = plan_builder_component_use(
        &self->b, (struct component_uses_row){.def = id, .parent = parent, .arm = arm, .order = order},
        codes);
    // Slice-B: emit `component_use_frames` when this def takes action props OR this use
    // supplies `children` for a `slot` / `Node::Children`.
    struct u32_plan_code_list_pair_list action_bindings = {};
    for (uint32_t i = 0; i < inputs.count && i < action_props.count; i++) {
        if (!action_props.at[i].some)
            continue;
        const struct syntax_ast_param *prop = inputs.at[i];
        const struct ast_attr *arg = attr_named(args, prop->name);
        if (!arg)
            return error_err(TEXT("lower-missing-prop"),
                             format("missing action prop `{}` on `{}`", prop->name, name), span, error);
        struct slice_expr_list_pair_option split = components_frames_split_action_arg(&arg->value);
        if (!split.some)
            return error_err(
                TEXT("lower-action-prop"),
                format("action prop `{}` on `{}` must name an action or `action(args)`", prop->name, name),
                arg->span, error);
        size_t *ai = slice_size_map_get(self->action_names, split.value.first);
        if (!ai)
            return error_err(TEXT("lower-unknown-action"),
                             format("`{}` is not an action in scope", split.value.first), arg->span, error);
        uint32_t target = self->actions.at[*ai];
        struct plan_code_list curried_codes = {};
        EACH (ce, split.value.second) {
            struct plan_code code;
            TRY(lower_lowerer_expr_code(self, ce, scope, locals, &code, error));
            PUSH(&curried_codes, code);
        }
        PUSH(&action_bindings, ((struct u32_plan_code_list_pair){target, curried_codes}));
    }
    struct u32_option slot_arm = {};
    if (children.count) {
        struct plan_code unit =
            plan_builder_constant(&self->b, &(struct plan_value){.kind = PLAN_VALUE_UNIT});
        uint32_t fill_arm = plan_builder_region(&self->b, REGION_KIND_WHEN, (struct u32_option){},
                                                (struct u32_option){}, 0, unit, unit, 2)
                                .second.at[0];
        if (self->sites)
            sites_region(self->sites, 0, span, self->components.active_instance);
        struct u32_option host_instance = {};
        if (self->sites) {
            for (uint32_t idx = 0; idx < self->sites->instances.count; idx++) {
                const struct instance *inst = &self->sites->instances.at[idx];
                if (slice_equal(inst->component, name) && inst->span.some
                    && syntax_span_equal(inst->span.value, span)) {
                    host_instance = (struct u32_option){true, idx};
                    break;
                }
            }
        }
        if (host_instance.some)
            PUSH(&self->site_slot_hosts, host_instance.value);
        struct parents parents_value = {};
        TRY(lower_lowerer_fill_parents(self, name, self->parents, &parents_value, error));
        struct parents outer = REPLACE(&self->parents, parents_value);
        PUSH(&self->fills, ((struct u32_u32_option_u32_option_pair_pair){
                               fill_arm, (struct u32_option_u32_option_pair){parent, arm}}));
        size_t next_order = 0;
        lower_lowerer_nodes_ordered(self, children, (struct u32_option){},
                                    (struct u32_option){true, fill_arm}, &next_order, scope, locals,
                                    parent_tag);
        POP(&self->fills);
        self->parents = outer;
        if (host_instance.some)
            POP(&self->site_slot_hosts);
        slot_arm = (struct u32_option){true, fill_arm};
    }
    if (action_bindings.count || slot_arm.some)
        plan_builder_component_use_frame(&self->b, use_id, action_bindings, slot_arm);
    if (self->sites && self->sites->capture_uses)
        PUSH(&self->sites->component_uses, ((struct syntax_span_u32_pair){span, use_id}));
    return true;
}

// components.rs:846-868
bool lower_lowerer_lower_component_slot(struct lower_lowerer *self, struct syntax_span span,
                                        struct u32_option parent, struct u32_option arm, uint32_t order,
                                        struct lower_error *error) {
    if (!self->components.active_def.some)
        return error_err(TEXT("lower-uninlined-use"), TEXT("`children` is inlined away before lowering"),
                         span, error);
    plan_builder_component_slot(&self->b, (struct component_slots_row){
                                              .def = self->components.active_def.value,
                                              .parent = parent,
                                              .arm = arm,
                                              .order = order,
                                          });
    return true;
}
