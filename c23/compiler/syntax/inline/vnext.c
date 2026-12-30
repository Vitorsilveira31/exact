// contract/syntax/src/inline/vnext.rs
#include "../syntax.h"

static struct ast_node_list vnext_panel_arm(uint32_t tag, struct ast_node_list then, struct syntax_span span);
static void vnext_push_element(struct slice tag, struct expr_list positional, struct element_attrs made,
                               struct ast_node_list children, struct syntax_span span,
                               struct subst_expr *subst, struct ctx *ctx, struct ast_node_list *out);

// Stores a default value of an inject, under its name.
static void vnext_bind_default(void *context, struct slice name, struct expr value) {
    slice_expr_map_put(context, name, value);
}

// Replaces the values of the defaults in `e`.
static void vnext_replace(struct expr *e, struct slice_expr_map defaults) {
    *e = subst_values(e, defaults);
}

// vnext.rs:17-72
struct slice_expr_map vnext_root_defaults(bool app_root, struct ast_component *root, struct ctx *ctx) {
    struct slice_expr_map defaults = {};
    if (!app_root || root->injects.count == 0)
        return defaults;
    bool typed = ctx->mode.kind == ARMS_EXPANSION_TYPED;
    use_node_bind_injects(&ctx->file->components.at[0], root->span, ctx, typed, vnext_bind_default,
                          &defaults);
    EACH (b, root->states)
        vnext_replace(&b->expr, defaults);
    EACH (b, root->derives)
        vnext_replace(&b->expr, defaults);
    EACH (action, root->actions) {
        struct subst_expr subst = subst_expr_into_calls(subst_expr_values(defaults, ctx->records), defaults);
        EACH (p, action->params)
            subst_expr_shadow(&subst, p->name);
        action->body = subst_stmts(action->body, &subst, (struct slice_slice_map){});
    }
    EACH (r, root->resources) {
        if (r->gate.some)
            vnext_replace(&r->gate.value, defaults);
        struct subst_expr subst = subst_expr_values(defaults, ctx->records);
        if (r->each.some) {
            vnext_replace(&r->each.value.list, defaults);
            subst_expr_shadow(&subst, r->each.value.item);
            if (r->each.value.key.some)
                r->each.value.key.value = subst_expr_expr(&r->each.value.key.value, &subst);
        }
        struct expr_list_resource_pages_option_pair request = subst_request(r, &subst);
        r->args = request.first;
        r->pages = request.second;
    }
    EACH (t, root->tasks) {
        // Its options are literals: an inject named `idle` cannot bind `wait=idle`.
        if (t->gate.some)
            vnext_replace(&t->gate.value, defaults);
        if (t->key.some)
            vnext_replace(&t->key.value, defaults);
        vnext_replace(&t->timer.first, defaults);
    }
    EACH (s, root->sequences) {
        if (s->gate.some)
            vnext_replace(&s->gate.value, defaults);
        if (s->key.some)
            vnext_replace(&s->key.value, defaults);
        vnext_replace(&s->tracks, defaults);
        EACH (option, s->options)
            vnext_replace(&option->second, defaults);
    }
    return defaults;
}

// Whether a view holds a call that must be expanded: one that is not compiled, one the
// site filter excludes, or a condition that folds. A child of a slot or of `children`
// makes the answer false, because such a body keeps its yields for the caller.
static bool vnext_needs_expansion(struct ast_node_list view, struct slice_set compiled,
                                  bool (*sites)(void *context, struct slice, struct syntax_span, bool),
                                  void *context, bool folds) {
    bool expand = false;
    struct ast_node_list_list pending = {};
    struct bool_list popovers = {};
    PUSH(&pending, view);
    PUSH(&popovers, false);
    while (pending.count) {
        struct ast_node_list nodes = *POP(&pending);
        bool popover = *POP(&popovers);
        EACH (node, nodes) {
            bool child_popover = popover;
            switch (node->kind) {
            case AST_NODE_CHILDREN:
            case AST_NODE_SLOT:
                return false;
            case AST_NODE_ELEMENT:
                child_popover = vnext_is_popover(node->element.attrs);
                break;
            case AST_NODE_USE:
                expand |= !slice_set_has(compiled, node->use.name)
                          || (sites && !sites(context, node->use.name, node->use.span, popover));
                break;
            case AST_NODE_WHEN:
                expand |= folds && arms_settled(&node->when.cond).some;
                break;
            default:
                break;
            }
            struct ast_node_list_list lists = ast_node_child_lists(node);
            EACH (list, lists)
                if (list->count) {
                    PUSH(&pending, *list);
                    PUSH(&popovers, child_popover);
                }
        }
    }
    return expand;
}

