// contract/lower/src/anatomy/platform.rs
#include "../lower.h"

static const struct slice PLATFORM_HOST_1[] = {TEXT("exactDelivery"), TEXT("exactSurface"),
                                               TEXT("exactCanvasPerformance")};
const struct slice_list PLATFORM_HOST = {(void *)PLATFORM_HOST_1, 3, 0};

// A node still to walk, with the slots that fill it.
struct platform_pending {
    const struct ast_node *node;
    struct size_list active;
};
LIST(platform_pending_list, struct platform_pending);

// One `fn`'s reads and returned parameters in a pass of the fixed point.
struct platform_returns {
    struct size_list reads;
    struct size_list returns;
};
LIST(platform_returns_list, struct platform_returns);

static const struct ast_binding *platform_binding(struct ast_binding_list bindings, struct slice name) {
    EACH (b, bindings)
        if (slice_equal(b->name, name))
            return b;
    return nullptr;
}

static bool platform_has_param(struct slice_size_pair_list params, struct slice name, size_t i) {
    EACH (p, params)
        if (p->second == i && slice_equal(p->first, name))
            return true;
    return false;
}

// The order of the reads before they are compared: by source, then by position.
static int platform_read_order(const void *a, const void *b) {
    const struct syntax_span *x = a, *y = b;
    if (x->source_id != y->source_id)
        return x->source_id < y->source_id ? -1 : 1;
    if (x->line != y->line)
        return x->line < y->line ? -1 : 1;
    if (x->col != y->col)
        return x->col < y->col ? -1 : 1;
    return 0;
}

static struct lower_error platform_refuse(struct slice what, struct slice comp, struct syntax_span span) {
    return (struct lower_error){TEXT("lower-library-platform"),
                                format("{} in `{}` reads the host a library runs on: a library never forks "
                                       "per OS; read dimensions, media "
                                       "preferences, page facts or capabilities instead",
                                       what, comp),
                                span};
}

// The bindings of `bindings` that name a viewport, added to `held`.
static void platform_add_viewport_bindings(const struct scan *scan, struct ast_binding_list bindings,
                                           struct slice_list *held) {
    EACH (b, bindings)
        if (!slice_list_has(*held, b->name) && scan_viewport(scan, &b->expr, *held))
            PUSH(held, b->name);
}

// platform.rs:26-71
// A package can supply an inject through a slot even when the app writes both uses. A named fill
// keeps the caller's providers.
struct slice_platform_source_list_map platform_callers(const struct ast_file *file,
                                                       struct ast_component_ref_bool_pair_list components) {
    struct slice_platform_source_list_map callers = {};
    struct slice_size_map slots = {};
    for (uint32_t i = 0; i < components.count; i++) {
        const struct ast_component *c = components.at[i].first;
        if (c->exposes.count)
            slice_size_map_put(&slots, c->name, i);
        EACH (node, ast_node_walk(c->view)) {
            if ((*node)->kind == AST_NODE_USE) {
                struct platform_source_list *sources =
                    slice_platform_source_list_map_entry(&callers, (*node)->use.name, nullptr);
                PUSH(sources, ((struct platform_source){PLATFORM_SOURCE_VIEW, .view = i}));
            }
        }
    }
    if (!slots.count)
        return callers;
    struct slice_set rendered = ast_file_child_renderers(file);
    EACH (c, file->components) {
        struct platform_pending_list pending = {};
        EACH (root, c->view)
            PUSH(&pending, ((struct platform_pending){root, {}}));
        while (pending.count) {
            struct platform_pending top = *POP(&pending);
            const struct ast_node *node = top.node;
            if (node->kind != AST_NODE_USE) {
                EACH (child, ast_node_children(node))
                    PUSH(&pending, ((struct platform_pending){*child, size_list_clone(top.active)}));
                continue;
            }
            struct platform_source_list *parents =
                slice_platform_source_list_map_entry(&callers, node->use.name, nullptr);
            if (!c->params.package.some)
                PUSH(parents, ((struct platform_source){PLATFORM_SOURCE_APP, .app = c}));
            EACH (slot, top.active)
                PUSH(parents, ((struct platform_source){PLATFORM_SOURCE_SLOT, .slot = *slot}));
            EACH (child, node->use.children) {
                struct size_list fill = size_list_clone(top.active);
                if (child->kind != AST_NODE_SECTION) {
                    if (!slice_set_has(rendered, node->use.name))
                        continue;
                    size_t *slot = slice_size_map_get(slots, node->use.name);
                    if (slot)
                        PUSH(&fill, *slot);
                }
                PUSH(&pending, ((struct platform_pending){child, fill}));
            }
        }
    }
    return callers;
}

