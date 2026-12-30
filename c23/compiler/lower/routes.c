// contract/lower/src/routes.rs
#include "lower.h"

static struct expr_option declared_routes_meta_scroll_expr(const struct declared_routes_meta *self,
                                                           struct slice entry_var,
                                                           struct slice_option arm_route,
                                                           struct syntax_span span);
static struct expr routes_resolve_scroll_expr(const struct expr *expr, struct slice entry_var,
                                              struct syntax_span span);
static struct expr_option routes_route_dispatch_expr(struct slice entry_var,
                                                     struct slice_expr_pair_list pairs,
                                                     struct syntax_span span);
static struct expr routes_top_id_expr(struct slice slot, struct syntax_span span);
static struct expr routes_entry_id_expr(struct slice entry_var, struct syntax_span span);

// The first field with this name, as `Iterator::find` gives it.
static const struct ast_attr *routes_attr_named(const struct ast_attr_list *fields, struct slice name) {
    EACH (field, *fields)
        if (slice_equal(field->name, name))
            return field;
    return nullptr;
}

// `as u32` from a double: NaN and negatives give 0, large values saturate.
static uint32_t routes_saturating_u32(double value) {
    if (!(value >= 0))
        return 0;
    if (value >= 4294967295.0)
        return UINT32_MAX;
    return (uint32_t)value;
}

// The number of the first field with this name, or 0 when it is absent or not a number.
static uint32_t routes_number_attr(const struct ast_attr_list *fields, struct slice name) {
    const struct ast_attr *attr = routes_attr_named(fields, name);
    return attr && attr->value.kind == EXPR_NUMBER ? routes_saturating_u32(attr->value.number.value) : 0;
}

// The `Member` of an expression with the field `id`, inside a template of one part.
static struct expr routes_id_template(struct expr *base, struct syntax_span span) {
    struct template_part_list parts = {};
    PUSH(&parts, ((struct template_part){TEMPLATE_PART_EXPR,
                                         .expr = {EXPR_MEMBER, .member = {base, TEXT("id"), span}}}));
    return (struct expr){EXPR_TEMPLATE, .template = {parts, span}};
}

// The kind of a route parameter, and the names of its enum's variants joined by `,`.
static enum route_param_kind routes_param_kind(const struct ast_file *file,
                                               const struct route_param_kind_ast *kind,
                                               struct slice *enum_values) {
    *enum_values = (struct slice){};
    switch (kind->kind) {
    case ROUTE_PARAM_KIND_AST_TEXT:
        return ROUTE_PARAM_KIND_TEXT;
    case ROUTE_PARAM_KIND_AST_SAFE_UINT:
        return ROUTE_PARAM_KIND_SAFE_UINT;
    case ROUTE_PARAM_KIND_AST_SAFE_INT:
        return ROUTE_PARAM_KIND_SAFE_INT;
    case ROUTE_PARAM_KIND_AST_BOOL:
        return ROUTE_PARAM_KIND_BOOL;
    case ROUTE_PARAM_KIND_AST_ENUM:
        break;
    }
    struct slice_list names = {};
    EACH (e, file->enums) {
        if (!slice_equal(e->name, kind->enum_))
            continue;
        EACH (variant, e->variants)
            PUSH(&names, variant->name);
        break;
    }
    *enum_values = slice_join(names, TEXT(","));
    return ROUTE_PARAM_KIND_ENUM;
}

// Whether a binding of this prop is already in the list.
static bool routes_has_prop(const struct bindings_row_list *rows, enum generated_prop_id prop) {
    EACH (row, *rows)
        if (row->kind == BINDING_KIND_PROP && row->id == prop)
            return true;
    return false;
}

// `Vec::resize` of the origins, with the tag origin for each new row.
static void routes_resize_origins(struct sites_origin_list *origins, uint32_t count) {
    while (origins->count > count)
        (void)POP(origins);
    while (origins->count < count)
        PUSH(origins, ((struct sites_origin){SITES_ORIGIN_TAG}));
}

// The route with this name, the first one when names repeat.
static const struct slice_u32_pair *routes_route_named(struct slice_u32_pair_list routes, struct slice name) {
    EACH (route, routes)
        if (slice_equal(route->first, name))
            return route;
    return nullptr;
}

