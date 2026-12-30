// contract/types/src/component.rs
#include "types.h"

// The result of a check that writes its type and error through pointers, as the sink keeps it.
static struct types_ty_type_error_result component_result(bool ok, struct types_ty ty,
                                                          struct type_error error) {
    if (ok)
        return (struct types_ty_type_error_result){.ok = true, .value = ty};
    return (struct types_ty_type_error_result){.ok = false, .error = error};
}

// A unit result from a check that writes its error only when it fails.
static struct unit_type_error_result component_unit(bool ok, struct type_error error) {
    if (ok)
        return (struct unit_type_error_result){.ok = true};
    return (struct unit_type_error_result){.ok = false, .error = error};
}

static struct types_ty component_unknown(void) {
    return (struct types_ty){.kind = TYPES_TY_UNKNOWN};
}

// `err(…)`: the refusal is recorded and the type is `?`.
static struct types_ty component_refused(struct sink_sink *sink, struct type_error error) {
    return sink_sink_keep(sink, component_result(false, (struct types_ty){}, error));
}

static struct types_ty component_resolved(struct sink_sink *sink, const struct types_shapes *shapes,
                                          const struct type_expr *t) {
    struct types_ty ty = {};
    struct type_error error = {};
    bool ok = types_shapes_resolve(shapes, t, &ty, &error);
    return sink_sink_keep(sink, component_result(ok, ty, error));
}

static struct types_ty component_resolved_value(struct sink_sink *sink, const struct types_shapes *shapes,
                                                const struct type_expr *t,
                                                struct slice (*holder)(void *context), void *context) {
    struct types_ty ty = {};
    struct type_error error = {};
    bool ok = types_shapes_resolve_value_with(shapes, t, holder, context, &ty, &error);
    return sink_sink_keep(sink, component_result(ok, ty, error));
}

static struct types_ty component_infer(struct sink_sink *sink, const struct expr *e,
                                       const struct types_scope *scope, const struct types_shapes *shapes) {
    struct types_ty ty = {};
    struct type_error error = {};
    bool ok = inference_infer(e, scope, shapes, &ty, &error);
    return sink_sink_keep(sink, component_result(ok, ty, error));
}

static struct types_ty component_source_argument(struct sink_sink *sink, const struct expr *arg, size_t index,
                                                 struct slice source, const struct types_scope *scope,
                                                 const struct types_shapes *shapes) {
    struct types_ty ty = {};
    struct type_error error = {};
    bool ok = types_source_argument(arg, index, source, scope, shapes, &ty, &error);
    return sink_sink_keep(sink, component_result(ok, ty, error));
}

static void component_keep_unit(struct sink_sink *sink, bool ok, struct type_error error) {
    sink_sink_keep_unit(sink, component_unit(ok, error));
}

static struct slice component_resource_text(void *context) {
    const struct resource_decl *r = context;
    return format("resource `{}`", r->name);
}

static struct slice component_mutation_text(void *context) {
    const struct mutation_decl *m = context;
    return format("mutation `{}`", m->name);
}

// The holder of an action parameter's type: it names the action, or the parameter by its position.
struct component_param_holder {
    const struct ast_action *action;
    const struct syntax_ast_param *param;
    size_t index;
};

static struct slice component_param_text(void *context) {
    const struct component_param_holder *h = context;
    if (ast_action_is_authored(h->action))
        return format("parameter `{}` of action `{}`", h->param->name, h->action->name);
    return format("parameter {} of `{}`", h->index + 1, calls_shown(h->action->name));
}

// A prop or inject: its declared type, or `?` once the missing type is refused.
static struct types_ty component_declared_type(struct sink_sink *sink, const struct types_shapes *shapes,
                                               const struct syntax_ast_param *p, struct slice kind,
                                               struct slice id) {
    if (p->ty.some)
        return component_resolved(sink, shapes, &p->ty.value);
    return component_refused(sink,
                             type_error_new(id, format("{} `{}` needs a type", kind, p->name), p->span));
}

// The props or injects of `c`, typed in order.
static void component_add_params(struct component_types *ct, const struct ast_component *c,
                                 struct syntax_ast_param_list params, const struct types_shapes *shapes,
                                 struct sink_sink *sink, struct slice kind, struct slice id) {
    EACH (p, params) {
        struct types_ty ty = component_declared_type(sink, shapes, p, kind, id);
        struct type_error_option hidden = component_hides_fn(c, p, &ty, kind, shapes);
        if (hidden.some)
            sink_sink_push(sink, hidden.value);
        PUSH(&ct->props, ty);
    }
}

