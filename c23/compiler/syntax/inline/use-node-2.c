// contract/syntax/src/inline/use_node.rs
#include "../syntax.h"

static struct expr use_node_ident(struct slice name, struct syntax_span span) {
    return (struct expr){EXPR_IDENT, .ident = {name, span}};
}

// `entry.id`, the visit id of a route entry.
static struct expr use_node_visit_id(struct slice entry, struct syntax_span span) {
    return (struct expr){EXPR_MEMBER, .member = {BOX(use_node_ident(entry, span)), TEXT("id"), span}};
}

static bool use_node_has_arg(struct ast_attr_list args, struct slice name) {
    EACH (a, args)
        if (slice_equal(a->name, name))
            return true;
    return false;
}

static bool use_node_has_gate(const struct ctx *ctx, enum gate_kind kind) {
    EACH (g, ctx->gates)
        if (g->kind == kind)
            return true;
    return false;
}

static bool use_node_has_data(const struct ast_component *c) {
    EACH (r, c->resources)
        if (!inline_reads_device(r))
            return true;
    return false;
}

static bool use_node_mutates(const struct ast_component *c, struct slice name) {
    EACH (m, c->mutations)
        if (slice_equal(m->name, name))
            return true;
    return false;
}

static bool use_node_declares_fn(const struct ast_file *file, struct slice name) {
    EACH (f, file->fns)
        if (slice_equal(f->name, name))
            return true;
    return false;
}

static bool use_node_names_action(const struct ast_component *c, struct slice name) {
    EACH (a, c->actions)
        if (inline_names_action(a->body, name))
            return true;
    return false;
}

static bool use_node_continues(const struct ast_component *c) {
    EACH (a, c->actions)
        if (inline_continues(a->body))
            return true;
    return false;
}

static void use_node_bind_input(void *context, struct slice name, struct expr value) {
    slice_expr_map_put(context, name, value);
}

// The derives of `c`, each with its expression substituted in `map`. In a view, a derive that
// reads the shared props gets them placed once (`share_props`), and the props its placed reads
// load are charged.
static struct ast_binding_ref_expr_pair_list use_node_resolve(
    const struct ast_binding_ref_expr_pair_list *derives, const struct ast_component *c,
    struct slice_expr_map map, bool view, struct slice_set value_names, const struct resources *lifted,
    struct slice_set records, struct slice_set shared, struct slice_set *charged) {
    struct subst_expr base = subst_expr_with_resources(
        subst_expr_with_value_only(subst_expr_new(map, records), value_names), lifted);
    struct ast_binding_ref_expr_pair_list out = {};
    EACH (d, *derives) {
        struct expr bound = {};
        bool placed = false;
        if (view && derives_expr_mentions_free(&d->second, shared)) {
            struct syntax_error ignored = {};
            placed = derives_share_props(&d->second, shared, c->name, &bound, &ignored);
        }
        if (placed)
            EACH (item, shared)
                if (derives_callback_loads(&bound, *item))
                    slice_set_add(charged, *item);
        struct expr resolved = subst_expr_expr(placed ? &bound : &d->second, &base);
        PUSH(&out, ((struct ast_binding_ref_expr_pair){d->first, resolved}));
    }
    return out;
}