// routes.rs:20-48
struct declared_routes_meta_option declared_routes_meta_from_file(const struct ast_file *file) {
    const struct routes_decl *routes = routes_declared_router(file);
    if (!routes)
        return (struct declared_routes_meta_option){};
    const struct ast_attr *back_field = routes_attr_named(&routes->fields, TEXT("back"));
    struct slice back = {};
    if (back_field && back_field->value.kind == EXPR_STR)
        back = back_field->value.str.text;
    struct slice_expr_pair_list scrolls = {};
    EACH (row, routes->rows) {
        const struct ast_attr *scroll = routes_attr_named(&row->fields, TEXT("scroll"));
        if (scroll)
            PUSH(&scrolls, ((struct slice_expr_pair){row->name, expr_clone(&scroll->value)}));
    }
    return (struct declared_routes_meta_option){true, {routes->slot, back, scrolls}};
}

// routes.rs:50-69
static struct expr_option declared_routes_meta_scroll_expr(const struct declared_routes_meta *self,
                                                           struct slice entry_var,
                                                           struct slice_option arm_route,
                                                           struct syntax_span span) {
    if (arm_route.some) {
        EACH (scroll, self->scrolls)
            if (slice_equal(scroll->first, arm_route.value))
                return (struct expr_option){true,
                                            routes_resolve_scroll_expr(&scroll->second, entry_var, span)};
        return (struct expr_option){};
    }
    struct slice_expr_pair_list pairs = {};
    EACH (scroll, self->scrolls)
        PUSH(&pairs, ((struct slice_expr_pair){
                         scroll->first, routes_resolve_scroll_expr(&scroll->second, entry_var, span)}));
    return routes_route_dispatch_expr(entry_var, pairs, span);
}

// routes.rs:72-98
static struct expr routes_resolve_scroll_expr(const struct expr *expr, struct slice entry_var,
                                              struct syntax_span span) {
    switch (expr->kind) {
    case EXPR_STR:
        return (struct expr){EXPR_STR, .str = {expr->str.text, span}};
    case EXPR_TEMPLATE: {
        struct template_part_list parts = {};
        EACH (part, expr->template.parts) {
            if (part->kind == TEMPLATE_PART_EXPR && part->expr.kind == EXPR_IDENT
                && slice_is(part->expr.ident.name, "id")) {
                struct expr *entry = BOX((struct expr){EXPR_IDENT, .ident = {entry_var, span}});
                PUSH(&parts,
                     ((struct template_part){TEMPLATE_PART_EXPR,
                                             .expr = {EXPR_MEMBER, .member = {entry, TEXT("id"), span}}}));
            } else {
                PUSH(&parts, template_part_clone(part));
            }
        }
        return (struct expr){EXPR_TEMPLATE, .template = {parts, span}};
    }
    default:
        return expr_clone(expr);
    }
}

// routes.rs:100-124
static struct expr_option routes_route_dispatch_expr(struct slice entry_var,
                                                     struct slice_expr_pair_list pairs,
                                                     struct syntax_span span) {
    if (!pairs.count)
        return (struct expr_option){};
    struct expr expr = {EXPR_STR, .str = {TEXT(""), span}};
    EACH_BACK (pair, pairs) {
        struct expr *entry = BOX((struct expr){EXPR_IDENT, .ident = {entry_var, span}});
        struct expr *name = BOX((struct expr){EXPR_MEMBER, .member = {entry, TEXT("name"), span}});
        struct expr *route = BOX((struct expr){EXPR_STR, .str = {pair->first, span}});
        struct expr cond = {EXPR_BINARY, .binary = {BIN_OP_EQ, name, route, span}};
        expr = (struct expr){EXPR_TERNARY, .ternary = {BOX(cond), BOX(pair->second), BOX(expr), span}};
    }
    return (struct expr_option){true, expr};
}

// routes.rs:126-139
static struct expr routes_top_id_expr(struct slice slot, struct syntax_span span) {
    struct expr_list args = {};
    PUSH(&args, ((struct expr){EXPR_IDENT, .ident = {slot, span}}));
    struct expr *call = BOX((struct expr){EXPR_CALL, .call = {TEXT("top"), args, span}});
    return routes_id_template(call, span);
}