// platform.rs:75-136
// Trace providers across packages. Only library components (marked true) can emit a
// `lower-library-platform` diagnostic.
struct lower_error_list platform_check(const struct ast_file *file,
                                       struct ast_component_ref_bool_pair_list components) {
    struct platform_summary_list fns = platform_summaries(file);
    struct scan scan = {fns};
    struct slice_platform_source_list_map callers = platform_callers(file, components);
    // Which injects hold the viewport, to a fixed point: a provide may
    // pass on an injected one.
    struct size_slice_pair_list injected = {};
    struct slice_list_slice_size_pair_list_pair_list helds = {};
    for (;;) {
        helds = (struct slice_list_slice_size_pair_list_pair_list){};
        for (uint32_t i = 0; i < components.count; i++)
            PUSH(&helds, platform_held(&scan, components.at[i].first, injected, i));
        struct size_slice_pair_list next = {};
        for (uint32_t i = 0; i < components.count; i++) {
            const struct ast_component *c = components.at[i].first;
            EACH (p, c->injects)
                if (platform_provided(&scan, components, helds, callers, i, p->name))
                    PUSH(&next, ((struct size_slice_pair){i, p->name}));
        }
        if (size_slice_pair_list_equal(next, injected))
            break;
        injected = next;
    }
    struct lower_error_list out = {};
    for (uint32_t i = 0; i < components.count; i++) {
        const struct ast_component *c = components.at[i].first;
        if (!components.at[i].second)
            continue;
        EACH (r, c->resources)
            if (slice_list_has(PLATFORM_HOST, r->source))
                PUSH(&out, platform_refuse(format("the resource `{}` of `{}`", r->name, r->source), c->name,
                                           r->span));
        struct platform_found found = {};
        platform_visit(&scan, c, helds.at[i].first, helds.at[i].second, &found);
        SORT(&found.reads, platform_read_order);
        uint32_t kept = 0;
        for (uint32_t k = 0; k < found.reads.count; k++)
            if (!kept || !syntax_span_equal(found.reads.at[kept - 1], found.reads.at[k]))
                found.reads.at[kept++] = found.reads.at[k];
        found.reads.count = kept;
        EACH (s, found.reads)
            PUSH(&out, platform_refuse(TEXT("`displayMode` of `exactViewport`"), c->name, *s));
    }
    return out;
}

// platform.rs:149-197
// Walk all of `c`'s expressions with `held` the names holding the viewport, each action's tainted
// parameters `params` added to its own.
void platform_visit(const struct scan *scan, const struct ast_component *c, struct slice_list held,
                    struct slice_size_pair_list params, struct platform_found *f) {
    struct slice_list actions = {};
    EACH (a, c->actions)
        PUSH(&actions, a->name);
    struct platform_cx cx = {scan, actions, f};
    platform_cx_nodes(&cx, c->view, held);
    EACH (b, ast_component_bindings(c))
        platform_cx_expr(&cx, &(*b)->expr, held);
    EACH (r, c->resources)
        EACH (e, r->args)
            platform_cx_expr(&cx, e, held);
    EACH (q, c->sequences) {
        if (q->gate.some)
            platform_cx_expr(&cx, &q->gate.value, held);
        if (q->key.some)
            platform_cx_expr(&cx, &q->key.value, held);
        platform_cx_expr(&cx, &q->tracks, held);
        EACH (o, q->options)
            platform_cx_expr(&cx, &o->second, held);
    }
    EACH (t, c->tasks) {
        if (t->gate.some)
            platform_cx_expr(&cx, &t->gate.value, held);
        if (t->key.some)
            platform_cx_expr(&cx, &t->key.value, held);
        platform_cx_expr(&cx, &t->timer.first, held);
    }
    EACH (a, c->actions) {
        struct slice_list own = slice_list_clone(held);
        for (uint32_t i = 0; i < a->params.count; i++) {
            struct slice name = a->params.at[i].name;
            if (platform_has_param(params, a->name, i))
                PUSH(&own, name);
            else
                RETAIN(h, &own, !slice_equal(*h, name));
        }
        platform_cx_stmts(&cx, a->body, own);
    }
}