// use_node.rs:375-1102
struct use_node_prepared_option use_node_prepare_use(const struct ast_node *node, struct subst_expr *subst,
                                                     struct ctx *ctx) {
    if (node->kind != AST_NODE_USE)
        UNREACHABLE("prepare_use only receives uses");
    struct slice name = node->use.name;
    const struct ast_attr_list args = node->use.args;
    const struct ast_node_list children = node->use.children;
    const struct syntax_span span = node->use.span;
    const struct ast_file *file = ctx->file;
    bool unknown = ctx->copied;
    ctx->copied = false;
    if (ctx->depth > 32) {
        ctx_refuse(ctx, TEXT("syntax-inline-depth"),
                   format("component `{}` nests too deeply (a cycle?)", name), span);
        return (struct use_node_prepared_option){};
    }
    size_t *found = slice_size_map_get(ctx->component_index, name);
    if (!found) {
        ctx_refuse(ctx, TEXT("syntax-unknown-component"), ast_file_unknown_component_message(file, name),
                   span);
        return (struct use_node_prepared_option){};
    }
    size_t index = *found;
    const struct ast_component *c = &file->components.at[index];
    if (c->exposes.count) {
        struct slice_list taken = {};
        EACH (b, c->exposes) {
            const struct provided *p = nullptr;
            EACH_BACK (q, ctx->provides)
                if (slice_equal(q->name, b->name)) {
                    p = q;
                    break;
                }
            if (p && !(p->origin.kind == USE_NODE_ORIGIN_SLOT && p->origin.slot == index)
                && p->origin.kind != USE_NODE_ORIGIN_FALLBACK)
                PUSH(&taken, format("`{}`", b->name));
        }
        if (taken.count)
            ctx_refuse(
                ctx, TEXT("syntax-slot-name-taken"),
                format("`{}` exposes {} already supplied here. Rename the slot bindings and their matching "
                       "injects.",
                       ast_component_declared_name(c), slice_join(taken, TEXT(", "))),
                span);
    }
    // A use of a component already being inlined above it never ends; with
    // two such uses, expansion doubled for 32 levels before the depth bound.
    for (size_t at = 0; at < ctx->path.count; at++)
        if (slice_equal(ctx->path.at[at], name)) {
            refusals_refuse_recursion(ctx, name, at, span);
            return (struct use_node_prepared_option){};
        }
    // Renaming walks the child's authored tree while the caller's inline
    // frames remain live. Refuse an over-deep expansion before that walk.
    struct bool_option rename_check =
        use_node_needs_rename(c->view, file, ctx->component_index, ctx->discarded_slots, ctx->site_depth);
    if (!rename_check.some) {
        ctx_refuse(ctx, TEXT("syntax-inline-depth"), TEXT("inlined views nest more than 256 sites deep"),
                   span);
        return (struct use_node_prepared_option){};
    }
    bool rename = rename_check.value;
    struct slice_expr_map child_subst = use_node_data_reads(c, span, ctx);
    struct slice_set value_names = use_node_value_names(c);
    EACH (e, child_subst)
        slice_set_add(&value_names, e->key);
    struct slice_expr_map_option action_data = {};
    if (c->actions.count)
        action_data = (struct slice_expr_map_option){true, slice_expr_map_clone(child_subst)};
    bool missing_prop = false;
    EACH (p, c->props)
        if (!use_node_has_arg(args, p->name) && !ast_file_prop_default(file, c->name, p->name)) {
            missing_prop = true;
            break;
        }
    if (missing_prop)
        refusals_refuse_missing_props(c, args, span, ctx);
    bool typed_props = ctx->mode.kind == ARMS_EXPANSION_TYPED;
    EACH (p, c->props) {
        struct expr_option supplied = {};
        EACH (a, args)
            if (slice_equal(a->name, p->name)) {
                supplied = (struct expr_option){true, subst_expr_expr(&a->value, subst)};
                break;
            }
        if (!supplied.some)
            supplied = use_node_omitted_noop(c, p, file, subst);
        bool typed = typed_props || (supplied.some && inline_untyped_leaf(&supplied.value))
                     || (p->ty.some && type_expr_contains_enum(&p->ty.value));
        struct expr_option input = use_node_input_value(ctx, c, p, supplied, typed);
        struct expr value = input.some ? input.value : inline_absent(span);
        slice_expr_map_put(&child_subst, p->name, value);
    }
    use_node_bind_injects(c, span, ctx, typed_props, use_node_bind_input, &child_subst);
    // The child's own `state`, `derive`, and `action` (LLP 1017 P4c):
    // renamed apart with this use's number and lifted into the
    // root — a derive as an expression substituted at each read.
    *ctx->counter += 1;
    uint32_t n = *ctx->counter;
    struct inline_owner owner = {INLINE_OWNER_INSTANCE};
    if (ctx->arms.count)
        owner = ctx->arms.at[ctx->arms.count - 1];
    uint32_t instance = ctx->instances.count;
    if (unknown)
        u32_set_add(&ctx->bodies, instance);
    PUSH(&ctx->instances, ((struct instance){name,
                                             {true, ctx->instance},
                                             span,
                                             ctx->capture_callers ? (struct syntax_span_option){true, span}
                                                                  : (struct syntax_span_option){}}));
    struct syntax_ast_param_ref_list prop_refs = {};
    EACH (p, c->props)
        PUSH(&prop_refs, p);
    EACH (p, c->injects)
        PUSH(&prop_refs, p);
    for (uint32_t i = 0; i < prop_refs.count; i++) {
        const struct syntax_ast_param *prop = prop_refs.at[i];
        if (prop->ty.some && inline_is_action(&prop->ty.value))
            continue;
        const struct expr *expr = slice_expr_map_get(child_subst, prop->name);
        // An annotated name or `none` still needs no shared computation.
        bool share;
        if (expr->kind == EXPR_TYPED && !ast_file_prop_default(file, c->name, prop->name))
            share = true;
        else
            share = shared_reads_computed(expr);
        if (share)
            PUSH(&ctx->thunks, ((struct thunk){format("@argument:{}#{}", prop->name, n), expr_clone(expr),
                                               owner, instance, prop->span}));
    }
    struct slice_slice_map names = {};
    EACH (st, c->states)
        slice_slice_map_put(&names, st->name, inline_lifted(st->name, n));
    EACH (a, c->actions)
        slice_slice_map_put(&names, a->name, inline_lifted(a->name, n));
    EACH (st, c->states)
        slice_expr_map_put(&child_subst, st->name,
                           use_node_ident(*slice_slice_map_get(names, st->name), span));
    // Its device facts read the root's one resource for them.
    EACH (r, c->resources)
        if (inline_reads_device(r))
            slice_expr_map_put(&child_subst, r->name, use_node_ident(inline_hoisted(c->name, r->name), span));
    // Closure-convert child props/injects into hidden action
    // parameters. A handler evaluates these curried arguments
    // at its exact node site, so intervening `if`/`match`
    // frames and arbitrarily nested rows cannot change what the
    // lifted action reads.
    struct syntax_ast_param_expr_slice_triple_list captures = {};
    uint32_t position = 0;
    for (uint32_t i = 0; i < prop_refs.count; i++) {
        const struct syntax_ast_param *prop = prop_refs.at[i];
        if (prop->ty.some && inline_is_action(&prop->ty.value))
            continue;
        struct syntax_ast_param param = {format("@capture:{}:{}", n, position),
                                         type_expr_option_clone(prop->ty), prop->span};
        position++;
        PUSH(&captures, ((struct syntax_ast_param_expr_slice_triple){
                            param, expr_clone(slice_expr_map_get(child_subst, prop->name)), prop->name}));
    }
    // An action prop or injected action an action calls (LLP
    // 1089 D7): the action it names and the arguments it was
    // curried with, captured as the props above are (they are
    // the parent's), and where it was bound.
    struct slice_slice_expr_list_syntax_span_triple_map called = {};
    for (uint32_t pi = 0; pi < prop_refs.count; pi++) {
        const struct syntax_ast_param *prop = prop_refs.at[pi];
        bool is_action = prop->ty.some && inline_is_callback(&prop->ty.value, file->shapes);
        bool used =
            is_action && !slice_list_has(HOST_COMMANDS, prop->name) && use_node_names_action(c, prop->name);
        struct expr *value = slice_expr_map_get(child_subst, prop->name);
        if (!value || !used)
            continue;
        struct slice target = {};
        struct expr_list curried = {};
        switch (value->kind) {
        case EXPR_IDENT:
            target = value->ident.name;
            break;
        case EXPR_CALL:
            target = value->call.name;
            curried = expr_list_clone(value->call.args);
            break;
        default:
            ctx_refuse(
                ctx, TEXT("syntax-call-target"),
                format(
                    "`{}` is called by an action, so it must name an action, as `{}=act` or `{}=act(args)` "
                    "does",
                    prop->name, prop->name, prop->name),
                expr_span(value));
            // Keep the call marked; an unknown command here would only
            // repeat this binding's refusal in the child's body.
            target = TEXT("?");
            break;
        }
        const struct ast_attr *binding = nullptr;
        EACH (a, args)
            if (slice_equal(a->name, prop->name)) {
                binding = a;
                break;
            }
        struct expr_list written = {};
        if (binding && binding->value.kind == EXPR_CALL)
            written = binding->value.call.args;
        // Substitution prepends the arguments the action prop's value carries.
        // Record only arguments written at this use whose span survived substitution.
        uint32_t inherited = curried.count > written.count ? curried.count - written.count : 0;
        struct expr_list held = {};
        for (uint32_t j = 0; j < curried.count; j++) {
            struct expr arg = curried.at[j];
            const struct expr *written_arg = nullptr;
            if (j >= inherited && j - inherited < written.count)
                written_arg = &written.at[j - inherited];
            struct slice hidden = format("@capture:{}:a{}:{}", n, pi, j);
            if (written_arg && syntax_span_equal(expr_span(written_arg), expr_span(&arg)))
                slice_expr_inline_owner_pair_map_put(
                    &ctx->curried_args, hidden, (struct expr_inline_owner_pair){expr_clone(&arg), owner});
            PUSH(&held, use_node_ident(hidden, prop->span));
            PUSH(&captures,
                 ((struct syntax_ast_param_expr_slice_triple){{hidden, {}, prop->span}, arg, TEXT("")}));
        }
        struct syntax_span called_span = binding ? binding->span : expr_span(value);
        slice_slice_expr_list_syntax_span_triple_map_put(
            &called, prop->name, (struct slice_expr_list_syntax_span_triple){target, held, called_span});
    }
    // Resolve derives in the child's own scope before substituting
    // parent expressions for props. That distinction is what
    // keeps a parent `a` passed through a prop from being mistaken
    // for the child's derive `a`.
    // A resolved derive reads no other derive by name, so every
    // one is substituted against the same props, states and actions.
    struct slice_set records = ctx->records;
    struct ast_binding_ref_expr_pair_list **cached =
        slice_ast_binding_ref_expr_pair_list_shared_map_get(ctx->resolved_derives_cache, c->name);
    struct ast_binding_ref_expr_pair_list *derives = cached ? *cached : nullptr;
    if (!derives) {
        struct ast_binding_ref_expr_pair_list resolved = {};
        struct syntax_error error = {};
        if (derives_resolved_derives(c, &resolved, &error)) {
            derives = NEW(struct ast_binding_ref_expr_pair_list);
            *derives = resolved;
            slice_ast_binding_ref_expr_pair_list_shared_map_put(&ctx->resolved_derives_cache, c->name,
                                                                derives);
        } else {
            PUSH(&ctx->errors, error);
            derives = NEW(struct ast_binding_ref_expr_pair_list);
            EACH (d, c->derives)
                PUSH(derives, ((struct ast_binding_ref_expr_pair){d, inline_absent(d->span)}));
        }
    }
    // Visit-owned resources declared on a declarative route component: lift
    // each non-device resource into a root `each` resource keyed by `@rv.id`
    // over the route's active visits, so concurrent visits own independent
    // request lifecycles and cross-entity `replace`/Back retire them cleanly.
    struct resources lifted_resources = {};
    struct slice_expr_pair_list action_bindings = {};
    const struct route_visit *visit = nullptr;
    const struct routes_decl *routes = nullptr;
    size_t route_index = 0;
    if (ctx->route_entry.some && ctx->route_entry.value.depth == ctx->gates.count && file->routes.some) {
        routes = &file->routes.value;
        for (size_t i = 0; i < routes->rows.count; i++)
            if (slice_equal(routes->rows.at[i].name, ctx->route_entry.value.route)) {
                visit = &ctx->route_entry.value;
                route_index = i;
                break;
            }
    }
    bool routed = visit != nullptr;
    if (visit && visit->parent_instance == ctx->instance && !use_node_declares_fn(file, TEXT("path")))
        routes_bind_child_paths(routes, route_index, visit->entry, n, &child_subst, &action_bindings,
                                &captures);
    // Every other request the child declares is its instance's own
    // (`owned`): read by its root name at this use.
    struct slice_slice_map owned = owned_names(c, n);
    if (routed)
        RETAIN(e, &owned, use_node_mutates(c, e->key));
    // A mutation's name is a send's target; a resource's is a `refresh`'s,
    // which an action parameter of the same name does not shadow.
    EACH (e, owned) {
        slice_expr_map_put(&child_subst, e->key, use_node_ident(e->value, span));
        if (use_node_mutates(c, e->key))
            slice_slice_map_put(&names, e->key, e->value);
        else
            slice_slice_map_put(&lifted_resources.names, e->key, e->value);
    }
    bool has_data = use_node_has_data(c);
    if (visit && has_data) {
        struct slice entry_var = visit->entry;
        struct expr visits_expr = visits_route_visits_expr(file, routes, visit->route, span);
        // Actual arguments have already passed through every enclosing
        // component. Evaluate them with the resource family's visit as the binder.
        struct slice_slice_map visit_row = {};
        slice_slice_map_put(&visit_row, entry_var, TEXT("@rv"));
        struct subst_slice visit_rename = subst_slice_values(visit_row, records);
        struct slice_expr_map visit_subst = {};
        EACH (e, child_subst)
            if (slice_set_has(value_names, e->key) || slice_starts(e->key, TEXT("./")))
                slice_expr_map_put(&visit_subst, e->key, subst_expr_slice(&e->value, &visit_rename));
        EACH (r, c->resources)
            if (!inline_reads_device(r))
                slice_expr_map_put(&visit_subst, r->name, use_node_ident(inline_lifted(r->name, n), r->span));
        EACH (d, *derives) {
            struct subst_expr vs =
                subst_expr_with_value_only(subst_expr_new(visit_subst, records), value_names);
            struct expr resolved = subst_expr_expr(&d->second, &vs);
            slice_expr_map_put(&visit_subst, d->first->name, resolved);
        }
        struct slice visit_capture = format("@capture:{}:visit", n);
        PUSH(&captures, ((struct syntax_ast_param_expr_slice_triple){
                            {visit_capture, {true, {TYPE_EXPR_NAMED, .named = {TEXT("number"), span}}}, span},
                            use_node_visit_id(entry_var, span),
                            TEXT("")}));
        EACH (r, c->resources) {
            if (inline_reads_device(r))
                continue;
            if (r->pages.some) {
                ctx_refuse(ctx, TEXT("syntax-resource-pages-for"),
                           TEXT("route screens and their subsections own one request per visit. Declare the "
                                "paginated resource in the root and pass its pages and actions as props"),
                           r->span);
                continue;
            }
            struct slice lifted_name = inline_lifted(r->name, n);
            struct subst_expr vs =
                subst_expr_with_value_only(subst_expr_new(visit_subst, records), value_names);
            struct expr_list r_args = {};
            EACH (a, r->args)
                PUSH(&r_args, subst_expr_expr(a, &vs));
            struct expr_option r_gate = {};
            if (r->gate.some)
                r_gate = (struct expr_option){true, subst_expr_expr(&r->gate.value, &vs)};
            if (r->keep || r->each.some) {
                ctx_refuse(
                    ctx, TEXT("syntax-child-request-place"),
                    format("route resource `{}` owns one request per visit: declare it without `keep` or a "
                           "second `for`",
                           r->name),
                    r->span);
                continue;
            }
            slice_inline_owner_slice_pair_map_put(&ctx->visits, lifted_name,
                                                  (struct inline_owner_slice_pair){owner, entry_var});
            PUSH(&ctx->extra_resources, ((struct resource_decl){
                                            .name = lifted_name,
                                            .source = r->source,
                                            .args = r_args,
                                            .identity = r->identity,
                                            .shape = type_expr_clone(&r->shape),
                                            .placeholder = {},
                                            .each = {true,
                                                     {TEXT("@rv"),
                                                      expr_clone(&visits_expr),
                                                      {true, use_node_visit_id(TEXT("@rv"), r->span)},
                                                      r->span}},
                                            .pages = {},
                                            .transient = r->transient,
                                            .keep = false,
                                            .gate = r_gate,
                                            .tests_idle = r->tests_idle,
                                            .span = r->span,
                                        }));
            struct expr fallback = visits_zero_expr_for_type(
                &r->shape, r->placeholder.some ? &r->placeholder.value : nullptr, file, r->span);
            struct expr view_lookup = visits_route_resource_lookup_expr(&visits_expr, lifted_name,
                                                                        use_node_visit_id(entry_var, r->span),
                                                                        expr_clone(&fallback), r->span);
            struct expr action_lookup = visits_route_resource_lookup_expr(
                &visits_expr, lifted_name, use_node_ident(visit_capture, r->span), fallback, r->span);
            PUSH(&ctx->thunks, ((struct thunk){format("@route_res:{}#{}", r->name, n),
                                               expr_clone(&view_lookup), owner, instance, r->span}));
            slice_slice_map_put(&lifted_resources.names, r->name, lifted_name);
            slice_expr_map_put(&child_subst, r->name, view_lookup);
            PUSH(&action_bindings, ((struct slice_expr_pair){r->name, action_lookup}));
        }
    } else {
        struct syntax_owned_row *row = ctx_request_row(ctx, c);
        if (row && has_data) {
            lifted_resources.row_operation = NEW(struct slice_option);
            EACH (r, c->resources) {
                if (inline_reads_device(r))
                    continue;
                struct expr fallback = visits_zero_expr_for_type(&r->shape, nullptr, file, r->span);
                struct expr answer =
                    syntax_owned_row_answer(row, *slice_slice_map_get(owned, r->name), fallback, r->span);
                slice_expr_map_put(&child_subst, r->name, expr_clone(&answer));
                PUSH(&captures,
                     ((struct syntax_ast_param_expr_slice_triple){
                         {format("@answer:{}:{}", n, r->name), {true, type_expr_clone(&r->shape)}, r->span},
                         answer,
                         r->name}));
            }
        }
    }
    struct slice_set shared = shared_reads_shared_props(c, child_subst, ctx);
    struct slice_set charged = {};
    EACH (item, shared)
        if (derives_may_spend_list_steps(slice_expr_map_get(child_subst, *item)))
            slice_set_add(&charged, *item);
    struct ast_action_list actions = {};
    if (action_data.some) {
        struct slice_expr_map scope = action_data.value;
        EACH (cap, captures)
            if (cap->third.length)
                slice_expr_map_put(&scope, cap->third, use_node_ident(cap->first.name, cap->first.span));
        EACH (st, c->states)
            slice_expr_map_put(&scope, st->name,
                               use_node_ident(*slice_slice_map_get(names, st->name), st->span));
        EACH (r, c->resources)
            if (inline_reads_device(r))
                slice_expr_map_put(&scope, r->name,
                                   use_node_ident(inline_hoisted(c->name, r->name), r->span));
        EACH (b, action_bindings)
            slice_expr_map_put(&scope, b->first, b->second);
        EACH (e, owned) {
            bool fresh;
            struct expr *place = slice_expr_map_entry(&scope, e->key, &fresh);
            if (fresh)
                *place = use_node_ident(e->value, span);
        }
        struct ast_binding_ref_expr_pair_list scope_derives = use_node_resolve(
            derives, c, scope, false, value_names, &lifted_resources, records, shared, &charged);
        EACH (d, scope_derives)
            slice_expr_map_put(&scope, d->first->name, d->second);
        struct subst_expr action_subst = subst_expr_into_calls(
            subst_expr_with_resources(subst_expr_with_value_only(subst_expr_new(scope, records), value_names),
                                      &lifted_resources),
            scope);
        struct slice_syntax_ast_param_ref_list_map held = {};
        // An action that names a sibling for later supplies its captures too.
        bool continues = use_node_continues(c);
        EACH (a, c->actions) {
            // A parameter hides a component name only in the caller.
            bool shadows = false;
            EACH (p, a->params)
                if (slice_expr_map_has(scope, p->name)) {
                    shadows = true;
                    break;
                }
            struct stmt_list body;
            if (shadows) {
                struct slice_expr_map local = slice_expr_map_clone(scope);
                EACH (p, a->params)
                    slice_expr_map_remove(&local, p->name, nullptr);
                struct subst_expr caller = subst_expr_into_calls(
                    subst_expr_with_resources(
                        subst_expr_with_value_only(subst_expr_new(local, records), value_names),
                        &lifted_resources),
                    scope);
                body = subst_stmts(a->body, &caller, names);
            } else {
                body = subst_stmts(a->body, &action_subst, names);
            }
            // Derives and sibling calls are expanded. Marking prop calls
            // exposes their curried arguments to the same scan.
            body = inline_call_marked(body, called);
            struct slice_set reads = {};
            if (captures.count) {
                derives_stmt_reads(body, &reads);
                if (continues)
                    EACH (cap, captures)
                        slice_set_add(&reads, cap->first.name);
            }
            struct syntax_ast_param_list params = {};
            struct expr_list call_args = {};
            struct syntax_ast_param_ref_list bindings = {};
            EACH (cap, captures) {
                if (slice_set_has(reads, cap->first.name)) {
                    PUSH(&params, syntax_ast_param_clone(&cap->first));
                    PUSH(&call_args, expr_clone(&cap->second));
                    PUSH(&bindings, &cap->first);
                } else if (!cap->first.ty.some) {
                    // A handler can still type a sibling's curried argument
                    // in its scope without passing it at dispatch.
                    bool fresh;
                    struct expr *place =
                        slice_expr_map_entry(&ctx->sibling_captures, cap->first.name, &fresh);
                    if (fresh)
                        *place = expr_clone(&cap->second);
                }
            }
            struct slice callee = *slice_slice_map_get(names, a->name);
            if (bindings.count)
                slice_syntax_ast_param_ref_list_map_put(&held, callee, bindings);
            slice_expr_map_put(&child_subst, a->name,
                               (struct expr){EXPR_CALL, .call = {callee, call_args, span}});
            EACH (p, a->params)
                PUSH(&params, syntax_ast_param_clone(p));
            PUSH(&actions, ((struct ast_action){callee, params, {}, body, a->span}));
        }
        if (held.count)
            EACH (action, actions)
                inline_bind_captures(&action->body, held);
    }
    struct ast_binding_ref_expr_pair_list child_derives = use_node_resolve(
        derives, c, child_subst, true, value_names, &lifted_resources, records, shared, &charged);
    EACH (d, child_derives) {
        PUSH(&ctx->thunks, ((struct thunk){inline_lifted(d->first->name, n), expr_clone(&d->second), owner,
                                           instance, d->first->span}));
        slice_expr_map_put(&child_subst, d->first->name, d->second);
    }
    // A keyed mount runs its tasks in the frame that owns this state.
    // Only lifted timers need slots that the root can reach.
    bool row_task = c->tasks.count > 0 && use_node_has_gate(ctx, GATE_ROW)
                    && !use_node_has_gate(ctx, GATE_LOCAL) && ast_component_supports_frame_tasks(c, true);
    if (row_task || (c->tasks.count > 0 && c->mutations.count > 0 && owned_keyed_mount(ctx))) {
        bool fresh;
        struct syntax_span *frame = slice_syntax_span_map_entry(&ctx->task_frames, c->name, &fresh);
        if (fresh)
            *frame = span;
    }
    bool lift_tasks = c->tasks.count > 0 && !row_task && !owned_keyed_mount(ctx);
    struct inline_owner state_owner = lift_tasks ? (struct inline_owner){INLINE_OWNER_INSTANCE} : owner;
    size_t mutations = ctx->extra_mutations.count;
    struct ast_action_list callbacks = {};
    if (owned.count) {
        struct ast_action_list_option lifted =
            owned_lift(c, n, owned, child_subst, value_names, span, routed, state_owner, ctx);
        if (!lifted.some)
            return (struct use_node_prepared_option){};
        callbacks = lifted.value;
        EACH (r, owned)
            slice_inline_owner_u32_pair_map_put(&ctx->requests, r->value,
                                                (struct inline_owner_u32_pair){owner, instance});
    }
    struct subst_expr child = subst_expr_with_resources(
        subst_expr_with_value_only(subst_expr_new(child_subst, records), value_names), &lifted_resources);
    if (lift_tasks) {
        struct ast_action_list_option wrappers = owned_lift_tasks(c, n, &child, span, routed, ctx);
        if (!wrappers.some) {
            // The actions that these mutations call are not lifted either.
            if (ctx->extra_mutations.count > mutations)
                ctx->extra_mutations.count = (uint32_t)mutations;
            return (struct use_node_prepared_option){};
        }
        EXTEND(&callbacks, wrappers.value);
    } else {
        EACH (t, c->tasks) {
            if (!t->gate.some && !t->key.some)
                continue;
            struct task task = task_clone(t);
            task.gate = t->gate.some ? (struct expr_option){true, subst_expr_expr(&t->gate.value, &child)}
                                     : (struct expr_option){};
            task.key = t->key.some ? (struct expr_option){true, subst_expr_expr(&t->key.value, &child)}
                                   : (struct expr_option){};
            task.timer.first = subst_expr_expr(&t->timer.first, &child);
            struct expr *timer_action = slice_expr_map_get(subst_expr_map(&child), t->timer.second);
            if (timer_action && timer_action->kind == EXPR_CALL)
                task.timer.second = timer_action->call.name;
            PUSH(&ctx->framed_tasks, task);
        }
    }
    EACH (a, callbacks)
        PUSH(&ctx->extra_actions, ((struct ast_action_u32_pair){*a, instance}));
    EACH (st, c->states) {
        struct expr expr = use_node_with_lets(subst_expr_expr(&st->expr, &child), ctx->lets);
        if (!inline_owner_equal(state_owner, owner))
            owned_refuse_framed_state(c, &expr, st, ctx);
        PUSH(&ctx->extra_states,
             ((struct ast_binding_inline_owner_u32_triple){
                 {*slice_slice_map_get(names, st->name), expr, st->span}, state_owner, instance}));
    }
    EACH (a, actions)
        PUSH(&ctx->extra_actions, ((struct ast_action_u32_pair){*a, instance}));
    if (children.count && !c->slot)
        ctx_refuse(ctx, TEXT("syntax-no-slot"), ast_component_no_slot_message(c),
                   ast_node_span(&children.at[0]));
    // The fill is the use site's: inlined in this scope, at each
    // `children` node (or named `@slot` placeholder) of the child's view.
    struct inline_fill *fill = nullptr;
    if (c->slot && !slice_set_has(ctx->discarded_slots, name)) {
        struct ast_node_list_slice_ast_node_list_map_pair split = use_node_split_slot_children(children);
        struct resources fill_resources = {};
        if (subst->resources && subst->resources->row_operation)
            fill_resources = resources_clone(subst->resources);
        struct provided_list exposes = {};
        EACH (b, c->exposes)
            PUSH(&exposes,
                 provided_new(b, &child, (struct use_node_origin){USE_NODE_ORIGIN_SLOT, .slot = index}));
        fill = BOX((struct inline_fill){
            .unknown = unknown,
            .local_ids = ast_node_has_local_id_calls(children) || (ctx->fill && ctx->fill->local_ids),
            .nodes = split.first,
            .named = split.second,
            .subst = slice_expr_map_clone(subst_expr_map(subst)),
            .resources = fill_resources,
            .value_only = slice_set_clone(subst->value_only),
            .provider_depth = ctx->provides.count,
            .exposes = exposes,
            .outer = ctx->fill,
            .instance = ctx->instance,
            .path = slice_list_clone(ctx->path),
        });
    }
    // Inlining can read the original view until the instance needs its own
    // binders, a pruned slot fill or a rewritten prop expression.
    struct ast_node_list view_nodes =
        rename ? rename_nodes(c->view, (struct slice_slice_map){}, n, ctx->discarded_slots) : c->view;
    struct syntax_error share_error = {};
    if (!shared_reads_share_instance_props(c, &view_nodes, charged, *derives, shared, ctx, &share_error)) {
        ctx_refuse(ctx, share_error.id, share_error.message, share_error.span);
        return (struct use_node_prepared_option){};
    }
    struct provided_list provides = {};
    EACH (b, c->provides)
        PUSH(&provides, provided_new(b, &child, (struct use_node_origin){USE_NODE_ORIGIN_VIEW}));
    return (struct use_node_prepared_option){
        true,
        {view_nodes, child_subst, lifted_resources, value_names, fill, instance, provides},
    };
}