// routes.rs:141-150
static struct expr routes_entry_id_expr(struct slice entry_var, struct syntax_span span) {
    return routes_id_template(BOX((struct expr){EXPR_IDENT, .ident = {entry_var, span}}), span);
}

// routes.rs:152-161
struct slice_option lower_routes_route_arm_match(const struct expr *cond) {
    if (cond->kind != EXPR_BINARY || cond->binary.op != BIN_OP_EQ)
        return (struct slice_option){};
    const struct expr *l = cond->binary.left, *r = cond->binary.right;
    if (l->kind == EXPR_MEMBER && slice_is(l->member.field, "name") && r->kind == EXPR_STR)
        return (struct slice_option){true, r->str.text};
    if (l->kind == EXPR_STR && r->kind == EXPR_MEMBER && slice_is(r->member.field, "name"))
        return (struct slice_option){true, l->str.text};
    return (struct slice_option){};
}

// routes.rs:163-173
struct slice_syntax_span_pair_option routes_detents(const struct route_decl *row, bool android) {
    struct slice_syntax_span_pair_option fallback = {};
    EACH (field, row->fields) {
        if (field->value.kind != EXPR_STR)
            continue;
        struct slice_syntax_span_pair found = {field->value.str.text, field->span};
        if (android && slice_equal(field->name, ANDROID_DETENTS))
            return (struct slice_syntax_span_pair_option){true, found};
        if (slice_is(field->name, "detents"))
            fallback = (struct slice_syntax_span_pair_option){true, found};
    }
    return fallback;
}

// routes.rs:177-246
// Synthesize navigation IR props from declarative `routes` when not authored explicitly (LLP 1212 D2/D3).
bool lower_lowerer_bind_navigation(struct lower_lowerer *self, bool first_root, struct syntax_span span,
                                   const struct types_scope *scope, uint16_t locals,
                                   struct bindings_row_list *bindings,
                                   struct sites_origin_list_option *origins, struct lower_error *error) {
    if (first_root) {
        if (self->declared_routes.some) {
            struct declared_routes_meta meta = self->declared_routes.value;
            if (!routes_has_prop(bindings, GENERATED_PROP_ID_NAVIGATION_KEY)) {
                struct expr key_expr = routes_top_id_expr(meta.slot, span);
                struct plan_code key_code = {};
                if (!lower_lowerer_expr_code(self, &key_expr, scope, locals, &key_code, error))
                    return false;
                PUSH(bindings, lower_prop_row(GENERATED_PROP_ID_NAVIGATION_KEY, key_code, IMPLIED));
            }
            if (!routes_has_prop(bindings, GENERATED_PROP_ID_NAVIGATION_BACK)) {
                struct plan_value back = plan_value_str(meta.back);
                struct plan_code back_code = plan_builder_constant(&self->b, &back);
                PUSH(bindings, lower_prop_row(GENERATED_PROP_ID_NAVIGATION_BACK, back_code, IMPLIED));
            }
            if (origins->some)
                routes_resize_origins(&origins->value, bindings->count);
        }
    } else if (self->route_entry_var.some) {
        struct slice entry_var = self->route_entry_var.value;
        if (self->declared_routes.some) {
            struct declared_routes_meta meta = self->declared_routes.value;
            struct expr key_expr = routes_entry_id_expr(entry_var, span);
            struct expr_option scroll_expr =
                declared_routes_meta_scroll_expr(&meta, entry_var, self->route_arm_name, span);
            if (!routes_has_prop(bindings, GENERATED_PROP_ID_NAVIGATION_KEY)) {
                struct plan_code key_code = {};
                if (!lower_lowerer_expr_code(self, &key_expr, scope, locals, &key_code, error))
                    return false;
                PUSH(bindings, lower_prop_row(GENERATED_PROP_ID_NAVIGATION_KEY, key_code, IMPLIED));
            }
            if (scroll_expr.some && !routes_has_prop(bindings, GENERATED_PROP_ID_NAVIGATION_SCROLL)) {
                struct plan_code scroll_code = {};
                if (!lower_lowerer_expr_code(self, &scroll_expr.value, scope, locals, &scroll_code, error))
                    return false;
                PUSH(bindings, lower_prop_row(GENERATED_PROP_ID_NAVIGATION_SCROLL, scroll_code, IMPLIED));
            }
            if (origins->some)
                routes_resize_origins(&origins->value, bindings->count);
        }
    }
    return true;
}