// Records a declared name. A name declared before is refused, and the refusal names the latest
// earlier declaration, as a map insert would find it.
static void component_note_name(struct slice_syntax_span_map *seen, const struct ast_component *c,
                                struct slice name, struct syntax_span span, struct sink_sink *sink) {
    struct syntax_span *first = slice_syntax_span_map_get(*seen, name);
    if (first) {
        struct syntax_span previous = *first;
        sink_sink_push(
            sink, type_error_new(
                      TEXT("type-duplicate-name"),
                      format("`{}` is declared twice in `{}` (first on line {}): its props, injects, states, "
                             "derives, resources, mutations and actions share one set of names; rename one",
                             name, c->name, previous.line),
                      span));
    }
    slice_syntax_span_map_put(seen, name, span);
}

// Refuses each name that `c` declares twice, in the order the declarations are listed.
static void component_note_names(const struct ast_component *c, struct sink_sink *sink) {
    struct slice_syntax_span_map seen = {};
    EACH (p, c->props)
        component_note_name(&seen, c, p->name, p->span, sink);
    EACH (p, c->injects)
        component_note_name(&seen, c, p->name, p->span, sink);
    EACH (s, c->states)
        component_note_name(&seen, c, s->name, s->span, sink);
    EACH (d, c->derives)
        component_note_name(&seen, c, d->name, d->span, sink);
    EACH (r, c->resources)
        component_note_name(&seen, c, r->name, r->span, sink);
    EACH (m, c->mutations)
        component_note_name(&seen, c, m->name, m->span, sink);
    EACH (a, c->actions)
        component_note_name(&seen, c, a->name, a->span, sink);
}

// The inferred type of parameter `index` of action `ai`, or `?` when no use gave one.
static struct types_ty component_inferred_param(struct types_ty_list_list inferred, size_t ai, size_t index) {
    if (ai < inferred.count && index < inferred.at[ai].count)
        return types_ty_clone(&inferred.at[ai].at[index]);
    return component_unknown();
}

// A state's type while its slot is being initialized, given the scope of the earlier slots.
static struct types_ty component_state_or_unknown(const struct ast_binding *s,
                                                  const struct types_scope *scope,
                                                  const struct types_shapes *shapes) {
    struct types_ty ty = {};
    struct type_error error = {};
    if (component_state_type(s, scope, shapes, &ty, &error))
        return ty;
    return component_unknown();
}

// The type of state `i` of `c`. A root initializer that reads a name not yet available is refused, a
// child's waits for its use site, and any other is typed in the scope of the earlier slots.
static struct types_ty component_slot_type(const struct ast_component *c,
                                           const struct component_expansion *expansion, size_t i,
                                           const struct ast_binding *s, const struct types_scope *scope,
                                           const struct types_shapes *shapes,
                                           struct inline_owner_list_option owners, struct sink_sink *sink) {
    if (i == 0 && owners.some && shapes->routes.some)
        return (struct types_ty){.kind = TYPES_TY_RECORD, .record = TEXT("Router")};
    if (owners.some && i < owners.value.count && owners.value.at[i].kind != INLINE_OWNER_ROOT)
        return component_unknown();
    struct slice_syntax_span_pair_option split = {};
    if (expansion->file)
        split = calls_split_read(expansion->file, shapes, &s->expr);
    if (split.some) {
        sink_sink_push(sink,
                       type_error_new(TEXT("type-initializer-scope"),
                                      format("Root state initializers run before `{}` is available. Read it "
                                             "in the view or in a `derive` that no route guard uses.",
                                             split.value.first),
                                      split.value.second));
        return component_state_or_unknown(s, scope, shapes);
    }
    struct type_error_option refused = component_initializer_scope(c, i, scope, shapes);
    if (refused.some) {
        sink_sink_push(sink, refused.value);
        return component_unknown();
    }
    struct types_ty ty = {};
    struct type_error error = {};
    bool ok = component_state_type(s, scope, shapes, &ty, &error);
    return sink_sink_keep(sink, component_result(ok, ty, error));
}

