// contract/cli/src/symbols/hints.rs
#include "../driver.h"

struct hints_context {
    struct slice refused;
    bool call;
};

// A view or provider hit: whether the refused name was found, and the spelling it suggests.
struct hints_hit {
    bool found;
    struct slice_option candidate;
};

struct hints_site {
    uint32_t instance;
    struct syntax_span span;
};

struct hints_site_option {
    bool some;
    struct hints_site value;
};

struct hints_resolved {
    struct syntax_span span;
    struct slice name;
};
LIST(hints_resolved_list, struct hints_resolved);

static bool hints_is_ascii(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        if ((uint8_t)text.at[i] >= 0x80)
            return false;
    return true;
}

static const struct ast_component *hints_component(const struct ast_file *file, struct slice name) {
    EACH (c, file->components)
        if (slice_equal(c->name, name))
            return c;
    return nullptr;
}

static const struct ast_binding *hints_exposed(const struct ast_component *c, struct slice name) {
    EACH (b, c->exposes)
        if (slice_equal(b->name, name))
            return b;
    return nullptr;
}

static bool hints_has_prop(const struct ast_component *c, struct slice name) {
    EACH (p, c->props)
        if (slice_equal(p->name, name))
            return true;
    return false;
}

static bool hints_has_inject(const struct ast_component *c, struct slice name) {
    EACH (p, c->injects)
        if (slice_equal(p->name, name))
            return true;
    return false;
}

static bool hints_has_param(const struct ast_component *c, struct slice name) {
    return hints_has_prop(c, name) || hints_has_inject(c, name);
}

static bool hints_has_fn(const struct ast_file *file, struct slice name) {
    EACH (f, file->fns)
        if (slice_equal(f->name, name))
            return true;
    return false;
}

// hints.rs:85-89
// `Some(TypeExpr::Action(..))`, or the legacy bare `action` when no shape of that name is declared.
static bool hints_action_type(const struct ast_file *file, const struct type_expr_option *ty) {
    if (!ty->some)
        return false;
    if (ty->value.kind == TYPE_EXPR_ACTION)
        return true;
    if (ty->value.kind != TYPE_EXPR_NAMED || !slice_is(ty->value.named.name, "action"))
        return false;
    EACH (shape, file->shapes)
        if (slice_is(shape->name, "action"))
            return false;
    return true;
}

// hints.rs:146-152
static bool hints_is_action_prop(const struct ast_file *file, const struct ast_component *target,
                                 struct slice name) {
    EACH (p, target->props)
        if (slice_equal(p->name, name) && hints_action_type(file, &p->ty))
            return true;
    return false;
}

// hints.rs:81-84
// The action that a handler of an element names, also where a condition turns it off.
static const struct expr *hints_action(const struct ast_attr *handler) {
    return syntax_switched_handler(handler->name, &handler->value).first;
}

// hints.rs:241-246
static struct slice_option hints_expression_name(const struct expr *e) {
    if (e->kind == EXPR_IDENT)
        return (struct slice_option){true, e->ident.name};
    if (e->kind == EXPR_CALL)
        return (struct slice_option){true, e->call.name};
    return (struct slice_option){};
}

static bool hints_names_is(const struct expr *e, struct slice name) {
    struct slice_option found = hints_expression_name(e);
    return found.some && slice_equal(found.value, name);
}

// hints.rs:135-143
// The attributes of an element, or of a use of a component the file declares, with that component.
static bool hints_node_attrs(const struct ast_file *file, const struct ast_node *node,
                             struct ast_attr_list *attrs, const struct ast_component **target) {
    *target = nullptr;
    if (node->kind == AST_NODE_ELEMENT) {
        *attrs = node->element.attrs;
        return true;
    }
    if (node->kind != AST_NODE_USE)
        return false;
    *target = hints_component(file, node->use.name);
    if (!*target)
        return false;
    *attrs = node->use.args;
    return true;
}

