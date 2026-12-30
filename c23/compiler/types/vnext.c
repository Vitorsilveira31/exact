// contract/types/src/vnext.rs
#include "types.h"

static void vnext_check_typed_action_props(const struct ast_file *file, const struct types *types,
                                           const struct expanded *expanded, struct sink_sink *sink);

// The rows of the app's routes, when it declares them.
static struct route_decl_list file_route_rows(const struct ast_file *file) {
    return file->routes.some ? file->routes.value.rows : (struct route_decl_list){};
}

static struct u32_u32_pair span_line(struct syntax_span span) {
    return (struct u32_u32_pair){span.source_id, span.line};
}

static bool line_in(struct u32_u32_pair_list lines, struct u32_u32_pair line) {
    EACH (x, lines)
        if (x->first == line.first && x->second == line.second)
            return true;
    return false;
}

// A prop written as `action(T...)` or `action()`.
static bool typed_action_prop(const struct syntax_ast_param *p) {
    return p->ty.some && p->ty.value.kind == TYPE_EXPR_ACTION && p->ty.value.action.params.some;
}

static bool file_has_typed_action_prop(const struct ast_file *file) {
    EACH (c, file->components)
        EACH (p, c->props)
            if (typed_action_prop(p))
                return true;
    return false;
}

// vnext.rs:14-20
struct u32_slice_pair *vnext_media_viewport(const struct ast_file *file) {
    struct size_resource_decl_ref_pair_option viewport = ast_file_media_viewport(file);
    if (!viewport.some || viewport.value.second->shape.kind != TYPE_EXPR_NAMED)
        return nullptr;
    return BOX(
        (struct u32_slice_pair){(uint32_t)viewport.value.first, viewport.value.second->shape.named.name});
}

// Resolve `action(T1, T2, ...)` or `action()` into `Ty::Action(Some(Vec<Ty>))`.
// vnext.rs:24-30
bool types_shapes_resolve_action_ty(const struct types_shapes *self, struct type_expr_list params,
                                    struct types_ty *out, struct type_error *error) {
    struct types_ty_list resolved = {};
    EACH (p, params) {
        struct types_ty ty = {};
        TRY(types_shapes_resolve(self, p, &ty, error));
        PUSH(&resolved, ty);
    }
    *out = (struct types_ty){.kind = TYPES_TY_ACTION, .action = {.some = true, .value = resolved}};
    return true;
}

// Children are views over their props, checked standalone before the root inlines them, so an
// error in a child is reported in its own terms.
// vnext.rs:35-76
void vnext_check_children(const struct ast_file *file, struct types *types, struct sink_sink *sink) {
    for (uint32_t i = 1; i < file->components.count; i++) {
        const struct ast_component *c = &file->components.at[i];
        bool is_route_comp = slice_set_has(types->shapes.route_components, c->name);
        // A host's source has one answer for the app; a row per use would
        // ask it once for each instance.
        // A device fact's value is the same for every instance, gated or
        // not; a gated one's request row is its instance's own.
        const struct resource_decl *host = nullptr;
        EACH (r, c->resources)
            if (!inline_device_fact(r) && sources_host_owned_source(r->source)) {
                host = r;
                break;
            }
        if (host && !is_route_comp) {
            struct slice root = ast_component_declared_name(&file->components.at[0]);
            struct slice child = ast_component_declared_name(c);
            sink_sink_push(
                sink, type_error_new(TEXT("type-child-resource"),
                                     format("`{}` is the host's, one answer for the app, so only the root "
                                            "(`{}`) may declare a resource of it; `{}` is a child. Declare "
                                            "`resource {} = {}(…)` in `{}` and pass `{}` its value as a prop",
                                            host->source, root, child, host->name, host->source, root, child),
                                     host->span));
        }
        if (is_route_comp) {
            EACH (r, c->resources) {
                if (inline_reads_device(r) || !r->keep)
                    continue;
                sink_sink_push(
                    sink, type_error_new(
                              TEXT("type-route-resource-keep"),
                              format("route resource `{}` is visit-owned and cannot declare `keep`", r->name),
                              r->span));
            }
        }
    }
    for (uint32_t i = 1; i < file->components.count; i++) {
        struct component_types ct = component_check_component(&file->components.at[i], types,
                                                              (struct inline_owner_list_option){}, sink);
        PUSH(&types->components, ct);
    }
}

// What the enums module's `as_written` checks run with: the scope of the expressions it checks.
struct as_written_check {
    const struct ast_file *file;
    const struct types_scope *scope;
    struct sink_sink *sink;
};

static void check_route_guards_as_written(void *context, const struct types *types) {
    const struct as_written_check *check = context;
    guards_check_route_guards(check->file, check->scope, types, check->sink);
}

static void check_link_attrs_as_written(void *context, const struct types *types) {
    const struct as_written_check *check = context;
    guards_check_link_attrs(check->file, check->scope, types, check->sink);
}