// vnext.rs:77-139
struct slice_instance_list_map_syntax_error_list_pair vnext_inline_non_compiled_body_uses(
    struct ast_file *called, struct slice_set compiled,
    bool (*sites)(void *context, struct slice, struct syntax_span, bool), void *context,
    struct bool_arms_expansion_pair flags) {
    struct syntax_error_list errors = {};
    struct slice_instance_list_map instances = {};
    // Expand each body as the root without injecting the app's router slot.
    struct routes_decl_option routes = TAKE(&called->routes);
    bool folds = !arms_expansion_owning(flags.second);
    for (uint32_t idx = 1; idx < called->components.count; idx++) {
        struct ast_component *c = &called->components.at[idx];
        if (!slice_set_has(compiled, c->name)
            || !vnext_needs_expansion(c->view, compiled, sites, context, folds))
            continue;
        struct ast_component body = ast_component_clone(c);
        struct ast_component root = REPLACE(&called->components.at[0], body);
        struct expanded_syntax_error_list_pair sub = owned_expand_prepared(
            called, flags, (struct slice_set_option){true, compiled}, sites, context, false);
        called->components.at[0] = root;
        c = &called->components.at[idx];
        if (sub.second.count == 0 && sub.first.root.states.count == c->states.count
            && sub.first.root.actions.count == c->actions.count
            && sub.first.root.resources.count == c->resources.count
            && sub.first.root.mutations.count == c->mutations.count) {
            c->view = sub.first.root.view;
            slice_instance_list_map_put(&instances, c->name, sub.first.instances);
        } else {
            EXTEND(&errors, sub.second);
        }
    }
    called->routes = routes;
    return (struct slice_instance_list_map_syntax_error_list_pair){instances, errors};
}

// vnext.rs:142-144
bool vnext_is_popover(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (slice_is(a->name, "popover"))
            return true;
    return false;
}

// The arguments of the children of an element whose region arm is inlined.
struct element_children {
    struct ast_node_list children;
    struct subst_expr *subst;
};

static bool vnext_inline_children(void *context, struct ctx *ctx, struct ast_node_list *out,
                                  struct syntax_error *error) {
    const struct element_children *arm = context;
    return inline_nodes(arm->children, arm->subst, ctx, out, error);
}

// vnext.rs:158-210
bool vnext_inline_element(struct slice tag, struct expr_list positional, struct ast_attr_list attrs,
                          struct ast_node_list children, struct syntax_span span, struct subst_expr *subst,
                          struct ctx *ctx, struct ast_node_list *out, struct syntax_error *error) {
    bool check_panel = ctx->tabs && children.count > 0;
    struct element_attrs made = vnext_element_attrs(attrs, check_panel, subst);
    // A virtualized list that is a panel waits whole
    // (`exact_runner::instance::panel_sites`); its one `for`
    // already owns its rows' state, and must stay its one child.
    bool panel = check_panel && made.tabpanel && !made.virtualized;
    bool tabs = ctx->tabs;
    // Lowering supplies the root's Back binding even when it names no control.
    if (TAKE(&ctx->first_root)) {
        ctx->tabs = made.nav_key || ctx->declared_router.some;
    } else if (made.nav_key) {
        ctx->tabs = false;
    }
    bool popover = ctx->popover_child;
    ctx->popover_child = ctx->compiled_sites != nullptr && vnext_is_popover(attrs);
    bool blocked = ctx->row_blocked;
    ctx->row_blocked |= made.virtualized;
    bool virtual_panel = ctx->virtual_panel;
    ctx->virtual_panel |= made.tabpanel && made.virtualized;
    // @ref LLP 1075.003 §9.14 — a tab panel's contents are made
    // when its tab is first selected: they are one arm, which
    // owns the state of the children used in it, as an `if`'s
    // arm does, so that state starts when the tab is built.
    struct ast_node_list kids = {};
    if (panel) {
        uint32_t arm_tag = ctx_tag(ctx);
        struct element_children arm = {children, subst};
        struct ast_node_list then = {};
        if (!ctx_in_arm(ctx, arm_tag, 0, (struct gate){.kind = GATE_LOCAL}, vnext_inline_children, &arm,
                        &then, error))
            return false;
        kids = vnext_panel_arm(arm_tag, then, span);
    } else {
        bool in_element = REPLACE(&ctx->in_element, true);
        bool ok = inline_nodes(children, subst, ctx, &kids, error);
        ctx->in_element = in_element;
        if (!ok)
            return false;
    }
    ctx->virtual_panel = virtual_panel;
    ctx->row_blocked = blocked;
    ctx->popover_child = popover;
    ctx->tabs = tabs;
    vnext_push_element(tag, positional, made, kids, span, subst, ctx, out);
    return true;
}

