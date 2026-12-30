// contract/syntax/src/inline.rs
#include "syntax.h"

// inline.rs:519-749
struct expanded_syntax_error_list_syntax_span_set_option_triple inline_expand_once(
    const struct ast_file *file, struct bool_arms_expansion_pair arg1, struct slice_set_option compiled,
    bool (*compiled_sites)(void *context, struct slice, struct syntax_span, bool), void *context,
    bool app_root, struct syntax_span_set unshared) {
    bool capture_callers = arg1.first;
    struct arms_expansion mode = arg1.second;
    if (!file->components.count)
        return (struct expanded_syntax_error_list_syntax_span_set_option_triple){
            {},
            LIST_OF(struct syntax_error_list,
                    ((struct syntax_error){TEXT("analyze-no-component"), TEXT("a file needs a component"),
                                           syntax_span_point(1, 1)})),
            {true, {}},
        };
    const struct ast_component *source = &file->components.at[0];
    // Expansion replaces the view; retain only the root declarations here.
    struct ast_component root = ast_component_clone(source);
    root.view = (struct ast_node_list){};
    root.members = (struct members_members){};
    // Only the app owns the device facts shared by all instances.
    if (app_root) {
        for (uint32_t i = 1; i < file->components.count; i++) {
            const struct ast_component *c = &file->components.at[i];
            EACH (r, c->resources)
                if (inline_reads_device(r)) {
                    struct resource_decl lifted = resource_decl_clone(r);
                    lifted.name = inline_hoisted(c->name, r->name);
                    PUSH(&root.resources, lifted);
                }
        }
    }
    // The router precedes authored initializers. Type checking supplies its type,
    // and launch replaces the placeholder with the initial URL (LLP 1038 D3).
    if (file->routes.some) {
        const struct routes_decl *routes = &file->routes.value;
        struct ast_binding router = {routes->slot, {.kind = EXPR_NONE, .none = routes->span}, routes->span};
        INSERT(&root.states, 0, router);
        if (routes_has_settled_route_guards(file)) {
            struct ast_binding hold = {
                ROUTE_HOLD_SLOT, {.kind = EXPR_BOOL, .bool_ = {false, routes->span}}, routes->span};
            INSERT(&root.states, 1, hold);
        }
    }
    uint32_t counter = 0;
    struct slice_set records = inline_record_constructors(file);
    struct slice_set discarded_slots = use_node_discarded_slots(file);
    struct slice_size_map component_index = {};
    for (uint32_t i = 0; i < file->components.count; i++) {
        bool fresh;
        size_t *place = slice_size_map_entry(&component_index, file->components.at[i].name, &fresh);
        if (fresh)
            *place = i;
    }
    const struct routes_decl *declared_router = routes_declared_router(file);
    struct instance root_instance = {.component = source->name, .call = source->span};
    struct ctx ctx = {
        .file = file,
        .component_index = component_index,
        .records = records,
        .discarded_slots = discarded_slots,
        .counter = &counter,
        .path = LIST_OF(struct slice_list, source->name),
        .first_root = true,
        .declared_router = {declared_router != nullptr,
                            declared_router ? declared_router->slot : (struct slice){}},
        .next_tag = 1,
        .instances = LIST_OF(struct instance_list, root_instance),
        .capture_callers = capture_callers,
        .mode = mode,
        .compiled = compiled,
        .compiled_sites = compiled_sites,
        .compiled_sites_context = context,
        .unshared = unshared,
    };
    struct slice_expr_map defaults = vnext_root_defaults(app_root, &root, &ctx);
    struct slice_set default_names = {};
    EACH (e, defaults)
        slice_set_add(&default_names, e->key);
    struct subst_expr subst = subst_expr_with_value_only(subst_expr_new(defaults, records), default_names);
    use_node_root_providers(&ctx, &subst, app_root);
    // The implicit not-found screen wraps the expanded outlet (LLP 1116.009 D2).
    struct ast_node_list_option outlet_view = routes_expand_outlets(file, source->view);
    struct ast_node_list view_after_outlet = outlet_view.some ? outlet_view.value : source->view;
    struct ast_node_list_option screen = {};
    if (notfound_implicit_notfound(file) || notfound_undrawn_notfound(file, view_after_outlet)) {
        if (file->routes.some)
            screen = notfound_implicit_notfound_view(&file->routes.value, view_after_outlet);
    }
    struct ast_node_list source_view = screen.some ? screen.value : view_after_outlet;
    struct ast_node_list renamed = rename_nodes(source_view, (struct slice_slice_map){}, 0, discarded_slots);
    if (!inline_nodes(renamed, &subst, &ctx, &root.view, &(struct syntax_error){}))
        root.view = (struct ast_node_list){};
    struct syntax_span_set_option misplaced = {};
    if (!ctx_too_many_sites(&ctx))
        misplaced = (struct syntax_span_set_option){true, TAKE(&ctx.misplaced)};
    struct inline_owner_list owners = {};
    struct u32_list state_instances = {};
    for (uint32_t i = 0; i < root.states.count; i++) {
        PUSH(&owners, (struct inline_owner){INLINE_OWNER_ROOT});
        PUSH(&state_instances, 0);
    }
    EACH (extra, ctx.extra_states) {
        PUSH(&root.states, extra->first);
        PUSH(&owners, extra->second);
        PUSH(&state_instances, extra->third);
    }
    struct u32_list action_instances = {};
    for (uint32_t i = 0; i < root.actions.count; i++)
        PUSH(&action_instances, 0);
    EACH (extra, ctx.extra_actions) {
        PUSH(&root.actions, extra->first);
        PUSH(&action_instances, extra->second);
    }
    EXTEND(&root.resources, ctx.extra_resources);
    EXTEND(&root.mutations, ctx.extra_mutations);
    calls_resolve(&root.actions, records, file, &ctx.curried_args, &ctx.errors);
    EXTEND(&root.tasks, ctx.extra_tasks);
    owned_check_task_actions(&root, owners, ctx.requests, &ctx.errors);
    struct size_set early = owned_early_states(&root, owners, ctx.owned, &ctx.errors);
    struct size_size_bool_triple_list visit_inputs =
        visits_visit_inputs(&root, owners, ctx.visits, &ctx.errors);
    struct syntax_error_list errors = ctx.errors;
    struct syntax_span_syntax_span_map string_inputs = {};
    EACH (e, ctx.string_inputs)
        syntax_span_syntax_span_map_put(&string_inputs, e->key, type_expr_span(e->value));
    struct expanded expanded = {
        .root = root,
        .framed_tasks = ctx.framed_tasks,
        .task_frames = ctx.task_frames,
        .string_inputs = string_inputs,
        .thunks = ctx.thunks,
        .owners = owners,
        .instances = ctx.instances,
        .region_instances = ctx.region_instances,
        .state_instances = state_instances,
        .action_instances = action_instances,
        .curried_args = ctx.curried_args,
        .sibling_captures = ctx.sibling_captures,
        .owned = ctx.owned,
        .instance_mutations = ctx.instance_mutations,
        .requests = ctx.requests,
        .visit_inputs = visit_inputs,
        .early = early,
        .bodies = ctx.bodies,
        .decided_arms = ctx.decided_arms,
        .folded_arms = ctx.folded_arms,
        .owning_arms = arms_expansion_owning(mode),
    };
    return (struct expanded_syntax_error_list_syntax_span_set_option_triple){expanded, errors, misplaced};
}

