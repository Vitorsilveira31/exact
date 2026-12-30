// contract/lower/src/components_frames.rs
#include "lower.h"

static bool components_frames_visit_reads(struct ast_node_list nodes,
                                          struct slice_size_ast_component_ref_pair_map components,
                                          bool native, struct slice_bool_map *reads);
static bool components_frames_inlineable_pure_child(struct slice_ast_component_ref_map by_name,
                                                    bool (*may_copy)(void *context, struct slice,
                                                                     struct slice),
                                                    void *context, struct slice holder, struct slice name);
static struct size_option components_frames_visit_dag(struct slice u,
                                                      struct slice_ast_component_ref_map by_name,
                                                      struct slice_set keep, struct slice_u8_map *color,
                                                      struct slice_size_map *depth, struct slice_set *bad);

// components_frames.rs:441-443
bool components_frames_has_children_slot(const struct ast_component *c) {
    EACH (n, ast_node_walk(c->view))
        if ((*n)->kind == AST_NODE_CHILDREN)
            return true;
    return false;
}

// components_frames.rs:447-454
struct slice_set components_frames_draw_children_twice(struct ast_component_list components) {
    struct slice_set names = {};
    EACH (c, components) {
        uint32_t drawn = 0;
        EACH (n, ast_node_walk(c->view))
            if ((*n)->kind == AST_NODE_CHILDREN)
                drawn++;
        if (drawn >= 2)
            slice_set_add(&names, c->name);
    }
    return names;
}

// components_frames.rs:457-465
struct slice_list components_frames_direct_use_targets(const struct ast_component *c) {
    struct slice_list out = {};
    EACH (n, ast_node_walk(c->view))
        if ((*n)->kind == AST_NODE_USE)
            PUSH(&out, (*n)->use.name);
    return out;
}

// components_frames.rs:469-484
struct slice_syntax_span_pair_list components_frames_page_calls(struct ast_node_list view,
                                                                struct slice router) {
    struct ast_node_ref_list pending = {};
    EACH (n, ast_node_walk(view))
        if ((*n)->kind == AST_NODE_EACH && routes_is_stack_list(&(*n)->each.list, router))
            EACH (body, (*n)->each.body)
                PUSH(&pending, body);
    struct slice_syntax_span_pair_list calls = {};
    for (const struct ast_node **top; (top = POP(&pending));) {
        const struct ast_node *node = *top;
        switch (node->kind) {
        case AST_NODE_USE:
            PUSH(&calls, ((struct slice_syntax_span_pair){node->use.name, node->use.span}));
            break;
        case AST_NODE_ELEMENT:
        case AST_NODE_EACH:
            break;
        default:
            EACH (list, ast_node_child_lists(node))
                for (uint32_t i = 0; i < list->count; i++)
                    PUSH(&pending, &list->at[i]);
            break;
        }
    }
    return calls;
}

// components_frames.rs:487-546
struct slice_set components_frames_grouped_calls(const struct ast_component *root,
                                                 struct slice_size_ast_component_ref_pair_map components,
                                                 bool native) {
    struct slice_bool_map reads = {};
    EACH (n, ast_node_walk(root->view)) {
        if ((*n)->kind != AST_NODE_ELEMENT || !slice_is((*n)->element.tag, "fieldset"))
            continue;
        bool disabled = false;
        EACH (a, (*n)->element.attrs)
            if (slice_is(a->name, "disabled"))
                disabled = true;
        if (!disabled)
            continue;
        EACH (child, fieldset_grouped((*n)->element.children, true)) {
            if (!child->second)
                continue;
            // A list of the one node: the walk only reads it.
            struct ast_node_list one = {(struct ast_node *)child->first, 1, 1};
            components_frames_visit_reads(one, components, native, &reads);
        }
    }
    struct slice_set names = {};
    EACH (e, reads)
        if (e->value)
            slice_set_add(&names, e->key);
    return names;
}

// components_frames.rs:496-521 (the recursive `visit` of `grouped_calls`)
static bool components_frames_visit_reads(struct ast_node_list nodes,
                                          struct slice_size_ast_component_ref_pair_map components,
                                          bool native, struct slice_bool_map *reads) {
    bool needed = false;
    EACH (n, ast_node_walk(nodes)) {
        if ((*n)->kind == AST_NODE_ELEMENT) {
            needed |= fieldset_may_read_group(*n, native);
        } else if ((*n)->kind == AST_NODE_USE) {
            struct size_ast_component_ref_pair *found =
                slice_size_ast_component_ref_pair_map_get(components, (*n)->use.name);
            if (!found)
                continue;
            const struct ast_component *c = found->second;
            bool *known = slice_bool_map_get(*reads, (*n)->use.name);
            bool needs = known ? *known : false;
            if (!known) {
                needs = components_frames_visit_reads(c->view, components, native, reads);
                slice_bool_map_put(reads, (*n)->use.name, needs);
            }
            needed |= needs;
        }
    }
    return needed;
}

