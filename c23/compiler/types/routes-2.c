// contract/types/src/routes.rs
#include "types.h"

static const struct ast_component *routes_find_component(const struct ast_file *file, struct slice name) {
    EACH (c, file->components)
        if (slice_equal(c->name, name))
            return c;
    return nullptr;
}

// routes.rs:172 and 701: a `pages=` that is not an external data source.
static bool routes_has_static_pages(const struct route_decl *row, const struct types_shapes *shapes) {
    EACH (f, row->fields)
        if (slice_is(f->name, "pages") && !pages_is_external_pages_call(&f->value, shapes))
            return true;
    return false;
}

// The first route that is not `notfound` and has `name`; its index in `index`.
static bool routes_find_route(const struct routes_decl *routes, struct slice name, size_t *index) {
    for (size_t i = 0; i < routes->rows.count; i++)
        if (!routes->rows.at[i].notfound && slice_equal(routes->rows.at[i].name, name)) {
            *index = i;
            return true;
        }
    return false;
}

static struct types_ty routes_record(struct slice name) {
    return (struct types_ty){.kind = TYPES_TY_RECORD, .record = name};
}

static struct types_ty routes_list(struct types_ty item) {
    return (struct types_ty){.kind = TYPES_TY_LIST, .list = BOX(item)};
}

// routes.rs:181-215
static bool routes_pure_component(const struct ast_file *file, struct slice attr_name, struct slice err_id,
                                  struct slice context, const struct ast_attr *field,
                                  struct type_error *error) {
    if (field->value.kind != EXPR_IDENT)
        return sink_err(err_id, format("`{}=` on {} must name a component", attr_name, context), field->span,
                        error);
    struct slice comp_name = field->value.ident.name;
    const struct ast_component *comp = routes_find_component(file, comp_name);
    if (!comp)
        return sink_err(err_id,
                        format("`{}=` on {} names unknown component `{}`", attr_name, context, comp_name),
                        field->span, error);
    bool has_required_prop = false;
    EACH (p, comp->props)
        if (!slice_equal(p->name, LOCAL_ID_PATH)) {
            has_required_prop = true;
            break;
        }
    bool has_effects = comp->resources.count || comp->mutations.count;
    if (has_required_prop || has_effects)
        return sink_err(
            err_id,
            format("`{}=` component `{}` on {} must be a pure view with no required props, resources, or "
                   "mutations",
                   attr_name, comp_name, context),
            field->span, error);
    return true;
}

// routes.rs:246-266
static bool routes_check_enum(const struct ast_file *file, const struct route_param_kind_ast *kind,
                              struct syntax_span span, struct type_error *error) {
    if (kind->kind != ROUTE_PARAM_KIND_AST_ENUM)
        return true;
    struct slice ename = kind->enum_;
    const struct ast_enum_decl *decl = nullptr;
    EACH (e, file->enums)
        if (slice_equal(e->name, ename)) {
            decl = e;
            break;
        }
    if (!decl)
        return sink_err(TEXT("route-param-type"), format("route parameter enum `{}` is not declared", ename),
                        span, error);
    bool has_payload = false;
    EACH (v, decl->variants)
        if (v->fields.count) {
            has_payload = true;
            break;
        }
    if (!decl->variants.count || has_payload)
        return sink_err(TEXT("route-param-type"),
                        format("route parameter enum `{}` must be a non-empty closed unit enum", ename), span,
                        error);
    return true;
}

// routes.rs:342-365: `parse_pos_u32`, for the split route `row_name`.
static bool routes_parse_pos_u32(struct slice row_name, struct slice field_name, const struct ast_attr *f,
                                 uint32_t *out, struct type_error *error) {
    if (f->value.kind != EXPR_NUMBER)
        return sink_err(TEXT("route-split-width"),
                        format("`{}=` on split route `{}` must be a positive integer", field_name, row_name),
                        f->span, error);
    double n = f->value.number.value;
    if (!isfinite(n) || n <= 0.0 || n - trunc(n) != 0.0 || n > (double)UINT32_MAX)
        return sink_err(TEXT("route-split-width"),
                        format("`{}=` on split route `{}` must be a positive integer", field_name, row_name),
                        f->span, error);
    *out = (uint32_t)n;
    return true;
}