// inline.rs:894-900
bool ctx_retained(struct ctx *self, struct slice name, struct syntax_span span, bool popover) {
    return self->compiled.some && slice_set_has(self->compiled.value, name)
           && !syntax_span_set_has(self->unshared, span)
           && (!self->compiled_sites
               || self->compiled_sites(self->compiled_sites_context, name, span, popover));
}

// inline.rs:903-907
bool ctx_shows(struct ctx *self, struct slice name, bool slot) {
    if (self->mode.kind != ARMS_EXPANSION_CHECKED)
        return false;
    size_t *index = slice_size_map_get(self->component_index, name);
    if (!index)
        return false;
    const struct ast_component *component = &self->file->components.at[*index];
    return component->slot == slot && slice_set_add(&self->shown, component->name);
}

// inline.rs:910-916
uint32_t ctx_tag(struct ctx *self) {
    self->first_root = false;
    uint32_t tag = self->next_tag;
    u32_u32_map_put(&self->region_instances, tag, self->instance);
    self->next_tag++;
    return tag;
}

// inline.rs:920-929
bool ctx_in_arm(struct ctx *self, uint32_t tag, uint8_t arm, struct gate gate,
                bool (*f)(void *context, struct ctx *, struct ast_node_list *out, struct syntax_error *error),
                void *context, struct ast_node_list *out, struct syntax_error *error) {
    PUSH(&self->arms, ((struct inline_owner){.kind = INLINE_OWNER_ARM, .arm = {tag, arm}}));
    PUSH(&self->gates, gate);
    bool in_element = self->in_element;
    self->in_element = false;
    bool ok = f(context, self, out, error);
    self->in_element = in_element;
    POP(&self->gates);
    POP(&self->arms);
    return ok;
}

// inline.rs:931-941
void ctx_refuse(struct ctx *self, struct slice id, struct slice message, struct syntax_span span) {
    // A fill inlined at two `children` nodes meets its errors twice.
    EACH (e, self->errors)
        if (slice_equal(e->id, id) && syntax_span_equal(e->span, span))
            return;
    PUSH(&self->errors, ((struct syntax_error){id, message, span}));
}

struct match_arm {
    struct ast_node_list nodes;
    struct subst_expr *subst;
};

static bool inline_match_arm(void *context, struct ctx *ctx, struct ast_node_list *out,
                             struct syntax_error *error) {
    const struct match_arm *arm = context;
    return inline_nodes(arm->nodes, arm->subst, ctx, out, error);
}

// inline.rs:945-967
bool inline_match(const struct expr *subject, const struct slice_ast_node_list_pair *some,
                  struct ast_node_list none, struct syntax_span span, struct subst_expr *subst,
                  struct ctx *ctx, struct ast_node_list *out, struct syntax_error *error) {
    uint32_t tag = ctx_tag(ctx);
    struct match_arm some_arm = {some->second, subst};
    struct match_arm none_arm = {none, subst};
    struct ast_node_list body = {}, none_nodes = {};
    struct syntax_error body_error, none_error;
    bool body_ok = ctx_in_arm(ctx, tag, 0, (struct gate){.kind = GATE_OPTION}, inline_match_arm, &some_arm,
                              &body, &body_error);
    bool none_ok = ctx_in_arm(ctx, tag, 1, (struct gate){.kind = GATE_OPTION}, inline_match_arm, &none_arm,
                              &none_nodes, &none_error);
    struct expr subject_out = subst_expr_expr(subject, subst);
    if (!body_ok) {
        *error = body_error;
        return false;
    }
    if (!none_ok) {
        *error = none_error;
        return false;
    }
    PUSH(out, ((struct ast_node){.kind = AST_NODE_MATCH,
                                 .match = {tag, subject_out, {some->first, body}, none_nodes, span}}));
    return true;
}