// components_frames.rs:556-684
void components_frames_prune_nested_dag(const struct ast_file *file, struct slice_set *keep,
                                        bool (*may_copy)(void *context, struct slice, struct slice),
                                        void *context) {
    struct slice_ast_component_ref_map by_name = {};
    for (uint32_t i = 1; i < file->components.count; i++)
        slice_ast_component_ref_map_put(&by_name, file->components.at[i].name, &file->components.at[i]);
    // 1. Fixpoint: drop any component whose body contains a `Node::Use` that is neither in `keep`
    //    nor a self-contained stateless helper safe to inline into the def body.
    for (;;) {
        struct slice_list dropped = {};
        EACH (name, *keep) {
            const struct ast_component **found = slice_ast_component_ref_map_get(by_name, *name);
            if (!found) {
                PUSH(&dropped, *name);
                continue;
            }
            const struct ast_component *c = *found;
            bool bad_use = false;
            EACH (n, ast_node_walk(c->view)) {
                if ((*n)->kind != AST_NODE_USE)
                    continue;
                struct slice target = (*n)->use.name;
                const struct ast_component **child = slice_ast_component_ref_map_get(by_name, target);
                bool bad;
                // Only expansion at the caller can bind the child's nearest provider.
                if (slice_set_has(*keep, target)) {
                    bad = child && (*child)->injects.count;
                } else {
                    bad =
                        components_frames_has_children_slot(c)
                        || !components_frames_inlineable_pure_child(by_name, may_copy, context, *name, target)
                        || (child
                            && components_svg_tint_has_inline_unproved_svg_tint(*child, (*n)->use.args));
                }
                if (bad) {
                    bad_use = true;
                    break;
                }
            }
            if (bad_use)
                PUSH(&dropped, *name);
        }
        if (!dropped.count)
            break;
        for (uint32_t i = 0; i < dropped.count; i++)
            slice_set_remove(keep, dropped.at[i]);
    }
    // 2. Drop cycles or DAG chains deeper than 16.
    struct slice_u8_map color = {};
    struct slice_size_map depth = {};
    struct slice_set bad = {};
    EACH (name, *keep)
        components_frames_visit_dag(*name, by_name, *keep, &color, &depth, &bad);
    if (bad.count) {
        EACH (name, bad)
            slice_set_remove(keep, *name);
        // Re-prune dependents of dropped nodes.
        components_frames_prune_nested_dag(file, keep, may_copy, context);
    }
}

// components_frames.rs:567-586 (the `inlineable_pure_child` closure)
static bool components_frames_inlineable_pure_child(struct slice_ast_component_ref_map by_name,
                                                    bool (*may_copy)(void *context, struct slice,
                                                                     struct slice),
                                                    void *context, struct slice holder, struct slice name) {
    const struct ast_component **found = slice_ast_component_ref_map_get(by_name, name);
    if (!found)
        return false;
    const struct ast_component *c = *found;
    return !c->states.count && !c->actions.count && !c->resources.count && !c->mutations.count
           && !c->tasks.count && !c->sequences.count && !c->tools.count && !c->provides.count
           && !c->exposes.count && !c->injects.count && !c->params.list.count && anatomy_is_empty(&c->anatomy)
           && !components_frames_direct_use_targets(c).count && !components_frames_has_children_slot(c)
           && may_copy(context, holder, name);
}

// components_frames.rs:625-666 (the `visit` closure of `prune_nested_dag`)
static struct size_option components_frames_visit_dag(struct slice u,
                                                      struct slice_ast_component_ref_map by_name,
                                                      struct slice_set keep, struct slice_u8_map *color,
                                                      struct slice_size_map *depth, struct slice_set *bad) {
    uint8_t *state = slice_u8_map_get(*color, u);
    switch (state ? *state : 0) {
    case 1:
        slice_set_add(bad, u);
        return (struct size_option){};
    case 2: {
        size_t *known = slice_size_map_get(*depth, u);
        return known ? (struct size_option){true, *known} : (struct size_option){};
    }
    default:
        break;
    }
    slice_u8_map_put(color, u, 1);
    size_t best = 1;
    const struct ast_component **found = slice_ast_component_ref_map_get(by_name, u);
    if (found) {
        EACH (v, components_frames_direct_use_targets(*found)) {
            if (!slice_set_has(keep, *v))
                continue;
            struct size_option d = components_frames_visit_dag(*v, by_name, keep, color, depth, bad);
            if (!d.some || d.value + 1 > 16) {
                slice_set_add(bad, u);
                slice_u8_map_put(color, u, 2);
                return (struct size_option){};
            }
            if (d.value + 1 > best)
                best = d.value + 1;
        }
    }
    slice_u8_map_put(color, u, 2);
    slice_size_map_put(depth, u, best);
    return (struct size_option){true, best};
}