// hints.rs:110-115
// Whether `candidate` may be suggested for the misspelled `name`: not a local, and for a call not a
// status call, `path` or a function; and one spelling edit away.
static bool hints_fits(const struct ast_file *file, struct slice name, struct slice_list shadowed, bool call,
                       struct slice candidate) {
    if (slice_list_has(shadowed, candidate))
        return false;
    if (call
        && (slice_list_has(STATUS_CALLS, candidate) || slice_is(candidate, "path")
            || hints_has_fn(file, candidate)))
        return false;
    return spelling_one_spelling_edit(bytes_of_text(name), bytes_of_text(candidate));
}

// hints.rs:115-122
// Adds a fitting candidate to the suggestion. False when two different candidates fit: no suggestion.
static bool hints_offer(const struct ast_file *file, struct slice name, struct slice_list shadowed, bool call,
                        struct slice candidate, struct slice_option *found) {
    if (!hints_fits(file, name, shadowed, call, candidate))
        return true;
    if (found->some && !slice_equal(found->value, candidate))
        return false;
    *found = (struct slice_option){true, candidate};
    return true;
}

// hints.rs:101-107
static bool hints_offer_params(const struct ast_file *file, struct syntax_ast_param_list params,
                               struct slice name, struct slice_list shadowed, bool timer, bool call,
                               struct slice_option *found) {
    EACH (p, params)
        if ((!timer && hints_action_type(file, &p->ty))
            && !hints_offer(file, name, shadowed, call, p->name, found))
            return false;
    return true;
}

// hints.rs:90-125
// The one spelling that a misspelled `name` most plausibly meant among the actions and action props of `c`.
static struct slice_option hints_suggestion(const struct ast_file *file, const struct ast_component *c,
                                            struct slice name, struct slice_list shadowed, bool timer,
                                            bool call) {
    if (!hints_is_ascii(name) || name.length < 3 || name.length > 64)
        return (struct slice_option){};
    struct slice_option found = {};
    EACH (action, c->actions)
        if (!hints_offer(file, name, shadowed, call, action->name, &found))
            return (struct slice_option){};
    if (!hints_offer_params(file, c->props, name, shadowed, timer, call, &found)
        || !hints_offer_params(file, c->injects, name, shadowed, timer, call, &found))
        return (struct slice_option){};
    return found;
}

