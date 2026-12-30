// contract/types/src/closed.rs
#include "types.h"

void closed_root_slots(const struct ast_node *node, const struct ast_file *file,
                              struct slice_slice_option_list_map *found, struct slice_option_list *slots);
static void closed_prune_closed_dag(const struct ast_file *file, struct slice_set *keep);

// closed.rs:351-355
static bool closed_has_anchored(const struct ast_file *file) {
    EACH (c, file->components) {
        struct ast_node_ref_list nodes = ast_node_walk(c->view);
        EACH (n, nodes) {
            if ((*n)->kind != AST_NODE_ELEMENT)
                continue;
            EACH (a, (*n)->element.attrs) {
                if (slice_is(a->name, "contextTarget"))
                    return true;
            }
        }
    }
    return false;
}

// closed.rs:336-404
struct slice_set closed_select_unexpanded(const struct ast_file *file, const struct types *types) {
    if (file->components.count <= 1 || ast_file_collections(file).count)
        return (struct slice_set){};
    const struct v_next_syntax *vn = ast_file_vnext(file);
    if (vn
        && (vn->chrome.count || vn->refinements.count || vn->asserts.count || vn->assert_scenarios.count
            || vn->previews.count || vn->holes.count))
        return (struct slice_set){};
    if (closed_has_anchored(file))
        return (struct slice_set){};

    // Keep `select_unexpanded` strictly below the Format-6 DAG nesting limit (16) and allow
    // single-use closed wrappers inside multi-yield `slot` DAGs (e.g. Curve D depth-16) so
    // `expand_checked_selective` never blows up exponentially in `contract_types`.
    struct slice_size_map_bool_pair stats = closed_reachable_stats(file, types);
    size_t max_uses = 0;
    EACH (e, stats.first) {
        if (e->value > max_uses)
            max_uses = e->value;
    }
    if (!stats.second && max_uses < 8)
        return (struct slice_set){};

    struct slice_set page_roots = closed_page_roots(file, types);
    struct slice_set closed = {};
    for (uint32_t ci = 1; ci < file->components.count; ci++) {
        const struct ast_component *c = &file->components.at[ci];
        if (slice_set_has(page_roots, c->name))
            continue;
        const size_t *count = slice_size_map_get(stats.first, c->name);
        size_t use_count = count ? *count : 0;
        if (use_count < 2 && !(stats.second && use_count >= 1))
            continue;
        if (ci >= types->components.count)
            continue;
        if (closed_is_closed_candidate(file, c, &types->components.at[ci]))
            slice_set_add(&closed, c->name);
    }
    if (!closed.count)
        return closed;

    // Drop any component whose call sites are not in a plain container context or miss props,
    // and ensure every nested `Node::Use` inside a kept component targets another kept component.
    // Also detect slot-wrapper nesting depth: a multi-yield `slot` chain whose root is `W0`
    // nesting `W1` ... `W15` keeps `W0..W15` unexpanded even though each wrapper is referenced
    // once in the caller's slot fill (because each wrapper yields `children` twice, giving 2^D
    // virtual leaves under full expansion).
    struct slice_set tainted = closed_all_sites_plain_and_complete(file, closed);
    EACH (name, tainted)
        slice_set_remove(&closed, *name);

    // Prune to a valid acyclic DAG of depth <= 16 where every nested `Node::Use` inside a
    // closed component targets another closed component.
    closed_prune_closed_dag(file, &closed);
    return closed;
}

// closed.rs:409-417
struct slice_set closed_page_roots(const struct ast_file *file, const struct types *types) {
    struct slice_slice_option_list_map found = {};
    EACH (c, file->components) {
        if (slice_set_has(types->shapes.route_components, c->name))
            closed_supply(c->name, file, &found);
    }
    struct slice_set roots = {};
    EACH (entry, found)
        slice_set_add(&roots, entry->key);
    return roots;
}

// closed.rs:423-434
struct slice_option_list closed_supply(struct slice name, const struct ast_file *file,
                                       struct slice_slice_option_list_map *found) {
    const struct slice_option_list *known = slice_slice_option_list_map_get(*found, name);
    if (known)
        return slice_option_list_clone(*known);
    slice_slice_option_list_map_put(found, name, (struct slice_option_list){});
    struct slice_option_list slots = {};
    EACH (c, file->components) {
        if (!slice_equal(c->name, name))
            continue;
        EACH (node, c->view)
            closed_root_slots(node, file, found, &slots);
        slice_slice_option_list_map_put(found, name, slice_option_list_clone(slots));
        break;
    }
    return slots;
}