// Whether `owners` gives some state an owner other than the root.
static bool component_owns_state(struct inline_owner_list_option owners) {
    if (!owners.some)
        return false;
    EACH (o, owners.value)
        if (o->kind != INLINE_OWNER_ROOT)
            return true;
    return false;
}

// Whether `c` has an action parameter without a type.
static bool component_has_untyped_param(const struct ast_component *c) {
    EACH (a, c->actions)
        EACH (p, a->params)
            if (!p->ty.some)
                return true;
    return false;
}

// The parameter types of the action `action` of component `component`, as the first non-root
// component with that name types them.
static struct types_ty_list_option component_declared_params(const struct ast_file *file,
                                                             const struct types *types,
                                                             struct slice component, struct slice action) {
    for (uint32_t i = 1; i < file->components.count && i < types->components.count; i++) {
        const struct ast_component *c = &file->components.at[i];
        const struct component_types *ct = &types->components.at[i];
        if (!slice_equal(c->name, component))
            continue;
        for (uint32_t j = 0; j < c->actions.count && j < ct->actions.count; j++) {
            if (slice_equal(c->actions.at[j].name, action))
                return (struct types_ty_list_option){true, ct->actions.at[j]};
        }
    }
    return (struct types_ty_list_option){};
}

// The parameter types of each action of the expanded root, in the order the expansion lists them.
static struct types_ty_list_option_list component_expanded_params(const struct expanded *expanded,
                                                                  const struct ast_file *file,
                                                                  const struct types *types) {
    struct types_ty_list_option_list params = {};
    struct instance_ref_slice_pair_list actions = expanded_component_actions(expanded);
    EACH (pair, actions) {
        struct types_ty_list_option found =
            component_declared_params(file, types, pair->first->component, calls_shown(pair->second));
        PUSH(&params, found);
    }
    return params;
}

// component.rs:29-64
struct component_expansion component_expansion_checked(const struct expanded *expanded,
                                                       const struct ast_file *file,
                                                       const struct types *types) {
    bool untyped = false;
    for (uint32_t i = 1; i < file->components.count && !untyped; i++)
        untyped = component_has_untyped_param(&file->components.at[i]);
    struct types_ty_list_option_list component_params = {};
    if (untyped)
        component_params = component_expanded_params(expanded, file, types);
    return (struct component_expansion){
        .owners = {true, expanded->owners},
        .file = file,
        .expanded = expanded,
        .component_params = component_params,
    };
}

// component.rs:180-191
struct component_types component_check_component(const struct ast_component *c, const struct types *types,
                                                 struct inline_owner_list_option owners,
                                                 struct sink_sink *sink) {
    struct component_expansion expansion = {.owners = owners};
    return component_check_component_expanded(c, types, &expansion, (struct types_ty_list_list){}, sink);
}

// component.rs:196-208
struct component_types component_check_component_with(const struct ast_component *c,
                                                      const struct types *types,
                                                      struct inline_owner_list_option owners,
                                                      struct types_ty_list_list inferred,
                                                      struct sink_sink *sink) {
    struct component_expansion expansion = {.owners = owners};
    return component_check_component_expanded(c, types, &expansion, inferred, sink);
}

// component.rs:210-218
size_t component_declaration_count(const struct ast_component *c) {
    return (size_t)c->props.count + c->injects.count + c->states.count + c->derives.count + c->resources.count
           + c->mutations.count + c->actions.count;
}

// The send keys of a component or scope, which are empty when absent.
static bool component_no_send_keys(const struct component_types *ct) {
    return !ct->send_keys || ct->send_keys->count == 0;
}

// A null map is the empty one, as the Rust default is an empty map.
static bool component_same_send_keys(const struct size_types_ty_map *a, const struct size_types_ty_map *b) {
    struct size_types_ty_map empty = {};
    return size_types_ty_map_equal(a ? *a : empty, b ? *b : empty);
}

static bool component_slots_complete(const struct component_types *ct) {
    EACH (slot, ct->slots)
        if (!types_ty_is_complete(slot))
            return false;
    return true;
}

// The state the settle loop needs: the component, its dependencies, names, handlers and owners.
struct component_settling {
    const struct ast_component *c;
    const struct dependencies *derives;
    const struct actions_names *names;
    const struct types *types;
    struct handlers *handlers;
    struct inline_owner_list_option owners;
};

