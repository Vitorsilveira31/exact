// contract/lower/src/lib.rs
#include "lower.h"

// What the action bodies of `lower_body` read.
struct body_sources {
    const struct ast_file *file;
    const struct ast_component *root;
    const struct component_types *root_types;
    const struct expanded *ex;
};

// The callbacks of the actions that a continuation runs, by action index.
MAP(lower_body_callbacks, size_t, struct inline_owner_u32_pair, size_order);

struct lower_body_param_context {
    size_t index;
    struct slice param;
    struct slice action;
};

static struct slice lower_body_param_what(void *context, uint64_t most) {
    struct lower_body_param_context *c = context;
    return format("parameter `{}` is number {} of action `{}`, past {}, the last an instruction reads: "
                  "pass a record instead",
                  c->param, c->index, c->action, most);
}

// A refusal of one error, as the list the function returns.
static bool refuse_one(struct lower_error e, struct lower_error_list *error) {
    *error = error_err_one(e.id, e.message, e.span);
    return false;
}

// A stop with no refusal of its own: the refusals already recorded say why.
static bool refuse_none(struct lower_error_list *error) {
    *error = (struct lower_error_list){};
    return false;
}

// The index of the root's resource named `name`, which a mutation refreshes.
static size_t root_resource_index(const struct ast_component *root, struct slice name) {
    for (size_t i = 0; i < root->resources.count; i++)
        if (slice_equal(root->resources.at[i].name, name))
            return i;
    UNREACHABLE("a refreshed resource is declared by the root");
}

// One action's body, with its parameters in scope. A `result` route returns from the action
// through the router's assignment.
static bool lower_body_action(struct lower_lowerer *l, const struct body_sources *s, size_t i,
                              struct types_scope inner, struct lower_error *error) {
    const struct ast_action *a = &s->root->actions.at[i];
    struct slice_ref_types_ty_triple_list params = {};
    for (uint32_t pi = 0; pi < a->params.count; pi++) {
        const struct syntax_ast_param *p = &a->params.at[pi];
        struct lower_body_param_context context = {pi, p->name, a->name};
        if (!error_operand(pi, p->span, lower_body_param_what, &context, error))
            return false;
        uint16_t at = (uint16_t)pi;
        struct slice_ref_types_ty_triple param = {
            p->name,
            {.kind = REF_PARAM, .param = at},
            types_ty_clone(&s->root_types->actions.at[i].at[pi]),
        };
        PUSH(&params, param);
    }
    types_scope_push(&inner, params);
    if (s->file->routes.some) {
        struct stmt_expr_ref_expr_ref_triple_option call =
            routes_result_call(a->body, s->file->routes.value.slot);
        if (call.some) {
            struct stmt assignment = call.value.first;
            const struct expr *value = call.value.second;
            const struct expr *path = call.value.third;
            struct u32_option receiver = {};
            struct args_range args;
            if (path) {
                struct size_option routed = routes_receiver(s->ex, i, value);
                if (!routed.some
                    || plan_action(plan_builder_plan(&l->b), l->actions.at[routed.value])->params.len != 1) {
                    *error = (struct lower_error){
                        TEXT("route-result"),
                        TEXT(
                            "Use a receiving action on the routed editor that reads only local state and its "
                            "result parameter."),
                        expr_span(value),
                    };
                    return false;
                }
                receiver = (struct u32_option){true, l->actions.at[routed.value]};
                args = plan_builder_args(&l->b, (struct plan_code_list){});
            } else {
                struct plan_code code;
                if (!lower_lowerer_expr_code(l, value, &inner, 0, &code, error))
                    return false;
                args = plan_builder_args(&l->b, LIST_OF(struct plan_code_list, code));
            }
            plan_builder_route_result(&l->b, l->actions.at[i], receiver, args);
            return lower_lowerer_action_body(l, l->actions.at[i], LIST_OF(struct stmt_list, assignment),
                                             &inner, error);
        }
    }
    return lower_lowerer_action_body(l, l->actions.at[i], a->body, &inner, error);
}