// closed.rs:436-462
void closed_root_slots(const struct ast_node *node, const struct ast_file *file,
                              struct slice_slice_option_list_map *found, struct slice_option_list *slots) {
    switch (node->kind) {
    // `key=` on a use is a loop, and it needs the component's own frame.
    case AST_NODE_ELEMENT:
    case AST_NODE_EACH:
        break;
    case AST_NODE_CHILDREN:
        PUSH(slots, ((struct slice_option){}));
        break;
    case AST_NODE_SLOT:
        PUSH(slots, node->slot.name);
        break;
    case AST_NODE_USE: {
        struct slice_option_list supplied = closed_supply(node->use.name, file, found);
        EACH (slot, supplied) {
            EACH (fill, node->use.children) {
                struct slice_option named = {};
                if (fill->kind == AST_NODE_SECTION)
                    named = (struct slice_option){true, fill->section.name};
                if (named.some == slot->some && (!named.some || slice_equal(named.value, slot->value)))
                    closed_root_slots(fill, file, found, slots);
            }
        }
        break;
    }
    default: {
        struct ast_node_ref_list children = ast_node_children(node);
        EACH (child, children)
            closed_root_slots(*child, file, found, slots);
        break;
    }
    }
}

// closed.rs:497-533
static bool closed_visit_dag(struct slice u, struct slice_ast_component_ref_map by_name,
                             struct slice_set keep, struct slice_u8_map *color, struct slice_size_map *depth,
                             struct slice_set *bad, size_t *out) {
    const uint8_t *state = slice_u8_map_get(*color, u);
    if (state && *state == 1) {
        slice_set_add(bad, u);
        return false;
    }
    if (state && *state == 2) {
        const size_t *known = slice_size_map_get(*depth, u);
        if (known)
            *out = *known;
        return known != nullptr;
    }
    slice_u8_map_put(color, u, 1);
    size_t best = 1;
    const struct ast_component *const *c = slice_ast_component_ref_map_get(by_name, u);
    if (c) {
        struct slice_list targets = closed_direct_use_targets(*c);
        EACH (target, targets) {
            if (!slice_set_has(keep, *target))
                continue;
            size_t d = 0;
            if (!closed_visit_dag(*target, by_name, keep, color, depth, bad, &d) || d + 1 > 16) {
                slice_set_add(bad, u);
                slice_u8_map_put(color, u, 2);
                return false;
            }
            if (d + 1 > best)
                best = d + 1;
        }
    }
    slice_u8_map_put(color, u, 2);
    slice_size_map_put(depth, u, best);
    *out = best;
    return true;
}

// closed.rs:464-550
static void closed_prune_closed_dag(const struct ast_file *file, struct slice_set *keep) {
    struct slice_ast_component_ref_map by_name = {};
    for (uint32_t i = 1; i < file->components.count; i++)
        slice_ast_component_ref_map_put(&by_name, file->components.at[i].name, &file->components.at[i]);
    while (true) {
        struct slice_list drop = {};
        EACH (name, *keep) {
            const struct ast_component *const *c = slice_ast_component_ref_map_get(by_name, *name);
            if (!c) {
                PUSH(&drop, *name);
                continue;
            }
            EACH (target, closed_direct_use_targets(*c)) {
                if (!slice_set_has(*keep, *target)) {
                    PUSH(&drop, *name);
                    break;
                }
            }
        }
        if (!drop.count)
            break;
        EACH (name, drop)
            slice_set_remove(keep, *name);
    }

    // Enforce acyclic DAG depth <= 16 (matching Format-6 `FRAMES_FORMAT_DIGEST` validator).
    struct slice_list names = {};
    EACH (name, *keep)
        PUSH(&names, *name);
    struct slice_u8_map color = {};
    struct slice_size_map depth = {};
    struct slice_set bad = {};
    EACH (name, names) {
        size_t top = 0;
        closed_visit_dag(*name, by_name, *keep, &color, &depth, &bad, &top);
    }
    if (bad.count) {
        EACH (name, bad)
            slice_set_remove(keep, *name);
        closed_prune_closed_dag(file, keep);
    }
}