// Derives, sends and writes settle one another (the probe repeats until no slot or key changes).
static void component_settle(const struct component_settling *s, struct component_types *ct,
                             struct sink_sink *sink) {
    size_t rounds = s->c->states.count + s->c->mutations.count + 2;
    for (size_t round = 0; round < rounds; round++) {
        dependencies_settle(s->derives, s->c, ct, s->types);
        if (component_no_send_keys(ct) && component_slots_complete(ct))
            break;
        struct bool_bool_pair changed = component_probe_writes(s->names, ct, s->types);
        if (!changed.first && !changed.second)
            break;
        if (changed.second) {
            mutations_bind_keys(s->c, ct, s->handlers);
            calls_refine(s->c, ct, s->types, s->handlers);
        }
        captures_revisit_initializers(s->c, ct, s->types, s->owners, sink);
    }
}

// Refuses a handler's arity error when it is a payload error, or when its action still has an untyped
// parameter.
static void component_refuse(struct size_type_error_pair_list miscounted, const struct component_types *ct,
                             struct sink_sink *sink) {
    EACH (m, miscounted) {
        bool incomplete = false;
        EACH (t, ct->actions.at[m->first])
            if (!types_ty_is_complete(t))
                incomplete = true;
        if (slice_is(m->second.id, "type-handler-payload") || incomplete)
            sink_sink_push(sink, m->second);
    }
}

// Whether a miscounted handler was given for action `ai`.
static bool component_miscounted_at(struct size_type_error_pair_list miscounted, size_t ai) {
    EACH (m, miscounted)
        if (m->first == ai)
            return true;
    return false;
}

static void component_infer_owned(struct sink_sink *sink, const struct ast_component *c,
                                  struct component_types *ct, const struct types *types,
                                  struct inline_owner_list_option owners) {
    struct type_error error = {};
    bool ok = checks_infer_owned_state_initializers(c, ct, types, owners, &error);
    component_keep_unit(sink, ok, error);
}

static void component_refine_view(struct sink_sink *sink, const struct ast_component *c,
                                  const struct types_scope *scope, struct handlers *handlers,
                                  struct component_types *ct, const struct types_shapes *shapes,
                                  struct size_type_error_pair_list *miscounted) {
    struct type_error error = {};
    bool ok = component_refine_params_from_view(c->view, scope, c, handlers, ct, shapes, miscounted, &error);
    component_keep_unit(sink, ok, error);
}

// The curried arguments a body call reads, each with the scope it is checked in. An argument whose
// owner has no scope is left out.
static struct slice_expr_ref_types_scope_ref_pair_map component_bound_curried(
    const struct slice_expr_inline_owner_pair_map *curried, const struct types_scope *binding_scope,
    struct u32_u8_pair_types_scope_map arms) {
    struct slice_expr_ref_types_scope_ref_pair_map bound = {};
    if (!curried)
        return bound;
    EACH (e, *curried) {
        const struct types_scope *scope = binding_scope;
        if (e->value.second.kind == INLINE_OWNER_ARM)
            scope = u32_u8_pair_types_scope_map_get(
                arms, (struct u32_u8_pair){e->value.second.arm.tag, e->value.second.arm.arm});
        if (scope)
            slice_expr_ref_types_scope_ref_pair_map_put(
                &bound, e->key, (struct expr_ref_types_scope_ref_pair){&e->value.first, scope});
    }
    return bound;
}

// Checks each action's body in turn, with the action's parameters in scope.
static void component_check_bodies(const struct ast_component *c, struct component_types *ct,
                                   const struct actions_names *names, struct types_scope *scope,
                                   const struct types_shapes *shapes, const struct calls_bindings *calls,
                                   struct sink_sink *sink) {
    for (uint32_t ai = 0; ai < c->actions.count; ai++) {
        const struct ast_action *a = &c->actions.at[ai];
        types_scope_enter_body(scope, a, ct->actions.at[ai]);
        properties_check_requires_list(a->requires, scope, shapes, sink);
        struct size_list written = actions_check_body(a, scope, names, ct, shapes, calls, sink);
        if (a->params.count)
            types_scope_pop(scope);
        types_scope_retype_written(scope, c, ct, written);
    }
    types_scope_leave_action(scope);
}

