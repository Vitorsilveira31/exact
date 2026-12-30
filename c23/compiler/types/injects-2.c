// contract/types/src/injects.rs
#include "types.h"

// injects.rs:367-498
bool injects_check_inject_use(struct slice name, struct ast_node_list children, struct syntax_span span,
                              const struct types_scope *scope, const struct types *types,
                              const struct ast_file *file, struct provide_env *provides,
                              const struct injects_fill *fill, uint32_t depth, size_t next_site_depth,
                              struct inject_cache *cache, struct type_error *error) {
    // A use of an unknown component was refused and never expanded.
    const size_t *index = slice_size_map_get(cache->component_index, name);
    if (!index)
        return true;
    size_t target = *index;
    const struct ast_component *target_c = &file->components.at[target];
    const struct component_types *target_t = &types->components.at[target];
    for (uint32_t j = 0; j < target_c->injects.count; j++) {
        const struct syntax_ast_param *inject = &target_c->injects.at[j];
        const struct types_ty *want = &target_t->props.at[target_c->props.count + j];
        bool action = want->kind == TYPES_TY_ACTION;
        const struct injects_provider *provider = provide_env_get(provides, inject->name);
        if (provider && !action && ast_file_is_preview_fallback(file, provider->binding))
            provider = nullptr;
        if (!provider)
            // Defaults are checked once at their declarations. Expansion
            // reports missing required providers across all paths to a use.
            continue;
        const struct ast_binding *binding = provider->binding;
        if (action
            && !uses_check_action_binding(binding->name, &binding->expr, binding->span,
                                          provider->computed_action, true, error))
            return false;
        if (!checks_can_unify(want, &provider->ty))
            return sink_err(TEXT("type-provide"),
                            format("the provided `{}` is `{}`, but `{}` injects `{}`", inject->name,
                                   types_ty_text(&provider->ty), name, types_ty_text(want)),
                            binding->span, error);
    }
    if (depth >= 32)
        return sink_err(TEXT("syntax-inline-depth"),
                        format("component `{}` nests too deeply (a cycle?)", name), span, error);
    // Closed-interface components kept unexpanded have zero `provide`/`inject` and
    // form a bounded acyclic DAG (<= 16), so their slot fills can be checked once
    // directly in the caller's environment without exponentially re-walking
    // multi-yield `slot` wrappers (`LLP 1243.002` D4 / Wave 4).
    if (slice_set_has(cache->unexpanded, name)) {
        if (children.count && slice_set_has(cache->drawing, name)) {
            if (!injects_check_inject_nodes(children, scope, types, file, provides, fill, depth + 1,
                                            next_site_depth, cache, error))
                return false;
        }
        return true;
    }
    // Only memoize components that do not declare a `slot`: a `slot`
    // component's view renders the caller's particular `fill` in its
    // captured caller context, so a valid first use must never suppress
    // a refusal inside a later use's fill (`LLP 1243.000` D2.8).
    bool memo = !target_c->slot;
    struct size_u64_pair key = {target, provides->sig};
    if (memo) {
        const struct u32_size_pair *ok = size_u64_pair_u32_size_pair_map_get(cache->checked, key);
        if (ok && depth <= ok->first && next_site_depth <= ok->second)
            return true;
    }
    struct types_scope target_scope = inject_cache_scope(cache, target, types, file);
    struct injects_provider_list exposes = {};
    EACH (b, target_c->exposes) {
        struct injects_provider p;
        if (!injects_provider_new(b, &target_scope, types, file, &p, error))
            return false;
        PUSH(&exposes, p);
    }
    struct injects_fill child_fill = {};
    if (target_c->slot)
        child_fill = (struct injects_fill){
            .nodes = children,
            .scope = types_scope_clone(scope),
            .provides = provide_env_snapshot(provides),
            .exposes = exposes,
            .outer = fill ? BOX(injects_fill_clone(fill)) : nullptr,
        };
    size_t outer = provide_env_len(provides);
    EACH (b, target_c->provides) {
        struct injects_provider p;
        if (!injects_provider_new(b, &target_scope, types, file, &p, error))
            return false;
        provide_env_push(provides, p);
    }
    bool checked = injects_check_inject_nodes(target_c->view, &target_scope, types, file, provides,
                                              target_c->slot ? &child_fill : nullptr, depth + 1,
                                              next_site_depth, cache, error);
    provide_env_truncate(provides, outer);
    if (!checked)
        return false;
    if (memo) {
        // A new entry is zeroed, so taking the maximum gives the new values.
        struct u32_size_pair *entry = size_u64_pair_u32_size_pair_map_entry(&cache->checked, key, nullptr);
        entry->first = entry->first > depth ? entry->first : depth;
        entry->second = entry->second > next_site_depth ? entry->second : next_site_depth;
    }
    return true;
}

// injects.rs:501-535
bool injects_check_inject_fill(const struct injects_fill *fill, struct slice_option name,
                               const struct types *types, const struct ast_file *file, uint32_t depth,
                               size_t next_site_depth, struct inject_cache *cache, struct type_error *error) {
    struct provide_env env = provide_env_from_vec(injects_provider_list_clone(fill->provides));
    if (!name.some) {
        EACH (p, fill->exposes)
            provide_env_push(&env, injects_provider_clone(p));
    }
    EACH (node, fill->nodes) {
        struct ast_node_list nodes = {.at = node, .count = 1};
        if (name.some) {
            if (node->kind != AST_NODE_SECTION || !slice_equal(node->section.name, name.value))
                continue;
            nodes = node->section.body;
        } else if (node->kind == AST_NODE_SECTION) {
            continue;
        }
        if (!injects_check_inject_nodes(nodes, &fill->scope, types, file, &env, fill->outer, depth,
                                        next_site_depth, cache, error))
            return false;
    }
    return true;
}