// hints.rs:126-225
// The view's hit on the refused action at `span`. A local shadows an action of the same name, so the
// locals in `shadowed` are kept for the suggestion.
static struct hints_hit hints_view(const struct ast_file *file, const struct ast_component *c,
                                   struct ast_node_list nodes, struct syntax_span span,
                                   struct slice_list *shadowed, struct hints_context context) {
    EACH (node, nodes) {
        struct ast_attr_list attrs = {};
        const struct ast_component *target = nullptr;
        if (hints_node_attrs(file, node, &attrs, &target)) {
            EACH (attr, attrs) {
                bool is_action = target ? hints_is_action_prop(file, target, attr->name)
                                        : slice_list_has(PAYLOAD_HANDLERS, attr->name);
                const struct expr *value = target ? &attr->value : hints_action(attr);
                if (!is_action || !syntax_span_equal(expr_span(value), span))
                    continue;
                struct slice_option name = hints_expression_name(value);
                if (!name.some || !slice_equal(name.value, context.refused) || hints_has_param(c, name.value))
                    continue;
                return (struct hints_hit){
                    true, hints_suggestion(file, c, name.value, *shadowed, false, context.call)};
            }
        }
        struct hints_hit found = {};
        switch (node->kind) {
        case AST_NODE_ELEMENT:
            found = hints_view(file, c, node->element.children, span, shadowed, context);
            break;
        case AST_NODE_USE:
            found = hints_view(file, c, node->use.children, span, shadowed, context);
            break;
        case AST_NODE_EACH: {
            uint32_t prev = shadowed->count;
            PUSH(shadowed, node->each.var);
            if (node->each.index.some)
                PUSH(shadowed, node->each.index.value);
            found = hints_view(file, c, node->each.body, span, shadowed, context);
            shadowed->count = prev;
            break;
        }
        case AST_NODE_MATCH: {
            uint32_t prev = shadowed->count;
            PUSH(shadowed, node->match.some.first);
            found = hints_view(file, c, node->match.some.second, span, shadowed, context);
            shadowed->count = prev;
            if (!found.found)
                found = hints_view(file, c, node->match.none, span, shadowed, context);
            break;
        }
        case AST_NODE_WHEN:
            found = hints_view(file, c, node->when.then, span, shadowed, context);
            if (!found.found)
                found = hints_view(file, c, node->when.otherwise, span, shadowed, context);
            break;
        case AST_NODE_MATCH_ARMS:
            EACH (arm, node->match_arms.arms) {
                uint32_t prev = shadowed->count;
                if (arm->pattern.kind == MATCH_PATTERN_VARIANT)
                    EACH (binding, arm->pattern.variant.bindings)
                        if (!slice_is(*binding, "_"))
                            PUSH(shadowed, *binding);
                found = hints_view(file, c, arm->body, span, shadowed, context);
                shadowed->count = prev;
                if (found.found)
                    break;
            }
            break;
        case AST_NODE_LET: {
            uint32_t prev = shadowed->count;
            PUSH(shadowed, node->let.name);
            found = hints_view(file, c, node->let.body, span, shadowed, context);
            shadowed->count = prev;
            break;
        }
        case AST_NODE_WITH_STYLE:
            found = hints_view(file, c, node->with_style.body, span, shadowed, context);
            break;
        case AST_NODE_SECTION:
            found = hints_view(file, c, node->section.body, span, shadowed, context);
            break;
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
        if (found.found)
            return found;
    }
    return (struct hints_hit){};
}

// hints.rs:227-240
// The refused action written as a provider binding of `c` at `span`. The binding's own expression
// must name it. View locals cannot shadow an action in a provider binding.
static struct hints_hit hints_provided(const struct ast_file *file, const struct ast_component *c,
                                       struct syntax_span span, struct hints_context context) {
    EACH (entry, ast_component_provider_bindings(c)) {
        const struct ast_binding *b = *entry;
        if (!syntax_span_equal(expr_span(&b->expr), span))
            continue;
        if (!hints_names_is(&b->expr, context.refused))
            return (struct hints_hit){};
        return (struct hints_hit){
            true, hints_suggestion(file, c, context.refused, (struct slice_list){}, false, context.call)};
    }
    return (struct hints_hit){};
}

// hints.rs:247-261
// The expression that `c` writes at `span`: a provider binding's, else the last handler or argument of
// its view that has it.
static const struct expr *hints_authored_expr(const struct ast_component *c, struct syntax_span span) {
    EACH (entry, ast_component_provider_bindings(c))
        if (syntax_span_equal(expr_span(&(*entry)->expr), span))
            return &(*entry)->expr;
    const struct expr *found = nullptr;
    EACH (node, ast_node_walk(c->view)) {
        const struct expr *value = nullptr;
        if ((*node)->kind == AST_NODE_ELEMENT) {
            EACH (attr, (*node)->element.attrs) {
                const struct expr *v = hints_action(attr);
                if (syntax_span_equal(expr_span(v), span)) {
                    value = v;
                    break;
                }
            }
        }
        if ((*node)->kind == AST_NODE_USE) {
            EACH (arg, (*node)->use.args) {
                if (syntax_span_equal(expr_span(&arg->value), span)) {
                    value = &arg->value;
                    break;
                }
            }
        }
        if (value)
            found = value;
    }
    return found;
}

// hints.rs:305-306
// Whether `node` or a node under it has `span`.
static bool hints_reaches(struct ast_node *node, struct syntax_span span) {
    EACH (n, ast_node_walk((struct ast_node_list){node, 1, 1}))
        if (syntax_span_equal(ast_node_span(*n), span))
            return true;
    return false;
}

// hints.rs:262-315
// The instance and span that supply the argument or inject `name` to instance `child`, as its parent
// `parent` writes them. An inject that no provider of the parent fills is filled by a fill's receiver.
static struct hints_site_option hints_supplied(const struct ast_file *file, struct instance_list instances,
                                               uint32_t parent, uint32_t child, struct slice name,
                                               bool inject) {
    const struct ast_component *c = hints_component(file, instances.at[parent].component);
    if (!c || !instances.at[child].span.some)
        return (struct hints_site_option){};
    struct syntax_span use_span = instances.at[child].span.value;
    if (!inject) {
        EACH (node, ast_node_walk(c->view)) {
            if ((*node)->kind != AST_NODE_USE || !syntax_span_equal((*node)->use.span, use_span))
                continue;
            EACH (arg, (*node)->use.args)
                if (slice_equal(arg->name, name))
                    return (struct hints_site_option){true, {parent, expr_span(&arg->value)}};
        }
        return (struct hints_site_option){};
    }
    EACH (provide, c->provides)
        if (slice_equal(provide->name, name))
            return (struct hints_site_option){true, {parent, expr_span(&provide->expr)}};
    // A fill and its receiver share a caller. Find the nearest receiver whose default fill contains this
    // use, then follow its own arguments.
    bool bound = false;
    struct syntax_span call = {};
    struct syntax_span binding = {};
    EACH (node, ast_node_walk(c->view)) {
        if ((*node)->kind != AST_NODE_USE)
            continue;
        const struct ast_component *receiver = hints_component(file, (*node)->use.name);
        const struct ast_binding *exposed = receiver ? hints_exposed(receiver, name) : nullptr;
        if (!exposed)
            continue;
        bool nested = false;
        EACH (kid, (*node)->use.children)
            if (kid->kind != AST_NODE_SECTION && hints_reaches(kid, use_span))
                nested = true;
        if (nested) {
            call = (*node)->use.span;
            binding = expr_span(&exposed->expr);
            bound = true;
        }
    }
    if (!bound)
        return (struct hints_site_option){};
    for (uint32_t j = child; j-- > 0;) {
        const struct instance *i = &instances.at[j];
        if (i->parent.some && i->parent.value == parent && i->span.some
            && syntax_span_equal(i->span.value, call))
            return (struct hints_site_option){true, {j, binding}};
    }
    return (struct hints_site_option){};
}

// hints.rs:316-349
// The instance and span where the refused action is written by its origin, following the injects and
// props that pass it down from the instance at `instance`.
static struct hints_site_option hints_origin(const struct ast_file *file, struct instance_list instances,
                                             uint32_t instance, struct syntax_span span,
                                             struct slice refused) {
    for (;;) {
        const struct instance *site = &instances.at[instance];
        const struct ast_component *c = hints_component(file, site->component);
        if (!c)
            return (struct hints_site_option){};
        const struct expr *expr = hints_authored_expr(c, span);
        if (!expr)
            return (struct hints_site_option){};
        struct slice_option name = hints_expression_name(expr);
        if (!name.some)
            return (struct hints_site_option){};
        bool inject = hints_has_inject(c, name.value);
        if (slice_equal(name.value, refused) && !inject && !hints_has_prop(c, name.value))
            return (struct hints_site_option){true, {instance, span}};
        if (!inject && !hints_has_prop(c, name.value))
            return (struct hints_site_option){};
        uint32_t child = instance;
        for (;;) {
            const struct instance *step = &instances.at[child];
            if (!step->parent.some)
                return (struct hints_site_option){};
            struct hints_site_option source =
                hints_supplied(file, instances, step->parent.value, child, name.value, inject);
            if (source.some) {
                instance = source.value.instance;
                span = source.value.span;
                break;
            }
            if (!inject)
                return (struct hints_site_option){};
            child = step->parent.value;
        }
    }
}

// hints.rs:45-441
// Expansion lifts child declarations into the root. Only the original tree
// can say which action spellings the author can use at a failing handler.
// Walk it on refusal only; successful compilation does no diagnostic work.
struct compile_error hints_action_hint(const struct ast_file *file, struct compile_error error,
                                       struct syntax_span_slice_option_map *supplied_hints) {
    if (!file->components.count)
        return error;
    // An ambiguous call (LLP 1089 D1): the declaration it collides with.
    if (slice_equal(error.id, AMBIGUOUS_ID)) {
        struct ambiguous_list found = calls_ambiguous(file);
        EACH (a, found) {
            if (!syntax_span_equal(a->span, error.span))
                continue;
            struct related_location_list related = {};
            PUSH(&related, {a->declared, {}, format("the {} `{}` is declared here", a->what, a->name)});
            error.related = related;
            break;
        }
        return error;
    }
    if (!slice_in(error.id, "type-unknown-name", "type-unknown-function", "analyze-unknown-action"))
        return error;
    // The text between the first two backquotes of the message: `split('`').nth(1)`.
    struct slice_list pieces = slice_split(error.message, TEXT("`"));
    struct slice refused = pieces.count > 1 ? pieces.at[1] : (struct slice){};
    struct hints_context context = {refused, slice_is(error.id, "type-unknown-function")};
    EACH (c, file->components) {
        struct hints_hit found = {};
        if (slice_is(error.id, "analyze-unknown-action")) {
            EACH (task, c->tasks)
                if (syntax_span_equal(task->timer.third, error.span)) {
                    found = (struct hints_hit){true, hints_suggestion(file, c, task->timer.second,
                                                                      (struct slice_list){}, true, false)};
                    break;
                }
        } else {
            struct slice_list shadowed = {};
            found = hints_view(file, c, c->view, error.span, &shadowed, context);
        }
        // A similarly spelled global function cannot repair an action-valued position. Replace only the
        // old hint, retaining the refusal and span.
        if (found.found) {
            hints_suggest(&error, found.candidate);
            return error;
        }
    }
    if (!slice_is(error.id, "analyze-unknown-action")) {
        struct expanded expanded = {};
        struct syntax_error expand_error = {};
        if (inline_expand_mapped(file, &expanded, &expand_error)) {
            struct u32_list sites = {};
            EACH (node, ast_node_walk(expanded.root.view)) {
                if ((*node)->kind != AST_NODE_ELEMENT)
                    continue;
                bool handled = false;
                EACH (a, (*node)->element.attrs) {
                    const struct expr *value = hints_action(a);
                    if (slice_list_has(PAYLOAD_HANDLERS, a->name)
                        && syntax_span_equal(expr_span(value), error.span) && hints_names_is(value, refused))
                        handled = true;
                }
                if (handled)
                    PUSH(&sites, (*node)->element.instance);
            }
            if (sites.count) {
                // A bare handler can expand to a call with the binding's own span.
                bool provided_found = false;
                struct slice_option provided_candidate = {};
                EACH (c, file->components) {
                    struct hints_hit hit = hints_provided(file, c, error.span, context);
                    if (hit.found) {
                        provided_found = true;
                        provided_candidate = hit.candidate;
                        break;
                    }
                }
                if (provided_found) {
                    syntax_span_slice_option_map_put(supplied_hints, error.span, provided_candidate);
                    return error;
                }
                hints_suggest(&error, (struct slice_option){});
            }
            struct hints_resolved_list resolved = {};
            EACH (instance, sites) {
                struct hints_site_option origin =
                    hints_origin(file, expanded.instances, *instance, error.span, refused);
                if (!origin.some)
                    return error;
                const struct ast_component *c =
                    hints_component(file, expanded.instances.at[origin.value.instance].component);
                if (!c)
                    UNREACHABLE("an instance names a component that the file declares");
                struct hints_hit hit = hints_provided(file, c, origin.value.span, context);
                if (!hit.found) {
                    struct slice_list no_shadow = {};
                    hit = hints_view(file, c, c->view, origin.value.span, &no_shadow, context);
                }
                // A standard function cannot repair a supplied action.
                if (!hit.found || !hit.candidate.some) {
                    syntax_span_slice_option_map_entry(supplied_hints, origin.value.span, nullptr);
                    return error;
                }
                PUSH(&resolved, {origin.value.span, hit.candidate.value});
            }
            if (resolved.count) {
                struct slice candidate = resolved.at[0].name;
                bool same = true;
                EACH (r, resolved)
                    if (!slice_equal(r->name, candidate))
                        same = false;
                if (same) {
                    hints_suggest(&error, (struct slice_option){true, candidate});
                    struct related_location_list related = error.related;
                    EACH (r, resolved) {
                        syntax_span_slice_option_map_put(supplied_hints, r->span,
                                                         (struct slice_option){true, r->name});
                        bool listed = false;
                        EACH (l, related)
                            if (syntax_span_equal(l->span, r->span))
                                listed = true;
                        if (!listed)
                            PUSH(&related,
                                 {r->span, {}, format("the unknown action `{}` is supplied here", refused)});
                    }
                    error.related = related;
                }
            }
        }
    }
    return error;
}
