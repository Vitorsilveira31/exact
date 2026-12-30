// contract/types/src/mutations.rs
#include "types.h"

static bool mutations_is_resource(const struct ast_component *c, struct slice name) {
    EACH (r, c->resources)
        if (slice_equal(r->name, name))
            return true;
    return false;
}

// mutations.rs:7-36
void mutations_check(const struct ast_component *c, const struct mutation_decl *m, struct sink_sink *sink) {
    // @ref LLP 1172.013 E11 — the slot shows only the latest of a parallel
    // mutation's replies, so its `then` action takes each one.
    if (m->mode == AST_MUTATION_MODE_PARALLEL && m->then.some) {
        const struct slice then = m->then.value.first;
        const struct ast_action *action = nullptr;
        EACH (a, c->actions) {
            if (slice_equal(a->name, then)) {
                action = a;
                break;
            }
        }
        if (action && (action->params.count < 1 || action->params.count > 2)) {
            struct slice shown = calls_shown(then);
            sink_sink_push(
                sink, type_error_new(TEXT("type-parallel-then"),
                                     format("`{}` is `parallel`, so it can skip a reply that another "
                                            "overtakes. Declare `action {}(reply)` to run once with each "
                                            "reply, or `action {}(reply, key)` when each send has `key=`",
                                            m->name, shown, shown),
                                     m->then.value.second));
        }
    }
    // @ref LLP 1054.000.000 D1 — what a send to this mutation refreshes.
    for (uint32_t i = 0; i < m->refreshes.count; i++) {
        struct slice name = m->refreshes.at[i].first;
        struct syntax_span span = m->refreshes.at[i].second;
        if (!mutations_is_resource(c, name)) {
            sink_sink_push(
                sink, type_error_new(TEXT("type-refreshes-not-resource"),
                                     format("`{}` is not a resource of this component. To refresh a root "
                                            "resource, declare the mutation in the root and pass the save "
                                            "action to the child.",
                                            name),
                                     span));
            continue;
        }
        for (uint32_t j = 0; j < i; j++) {
            if (slice_equal(m->refreshes.at[j].first, name)) {
                sink_sink_push(sink,
                               type_error_new(TEXT("type-refreshes-duplicate"),
                                              format("`{}` is already named in `refreshes`", name), span));
                break;
            }
        }
    }
}

// mutations.rs:38-65
bool mutations_check_key(struct slice name, const struct expr *key, const struct types_ty *expected,
                         const struct types_scope *scope, const struct types_shapes *shapes,
                         struct types_ty *out, struct type_error *error) {
    struct types_ty ty = {};
    if (!inference_infer(key, scope, shapes, &ty, error))
        return false;
    if (ty.kind == TYPES_TY_UNKNOWN && key->kind == EXPR_IDENT) {
        struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, key->ident.name);
        if (found.some && found.value.first.kind == REF_PARAM)
            return sink_err_for_type(
                &ty, TEXT("type-cannot-infer"),
                format("Cannot infer the type of key `{}` for `{}`. Give the action parameter a type or call "
                       "the action from a handler.",
                       key->ident.name, name),
                expr_span(key), error);
    }
    if (ty.kind == TYPES_TY_ENUM) {
        ty = (struct types_ty){.kind = TYPES_TY_STRING};
    } else if (ty.kind != TYPES_TY_STRING && ty.kind != TYPES_TY_NUMBER && ty.kind != TYPES_TY_BOOL
               && ty.kind != TYPES_TY_ID) {
        return sink_err_for_type(
            &ty, TEXT("type-send-key"),
            format("Use a string, number or bool as the key for `{}`. This expression has "
                   "type `{}`.",
                   name, types_ty_text(&ty)),
            expr_span(key), error);
    }
    if (expected->kind != TYPES_TY_UNKNOWN && !types_ty_equal(expected, &ty))
        return sink_err(TEXT("type-send-key"),
                        format("Use a `{}` key for `{}` here as on its other sends. This key has type `{}`.",
                               types_ty_text(expected), name, types_ty_text(&ty)),
                        expr_span(key), error);
    *out = ty;
    return true;
}

// mutations.rs:67-97
bool mutations_send_key(const struct mutation_decl *m, size_t index, const struct stmt *stmt,
                        struct component_types *ct, const struct types_scope *scope,
                        const struct types_shapes *shapes, struct type_error *error) {
    const struct slice name = m->name;
    const struct types_ty *expected = size_types_ty_map_get(*ct->send_keys, index);
    const struct expr *key = stmt_send_key(stmt);
    if (key) {
        if (m->mode != AST_MUTATION_MODE_PARALLEL)
            return sink_err(TEXT("type-send-key"),
                            format("Declare `{}` as `parallel` or remove `key=` from this send.", name),
                            expr_span(key), error);
        struct types_ty unknown = {.kind = TYPES_TY_UNKNOWN};
        struct types_ty ty = {};
        if (!mutations_check_key(name, key, expected ? expected : &unknown, scope, shapes, &ty, error))
            return false;
        if (!expected || !types_ty_equal(expected, &ty)) {
            // Copy on write, as Arc::make_mut does: a scope that shares the map keeps its keys.
            ct->send_keys = BOX(size_types_ty_map_clone(*ct->send_keys));
            size_types_ty_map_put(ct->send_keys, index, ty);
        }
    } else if (expected) {
        return sink_err(TEXT("type-send-key"), format("Supply `key=` on every send to `{}`.", name),
                        stmt_span(stmt), error);
    }
    return true;
}