// injects.rs:539-574
bool injects_check_inject_each(struct slice var, struct slice_option index, const struct expr *list,
                               struct ast_node_list body, const struct types_scope *scope,
                               const struct types *types, const struct ast_file *file,
                               struct provide_env *provides, const struct injects_fill *fill, uint32_t depth,
                               size_t next_site_depth, struct inject_cache *cache, struct type_error *error) {
    struct types_ty ty;
    if (!inference_infer(list, scope, &types->shapes, &ty, error))
        return false;
    const struct types_ty *item;
    if (ty.kind == TYPES_TY_LIST)
        item = ty.list;
    else if (ty.kind == TYPES_TY_BOUNDED_LIST)
        item = ty.bounded_list.item;
    else
        return sink_err(TEXT("type-each-list"), format("`for` needs a list, given `{}`", types_ty_text(&ty)),
                        expr_span(list), error);
    struct types_scope inner = types_scope_clone(scope);
    types_scope_push_each(&inner, var, index, *item);
    return injects_check_inject_nodes(body, &inner, types, file, provides, fill, depth, next_site_depth,
                                      cache, error);
}

// injects.rs:578-625
bool injects_check_inject_match(const struct expr *subject, const struct slice_ast_node_list_pair *some,
                                struct ast_node_list none, const struct types_scope *scope,
                                const struct types *types, const struct ast_file *file,
                                struct provide_env *provides, const struct injects_fill *fill, uint32_t depth,
                                size_t next_site_depth, struct inject_cache *cache,
                                struct type_error *error) {
    struct types_ty ty;
    if (!inference_infer(subject, scope, &types->shapes, &ty, error))
        return false;
    if (ty.kind != TYPES_TY_OPTION)
        return sink_err(TEXT("type-match-subject"),
                        format("`match` needs an option, given `{}`", types_ty_text(&ty)), expr_span(subject),
                        error);
    struct types_scope inner = types_scope_clone(scope);
    types_scope_push_region(&inner, (struct slice_ref_types_ty_triple_option){
                                        true, {some->first, {.kind = REF_BOUND, .bound = 0}, *ty.option}});
    if (!injects_check_inject_nodes(some->second, &inner, types, file, provides, fill, depth, next_site_depth,
                                    cache, error))
        return false;
    struct types_scope none_scope = types_scope_clone(scope);
    types_scope_push_region(&none_scope, (struct slice_ref_types_ty_triple_option){});
    return injects_check_inject_nodes(none, &none_scope, types, file, provides, fill, depth, next_site_depth,
                                      cache, error);
}

// injects.rs:629-669
bool injects_check_inject_match_arms(const struct expr *subject, const struct outcome_subject *outcome,
                                     struct view_match_arm_list arms, const struct types_scope *scope,
                                     const struct types *types, const struct ast_file *file,
                                     struct provide_env *provides, const struct injects_fill *fill,
                                     uint32_t depth, size_t next_site_depth, struct inject_cache *cache,
                                     struct type_error *error) {
    struct match_kind kind;
    if (!match_arms_classify(subject, outcome, scope, &types->shapes, &kind, error))
        return false;
    EACH (arm, arms) {
        struct types_scope inner = types_scope_clone(scope);
        types_scope_push_region(&inner, (struct slice_ref_types_ty_triple_option){});
        struct slice_types_ty_pair_list binds =
            match_arms_arm_bindings_lenient(&kind, &arm->pattern, &types->shapes);
        if (binds.count) {
            struct slice_ref_types_ty_triple_list frame = {};
            for (uint32_t i = 0; i < binds.count; i++)
                PUSH(&frame, {binds.at[i].first, {.kind = REF_LOCAL, .local = i}, binds.at[i].second});
            types_scope_push(&inner, frame);
        }
        if (!injects_check_inject_nodes(arm->body, &inner, types, file, provides, fill, depth,
                                        next_site_depth, cache, error))
            return false;
    }
    return true;
}

// injects.rs:673-700
bool injects_check_inject_let(struct slice name, const struct expr *value, struct ast_node_list body,
                              const struct types_scope *scope, const struct types *types,
                              const struct ast_file *file, struct provide_env *provides,
                              const struct injects_fill *fill, uint32_t depth, size_t next_site_depth,
                              struct inject_cache *cache, struct type_error *error) {
    struct types_ty ty;
    struct slice_syntax_span_pair refusal;
    if (!types_scope_probe(scope, value, &types->shapes, &ty, &refusal))
        ty = (struct types_ty){.kind = TYPES_TY_UNKNOWN};
    struct types_scope inner = types_scope_clone(scope);
    struct slice_ref_types_ty_triple_list frame = {};
    PUSH(&frame, {name, {.kind = REF_LOCAL, .local = 0}, ty});
    types_scope_push(&inner, frame);
    return injects_check_inject_nodes(body, &inner, types, file, provides, fill, depth, next_site_depth,
                                      cache, error);
}