// components_frames.rs:688-694
struct slice_expr_list_pair_option components_frames_split_action_arg(const struct expr *expr) {
    switch (expr->kind) {
    case EXPR_IDENT:
        return (struct slice_expr_list_pair_option){true, {expr->ident.name, {}}};
    case EXPR_CALL:
        return (struct slice_expr_list_pair_option){true, {expr->call.name, expr->call.args}};
    default:
        return (struct slice_expr_list_pair_option){};
    }
}

// components_frames.rs:698-751
void components_frames_extra_framed_reads(const struct ast_component *c, bool web_target,
                                          struct slice_set *names) {
    EACH (s, c->states)
        components_frames_collect_expr_idents(&s->expr, names);
    EACH (a, c->actions)
        components_frames_collect_stmt_idents(a->body, names);
    // A task's gate, key and delay run in the instance's frame (`component_def_timers`).
    EACH (t, c->tasks) {
        if (t->gate.some)
            components_frames_collect_expr_idents(&t->gate.value, names);
        if (t->key.some)
            components_frames_collect_expr_idents(&t->key.value, names);
        components_frames_collect_expr_idents(&t->timer.first, names);
    }
    // Handler attributes on elements (e.g. `press=open(card.handle)`) and `Node::Use` args.
    // `rename_attribute_values` so style-name references like `class=unused` are never misread
    // as value-prop reads.
    EACH (n, ast_node_walk(c->view)) {
        switch ((*n)->kind) {
        case AST_NODE_ELEMENT:
            EACH (a, (*n)->element.attrs) {
                if (!web_target && dataset_custom((*n)->element.tag, a->name))
                    continue;
                EACH (value, rename_attribute_values(a))
                    components_frames_collect_expr_idents(*value, names);
                if (payload_is_handler(a->name, &a->value))
                    components_frames_collect_expr_idents(&a->value, names);
            }
            break;
        case AST_NODE_USE:
            EACH (a, (*n)->use.args)
                components_frames_collect_expr_idents(&a->value, names);
            break;
        case AST_NODE_WITH_STYLE:
            EACH (a, (*n)->with_style.attrs)
                EACH (value, rename_attribute_values(a))
                    components_frames_collect_expr_idents(*value, names);
            break;
        default:
            break;
        }
    }
}

// components_frames.rs:753-765
void components_frames_collect_expr_idents(const struct expr *e, struct slice_set *names) {
    EACH (node, expr_walk(e)) {
        switch ((*node)->kind) {
        case EXPR_IDENT:
            slice_set_add(names, (*node)->ident.name);
            break;
        case EXPR_CALL:
            slice_set_add(names, (*node)->call.name);
            break;
        default:
            break;
        }
    }
}

// components_frames.rs:767-807
void components_frames_collect_stmt_idents(struct stmt_list stmts, struct slice_set *names) {
    EACH (s, stmts) {
        switch (s->kind) {
        case STMT_LET:
            components_frames_collect_expr_idents(&s->let.expr, names);
            break;
        case STMT_ASSIGN:
            components_frames_collect_expr_idents(&s->assign.expr, names);
            break;
        case STMT_COMMAND:
            EACH (arg, s->command.args)
                components_frames_collect_expr_idents(arg, names);
            break;
        case STMT_IF:
            components_frames_collect_expr_idents(&s->if_.cond, names);
            components_frames_collect_stmt_idents(s->if_.then, names);
            components_frames_collect_stmt_idents(s->if_.otherwise, names);
            break;
        case STMT_MATCH:
            components_frames_collect_expr_idents(&s->match.subject, names);
            components_frames_collect_stmt_idents(s->match.some.second, names);
            components_frames_collect_stmt_idents(s->match.none, names);
            break;
        case STMT_MATCH_ARMS:
            components_frames_collect_expr_idents(&s->match_arms.subject, names);
            EACH (arm, s->match_arms.arms)
                components_frames_collect_stmt_idents(arm->body, names);
            break;
        default:
            break;
        }
    }
}