static struct types_ty_type_error_result infer_result(const struct expr *e, const struct types_scope *scope,
                                                      const struct types_shapes *shapes) {
    struct types_ty ty = {};
    struct type_error error = {};
    if (inference_infer(e, scope, shapes, &ty, &error))
        return (struct types_ty_type_error_result){.ok = true, .value = ty};
    return (struct types_ty_type_error_result){.error = error};
}

// Check child uses before the expanded root; return the boundary between independent errors and
// errors substitution may have caused.
// vnext.rs:78-153
size_t vnext_check_root(const struct ast_file *file, struct types *types, const struct expanded *expanded,
                        struct sink_sink *sink) {
    struct slice_size_map index = uses_component_index(file);
    slots_check(file, index, sink);
    for (uint32_t i = 1; i < file->components.count && i < types->components.count; i++) {
        const struct ast_component *c = &file->components.at[i];
        struct types_scope scope = types_component_scope(types, c, &types->components.at[i]);
        uses_walk_uses(c->view, &scope, types, file, index, true, sink);
    }
    params_check_params(file, types, index, sink);
    size_t independent = sink->errors.count;
    // Only substituted reads take the input type. The caller's original
    // arguments and providers are checked below in their own scope.
    EACH (e, expanded->string_inputs) {
        struct types_ty *input = syntax_span_types_ty_map_get(types->shapes.defaulted_inputs, e->value);
        if (input)
            syntax_span_types_ty_map_put(&types->shapes.defaulted_inputs, e->key, types_ty_clone(input));
    }
    struct component_expansion expansion = component_expansion_checked(expanded, file, types);
    size_t view = sink->errors.count;
    types->components.at[0] = component_check_component_expanded(&expanded->root, types, &expansion,
                                                                 (struct types_ty_list_list){}, sink);
    EACH (e, expanded->string_inputs)
        syntax_span_types_ty_map_remove(&types->shapes.defaulted_inputs, e->key, nullptr);
    struct types_scope scope = types_component_scope(types, &expanded->root, &types->components.at[0]);
    // @ref LLP 1048.000 D2, LLP 1235 D1 — each route's `pages=` (pure expression or external source).
    EACH (row, file_route_rows(file)) {
        EACH (field, row->fields) {
            if (!slice_is(field->name, "pages"))
                continue;
            struct type_error error = {};
            bool ok = pages_source(row, field, &types->components.at[0], &scope, &types->shapes, &error);
            sink_sink_keep_unit(sink, (struct unit_type_error_result){.ok = ok, .error = error});
        }
    }
    struct type_error_list rest = COPY(SUBLIST(sink->errors, view, sink->errors.count));
    sink->errors.count = view;
    struct as_written_check check = {.file = file, .scope = &scope, .sink = sink};
    enums_as_written(types, check_route_guards_as_written, &check);
    // The branch of a guarded page repeats the condition of its guards. Their own errors stand for it.
    struct u32_u32_pair_list told = {};
    for (size_t i = view; i < sink->errors.count; i++)
        PUSH(&told, span_line(sink->errors.at[i].span));
    if (told.count)
        EACH (row, file_route_rows(file))
            if (row->guard.some)
                PUSH(&told, span_line(row->guard.value.span));
    EACH (e, rest)
        if (!line_in(told, span_line(e->span)))
            PUSH(&sink->errors, *e);
    enums_as_written(types, check_link_attrs_as_written, &check);
    const struct ast_component *root = &file->components.at[0];
    uses_walk_uses(root->view, &scope, types, file, index, true, sink);
    EACH (b, ast_component_provider_bindings(root))
        sink_sink_keep(sink, infer_result(&(*b)->expr, &scope, &types->shapes));
    struct type_error error = {};
    bool ok =
        injects_check_injects(root->view, root->provides, &scope, types, file, expanded->unexpanded, &error);
    sink_sink_keep_unit(sink, (struct unit_type_error_result){.ok = ok, .error = error});
    // Report the provider before repeated errors can fill the diagnostic limit.
    held_root_derives(&expanded->root, &types->components.at[0], sink);
    return independent;
}