// The type of argument `j` of resource `r` once every write has typed the slots.
static struct types_ty component_resource_argument(struct sink_sink *sink, const struct resource_decl *r,
                                                   size_t j, const struct expr *arg,
                                                   const struct types_scope *arguments,
                                                   const struct types_shapes *shapes) {
    struct types_ty t = component_infer(sink, arg, arguments, shapes);
    struct types_ty_option declared = declared_argument(arg, j, r->source, &t, arguments, shapes);
    if (declared.some)
        t = declared.value;
    // What is still `?` here has no plan type: a source's parameter is not filled in by another site.
    if (t.kind != TYPES_TY_UNKNOWN && !types_ty_is_complete(&t))
        sink_sink_push(
            sink, type_error_new(
                      TEXT("type-cannot-infer"),
                      format("cannot infer the type of this argument to `{}`: it is `{}` after every write",
                             r->source, types_ty_text(&t)),
                      expr_span(arg)));
    return t;
}

// The seam's signature of resource `i` (LLP 1027 D2): its arguments against the final scope, unified
// with the sends' signatures, and its answer.
static void component_record_resource(struct sink_sink *sink, struct component_types *ct, size_t i,
                                      const struct ast_component *c, const struct types_scope *scope,
                                      const struct types_shapes *shapes,
                                      struct types_ty_list_list resource_args) {
    const struct resource_decl *r = &c->resources.at[i];
    struct types_ty result = each_answer(r, &ct->resources.at[i]);
    struct types_scope_option args = each_args_scope(r, scope, shapes).first;
    const struct types_scope *arguments = args.some ? &args.value : scope;
    const struct types_scope *gate = arguments;
    if (r->pages.some) {
        struct type_error error = {};
        bool ok = pages_check_next(&r->pages.value, &result, scope, shapes, &error);
        component_keep_unit(sink, ok, error);
        gate = scope;
    }
    struct type_error gate_error = {};
    bool gate_ok = each_gate(r, gate, shapes, &gate_error);
    component_keep_unit(sink, gate_ok, gate_error);
    struct types_ty_list params = {};
    for (uint32_t j = 0; j < r->args.count && j < resource_args.at[i].count; j++) {
        struct types_ty before = resource_args.at[i].at[j];
        if (before.kind == TYPES_TY_UNKNOWN)
            PUSH(&params, before);
        else if (j > 0 && slice_is(r->source, "exactGeometry"))
            PUSH(&params, types_ty_clone(&before));
        else
            PUSH(&params, component_resource_argument(sink, r, j, &r->args.at[j], arguments, shapes));
    }
    struct type_error error = {};
    bool ok = account_resource(r, &result, shapes, &error)
              && types_record_source(ct, r->source, params, result, r->span, &error);
    component_keep_unit(sink, ok, error);
}

// The value of a placeholder (`else source(args)`, LLP 1048.003 D6): a source call over values, or the
// shape's zero for `empty(…)` (LLP 1054.000.002 D2).
static void component_check_placeholder(struct sink_sink *sink, struct component_types *ct, size_t i,
                                        const struct resource_decl *r, const struct types_scope *scope,
                                        const struct types_shapes *shapes) {
    if (!r->placeholder.some)
        return;
    const struct placeholder *p = &r->placeholder.value;
    if (slice_equal(p->source, PLACEHOLDER_EMPTY)) {
        struct plan_value value = {};
        struct type_error_list errors = {};
        if (!placeholder_materialize(&ct->resources.at[i], p->args, shapes, r->name, p->span, &value,
                                     &errors)) {
            EACH (e, errors)
                sink_sink_push(sink, *e);
        }
        return;
    }
    // `else Row(title="…")`: a shape's call builds a record, and a placeholder is a source's.
    if (slice_set_has(shapes->declared, p->source)) {
        sink_sink_push(
            sink, type_error_new(TEXT("type-placeholder-shape"),
                                 format("`{}`'s placeholder calls the shape `{}`: write `else "
                                        "empty(field=…)`, the shape's zero with `field=constant` overrides",
                                        r->name, p->source),
                                 p->span));
        return;
    }
    struct slice_syntax_span_pair_option read = {};
    EACH (a, p->args) {
        read = captures_reads_state(a, scope);
        if (read.some)
            break;
    }
    if (read.some) {
        sink_sink_push(sink, type_error_new(TEXT("type-placeholder-reads"),
                                            format("`{}`'s placeholder reads `{}`: a placeholder's arguments "
                                                   "are values, answered once at build",
                                                   r->name, read.value.first),
                                            read.value.second));
        return;
    }
    struct types_scope values = types_scope_default();
    struct types_ty_list params = {};
    for (uint32_t k = 0; k < p->args.count; k++) {
        struct types_ty arg = component_source_argument(sink, &p->args.at[k], k, p->source, &values, shapes);
        PUSH(&params, arg);
    }
    struct types_ty result = each_answer(r, &ct->resources.at[i]);
    struct type_error error = {};
    bool ok = account_other(p->source, p->span, &error)
              && types_record_source(ct, p->source, params, result, p->span, &error);
    component_keep_unit(sink, ok, error);
}

