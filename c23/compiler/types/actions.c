// contract/types/src/actions.rs
#include "types.h"

// The index of the first action, state or mutation with each name.
static void actions_first_index(struct slice_size_map *map, struct slice name, size_t index) {
    bool fresh;
    size_t *value = slice_size_map_entry(map, name, &fresh);
    if (fresh)
        *value = index;
}

// The span of the parameter `index` of the action at `action`, or null when there is none.
static const struct syntax_span *actions_param_span(const struct ast_component *c, struct syntax_span action,
                                                    uint32_t index) {
    EACH (a, c->actions) {
        if (!syntax_span_equal(a->span, action))
            continue;
        return index < a->params.count ? &a->params.at[index].span : nullptr;
    }
    return nullptr;
}

// The latest of the spans bound to `name` in `list`, or `latest` when none is later.
static const struct syntax_span *actions_latest_binding(struct slice_syntax_span_pair_list list,
                                                        struct slice name, const struct syntax_span *latest) {
    EACH (p, list)
        if (slice_equal(p->first, name) && (!latest || syntax_span_compare(p->second, *latest) > 0))
            latest = &p->second;
    return latest;
}

// actions.rs:29-49
void actions_names_discover_keys(const struct actions_names *self, struct component_types *ct) {
    bool parallel = false;
    EACH (m, self->c->mutations)
        parallel |= m->mode == AST_MUTATION_MODE_PARALLEL;
    if (!parallel)
        return;
    EACH (action, self->c->actions) {
        struct effect_list effects = ast_action_effects(action);
        EACH (effect, effects) {
            if (!effect->keyed)
                continue;
            const size_t *i = slice_size_map_get(self->mutations, effect->target);
            if (i) {
                // Copy on write, as Arc::make_mut does: a scope that shares the map keeps its keys.
                ct->send_keys = BOX(size_types_ty_map_clone(*ct->send_keys));
                size_types_ty_map_put(ct->send_keys, *i, (struct types_ty){.kind = TYPES_TY_UNKNOWN});
            }
        }
    }
}

// actions.rs:51-65
struct actions_names actions_names_new(const struct ast_component *c) {
    struct actions_names names = {.c = c};
    for (size_t i = 0; i < c->states.count; i++)
        actions_first_index(&names.states, c->states.at[i].name, i);
    for (size_t i = 0; i < c->mutations.count; i++)
        actions_first_index(&names.mutations, c->mutations.at[i].name, i);
    for (size_t i = 0; i < c->actions.count; i++)
        actions_first_index(&names.actions, c->actions.at[i].name, i);
    return names;
}

// actions.rs:70-114
struct size_list actions_check_body(const struct ast_action *action, const struct types_scope *scope,
                                    const struct actions_names *names, struct component_types *ct,
                                    const struct types_shapes *shapes, const struct calls_bindings *bindings,
                                    struct sink_sink *sink) {
    struct actions_cx cx = {
        .c = names->c,
        .names = names,
        .ct = ct,
        .shapes = shapes,
        .sink = sink,
        .lifted = slice_contains(action->name, TEXT("#")),
        .bindings = bindings,
    };
    struct stmt_expr_ref_expr_ref_triple_option result = {};
    if (shapes->route_slot.some)
        result = routes_result_call(action->body, shapes->route_slot.value);
    if (result.some) {
        struct stmt assignment = result.value.first;
        const struct expr *value = result.value.second;
        const struct expr *path = result.value.third;
        if (!path) {
            const struct types_ty *want = syntax_span_types_ty_map_get(shapes->route_returns, action->span);
            if (want) {
                struct types_ty have = {};
                struct type_error refusal;
                if (!inference_infer(value, scope, shapes, &have, &refusal))
                    sink_sink_push(cx.sink, refusal);
                else if (!enums_accepts_expr(want, value, &have, scope, shapes))
                    sink_sink_push(
                        cx.sink,
                        type_error_new(
                            TEXT("route-result"),
                            format("The result has type `{}`. Return `{}` to match the receiving action.",
                                   types_ty_text(&have), types_ty_text(want)),
                            expr_span(value)));
            }
        }
        actions_cx_block(&cx, (struct stmt_list){&assignment, 1, 1}, scope, &(struct lets){});
    } else {
        actions_cx_block(&cx, action->body, scope, &(struct lets){});
    }
    return cx.written;
}