// mutations.rs:100-110
void mutations_bind_replies(const struct ast_component *c, struct component_types *ct,
                            struct handlers *names) {
    struct size_size_pair_list receivers = mutations_receivers(c, names);
    EACH (pair, receivers) {
        struct types_ty_list *types = &ct->actions.at[pair->second];
        if (types->count && types->at[0].kind == TYPES_TY_UNKNOWN)
            types->at[0] = types_ty_clone(&ct->mutations.at[pair->first]);
    }
}

// mutations.rs:113-122
struct size_size_pair_list mutations_receivers(const struct ast_component *c, struct handlers *names) {
    struct size_size_pair_list out = {};
    for (uint32_t i = 0; i < c->mutations.count; i++) {
        const struct mutation_decl *m = &c->mutations.at[i];
        if (!m->then.some)
            continue;
        const size_t *action = slice_size_map_get(names->actions, m->then.value.first);
        if (action && c->actions.at[*action].params.count)
            PUSH(&out, {i, *action});
    }
    return out;
}

// mutations.rs:124-142
void mutations_bind_keys(const struct ast_component *c, struct component_types *ct, struct handlers *names) {
    struct size_size_pair_list pairs = {};
    for (uint32_t i = 0; i < c->mutations.count; i++) {
        const struct mutation_decl *m = &c->mutations.at[i];
        if (!m->failed.some)
            continue;
        const size_t *action = slice_size_map_get(names->actions, m->failed.value.first);
        if (action)
            PUSH(&pairs, {i, *action});
    }
    struct size_size_pair_list receivers = mutations_receivers(c, names);
    EXTEND(&pairs, receivers);
    EACH (pair, pairs) {
        const struct types_ty *ty = size_types_ty_map_get(*ct->send_keys, pair->first);
        const struct syntax_ast_param_list params = c->actions.at[pair->second].params;
        if (!ty || params.count < 2 || params.at[1].ty.some)
            continue;
        ct->actions.at[pair->second].at[1] = types_ty_clone(ty);
    }
}

// mutations.rs:144-197
void mutations_check_handlers(const struct ast_component *c, const struct component_types *ct,
                              struct handlers *names, struct sink_sink *sink) {
    for (uint32_t i = 0; i < c->mutations.count; i++) {
        const struct mutation_decl *m = &c->mutations.at[i];
        if (!m->failed.some)
            continue;
        const size_t *action = slice_size_map_get(names->actions, m->failed.value.first);
        if (!action)
            continue;
        const struct syntax_ast_param_list params = c->actions.at[*action].params;
        if (!size_types_ty_map_has(*ct->send_keys, i) && params.count > 1)
            sink_sink_push(
                sink, type_error_new(TEXT("type-send-key"),
                                     format("Use `on failed(e)` or supply `key=` on every parallel send to "
                                            "`{}`.",
                                            m->name),
                                     params.at[1].span));
    }
    // The analyzer checks the action of any other mutation, which takes the reply alone.
    struct size_size_pair_list receivers = mutations_receivers(c, names);
    EACH (pair, receivers) {
        if (c->mutations.at[pair->first].mode != AST_MUTATION_MODE_PARALLEL)
            continue;
        const struct slice name = c->mutations.at[pair->first].name;
        const struct syntax_ast_param_list params = c->actions.at[pair->second].params;
        const struct types_ty_list types = ct->actions.at[pair->second];
        const struct types_ty *reply = &ct->mutations.at[pair->first];
        const struct types_ty *found = &types.at[0];
        if (!types_ty_equal(found, reply))
            sink_sink_push(
                sink,
                type_error_new(TEXT("type-parallel-then"),
                               format("`{}` receives each reply to `{}`, of type `{}`. This parameter "
                                      "has type `{}`.",
                                      params.at[0].name, name, types_ty_text(reply), types_ty_text(found)),
                               params.at[0].span));
        if (params.count < 2)
            continue;
        const struct syntax_ast_param *param = &params.at[1];
        const struct types_ty *key = size_types_ty_map_get(*ct->send_keys, pair->first);
        if (!key)
            sink_sink_push(sink, type_error_new(TEXT("type-send-key"),
                                                format("Remove `{}` or supply `key=` on every send to `{}`.",
                                                       param->name, name),
                                                param->span));
        else if (!types_ty_equal(key, &types.at[1]))
            sink_sink_push(
                sink,
                type_error_new(TEXT("type-send-key"),
                               format("`{}` receives the key of each send to `{}`, of type `{}`. This "
                                      "parameter has type `{}`.",
                                      param->name, name, types_ty_text(key), types_ty_text(&types.at[1])),
                               param->span));
    }
}