// A substitution of one expression, for the attributes and positional arguments of an element.
static struct expr vnext_subst_one(void *context, const struct expr *e) {
    return subst_expr_expr(e, context);
}

// A literal through the type ascriptions typed expansion
// puts on a prop's argument (`expand_typed`), so both
// expansions make the same arm.
static const struct expr *vnext_literal(const struct expr *e) {
    while (e->kind == EXPR_TYPED)
        e = e->typed.value;
    return e;
}

// Consumes `rest` as the text that `e` writes, when it writes a prefix of it.
// Substituting a prop can leave typed strings inside a constant template.
// Consume the expected role directly so a dynamic expression never matches.
static struct slice_option vnext_strip_literal(const struct expr *e, struct slice rest) {
    e = vnext_literal(e);
    switch (e->kind) {
    case EXPR_STR:
        if (slice_strip_prefix(rest, e->str.text, &rest))
            return (struct slice_option){true, rest};
        return (struct slice_option){};
    case EXPR_TEMPLATE:
        EACH (part, e->template.parts) {
            if (part->kind == TEMPLATE_PART_TEXT) {
                if (!slice_strip_prefix(rest, part->text, &rest))
                    return (struct slice_option){};
            } else {
                struct slice_option inner = vnext_strip_literal(&part->expr, rest);
                if (!inner.some)
                    return (struct slice_option){};
                rest = inner.value;
            }
        }
        return (struct slice_option){true, rest};
    default:
        return (struct slice_option){};
    }
}

// vnext.rs:213-273
struct element_attrs vnext_element_attrs(struct ast_attr_list attrs, bool check_panel,
                                         struct subst_expr *subst) {
    struct element_attrs made = {};
    EACH (a, attrs) {
        struct expr value = rename_map_attr_value(a, vnext_subst_one, subst);
        if (value.kind == EXPR_NONE && sizing_is_choice(&a->value)) {
            const struct expr *own = sizing_unsized_value(&a->value);
            if (own->kind == EXPR_NONE)
                continue;
            // `none` alone has no type. The size that it clears gives it one.
            struct expr *cleared = BOX(value);
            struct expr *kept = BOX(subst_expr_expr(own, subst));
            value = (struct expr){
                EXPR_TERNARY,
                .ternary = {BOX((struct expr){EXPR_BOOL, .bool_ = {true, a->span}}), cleared, kept, a->span}};
        }
        const struct expr *lit = vnext_literal(&value);
        bool literal_false = lit->kind == EXPR_BOOL && !lit->bool_.value;
        if (slice_is(a->name, "navigationKey")) {
            made.nav_key = true;
        } else if (slice_is(a->name, "virtualized") && !literal_false) {
            made.virtualized = true;
        } else if (check_panel && slice_is(a->name, "role")) {
            struct slice_option role = vnext_strip_literal(&value, TEXT("tabpanel"));
            if (role.some && role.value.length == 0)
                made.tabpanel = true;
        }
        PUSH(&made.attrs,
             ((struct ast_attr){.name = a->name, .value = value, .span = a->span, .written = a->written}));
    }
    return made;
}

// vnext.rs:276-284
static struct ast_node_list vnext_panel_arm(uint32_t tag, struct ast_node_list then,
                                            struct syntax_span span) {
    return LIST_OF(
        struct ast_node_list,
        ((struct ast_node){
            .kind = AST_NODE_WHEN,
            .when = {.tag = tag, .cond = {EXPR_BOOL, .bool_ = {true, span}}, .then = then, .span = span}}));
}