// actions.rs:128-166
void actions_cx_block(struct actions_cx *self, struct stmt_list stmts, const struct types_scope *scope,
                      const struct lets *outer) {
    struct types_scope inner = types_scope_clone(scope);
    struct lets lets = lets_clone(outer);
    struct slice_syntax_span_pair_list here = {};
    for (uint32_t i = 0; i < stmts.count; i++) {
        const struct stmt *stmt = &stmts.at[i];
        lets.later = slice_syntax_span_pair_list_clone(outer->later);
        for (uint32_t j = i + 1; j < stmts.count; j++)
            if (stmts.at[j].kind == STMT_LET)
                PUSH(&lets.later, {stmts.at[j].let.name, stmts.at[j].let.span});
        struct type_error_option early = actions_read_too_early(stmt, &inner, &lets);
        if (early.some) {
            sink_sink_push(self->sink, early.value);
            continue;
        }
        struct type_error_option value_call = calls_called_for_value(stmt, &inner, self->shapes);
        if (value_call.some) {
            sink_sink_push(self->sink, value_call.value);
            continue;
        }
        if (stmt->kind == STMT_LET) {
            struct unit_type_error_result declared = {};
            declared.ok =
                actions_cx_declare(self, stmt->let.name, stmt->let.span, here, &inner, &declared.error);
            sink_sink_keep_unit(self->sink, declared);
            struct types_ty_type_error_result inferred = {};
            inferred.ok =
                inference_infer(&stmt->let.expr, &inner, self->shapes, &inferred.value, &inferred.error);
            struct types_ty ty = sink_sink_keep(self->sink, inferred);
            // A refused `let` still binds, so what reads it is not refused again as an unknown name.
            struct slice_ref_types_ty_triple binding = {stmt->let.name, {.kind = REF_LOCAL, .local = 0}, ty};
            types_scope_push(&inner, LIST_OF(struct slice_ref_types_ty_triple_list, binding));
            PUSH(&here, {stmt->let.name, stmt->let.span});
            PUSH(&lets.bound, {stmt->let.name, stmt->let.span});
            continue;
        }
        struct unit_type_error_result checked = {};
        checked.ok = actions_cx_stmt(self, stmt, &inner, &lets, &checked.error);
        sink_sink_keep_unit(self->sink, checked);
        if (stmt->kind == STMT_COMMAND && types_shapes_named_origin_add(self->shapes, stmt->command.span))
            types_scope_push_write_id(&inner, stmt->command.span, 0);
    }
}

// actions.rs:169-209
bool actions_cx_declare(const struct actions_cx *self, struct slice name, struct syntax_span span,
                        struct slice_syntax_span_pair_list here, const struct types_scope *scope,
                        struct type_error *error) {
    EACH (p, here)
        if (slice_equal(p->first, name))
            return sink_err(
                TEXT("type-let-duplicate"),
                format("`{}` is already declared by the `let` on line {}: a block declares a local once; "
                       "give this value its own name",
                       name, p->second.line),
                span, error);
    if (self->lifted)
        return true;
    struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, name);
    if (!found.some)
        return true;
    struct slice what = {};
    switch (found.value.first.kind) {
    case REF_SLOT:
        what = TEXT("a state");
        break;
    case REF_DERIVE:
        what = TEXT("a derive");
        break;
    case REF_RESOURCE:
        what = TEXT("a resource");
        break;
    case REF_MUTATION:
        what = TEXT("a mutation");
        break;
    case REF_ACTION:
        what = TEXT("an action");
        break;
    case REF_PROP:
        what = TEXT("a prop");
        break;
    case REF_PARAM:
        what = TEXT("a parameter");
        break;
    case REF_ITEM:
    case REF_INDEX:
    case REF_BOUND:
    case REF_LOCAL:
        what = TEXT("a local");
        break;
    }
    return sink_err(
        TEXT("type-let-shadow"),
        format("`{}` is already {} here: a `let` never shadows a name in scope; give the local its own name",
               name, what),
        span, error);
}

// actions.rs:211-253
struct slice_syntax_span_pair actions_cx_write_shadow(const struct actions_cx *self, struct slice name,
                                                      struct syntax_span action, struct ref binding,
                                                      const struct lets *lets) {
    const struct ast_component *c = self->c;
    struct slice kind = TEXT("local");
    const struct syntax_span *at = nullptr;
    switch (binding.kind) {
    case REF_SLOT:
        kind = TEXT("state");
        at = binding.slot < c->states.count ? &c->states.at[binding.slot].span : nullptr;
        break;
    case REF_DERIVE:
        kind = TEXT("derive");
        at = binding.derive < c->derives.count ? &c->derives.at[binding.derive].span : nullptr;
        break;
    case REF_RESOURCE:
        kind = TEXT("resource");
        at = binding.resource < c->resources.count ? &c->resources.at[binding.resource].span : nullptr;
        break;
    case REF_MUTATION:
        kind = TEXT("mutation");
        at = binding.mutation < c->mutations.count ? &c->mutations.at[binding.mutation].span : nullptr;
        break;
    case REF_ACTION:
        kind = TEXT("action");
        at = binding.action < c->actions.count ? &c->actions.at[binding.action].span : nullptr;
        break;
    case REF_PROP:
        kind = TEXT("prop");
        if (binding.prop < c->props.count)
            at = &c->props.at[binding.prop].span;
        else if (binding.prop - c->props.count < c->injects.count)
            at = &c->injects.at[binding.prop - c->props.count].span;
        break;
    case REF_PARAM:
        kind = TEXT("parameter");
        at = actions_param_span(c, action, binding.param);
        break;
    case REF_ITEM:
    case REF_INDEX:
    case REF_BOUND:
    case REF_LOCAL:
        at = actions_latest_binding(lets->patterns, name, actions_latest_binding(lets->bound, name, nullptr));
        break;
    }
    struct syntax_span span = at ? *at : action;
    const struct syntax_span *named = syntax_span_syntax_span_map_get(self->shapes->collections->names, span);
    return (struct slice_syntax_span_pair){kind, named ? *named : span};
}