// platform.rs:203-242
// The names in component `i` that hold the viewport: its `exactViewport` resources, its injects in
// `injected`, and, to a fixed point, a derive or state whose value is one, a state an action assigns
// one, an action's parameter a call passes one (kept per action).
struct slice_list_slice_size_pair_list_pair platform_held(const struct scan *scan,
                                                          const struct ast_component *c,
                                                          struct size_slice_pair_list injected, size_t i) {
    struct slice_list held = {};
    EACH (r, c->resources)
        if (slice_equal(r->source, TEXT("exactViewport")))
            PUSH(&held, r->name);
    EACH (p, injected)
        if (p->first == i)
            PUSH(&held, p->second);
    struct slice_size_pair_list params = {};
    for (;;) {
        uint32_t held_before = held.count, params_before = params.count;
        platform_add_viewport_bindings(scan, c->states, &held);
        platform_add_viewport_bindings(scan, c->derives, &held);
        struct platform_found found = {};
        platform_visit(scan, c, held, params, &found);
        EACH (s, found.states)
            if (!slice_list_has(held, *s))
                PUSH(&held, *s);
        EACH (p, found.params)
            if (!platform_has_param(params, p->first, p->second))
                PUSH(&params, *p);
        if (held.count == held_before && params.count == params_before)
            break;
    }
    return (struct slice_list_slice_size_pair_list_pair){held, params};
}

// platform.rs:251-290
// Whether inject `name` of component `i` holds the viewport: its nearest provider in a package, on any
// path a use of it takes, provides one. Only the writer's view can relay an ambient binding through a
// fill.
bool platform_provided(const struct scan *scan, struct ast_component_ref_bool_pair_list components,
                       struct slice_list_slice_size_pair_list_pair_list helds,
                       struct slice_platform_source_list_map callers, size_t i, struct slice name) {
    struct slice_list pending = {};
    PUSH(&pending, components.at[i].first->name);
    struct slice_set seen = {};
    while (pending.count) {
        struct slice component = *POP(&pending);
        if (!slice_set_add(&seen, component))
            continue;
        struct platform_source_list *parents = slice_platform_source_list_map_get(callers, component);
        if (!parents)
            continue;
        EACH (parent, *parents) {
            if (parent->kind == PLATFORM_SOURCE_APP) {
                if (!platform_binding(parent->app->provides, name))
                    PUSH(&pending, parent->app->name);
                continue;
            }
            bool view = parent->kind == PLATFORM_SOURCE_VIEW;
            size_t j = view ? parent->view : parent->slot;
            const struct ast_component *owner = components.at[j].first;
            const struct ast_binding *b = platform_binding(view ? owner->provides : owner->exposes, name);
            if (b) {
                if (scan_viewport(scan, &b->expr, helds.at[j].first))
                    return true;
            } else if (view) {
                PUSH(&pending, owner->name);
            }
        }
    }
    return false;
}

// platform.rs:301-350
// Every `fn`'s summary, to a fixed point.
struct platform_summary_list platform_summaries(const struct ast_file *file) {
    struct platform_summary_list all = {};
    EACH (f, file->fns)
        PUSH(&all, ((struct platform_summary){f->name, {}, {}}));
    for (;;) {
        struct platform_returns_list next = {};
        EACH (f, file->fns) {
            struct scan scan = {all};
            struct platform_returns out = {};
            for (uint32_t i = 0; i < f->params.count; i++) {
                struct slice_list held = {&f->params.at[i].name, 1, 1};
                struct platform_found found = {};
                struct platform_cx cx = {&scan, {}, &found};
                platform_cx_expr(&cx, &f->body, held);
                if (found.reads.count)
                    PUSH(&out.reads, i);
                if (scan_viewport(&scan, &f->body, held))
                    PUSH(&out.returns, i);
            }
            PUSH(&next, out);
        }
        bool changed = false;
        for (uint32_t i = 0; i < all.count; i++)
            if (!size_list_equal(all.at[i].reads, next.at[i].reads)
                || !size_list_equal(all.at[i].returns, next.at[i].returns))
                changed = true;
        for (uint32_t i = 0; i < all.count; i++) {
            all.at[i].reads = next.at[i].reads;
            all.at[i].returns = next.at[i].returns;
        }
        if (!changed)
            break;
    }
    return all;
}