// vnext.rs:288-331
static void vnext_push_element(struct slice tag, struct expr_list positional, struct element_attrs made,
                               struct ast_node_list children, struct syntax_span span,
                               struct subst_expr *subst, struct ctx *ctx, struct ast_node_list *out) {
    // The list measures one flow element. A retained component call has no element
    // of its own until its factory runs.
    if (made.virtualized && children.count == 1 && children.at[0].kind == AST_NODE_EACH) {
        struct ast_node_list *body = &children.at[0].each.body;
        if (body->count == 1 && body->at[0].kind == AST_NODE_USE
            && ctx->file->components.at[*slice_size_map_get(ctx->component_index, body->at[0].use.name)]
                   .tasks.count) {
            struct ast_node_list kept = TAKE(body);
            PUSH(body,
                 ((struct ast_node){
                     .kind = AST_NODE_ELEMENT,
                     .element = {
                         .tag = TEXT("column"), .children = kept, .span = span, .instance = ctx->instance}}));
        }
    }
    struct expr_list mapped = {};
    EACH (e, positional)
        PUSH(&mapped, rename_map_positional(tag, e, vnext_subst_one, subst));
    PUSH(out, ((struct ast_node){.kind = AST_NODE_ELEMENT,
                                 .element = {.tag = tag,
                                             .positional = mapped,
                                             .attrs = made.attrs,
                                             .children = children,
                                             .span = span,
                                             .instance = ctx->instance}}));
}

// vnext.rs:336-386
bool vnext_inline_fill(struct slice_option slot_name, struct syntax_span span, struct ctx *ctx,
                       struct ast_node_list *out, struct syntax_error *error) {
    struct inline_fill *fill = ctx->fill;
    if (!fill) {
        if (slot_name.some) {
            struct slice message = format("`@{}` belongs in a component that declares `slot {}`",
                                          slot_name.value, slot_name.value);
            ctx_refuse(ctx, TEXT("syntax-children-without-slot"), message, span);
        } else {
            ctx_refuse(ctx, TEXT("syntax-children-without-slot"),
                       TEXT("`children` belongs in a component that declares `slot`"), span);
        }
        return true;
    }
    if (fill->unknown) {
        PUSH(out, ((struct ast_node){.kind = AST_NODE_CHILDREN, .children = {.span = span}}));
        return true;
    }
    const struct ast_node_list *nodes = &fill->nodes;
    if (slot_name.some) {
        nodes = slice_ast_node_list_map_get(fill->named, slot_name.value);
        if (!nodes)
            return true;
    }
    if (ctx_overdrawn(ctx, fill->instance, *nodes))
        return true;
    size_t depth = fill->provider_depth;
    struct provided_list hidden = COPY(SUBLIST(ctx->provides, depth, ctx->provides.count));
    ctx->provides.count = depth;
    if (!slot_name.some)
        EXTEND(&ctx->provides, fill->exposes);
    struct inline_fill *outer_fill = REPLACE(&ctx->fill, fill->outer);
    uint32_t outer_instance = REPLACE(&ctx->instance, fill->instance);
    struct slice_list outer_path = REPLACE(&ctx->path, slice_list_clone(fill->path));
    struct subst_expr site = subst_expr_with_resources(
        subst_expr_with_value_only(subst_expr_new(fill->subst, ctx->records), fill->value_only),
        &fill->resources);
    struct ast_node_list inlined_nodes = *nodes;
    if (fill->local_ids) {
        inlined_nodes = ast_node_list_clone(*nodes);
        local_ids_qualify_fill(&inlined_nodes, ctx->instances.count, ctx->slot_keys);
    }
    struct ast_node_list body = {};
    bool ok = inline_nodes(inlined_nodes, &site, ctx, &body, error);
    if (ctx->provides.count > depth)
        ctx->provides.count = depth;
    EXTEND(&ctx->provides, hidden);
    ctx->fill = outer_fill;
    ctx->instance = outer_instance;
    ctx->path = outer_path;
    if (!ok)
        return false;
    EXTEND(out, body);
    return true;
}