// The seam and the placeholders of every resource of `c`.
static void component_check_resources(struct sink_sink *sink, const struct ast_component *c,
                                      struct component_types *ct, const struct types_scope *scope,
                                      const struct types_shapes *shapes,
                                      struct types_ty_list_list resource_args) {
    for (uint32_t i = 0; i < c->resources.count; i++)
        component_record_resource(sink, ct, i, c, scope, shapes, resource_args);
    for (uint32_t i = 0; i < c->resources.count; i++)
        component_check_placeholder(sink, ct, i, &c->resources.at[i], scope, shapes);
}

// component.rs:220-666
struct component_types component_check_component_expanded(const struct ast_component *c,
                                                          const struct types *types,
                                                          const struct component_expansion *expansion,
                                                          struct types_ty_list_list inferred,
                                                          struct sink_sink *sink) {
    struct inline_owner_list_option owners = expansion->owners;
    const struct types_shapes *shapes = &types->shapes;
    struct component_types ct = component_types_default();
    ct.name = c->name;
    // Duplicate names across all declarations.
    component_note_names(c, sink);
    component_add_params(&ct, c, c->props, shapes, sink, TEXT("prop"), TEXT("type-prop-untyped"));
    uses_check_binding_pair(c, &ct, sink);
    component_add_params(&ct, c, c->injects, shapes, sink, TEXT("inject"), TEXT("type-inject-untyped"));
    for (uint32_t i = 0; i < c->resources.count; i++) {
        const struct resource_decl *r = &c->resources.at[i];
        struct types_ty t =
            component_resolved_value(sink, shapes, &r->shape, component_resource_text, (void *)r);
        struct types_ty visible = each_visible(r, t);
        if (r->pages.some) {
            struct type_error error = {};
            bool ok = types_shapes_bounded(shapes, &visible, r->pages.value.span, &error);
            component_keep_unit(sink, ok, error);
        }
        PUSH(&ct.resources, visible);
    }
    for (uint32_t i = 0; i < c->mutations.count; i++) {
        const struct mutation_decl *m = &c->mutations.at[i];
        struct types_ty t =
            component_resolved_value(sink, shapes, &m->shape, component_mutation_text, (void *)m);
        // A mutation holds `option<T>` of its answer (LLP 1090 D2).
        struct types_ty option = {.kind = TYPES_TY_OPTION, .option = BOX(types_ty_clone(&t))};
        struct type_error error = {};
        bool ok = types_shapes_bounded(shapes, &option, type_expr_span(&m->shape), &error);
        component_keep_unit(sink, ok, error);
        PUSH(&ct.mutations, t);
        mutations_check(c, m, sink);
    }
    // Slots from initializers (may hold `?` inside an option).
    if (c->states.count) {
        struct types_scope scope = captures_state_scope(c, &ct);
        for (uint32_t i = 0; i < c->states.count; i++) {
            const struct ast_binding *s = &c->states.at[i];
            struct types_ty t = component_slot_type(c, expansion, i, s, &scope, shapes, owners, sink);
            // Duplicate declarations were refused above. Each initializer sees only earlier slots.
            types_scope_push_name(
                &scope, (struct slice_ref_types_ty_triple){s->name, (struct ref){.kind = REF_SLOT, .slot = i},
                                                           types_ty_clone(&t)});
            PUSH(&ct.slots, t);
        }
    }
    // Actions: parameters (declared or `?`), then refine slots from writes.
    for (uint32_t ai = 0; ai < c->actions.count; ai++) {
        const struct ast_action *a = &c->actions.at[ai];
        struct types_ty_list params = {};
        for (uint32_t pi = 0; pi < a->params.count; pi++) {
            const struct syntax_ast_param *p = &a->params.at[pi];
            struct types_ty ty;
            if (p->ty.some) {
                struct component_param_holder holder = {.action = a, .param = p, .index = params.count};
                ty = component_resolved_value(sink, shapes, &p->ty.value, component_param_text, &holder);
            } else {
                ty = component_inferred_param(inferred, ai, params.count);
            }
            PUSH(&params, ty);
        }
        PUSH(&ct.actions, params);
    }
    // Sends and assignments can type keys and empty state after a derive first reads them.
    ct.derives = (struct types_ty_list){};
    for (uint32_t i = 0; i < c->derives.count; i++)
        PUSH(&ct.derives, component_unknown());
    struct actions_names names = actions_names_new(c);
    actions_names_discover_keys(&names, &ct);
    // Seed row state before typing its readers. Check the initializers once their own
    // dependencies have settled (LLP 1088 D6). The result is not reported here.
    checks_infer_owned_state_initializers(c, &ct, types, owners, &(struct type_error){});
    struct dependencies derives = dependencies_new(c);
    struct handlers handlers = handlers_new(c, expansion->expanded);
    mutations_bind_replies(c, &ct, &handlers);
    struct component_settling settling = {.c = c,
                                          .derives = &derives,
                                          .names = &names,
                                          .types = types,
                                          .handlers = &handlers,
                                          .owners = owners};
    component_settle(&settling, &ct, sink);
    struct types_scope scope = types_component_scope(types, c, &ct);
    size_t after_derives = sink->errors.count;
    struct types_ty_list_list resource_args = {};
    for (uint32_t i = 0; i < c->resources.count; i++) {
        const struct resource_decl *r = &c->resources.at[i];
        struct types_scope_option_type_error_list_pair each = each_args_scope(r, &scope, shapes);
        EACH (e, each.second)
            sink_sink_push(sink, *e);
        const struct types_scope *arg_scope = each.first.some ? &each.first.value : &scope;
        struct types_ty_list args = {};
        for (uint32_t k = 0; k < r->args.count; k++) {
            struct types_ty arg =
                component_source_argument(sink, &r->args.at[k], k, r->source, arg_scope, shapes);
            PUSH(&args, arg);
        }
        PUSH(&resource_args, args);
    }
    bool has_owned_states = component_owns_state(owners);
    component_infer_owned(sink, c, &ct, types, owners);
    // Handler call sites give untyped parameters their types.
    // Row initializers have just resolved the lifted child slots. Curried
    // action-prop arguments must see those types too, not the earlier scope.
    if (has_owned_states)
        scope = types_component_scope(types, c, &ct);
    struct size_type_error_pair_list miscounted = {};
    // A handler supplied by a prop still needs its event checked.
    component_refine_view(sink, c, &scope, &handlers, &ct, shapes, &miscounted);
    if (c->actions.count || has_owned_states) {
        // A mutation runs its completion in the root scope, even when the
        // action takes no captures and needs no wrapper (LLP 1191).
        EACH (m, c->mutations) {
            struct slice_syntax_span_pair_ref_list continuations = mutation_decl_continuations(m);
            EACH (target, continuations) {
                size_t *ai = slice_size_map_get(handlers.actions, (*target)->first);
                if (ai)
                    handlers_refine_siblings(&handlers, *ai, c->actions.at[*ai].body, &scope, shapes, &ct);
            }
        }
        // Then the calls in action bodies (LLP 1089 D8), before any body is checked.
        calls_refine(c, &ct, types, &handlers);
        captures_share_captures(c, &ct);
        // A handler whose payload does not fit its action, which it left with
        // a parameter untyped: its arity refusal, at the handler, before any
        // body reads that parameter.
        component_refuse(miscounted, &ct, sink);
        // Handler parameters can type more writes. Settle those slots and their
        // derives before checking assignments or recording source signatures.
        component_settle(&settling, &ct, sink);
        // Those writes can type a `select`'s value, which types its handler, whose writes can
        // type the next one's.
        while (REPLACE(&handlers.late_select, false) && sink->errors.count == 0) {
            struct types_ty_list slots = types_ty_list_clone(ct.slots);
            scope = types_component_scope(types, c, &ct);
            uint32_t seen = miscounted.count;
            component_refine_view(sink, c, &scope, &handlers, &ct, shapes, &miscounted);
            component_refuse(SUBLIST(miscounted, seen, miscounted.count), &ct, sink);
            component_settle(&settling, &ct, sink);
            if (types_ty_list_equal(ct.slots, slots))
                break;
        }
        if (has_owned_states && !component_same_send_keys(scope.send_keys, ct.send_keys))
            component_infer_owned(sink, c, &ct, types, owners);
        mutations_check_handlers(c, &ct, &handlers, sink);
        scope = types_component_scope(types, c, &ct);
        const struct slice_expr_inline_owner_pair_map *curried = nullptr;
        if (expansion->expanded && expansion->expanded->curried_args.count)
            curried = &expansion->expanded->curried_args;
        struct types_scope binding_scope = {};
        struct inline_owner_list binding_owners = {};
        if (curried) {
            binding_scope = types_scope_clone(&scope);
            EACH (e, *curried)
                PUSH(&binding_owners, e->value.second);
        }
        struct u32_u8_pair_types_scope_map binding_arms = checks_owned_scopes(c, &ct, types, binding_owners);
        struct calls_bindings calls = {
            .curried = component_bound_curried(curried, curried ? &binding_scope : nullptr, binding_arms),
            .component_params = expansion->component_params,
        };
        component_check_bodies(c, &ct, &names, &scope, shapes, &calls, sink);
    }
    // Keep derive causes before errors from resources and actions that read them.
    struct type_error_list later_errors = {};
    for (uint32_t i = after_derives; i < sink->errors.count; i++)
        PUSH(&later_errors, sink->errors.at[i]);
    sink->errors.count = (uint32_t)after_derives;
    dependencies_check(&derives, c, &ct, &scope, types, sink);
    EACH (e, later_errors)
        sink_sink_push(sink, *e);
    // The seam's signatures (LLP 1027 D2): every resource's arguments against
    // the final scope, unified with the sends' (recorded as their bodies were
    // checked). One source, one signature.
    if (c->resources.count)
        component_check_resources(sink, c, &ct, &scope, shapes, resource_args);
    // A slot or parameter left `?` by a refusal above is not news.
    bool failed = sink->errors.count != 0;
    for (uint32_t i = 0; i < c->states.count; i++) {
        const struct ast_binding *s = &c->states.at[i];
        if (!types_ty_is_complete(&ct.slots.at[i]) && !(failed && ct.slots.at[i].kind == TYPES_TY_UNKNOWN))
            sink_sink_push(
                sink, type_error_new(
                          TEXT("type-cannot-infer"),
                          format("cannot infer the type of `{}`: nothing writes a value into it", s->name),
                          s->span));
    }
    struct slice_list said = {};
    for (uint32_t ai = 0; ai < c->actions.count; ai++) {
        const struct ast_action *a = &c->actions.at[ai];
        // Said at its handler, above, or at what leaves a `bind`'s `select` untyped, below.
        if (component_miscounted_at(miscounted, ai) || component_is_bind_setter(a->name))
            continue;
        for (uint32_t i = 0; i < a->params.count; i++) {
            const struct syntax_ast_param *p = &a->params.at[i];
            const struct types_ty *t = &ct.actions.at[ai].at[i];
            if (types_ty_is_complete(t) || (failed && t->kind == TYPES_TY_UNKNOWN)
                || slice_list_has(said, p->name))
                continue;
            if (slice_starts(p->name, TYPES_CALLS_CAPTURE)) {
                // Hidden: what an action prop was curried with (LLP 1089
                // D7), said once, at that prop's binding.
                PUSH(&said, p->name);
                sink_sink_push(sink, captures_untyped_capture(c, p->name, p->span));
                continue;
            }
            sink_sink_push(sink, type_error_new(TEXT("type-cannot-infer"),
                                                format("cannot infer the type of parameter `{}`; write `{}: "
                                                       "<type>` or call the action from a handler",
                                                       p->name, p->name),
                                                p->span));
        }
    }
    // A child's `provide` section and the view type. The expanded root's
    // section is checked with its uses (`check_root`), after expansion,
    // to preserve action invocation diagnostics (LLP 1006 §3).
    if (!owners.some) {
        struct ast_binding_ref_list bindings = ast_component_provider_bindings(c);
        EACH (b, bindings)
            component_infer(sink, &(*b)->expr, &scope, shapes);
    }
    checks_check_view(c->view, &scope, shapes, sink);
    tasks_check_tasks(c, &scope, shapes, sink);
    sequences_check(c, owners.some, &scope, shapes, sink);
    properties_check_component_properties(c, &ct, &scope, shapes, sink);
    return ct;
}