// routes.rs:622-646
static bool routes_guard_dfs(size_t u, const struct size_syntax_span_pair_list *edges,
                             const struct route_decl *rows, uint8_t *color, struct type_error *error) {
    color[u] = 1;
    EACH (e, edges[u]) {
        size_t v = e->first;
        if (color[v] == 1)
            return sink_err(
                TEXT("route-guard-cycle"),
                format("route guard redirect cycle involving `{}` -> `{}`", rows[u].name, rows[v].name),
                e->second, error);
        if (color[v] == 0 && !routes_guard_dfs(v, edges, rows, color, error))
            return false;
    }
    color[u] = 2;
    return true;
}

// routes.rs:154-821
bool routes_declare(const struct ast_file *file, struct types_shapes *shapes, struct type_error *error) {
    if (!file->routes.some)
        return true;
    const struct routes_decl *routes = &file->routes.value;
    if (!file->components.count)
        return sink_err(TEXT("analyze-routes-not-root"), TEXT("`routes` belongs to the app's root file"),
                        routes->span, error);
    struct route_table table = routes_table(routes);
    // A pure page list becomes known after its expression has been checked and evaluated.
    // An empty provisional domain can never shadow a later route.
    size_t rows = routes->rows.count;
    for (size_t i = 0; i < table.routes.count && i < rows; i++)
        if (routes_has_static_pages(&routes->rows.at[i], shapes))
            table.routes.at[i].allowed_values = (struct slice_list_option){.some = true};
    if (!routes_check_table(file, &table, error))
        return false;
    EACH (route, table.routes)
        route->allowed_values = (struct slice_list_option){};
    // Validate optional `shell=<Component>` and `pending=<Component>` header attributes.
    EACH (field, routes->fields) {
        if (slice_is(field->name, "shell")) {
            if (field->value.kind != EXPR_IDENT)
                return sink_err(TEXT("route-shell"),
                                TEXT("`shell=` on `routes` takes a component name (e.g. `shell=ShopShell`)"),
                                field->span, error);
            if (!routes_find_component(file, field->value.ident.name))
                return sink_err(TEXT("syntax-unknown-component"),
                                ast_file_unknown_component_message(file, field->value.ident.name),
                                field->span, error);
        } else if (slice_is(field->name, "pending")) {
            if (!routes_pure_component(file, TEXT("pending"), TEXT("route-guard-pending-pure"),
                                       TEXT("`routes`"), field, error))
                return false;
        } else if (slice_is(field->name, "detents") || slice_equal(field->name, ANDROID_DETENTS)) {
            return sink_err(
                TEXT("route-detents"),
                format("Move `{}=` from `routes` to a `modal` or `modal-on-compact` route or an adaptive "
                       "inspector",
                       field->name),
                field->span, error);
        }
    }
    shapes->route_slot = (struct slice_option){.some = true, .value = routes->slot};
    // Track effective minWidth and minPane per split route for nested monotonicity
    // validation (`LLP 1212.000` D2, `LLP 1212.002` D2).
    struct u32_option *split_min_widths = allocate(rows * sizeof *split_min_widths);
    struct u32_option *split_min_panes = allocate(rows * sizeof *split_min_panes);
    bool has_mounts = false;
    EACH (r, routes->rows)
        if (r->mount.some) {
            has_mounts = true;
            break;
        }
    for (size_t row_idx = 0; row_idx < rows; row_idx++) {
        const struct route_decl *row = &routes->rows.at[row_idx];
        if (row->component.some) {
            slice_set_add(&shapes->route_components, row->component.value);
            if (has_mounts)
                PUSH(slice_size_list_map_entry(&shapes->route_mounts, row->component.value, nullptr),
                     row_idx);
        }
        if (!row->notfound && row->tab)
            slice_set_add(&shapes->route_tabs, row->name);
        if (row->split) {
            slice_size_map_put(&shapes->route_splits, row->name, shapes->route_splits.count);
            if (row->notfound || row->presentation.some)
                return sink_err(TEXT("route-split-modal"),
                                format("`split` on route `{}` cannot be combined with `modal`, `fullscreen`, "
                                       "`modal-on-compact`, `inspector`, or `notfound`",
                                       row->name),
                                row->span, error);
            bool has_push_child = false;
            EACH (child, routes->rows)
                if (!child->notfound && child->parent.some && child->parent.value == row_idx
                    && !child->presentation.some) {
                    has_push_child = true;
                    break;
                }
            if (!has_push_child)
                return sink_err(
                    TEXT("route-split-leaf"),
                    format("`split` on route `{}` has no non-modal child route to project into its detail "
                           "column; nest a child route or remove `split`",
                           row->name),
                    row->span, error);
            size_t split_ancestors = 0;
            struct u32_option parent_min_width = {}, parent_min_pane = {};
            struct size_option cur = row->parent;
            while (cur.some) {
                size_t p = cur.value;
                if (routes->rows.at[p].split) {
                    split_ancestors++;
                    if (!parent_min_width.some) {
                        parent_min_width = split_min_widths[p];
                        parent_min_pane = split_min_panes[p];
                    }
                }
                cur = routes->rows.at[p].parent;
            }
            if (split_ancestors >= 2)
                return sink_err(
                    TEXT("route-split-depth"),
                    format("`split` on route `{}` exceeds maximum depth of two nested splits (three "
                           "columns)",
                           row->name),
                    row->span, error);
            uint32_t width = 320, min_width = 600;
            bool has_min_pane = false, has_max_pane = false;
            struct u32_syntax_span_pair min_pane = {}, max_pane = {};
            EACH (field, row->fields) {
                if (slice_is(field->name, "width")) {
                    if (!routes_parse_pos_u32(row->name, TEXT("width"), field, &width, error))
                        return false;
                } else if (slice_is(field->name, "minWidth")) {
                    if (!routes_parse_pos_u32(row->name, TEXT("minWidth"), field, &min_width, error))
                        return false;
                } else if (slice_is(field->name, "minPane")) {
                    uint32_t lo;
                    if (!routes_parse_pos_u32(row->name, TEXT("minPane"), field, &lo, error))
                        return false;
                    min_pane = (struct u32_syntax_span_pair){lo, field->span};
                    has_min_pane = true;
                } else if (slice_is(field->name, "maxPane")) {
                    uint32_t hi;
                    if (!routes_parse_pos_u32(row->name, TEXT("maxPane"), field, &hi, error))
                        return false;
                    max_pane = (struct u32_syntax_span_pair){hi, field->span};
                    has_max_pane = true;
                } else if (slice_is(field->name, "empty")) {
                    if (!routes_pure_component(file, TEXT("empty"), TEXT("route-split-empty"),
                                               format("split route `{}`", row->name), field, error))
                        return false;
                    if (field->value.kind == EXPR_IDENT)
                        slice_set_add(&shapes->route_empties, field->value.ident.name);
                }
            }
            if (has_min_pane && has_max_pane) {
                uint32_t lo = min_pane.first, hi = max_pane.first;
                if (lo >= hi)
                    return sink_err(
                        TEXT("route-split-width"),
                        format("`minPane={}` on split route `{}` must be strictly less than `maxPane={}`", lo,
                               row->name, hi),
                        min_pane.second, error);
                if (width < lo || width > hi)
                    return sink_err(
                        TEXT("route-split-width"),
                        format("`width={}` on split route `{}` must lie within `minPane={}`..=`maxPane={}`",
                               width, row->name, lo, hi),
                        row->span, error);
            } else if (has_min_pane) {
                return sink_err(
                    TEXT("route-split-field"),
                    format("`minPane=` on split route `{}` requires a paired `maxPane=`", row->name),
                    min_pane.second, error);
            } else if (has_max_pane) {
                return sink_err(
                    TEXT("route-split-field"),
                    format("`maxPane=` on split route `{}` requires a paired `minPane=`", row->name),
                    max_pane.second, error);
            }
            if (min_width <= width)
                return sink_err(TEXT("route-split-width"),
                                format("`minWidth={}` on split route `{}` must be greater than `width={}`",
                                       min_width, row->name, width),
                                row->span, error);
            if (parent_min_width.some && min_width < parent_min_width.value)
                return sink_err(TEXT("route-split-width"),
                                format("nested split route `{}` has `minWidth={}` smaller than parent split "
                                       "`minWidth={}`",
                                       row->name, min_width, parent_min_width.value),
                                row->span, error);
            uint32_t eff_min_pane = has_min_pane ? min_pane.first : width;
            if (parent_min_pane.some && has_min_pane) {
                uint32_t p_min_pane = parent_min_pane.value;
                uint32_t sum =
                    p_min_pane > UINT32_MAX - eff_min_pane ? UINT32_MAX : p_min_pane + eff_min_pane;
                if (sum >= min_width)
                    return sink_err(
                        TEXT("route-split-width"),
                        format("nested split route `{}` requires `parent.minPane ({}) + minPane ({}) < "
                               "minWidth ({})`",
                               row->name, p_min_pane, eff_min_pane, min_width),
                        row->span, error);
            }
            split_min_widths[row_idx] = (struct u32_option){.some = true, .value = min_width};
            split_min_panes[row_idx] = (struct u32_option){.some = true, .value = eff_min_pane};
        } else {
            EACH (field, row->fields)
                if (slice_in(field->name, "minWidth", "minPane", "maxPane", "empty"))
                    return sink_err(
                        TEXT("route-split-field"),
                        format("`{}=` belongs only on a `split` route (route `{}`)", field->name, row->name),
                        field->span, error);
        }
        if (!sheets_check(row, error))
            return false;
        EACH (field, row->fields) {
            if (slice_is(field->name, "pending")) {
                if (!routes_pure_component(file, TEXT("pending"), TEXT("route-guard-pending-pure"),
                                           format("route `{}`", row->name), field, error))
                    return false;
            }
            if (slice_is(field->name, "window")) {
                bool valid = field->value.kind == EXPR_IDENT
                             && slice_in(field->value.ident.name, "current", "reuse", "single", "new");
                if (row->notfound || !valid)
                    return sink_err(
                        TEXT("route-window-policy"),
                        format("`window=` on route `{}` must be one of `current`, `reuse`, `single`, or "
                               "`new` (and cannot be set on `notfound`)",
                               row->name),
                        field->span, error);
            }
        }
        struct slice_option escape = routes_escape_spelling(row->pattern);
        if (escape.some)
            return sink_err(TEXT("route-pattern"), format("route {}: {}", row->name, escape.value), row->span,
                            error);
        EACH (pp, row->path_params) {
            if (!routes_check_enum(file, &pp->kind, pp->span, error))
                return false;
            slice_slice_pair_route_param_kind_ast_map_put(
                &shapes->route_param_kinds, (struct slice_slice_pair){row->name, pp->name}, pp->kind);
        }
        EACH (qp, row->query_params) {
            if (!routes_check_enum(file, &qp->kind, qp->span, error))
                return false;
            slice_slice_pair_route_param_kind_ast_map_put(
                &shapes->route_query_kinds, (struct slice_slice_pair){row->name, qp->name}, qp->kind);
        }
        if (row->guard.some) {
            const struct route_guard_decl *guard = &row->guard.value;
            size_t target_idx;
            if (!routes_find_route(routes, guard->redirect_to, &target_idx))
                return sink_err(TEXT("route-guard-target"),
                                format("guard on route `{}` redirects to unknown route `{}`", row->name,
                                       guard->redirect_to),
                                guard->span, error);
            const struct route_decl *target = &routes->rows.at[target_idx];
            bool has_path_param = target->path_params.count > 0;
            EACH (s, slice_split(target->pattern, TEXT("/")))
                if (slice_starts(*s, TEXT(":"))) {
                    has_path_param = true;
                    break;
                }
            bool has_required_query = false;
            EACH (q, target->query_params)
                if (!q->default_value.some) {
                    has_required_query = true;
                    break;
                }
            if (has_path_param || has_required_query)
                return sink_err(
                    TEXT("route-guard-target-params"),
                    format("guard on route `{}` cannot redirect to `{}` because target routes may not "
                           "require path or query parameters",
                           row->name, target->name),
                    guard->span, error);
            // The redirect puts the refused address into the target's `next` query.
            const struct route_query_param_decl *next = nullptr;
            EACH (q, target->query_params)
                if (slice_is(q->name, "next") && q->kind.kind != ROUTE_PARAM_KIND_AST_TEXT) {
                    next = q;
                    break;
                }
            if (next)
                return sink_err(
                    TEXT("route-guard-next-type"),
                    format("guard on route `{}` redirects to `{}` and passes the refused address in its "
                           "query `next`, so `next` must be a `string` and not `{}`. Rename the query if "
                           "it means something else",
                           row->name, target->name, route_param_kind_ast_text(&next->kind)),
                    guard->span, error);
        }
    }
    // Propagate parent guards onto nested descendants, verify acyclicity (DAG),
    // and refuse `render=build` / `render=cached` on guarded routes (`LLP 1212.001` D1).
    struct size_syntax_span_pair_list *expanded_edges = allocate(rows * sizeof *expanded_edges);
    for (size_t row_idx = 0; row_idx < rows; row_idx++) {
        const struct route_decl *row = &routes->rows.at[row_idx];
        struct size_list chain = {};
        struct size_option cur = {.some = true, .value = row_idx};
        while (cur.some) {
            PUSH(&chain, cur.value);
            cur = routes->rows.at[cur.value].parent;
        }
        EACH_BACK (ci, chain) {
            const struct route_guard_decl *g =
                routes->rows.at[*ci].guard.some ? &routes->rows.at[*ci].guard.value : nullptr;
            size_t target_idx;
            if (g && routes_find_route(routes, g->redirect_to, &target_idx)) {
                bool seen = false;
                EACH (e, expanded_edges[row_idx])
                    if (e->first == target_idx) {
                        seen = true;
                        break;
                    }
                if (!seen)
                    PUSH(&expanded_edges[row_idx], ((struct size_syntax_span_pair){target_idx, g->span}));
            }
        }
        if (expanded_edges[row_idx].count)
            EACH (field, row->fields)
                if (slice_is(field->name, "render") && field->value.kind == EXPR_IDENT
                    && slice_in(field->value.ident.name, "build", "cached"))
                    return sink_err(
                        TEXT("route-guard-static-render"),
                        format("guarded route `{}` cannot use `render=build` or `render=cached`", row->name),
                        field->span, error);
    }
    uint8_t *color = allocate(rows * sizeof *color);
    for (size_t i = 0; i < rows; i++)
        if (color[i] == 0 && expanded_edges[i].count) {
            if (!routes_guard_dfs(i, expanded_edges, routes->rows.at, color, error))
                return false;
        }
    // Validate static acyclic single-hop redirect rows (`LLP 1209` D1/D2).
    for (size_t i = 0; i < routes->redirects.count; i++) {
        const struct route_redirect_decl *rd = &routes->redirects.at[i];
        if (rd->status != 301 && rd->status != 302 && rd->status != 307 && rd->status != 308)
            return sink_err(TEXT("route-redirect"),
                            format("redirect status `{}` must be 301, 302, 307, or 308", rd->status),
                            rd->span, error);
        if (!slice_starts(rd->from_pattern, TEXT("/")))
            return sink_err(TEXT("route-redirect"),
                            format("redirect pattern `{}` must start with `/`", rd->from_pattern), rd->span,
                            error);
        EACH (tp, rd->typed_params)
            if (!routes_check_enum(file, &tp->kind, tp->span, error))
                return false;
        struct reserved_pattern redirect = reserved_pattern_redirect(rd);
        struct slice_set src_captures = {};
        EACH (part, reserved_pattern_parts(&redirect)) {
            struct slice rest = {};
            if (slice_strip_prefix(*part, TEXT(":"), &rest))
                slice_set_add(&src_captures, rest);
        }
        for (size_t j = 0; j < i; j++) {
            struct reserved_pattern prev = reserved_pattern_redirect(&routes->redirects.at[j]);
            struct slice_option overlap = reserved_pattern_redirect_overlap(&redirect, &prev, file);
            if (overlap.some)
                return sink_err(TEXT("route-redirect"),
                                format("Redirects {} and {} {}. Choose disjoint patterns.",
                                       routes->redirects.at[j].from_pattern, rd->from_pattern, overlap.value),
                                rd->span, error);
        }
        // A literal redirect may reclaim a retired slug from a closed-domain static
        // `pages=` route (`LLP 1235` D2: e.g. `redirect "/docs/intro" -> home` after
        // removing `"intro"` from `doc "/docs/:slug" render=build pages=slugs`);
        // `contract/cli/src/route_pages.rs` still rejects any overlap with an active
        // enumerated slug!
        EACH (row, routes->rows) {
            if (row->notfound)
                continue;
            if (!src_captures.count && routes_has_static_pages(row, shapes))
                continue;
            struct reserved_pattern route_pattern = reserved_pattern_route(row, (struct slice_list_option){});
            struct slice_option overlap = reserved_pattern_redirect_overlap(&redirect, &route_pattern, file);
            if (overlap.some)
                return sink_err(TEXT("route-redirect"),
                                format("Redirect {} to {} and route {} {}. Choose disjoint patterns.",
                                       rd->from_pattern, rd->to_route, row->name, overlap.value),
                                rd->span, error);
        }
        size_t target_idx;
        if (!routes_find_route(routes, rd->to_route, &target_idx))
            return sink_err(TEXT("route-redirect"),
                            format("redirect targets unknown route `{}`", rd->to_route), rd->span, error);
        const struct route_decl *target = &routes->rows.at[target_idx];
        EACH (part, slice_split(target->pattern, TEXT("/"))) {
            struct slice dst = {};
            if (slice_strip_prefix(*part, TEXT(":"), &dst) && !slice_set_has(src_captures, dst))
                return sink_err(
                    TEXT("route-redirect"),
                    format("redirect `{}` -> `{}` is missing capture `:{}` required by target pattern `{}`",
                           rd->from_pattern, rd->to_route, dst, target->pattern),
                    rd->span, error);
        }
    }
    // @ref LLP 1116.009 D2 — the `notfound` the compiler writes, beside the
    // table the author wrote and checked: the check above is of that table,
    // so a missing `/` is still refused.
    if (notfound_implicit_notfound(file))
        PUSH(&table.routes, {.name = TEXT("notfound"), .notfound = true});
    EACH (s, file->shapes)
        if (slice_in(s->name, "Router", "Tab", "Entry", "Params", "SharedFiles"))
            return sink_err(TEXT("type-shape-reserved"), format("`{}` is declared by `routes`", s->name),
                            s->span, error);
    struct slice_types_ty_pair_list router = {};
    PUSH(&router, {TEXT("tab"), {.kind = TYPES_TY_STRING}});
    PUSH(&router, {TEXT("tabs"), routes_list(routes_record(TEXT("Tab")))});
    PUSH(&router, {TEXT("next"), {.kind = TYPES_TY_NUMBER}});
    struct slice_types_ty_pair_list tab = {};
    PUSH(&tab, {TEXT("name"), {.kind = TYPES_TY_STRING}});
    PUSH(&tab, {TEXT("stack"), routes_list(routes_record(TEXT("Entry")))});
    struct slice_types_ty_pair_list entry = {};
    PUSH(&entry, {TEXT("id"), {.kind = TYPES_TY_NUMBER}});
    PUSH(&entry, {TEXT("name"), {.kind = TYPES_TY_STRING}});
    PUSH(&entry, {TEXT("url"), {.kind = TYPES_TY_STRING}});
    PUSH(&entry, {TEXT("tab"), {.kind = TYPES_TY_STRING}});
    PUSH(&entry, {TEXT("params"), routes_record(TEXT("Params"))});
    // @ref LLP 1153 D5 — beside the url, never part of it.
    PUSH(&entry, {TEXT("fragment"), {.kind = TYPES_TY_STRING}});
    // @ref LLP 1133.024 D3 — what `sharedFiles(entry, name)` answers.
    struct slice_types_ty_pair_list shared_files = {};
    PUSH(&shared_files, {TEXT("files"), routes_list(routes_record(TEXT("Picked")))});
    PUSH(&shared_files, {TEXT("dropped"), {.kind = TYPES_TY_NUMBER}});
    PUSH(&shared_files, {TEXT("pending"), {.kind = TYPES_TY_NUMBER}});
    struct slice_types_ty_pair_list params = {};
    struct slice_list param_names = route_table_param_names(&table);
    EACH (name, param_names)
        PUSH(&params, {*name, {.kind = TYPES_TY_STRING}});
    slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT("Router"), router);
    slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT("Tab"), tab);
    slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT("Entry"), entry);
    slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT("SharedFiles"), shared_files);
    slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT("Params"), params);
    shapes->routes = (struct route_table_option){.some = true, .value = table};
    return true;
}