// lib.rs:665-1109
bool lower_body(struct lower_lowerer *l, struct ast_file_ref_types_ref_expanded_ref_triple arg1,
                const struct expanded *ex, const struct components_admit_prepared *compiled,
                struct slice_option_icons_target_list_pair arg4, struct lower_error_list *error) {
    const struct ast_file *file = arg1.first;
    const struct types *types = arg1.second;
    const struct expanded *full_ex = arg1.third;
    struct slice_option asset_root = arg4.first;
    struct icons_target_list targets = arg4.second;
    const struct ast_component *root = &ex->root;
    const struct component_types *root_types = &types->components.at[0];
    struct lower_error e;

    if (!lower_lowerer_declare_fonts(l, file, asset_root, &e))
        return refuse_one(e, error);
    if (!lower_lowerer_declare_sounds(l, file, asset_root, &e))
        return refuse_one(e, error);
    // Bound before any style is parsed, the profiles first: an entry may be a profile's colour.
    lower_lowerer_declare_color_profiles(l, file);
    lower_lowerer_declare_theme(l, file, &full_ex->root, native_names_tokens_outside_views(file, root_types),
                                asset_root, targets);
    // The design server's build: what it reads is known (`StopMode::RetentionOnly`).
    if (lower_cx_stops_at_retention(&l->cx))
        return refuse_none(error);
    if (lower_cx_stops_at_refusal(&l->cx) && l->errors.count)
        return refuse_none(error);
    if (!lower_lowerer_declare_decorations(l, file, &e))
        return refuse_one(e, error);
    if (!lower_lowerer_declare_atoms(l, file, &e))
        return refuse_one(e, error);
    // Styles: rows only, literal only (the parser holds the second), by name.
    lower_lowerer_declare_styles(l, file);
    // Each component's parts and the rows its classes bring them (LLP 1139 D2).
    lower_lowerer_check_anatomy(l, file);
    struct lower_error_list refused = lower_lowerer_declare_keyframes(l, file);
    EXTEND(&l->errors, refused);
    if (!lower_lowerer_declare_shapes(l, file, &e))
        return refuse_one(e, error);
    if (!lower_lowerer_declare_origin(l, &e))
        return refuse_one(e, error);

    // Ids for every declaration before any body, so bodies may reference any of them; each starts
    // with the one placeholder body its own replaces.
    struct plan_value unit = plan_value_default();
    struct plan_code placeholder = plan_builder_constant(&l->b, &unit);
    for (size_t i = 0; i < root->states.count; i++) {
        const struct ast_binding *s = &root->states.at[i];
        uint32_t ty;
        if (!lower_lowerer_ty_id(l, &root_types->slots.at[i], &ty, &e))
            return refuse_one(e, error);
        uint32_t id = plan_builder_slot(&l->b, s->name, ty, placeholder);
        plan_builder_set_slot_persist(&l->b, id, ast_component_persists(root, s->name));
        PUSH(&l->slots, id);
    }
    lower_lowerer_declare_routes(l, file);
    for (size_t i = 0; i < root->derives.count; i++) {
        const struct ast_binding *d = &root->derives.at[i];
        uint32_t ty;
        if (!lower_lowerer_ty_id(l, &root_types->derives.at[i], &ty, &e))
            return refuse_one(e, error);
        uint32_t id = plan_builder_derive(&l->b, d->name, ty, placeholder);
        dials_declare(&l->b, root, d, id);
        PUSH(&l->derives, id);
    }
    for (size_t i = 0; i < root->resources.count; i++) {
        const struct resource_decl *r = &root->resources.at[i];
        uint32_t ty;
        if (!lower_lowerer_ty_id(l, &root_types->resources.at[i], &ty, &e))
            return refuse_one(e, error);
        uint32_t id = plan_builder_resource(&l->b, r->name, r->source, (struct plan_code_list){}, ty, NULL);
        if (r->transient)
            plan_builder_set_resource_transient(&l->b, id);
        PUSH(&l->resources, id);
    }
    struct syntax_span_option interest;
    if (!menu_rows_interest(full_ex->root.view, &l->hint_ids, &interest, &e))
        return refuse_one(e, error);
    struct access_actions_uses references;
    if (!access_actions_check(full_ex->root.view, &l->hint_ids, &references, &e))
        return refuse_one(e, error);
    if (l->sites) {
        l->sites->interest = interest;
        l->sites->access_actions = references.actions;
        l->sites->access_details = references.details;
        l->sites->slider_marks = references.marks;
        l->sites->text_suggestions = references.suggestions;
    }
    TRY(lower_lowerer_declare_module_sources(l, file, root_types, full_ex->root.view, error));

    // A mutation is a slot of `option<T>`, `none` at boot, plus its row.
    for (size_t i = 0; i < root->mutations.count; i++) {
        const struct mutation_decl *m = &root->mutations.at[i];
        uint32_t t;
        if (!lower_lowerer_ty_id(l, &root_types->mutations.at[i], &t, &e))
            return refuse_one(e, error);
        uint32_t ot = plan_builder_option(&l->b, t);
        struct plan_value none = {.kind = PLAN_VALUE_OPTION};
        struct plan_code init = plan_builder_constant(&l->b, &none);
        uint32_t slot = plan_builder_slot(&l->b, m->name, ot, init);
        uint32_t id = plan_builder_mutation(&l->b, m->name, slot, t);
        if (slice_set_has(ex->instance_mutations, m->name)) {
            const struct inline_owner_u32_pair *request =
                slice_inline_owner_u32_pair_map_get(ex->requests, m->name);
            if (request->first.kind == INLINE_OWNER_ARM)
                u32_set_add(&l->sharing.mutation_arms, request->first.arm.tag);
            // A keyed owner holds the keys of its outstanding sends, any other a flag.
            struct types_ty pending = {.kind = TYPES_TY_BOOL};
            struct plan_value idle = {.kind = PLAN_VALUE_BOOL, .bool_ = false};
            struct types_ty *key = size_types_ty_map_get(*root_types->send_keys, i);
            if (key) {
                pending = (struct types_ty){.kind = TYPES_TY_LIST, .list = BOX(types_ty_clone(key))};
                idle = (struct plan_value){.kind = PLAN_VALUE_LIST};
            }
            uint32_t pending_ty;
            if (!lower_lowerer_ty_id(l, &pending, &pending_ty, &e))
                return refuse_one(e, error);
            struct types_ty failed = {.kind = TYPES_TY_RECORD, .record = TEXT("Failure")};
            struct types_ty failure_ty = {.kind = TYPES_TY_OPTION, .option = BOX(failed)};
            uint32_t failure;
            if (!lower_lowerer_ty_id(l, &failure_ty, &failure, &e))
                return refuse_one(e, error);
            struct plan_code idle_code = plan_builder_constant(&l->b, &idle);
            plan_builder_slot(&l->b, format("@pending:{}", m->name), pending_ty, idle_code);
            plan_builder_slot(&l->b, format("@failed:{}", m->name), failure, init);
        }
        PUSH(&l->mutation_slots, slot);
        PUSH(&l->mutations, id);
        // @ref LLP 1054.000.000 D1 — the type check named only resources.
        struct u32_list refreshes = {};
        EACH (refresh, m->refreshes)
            PUSH(&refreshes, l->resources.at[root_resource_index(root, refresh->first)]);
        if (refreshes.count)
            plan_builder_mutation_refreshes(&l->b, id, refreshes);
    }
    for (size_t i = 0; i < root->actions.count; i++) {
        const struct ast_action *a = &root->actions.at[i];
        struct slice_u32_pair_list params = {};
        for (uint32_t pi = 0; pi < a->params.count; pi++) {
            uint32_t t;
            if (!lower_lowerer_ty_id(l, &root_types->actions.at[i].at[pi], &t, &e))
                return refuse_one(e, error);
            struct slice_u32_pair param = {a->params.at[pi].name, t};
            PUSH(&params, param);
        }
        // @ref LLP 1035.005.000 D1 — the VM's allowlist is exactly what the
        // body assigns or sends through every branch, in slot order.
        struct u32_list writes = {};
        EACH (effect, ast_action_effects(a))
            PUSH(&writes, lower_lowerer_slot_named(l, effect->target));
        struct invocation invocation = {};
        bool has_invocation = types_ty_list_action(root_types->actions.at[i]);
        if (has_invocation) {
            struct types_ty number_ty = {.kind = TYPES_TY_NUMBER};
            uint32_t number;
            if (!lower_lowerer_ty_id(l, &number_ty, &number, &e))
                return refuse_one(e, error);
            struct slice_u32_pair list_param = {TEXT("@list"), number};
            PUSH(&params, list_param);
            if (!lower_lowerer_declare_list_action(l, i, &writes, &invocation, &e))
                return refuse_one(e, error);
        }
        lower_lowerer_local_write(l, a, ex->action_instances.at[i], &writes);
        if (!lower_lowerer_pane_writes(l, a->body, &writes, &e))
            return refuse_one(e, error);
        SORT(&writes, u32_order);
        DEDUP(&writes, u32_order);
        uint32_t id = plan_builder_action(&l->b, a->name, params, writes, placeholder);
        if (has_invocation)
            u32_invocation_map_put(&l->list_actions.actions, id, invocation);
        PUSH(&l->actions, id);
    }

    // Bodies.
    struct types_scope scope = types_component_scope(types, root, root_types);
    l->sharing.root_scope = types_scope_clone(&scope);
    for (size_t i = 0; i < root->states.count; i++) {
        if (ex->owners.at[i].kind == INLINE_OWNER_ROOT && !(i == 0 && file->routes.some)) {
            l->in_early_root_slot_init = true;
            struct plan_code code;
            bool ok = lower_lowerer_expr_code(l, &root->states.at[i].expr, &scope, 0, &code, &e);
            l->in_early_root_slot_init = false;
            if (!ok)
                return refuse_one(e, error);
            plan_builder_set_slot_init(&l->b, l->slots.at[i], code);
        }
    }
    for (size_t i = 0; i < root->derives.count; i++) {
        struct plan_code code;
        if (!lower_lowerer_expr_code(l, &root->derives.at[i].expr, &scope, 0, &code, &e))
            return refuse_one(e, error);
        plan_builder_set_derive_body(&l->b, l->derives.at[i], code);
    }
    bool has_account_partition = false;
    EACH (collection, ast_file_collections(file)) {
        if (collection->partition.some) {
            has_account_partition = true;
            break;
        }
    }
    if (!lower_lowerer_resource_args(l, root, &scope, ex->owned, has_account_partition, &e))
        return refuse_one(e, error);
    // @ref LLP 1048.003 D6 — a declared placeholder is a row of its own,
    // after every authored row; its arguments read no state.
    for (size_t i = 0; i < root->resources.count; i++) {
        const struct resource_decl *r = &root->resources.at[i];
        if (!r->placeholder.some)
            continue;
        const struct placeholder *p = &r->placeholder.value;
        // @ref LLP 1054.000.002 D3 — `empty(…)` rides the resource's row.
        if (slice_equal(p->source, PLACEHOLDER_EMPTY)) {
            struct plan_value value;
            struct type_error_list errors = {};
            if (!placeholder_materialize(&root_types->resources.at[i], p->args, &l->types->shapes, r->name,
                                         p->span, &value, &errors)) {
                struct lower_error refusal = {errors.at[0].id, errors.at[0].message, errors.at[0].span};
                return refuse_one(refusal, error);
            }
            plan_builder_set_resource_placeholder_value(&l->b, l->resources.at[i], &value);
            continue;
        }
        uint32_t ty;
        if (!lower_lowerer_ty_id(l, &root_types->resources.at[i], &ty, &e))
            return refuse_one(e, error);
        struct types_scope empty = types_scope_default();
        struct plan_code_list args = {};
        for (uint32_t k = 0; k < p->args.count; k++) {
            struct plan_code arg;
            if (!lower_lowerer_expr_code(l, &p->args.at[k], &empty, 0, &arg, &e))
                return refuse_one(e, error);
            PUSH(&args, arg);
        }
        uint32_t row = plan_builder_resource(&l->b, format("{}#else", r->name), p->source,
                                             (struct plan_code_list){}, ty, NULL);
        struct args_range range = plan_builder_args(&l->b, args);
        plan_builder_set_resource_args(&l->b, row, range);
        plan_builder_set_resource_placeholder(&l->b, l->resources.at[i], row);
    }
    if (!lower_lowerer_compile_route_guards(l, file, &scope, &e))
        return refuse_one(e, error);

    // A continuation can read the row item or visit that supplies its props.
    // Its lexical scope becomes available when the view has been lowered.
    struct lower_body_callbacks callbacks = {};
    for (size_t k = 0; k < root->mutations.count; k++) {
        const struct mutation_decl *m = &root->mutations.at[k];
        if (!slice_set_has(ex->instance_mutations, m->name))
            continue;
        EACH (continuation, mutation_decl_continuations(m)) {
            size_t action = *slice_size_map_get(l->action_names, (*continuation)->first);
            lower_body_callbacks_put(&callbacks, action,
                                     *slice_inline_owner_u32_pair_map_get(ex->requests, m->name));
        }
    }
    struct body_sources sources = {file, root, root_types, ex};
    for (size_t i = 0; i < root->actions.count; i++) {
        if (!lower_body_callbacks_has(callbacks, i)) {
            struct types_scope action_scope = types_scope_clone(&scope);
            if (!lower_body_action(l, &sources, i, action_scope, &e))
                return refuse_one(e, error);
        }
    }
    for (size_t i = 0; i < root->mutations.count; i++) {
        const struct mutation_decl *m = &root->mutations.at[i];
        enum generated_mutation_mode mode;
        switch (m->mode) {
        case AST_MUTATION_MODE_NEWEST:
            mode = GENERATED_MUTATION_MODE_NEWEST;
            break;
        case AST_MUTATION_MODE_QUEUE:
            mode = GENERATED_MUTATION_MODE_QUEUE;
            break;
        case AST_MUTATION_MODE_PARALLEL:
            mode = GENERATED_MUTATION_MODE_PARALLEL;
            break;
        }
        plan_builder_set_mutation_mode(&l->b, l->mutations.at[i], mode);
        struct types_ty *key = size_types_ty_map_get(*root_types->send_keys, i);
        if (key) {
            uint32_t ty;
            if (!lower_lowerer_ty_id(l, key, &ty, &e))
                return refuse_one(e, error);
            plan_builder_send_key(&l->b, l->mutations.at[i], ty);
        }
        if (m->failed.some) {
            size_t action = *slice_size_map_get(l->action_names, m->failed.value.first);
            plan_builder_set_mutation_failure(&l->b, l->mutations.at[i], l->actions.at[action]);
        }
        if (m->then.some) {
            size_t action = *slice_size_map_get(l->action_names, m->then.value.first);
            plan_builder_set_mutation_then(&l->b, l->mutations.at[i], l->actions.at[action]);
        }
    }
    // Each module event the root hears, and the action it runs (LLP 1133.004 D6).
    for (size_t k = 0; k < file->modules.count; k++) {
        const struct module_decl *m = &file->modules.at[k];
        if (!m->handler.some)
            continue;
        const size_t *i = slice_size_map_get(l->action_names, m->handler.value);
        if (!i)
            continue;
        plan_builder_module_event(&l->b, (struct slice_slice_pair){m->extension, m->package}, m->declared,
                                  l->actions.at[*i], m->raised, m->hold, m->budget);
    }
    TRY(lower_lowerer_tools(l, file, error));
    TRY(lower_lowerer_timers(l, &scope, error));
    TRY(lower_lowerer_sequences(l, root->sequences, &scope, error));

    // The view, inlined (by `expand`, above).
    const struct ast_node_list *view = &root->view;
    if (view->count == 0) {
        *error = error_err_one(TEXT("lower-one-root"),
                               TEXT("the view is empty: the root view is exactly one node"), root->span);
        return false;
    }
    // Peel transparent lexical wrappers (`Node::Let`, `Node::WithStyle`) that emit no DOM/Plan
    // wrapper node when verifying the single-element root invariant (`LLP 1223.001` D2/D5).
    const struct ast_node_list *root_view = view;
    while (root_view->count == 1) {
        const struct ast_node *node = &root_view->at[0];
        if (node->kind == AST_NODE_LET)
            root_view = &node->let.body;
        else if (node->kind == AST_NODE_WITH_STYLE)
            root_view = &node->with_style.body;
        else
            break;
    }
    if (root_view->count != 1) {
        // LLP 1116.018: a message that names no edit lets a repair regroup
        // the screen and drop what does not fit; this one keeps every node.
        struct slice_list names = {};
        for (uint32_t k = 0; k < root_view->count; k++) {
            const struct ast_node *node = &root_view->at[k];
            if (node->kind == AST_NODE_ELEMENT)
                PUSH(&names, format("`{}`", node->element.tag));
            else if (node->kind == AST_NODE_USE)
                PUSH(&names, format("`{}`", node->use.name));
            else
                PUSH(&names, TEXT("a region"));
        }
        *error = error_err_one(
            TEXT("lower-one-root"),
            format("wrap the view's {} top-level nodes ({}) in one `column` to stack them, or one `row` to "
                   "put them side by side, each node unchanged under it: the root view is exactly one node",
                   root_view->count, slice_join(names, TEXT(", "))),
            root_view->count > 1 ? ast_node_span(&root_view->at[1]) : root->span);
        return false;
    }
    if (ast_node_is_keyed_use(&root_view->at[0])) {
        *error =
            error_err_one(TEXT("lower-root-region"),
                          TEXT("A call with `key=` needs a stable parent. Put the call inside a `column` "
                               "or `main`."),
                          ast_node_span(&root_view->at[0]));
        return false;
    }
    if (root_view->at[0].kind != AST_NODE_ELEMENT) {
        *error =
            error_err_one(TEXT("lower-root-region"),
                          TEXT("the root of a view is a node; an `if`, `for`, or `match` cannot be the root "
                               "(a keyed root could not reorder) — put it inside a `column` or a `main`"),
                          ast_node_span(&root_view->at[0]));
        return false;
    }
    if (lower_cx_stops_before_view(&l->cx))
        return refuse_none(error);
    l->host_transforms = host_transforms_host_transform_recipients(l, *view);
    if (compiled) {
        struct slice_set kept = lower_lowerer_expandable(l, compiled, full_ex);
        struct slice_set_slice_set_pair drawn = lower_lowerer_drawn_apart(l, compiled, full_ex, kept);
        bool boxed = drawn.second.count != 0;
        l->cx.apart = drawn.first;
        EACH (item, drawn.second)
            slice_set_add(&l->cx.in_canvas, *item);
        struct slice_set labelled = lower_lowerer_labelled_apart(l, kept, full_ex);
        EACH (item, labelled)
            slice_set_add(&l->cx.apart, *item);
        if (boxed || l->cx.apart.count != 0)
            return refuse_none(error);
        if (!lower_lowerer_declare_component_defs(l, compiled->called, compiled->defs,
                                                  compiled->site_contexts, ex->body_instances, &e))
            return refuse_one(e, error);
    }
    struct ast_node_list scene = lower_lowerer_scene_view(l, *view);
    lower_lowerer_nodes(l, scene, (struct u32_option){}, (struct u32_option){}, &scope, 0,
                        (struct slice_option){});
    // Row slots name regions a refused element may not have lowered.
    if (l->errors.count)
        return refuse_none(error);

    // Child state (LLP 1017 P4c): each lifted state is initialized where its
    // instance is created — in its owning arm's scope, now that the arms
    // exist, or, for a use outside every region, at the boot render (or with
    // the root's, `early`).
    for (size_t i = 0; i < ex->owners.count; i++) {
        const struct inline_owner *owner = &ex->owners.at[i];
        const struct ast_binding *state = &root->states.at[i];
        l->sharing.instance = ex->state_instances.at[i];
        switch (owner->kind) {
        case INLINE_OWNER_ROOT:
            break;
        case INLINE_OWNER_INSTANCE: {
            struct plan_code init;
            if (!lower_lowerer_expr_code(l, &state->expr, &scope, 0, &init, &e))
                return refuse_one(e, error);
            plan_builder_set_slot_init(&l->b, l->slots.at[i], init);
            // A state a component-owned resource reads starts with the root's, before the boot
            // settlement that asks it.
            if (!size_set_has(ex->early, i))
                plan_builder_set_slot_late(&l->b, l->slots.at[i]);
            break;
        }
        case INLINE_OWNER_ARM: {
            const struct u32_types_scope_pair *found = u32_u8_pair_u32_types_scope_pair_map_get(
                l->arm_scopes, (struct u32_u8_pair){owner->arm.tag, owner->arm.arm});
            if (!found) {
                struct lower_error refusal = {
                    TEXT("lower-row-slot"),
                    format("child state `{}` names a region that was not lowered", state->name), state->span};
                return refuse_one(refusal, error);
            }
            uint32_t id = found->first;
            struct types_scope arm_scope = types_scope_clone(&found->second);
            l->sharing.arm = (struct u32_option){true, id};
            struct plan_code init;
            if (!lower_lowerer_expr_code(l, &state->expr, &arm_scope, 0, &init, &e))
                return refuse_one(e, error);
            l->sharing.arm = (struct u32_option){};
            plan_builder_set_slot_init(&l->b, l->slots.at[i], init);
            plan_builder_set_slot_owner(&l->b, l->slots.at[i], id);
            EACH (anchor, l->list_anchors) {
                if (anchor->first == i)
                    plan_builder_set_slot_owner(&l->b, anchor->second, id);
            }
            break;
        }
        }
    }
    lower_lowerer_unsettle_late_properties(l);
    for (size_t i = 0; i < root->mutations.count; i++) {
        const struct mutation_decl *m = &root->mutations.at[i];
        const struct inline_owner_u32_pair *request =
            slice_inline_owner_u32_pair_map_get(ex->requests, m->name);
        if (!request || request->first.kind != INLINE_OWNER_ARM)
            continue;
        const struct u32_types_scope_pair *found = u32_u8_pair_u32_types_scope_pair_map_get(
            l->arm_scopes, (struct u32_u8_pair){request->first.arm.tag, request->first.arm.arm});
        if (!found) {
            struct lower_error refusal = {TEXT("lower-row-slot"),
                                          format("mutation `{}` has no enclosing arm", m->name), m->span};
            return refuse_one(refusal, error);
        }
        plan_builder_set_slot_owner(&l->b, l->mutation_slots.at[i], found->first);
        struct u32_x2_option status = plan_mutation_status(plan_builder_plan(&l->b), i);
        if (status.some) {
            for (uint32_t k = 0; k < 2; k++)
                plan_builder_set_slot_owner(&l->b, status.value.at[k], found->first);
        }
    }
    EACH (entry, callbacks) {
        if (entry->value.first.kind != INLINE_OWNER_ARM)
            UNREACHABLE("a continuation's owner is a region arm");
        const struct u32_types_scope_pair *found = u32_u8_pair_u32_types_scope_pair_map_get(
            l->arm_scopes, (struct u32_u8_pair){entry->value.first.arm.tag, entry->value.first.arm.arm});
        if (!found)
            UNREACHABLE("a continuation's arm has a scope");
        l->sharing.arm = (struct u32_option){true, found->first};
        l->sharing.instance = entry->value.second;
        struct types_scope arm_scope = types_scope_clone(&found->second);
        if (!lower_body_action(l, &sources, entry->key, arm_scope, &e))
            return refuse_one(e, error);
        l->sharing.arm = (struct u32_option){};
    }
    for (size_t k = 0; k < ex->visit_inputs.count; k++) {
        const struct size_size_bool_triple *v = &ex->visit_inputs.at[k];
        plan_builder_visit_input(&l->b, l->resources.at[v->first], l->slots.at[v->second], v->third);
    }
    if (!lower_lowerer_lower_component_bodies(l, &e))
        return refuse_one(e, error);
    if (!lower_lowerer_bake_texts(l, &e))
        return refuse_one(e, error);
    // A refusal said after the elements' (none yet): never a plan beside it.
    if (l->errors.count)
        return refuse_none(error);
    // @ref LLP 1121 D10 — the icons a computed source may name.
    EACH (icon, icons_kept(&l->cx))
        plan_builder_icon(&l->b, icon->name, icon->sf, icon->view_box, icon->path, icon->svg);
    return true;
}