// routes.rs:248-470
void lower_lowerer_declare_routes(struct lower_lowerer *self, const struct ast_file *file) {
    if (!file->routes.some)
        return;
    const struct routes_decl *routes = &file->routes.value;
    struct slice_set names = {};
    EACH (e, routes_query_calls(file)) {
        const struct expr *call = *e;
        if (call->kind == EXPR_CALL && call->call.args.count > 1 && call->call.args.at[1].kind == EXPR_STR)
            slice_set_add(&names, call->call.args.at[1].str.text);
    }
    EACH (row, routes->rows)
        EACH (qp, row->query_params)
            slice_set_add(&names, qp->name);
    EACH (name, names)
        plan_builder_query_param(&self->b, *name);
    struct slice_u32_pair_list route_ids = {};
    EACH (row, routes->rows) {
        struct u32_option parent = {row->parent.some, (uint32_t)row->parent.value};
        uint32_t id = plan_builder_route(&self->b, row->name, row->pattern, parent, row->tab, row->notfound);
        PUSH(&route_ids, ((struct slice_u32_pair){row->name, id}));
        enum route_presentation presentation = ROUTE_PRESENTATION_PUSH;
        if (row->presentation.some) {
            struct slice word = row->presentation.value;
            if (slice_is(word, "inspector")) {
                plan_builder_route_inspector(&self->b, id);
                presentation = ROUTE_PRESENTATION_SHEET;
            } else if (slice_is(word, "modal")) {
                presentation = ROUTE_PRESENTATION_SHEET;
            } else if (slice_is(word, "fullscreen")) {
                presentation = ROUTE_PRESENTATION_FULL_SCREEN;
            } else if (slice_is(word, "modal-on-compact")) {
                presentation = ROUTE_PRESENTATION_MODAL_ON_COMPACT;
            }
        }
        struct slice stops = {};
        struct slice_syntax_span_pair_option picked = routes_detents(row, self->cx.android_target);
        if (picked.some)
            stops = picked.value.first;
        plan_builder_set_route_presentation(&self->b, id, presentation, stops);
        struct slice undimmed = {};
        bool edge_attached = false;
        struct bool_option scroll_expands = {};
        struct bool_option width_follows = {};
        struct bool_option form = {};
        struct f64_syntax_span_pair_option width = {};
        EACH (field, row->fields) {
            if (slice_is(field->name, "sizing") && field->value.kind == EXPR_STR)
                form = (struct bool_option){true, slice_is(field->value.str.text, "form")};
            else if (slice_is(field->name, "width") && field->value.kind == EXPR_NUMBER)
                width = (struct f64_syntax_span_pair_option){true, {field->value.number.value, field->span}};
            else if (slice_is(field->name, "undimmed") && field->value.kind == EXPR_STR)
                undimmed = field->value.str.text;
            else if (slice_is(field->name, "edgeAttached") && field->value.kind == EXPR_BOOL)
                edge_attached = field->value.bool_.value;
            else if (slice_is(field->name, "scrollExpands") && field->value.kind == EXPR_BOOL)
                scroll_expands = (struct bool_option){true, field->value.bool_.value};
            else if (slice_is(field->name, "widthFollowsPreferredContentSize")
                     && field->value.kind == EXPR_BOOL)
                width_follows = (struct bool_option){true, field->value.bool_.value};
        }
        plan_builder_route_sheet_options(&self->b, id, undimmed, edge_attached, scroll_expands,
                                         width_follows);
        if (form.some) {
            if (self->sites && width.some && !self->sites->form_width.some)
                self->sites->form_width = (struct syntax_span_option){true, width.value.second};
            plan_builder_route_sheet_size(&self->b, id, form.value,
                                          (struct f64_option){width.some, width.value.first});
        }
        if (row->split) {
            uint32_t split_width = width.some ? routes_saturating_u32(width.value.first) : 320;
            // Zero keeps an omitted threshold distinct from an authored 600.
            uint32_t min_width = routes_number_attr(&row->fields, TEXT("minWidth"));
            uint32_t min_pane = routes_number_attr(&row->fields, TEXT("minPane"));
            uint32_t max_pane = routes_number_attr(&row->fields, TEXT("maxPane"));
            plan_builder_route_split_bounds(&self->b, id, split_width, min_width, min_pane, max_pane);
        }
        const struct ast_attr *window = routes_attr_named(&row->fields, TEXT("window"));
        uint32_t policy = 0;
        if (window && window->value.kind == EXPR_IDENT) {
            struct slice word = window->value.ident.name;
            if (slice_is(word, "reuse"))
                policy = 1;
            else if (slice_is(word, "single"))
                policy = 2;
            else if (slice_is(word, "new"))
                policy = 3;
        }
        if (policy)
            plan_builder_route_window(&self->b, id, policy);
        EACH (pp, row->path_params) {
            struct slice enum_values = {};
            enum route_param_kind kind = routes_param_kind(file, &pp->kind, &enum_values);
            plan_builder_route_param(&self->b, id, pp->name, false, kind, true, true, TEXT(""), enum_values);
        }
        EACH (qp, row->query_params) {
            struct slice enum_values = {};
            enum route_param_kind kind = routes_param_kind(file, &qp->kind, &enum_values);
            struct slice default_value = qp->default_value.some ? qp->default_value.value : (struct slice){};
            plan_builder_route_param(&self->b, id, qp->name, true, kind, qp->identity,
                                     !qp->default_value.some, default_value, enum_values);
        }
        struct render_policy_activate_policy_paint_policy_triple policies = {};
        struct lower_error error = {};
        if (routes_route_policy(row, &policies, &error))
            plan_builder_set_route_policy(&self->b, id, policies.first, policies.second, policies.third);
        else
            PUSH(&self->errors, error);
        // @ref LLP 1048.000 D2, LLP 1235 D2 — either a pre-evaluated pure static
        // `pages=<expr>` list (stored as `pages = "@static"`, `pages_args = [slugs...]`)
        // or an external `pages=source(lit...)` call.
        const struct ast_attr *pages = routes_attr_named(&row->fields, TEXT("pages"));
        struct slice_list_option static_slugs = ast_file_route_static_pages(file, row->name);
        if (static_slugs.some) {
            struct plan_value_list values = {};
            EACH (slug, static_slugs.value)
                PUSH(&values, plan_value_str(*slug));
            plan_builder_set_route_pages(&self->b, id, STATIC_PAGES, values);
        } else if (pages && pages_is_external_pages_call(&pages->value, &self->types->shapes)) {
            if (pages->value.kind == EXPR_CALL) {
                struct plan_value_list args = {};
                EACH (arg, pages->value.call.args) {
                    struct plan_value value = {PLAN_VALUE_UNIT};
                    if (arg->kind == EXPR_NUMBER)
                        value = (struct plan_value){PLAN_VALUE_NUMBER, .number = arg->number.value};
                    else if (arg->kind == EXPR_STR)
                        value = plan_value_str(arg->str.text);
                    else if (arg->kind == EXPR_BOOL)
                        value = (struct plan_value){PLAN_VALUE_BOOL, .bool_ = arg->bool_.value};
                    PUSH(&args, value);
                }
                plan_builder_set_route_pages(&self->b, id, pages->value.call.name, args);
            }
        }
    }
    EACH (rd, routes->redirects) {
        const struct slice_u32_pair *target = routes_route_named(route_ids, rd->to_route);
        if (!target)
            continue;
        const struct route_decl *target_row = &routes->rows.at[target->second];
        struct slice_list params = {};
        EACH (segment, slice_split(target_row->pattern, TEXT("/"))) {
            struct slice param = {};
            if (slice_strip_prefix(*segment, TEXT(":"), &param))
                PUSH(&params, format("{}={}", param, param));
        }
        struct slice param_map = slice_join(params, TEXT(","));
        plan_builder_redirect(&self->b, rd->from_pattern, target->second, param_map, rd->status);
    }
    // @ref LLP 1116.009 D2 — the `notfound` the compiler writes: the
    // table `contract_types::routes` checked, in the plan.
    if (notfound_implicit_notfound(file))
        plan_builder_route(&self->b, TEXT("notfound"), TEXT(""), (struct u32_option){}, false, true);
    // expand inserted this root slot before all authored/lifted states.
    plan_builder_set_router(&self->b, self->slots.at[0]);
}