// Run all Contract vNext type checks on `file`. Returns immediately with zero allocations when no
// vNext constructs are present.
// vnext.rs:157-201
void vnext_check_file(const struct ast_file *file, const struct types *types, const struct expanded *expanded,
                      struct sink_sink *sink) {
    const struct v_next_syntax *vn = ast_file_vnext(file);
    bool has_typed_action_prop = file_has_typed_action_prop(file);
    if (!vn && !has_typed_action_prop)
        return;

    // 1. Typed `action(T...)` and explicit `action()` verification.
    if (has_typed_action_prop)
        vnext_check_typed_action_props(file, types, expanded, sink);

    // 2. Bounded scalar refinements (`where lo..hi`, `where !isEmpty`).
    if (vn) {
        if (vn->refinements.count)
            refinements_check(file, types, expanded, vn->refinements, sink);

        // 3. Compile-time `assert` typechecking (pure expressions & component scenarios).
        if (vn->asserts.count)
            vnext_check_asserts(file, types, sink);
        if (vn->assert_scenarios.count)
            vnext_check_assert_scenarios(file, types, expanded, sink);

        // 4. Source-resident `preview` typechecking.
        if (vn->previews.count)
            vnext_check_previews(file, types, sink);

        // 5. Dev-only typed holes `?` diagnostics without cascade (`LLP 1223.003` D1).
        if (vn->holes.count)
            holes_collect_and_report(file, types, expanded, vn->holes, sink);
    }
}

struct action_args_context {
    const struct types *types;
    const struct ast_file *file;
    struct sink_sink *sink;
};

static void check_action_args_visit(void *context, const struct ast_node *node,
                                    const struct types_scope *scope) {
    const struct action_args_context *ctx = context;
    vnext_check_typed_action_args(node, scope, ctx->types, ctx->file, ctx->sink);
}

struct handler_context {
    struct slice_types_ty_list_map typed_props;
    const struct types_shapes *shapes;
    struct sink_sink *sink;
};

static void check_handler_visit(void *context, const struct ast_node *node, const struct types_scope *scope) {
    const struct handler_context *ctx = context;
    if (node->kind != AST_NODE_ELEMENT)
        return;
    struct slice tag = node->element.tag;
    struct slice_option control = controls_payload_control(tag, node->element.attrs);
    EACH (a, node->element.attrs)
        if (types_shapes_is_host_handler(ctx->shapes, tag, a))
            vnext_check_handler_expr(a->name, control, syntax_switched_handler(a->name, &a->value).first,
                                     ctx->typed_props, scope, ctx->shapes, ctx->sink);
}

// vnext.rs:203-285
// Verify typed `action(T...)` and explicit zero-arity `action()` props both at every `Node::Use`
// call site and at call sites inside the declaring component.
static void vnext_check_typed_action_props(const struct ast_file *file, const struct types *types,
                                           const struct expanded *expanded, struct sink_sink *sink) {
    // 1a. Check every `Node::Use` argument passed to a `TypeExpr::Action` prop.
    for (uint32_t ci = 0; ci < file->components.count; ci++) {
        const struct ast_component *c = &file->components.at[ci];
        struct types_scope scope =
            ci == 0 ? types_component_scope(types, &expanded->root, &types->components.at[0])
                    : types_component_scope(types, c, &types->components.at[ci]);
        struct action_args_context ctx = {.types = types, .file = file, .sink = sink};
        vnext_visit_scoped(c->view, &scope, &types->shapes, check_action_args_visit, &ctx);
    }

    // 1b. Check internal calls inside each child component declaring a `TypeExpr::Action` prop.
    for (uint32_t ci = 0; ci < file->components.count; ci++) {
        const struct ast_component *c = &file->components.at[ci];
        struct slice_types_ty_list_map typed_props = {};
        EACH (p, c->props) {
            if (!typed_action_prop(p))
                continue;
            struct types_ty_list resolved = {};
            EACH (t, p->ty.value.action.params.value) {
                struct types_ty ty = {};
                struct type_error error = {};
                if (!types_shapes_resolve(&types->shapes, t, &ty, &error))
                    ty = (struct types_ty){.kind = TYPES_TY_UNKNOWN};
                PUSH(&resolved, ty);
            }
            slice_types_ty_list_map_put(&typed_props, p->name, resolved);
        }
        if (!typed_props.count)
            continue;
        struct types_scope scope = types_component_scope(types, c, &types->components.at[ci]);
        struct handler_context handlers = {
            .typed_props = typed_props, .shapes = &types->shapes, .sink = sink};
        vnext_visit_scoped(c->view, &scope, &types->shapes, check_handler_visit, &handlers);
        EACH (action, c->actions) {
            struct types_scope ascope = types_scope_clone(&scope);
            struct slice_ref_types_ty_triple_list locals = {};
            for (uint32_t i = 0; i < action->params.count; i++) {
                const struct syntax_ast_param *p = &action->params.at[i];
                struct types_ty ty = {.kind = TYPES_TY_UNKNOWN};
                if (p->ty.some) {
                    struct types_ty resolved = {};
                    struct type_error error = {};
                    if (types_shapes_resolve(&types->shapes, &p->ty.value, &resolved, &error))
                        ty = resolved;
                }
                PUSH(&locals, ((struct slice_ref_types_ty_triple){
                                  .first = p->name, .second = {.kind = REF_LOCAL, .local = i}, .third = ty}));
            }
            types_scope_push(&ascope, locals);
            vnext_check_child_action_calls_in_stmts(action->body, typed_props, &ascope, &types->shapes, sink);
        }
    }
}
