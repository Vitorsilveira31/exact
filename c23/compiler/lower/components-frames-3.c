// contract/lower/src/components_frames.rs
#include "lower.h"

static struct size_list_list components_frames_checked_instances(const struct expanded *full,
                                                                 const struct expanded *selected,
                                                                 bool pruned);
static struct expr_ref_slice_list_pair_list components_frames_scoped_style_results(const struct expr *value);

// Sites of one instance's uses, keyed by the used component and the call's span.
struct components_frames_site {
    struct slice component;
    struct syntax_span call;
};
static int components_frames_site_order(const void *a, const void *b) {
    const struct components_frames_site *x = a, *y = b;
    int order = slice_compare(x->component, y->component);
    return order ? order : syntax_span_order(&x->call, &y->call);
}
MAP(components_frames_sites, struct components_frames_site, struct size_list, components_frames_site_order);
LIST(components_frames_site_maps, struct components_frames_sites);

// components_frames.rs:864-875
static struct components_frames_site_maps components_frames_site_children(const struct expanded *ex) {
    struct components_frames_site_maps children = {};
    for (uint32_t i = 0; i < ex->instances.count; i++)
        PUSH(&children, (struct components_frames_sites){});
    for (uint32_t i = 1; i < ex->instances.count; i++) {
        const struct instance *site = &ex->instances.at[i];
        if (site->parent.some) {
            struct components_frames_site key = {site->component, site->call};
            struct size_list *siblings =
                components_frames_sites_entry(&children.at[site->parent.value], key, nullptr);
            PUSH(siblings, i);
        }
    }
    return children;
}

// One row of a declaration list: its name, where it is written, and the instance it belongs to.
struct components_frames_row {
    struct slice name;
    struct syntax_span span;
    uint32_t owner;
};
LIST(components_frames_rows, struct components_frames_row);

struct components_frames_key {
    struct slice name;
    struct syntax_span span;
    size_t owner;
};
static int components_frames_key_order(const void *a, const void *b) {
    const struct components_frames_key *x = a, *y = b;
    int order = slice_compare(x->name, y->name);
    if (!order)
        order = syntax_span_order(&x->span, &y->span);
    return order ? order : size_order(&x->owner, &y->owner);
}
MAP(components_frames_ids, struct components_frames_key, struct size_option, components_frames_key_order);

// components_frames.rs:918-925
static struct components_frames_key components_frames_key_of(struct components_frames_row row, size_t owner) {
    struct slice name = row.name, base = {}, suffix = {};
    uint32_t number = 0;
    if (slice_rsplit_once(row.name, TEXT("#"), &base, &suffix) && slice_u32(suffix, &number))
        name = base;
    return (struct components_frames_key){name, row.span, owner};
}

// components_frames.rs:952-958
static struct components_frames_rows components_frames_states(const struct expanded *ex) {
    struct components_frames_rows rows = {};
    for (uint32_t i = 0; i < ex->root.states.count && i < ex->state_instances.count; i++) {
        const struct ast_binding *b = &ex->root.states.at[i];
        PUSH(&rows, ((struct components_frames_row){b->name, b->span, ex->state_instances.at[i]}));
    }
    return rows;
}

// components_frames.rs:959-965
static struct components_frames_rows components_frames_actions(const struct expanded *ex) {
    struct components_frames_rows rows = {};
    for (uint32_t i = 0; i < ex->root.actions.count && i < ex->action_instances.count; i++) {
        const struct ast_action *a = &ex->root.actions.at[i];
        PUSH(&rows, ((struct components_frames_row){a->name, a->span, ex->action_instances.at[i]}));
    }
    return rows;
}

// components_frames.rs:974 and 980: the instance a request or mutation belongs to; 0 when it has none.
static uint32_t components_frames_requested(const struct expanded *ex, struct slice name) {
    const struct inline_owner_u32_pair *p = slice_inline_owner_u32_pair_map_get(ex->requests, name);
    return p ? p->second : 0;
}

// components_frames.rs:966-974
static struct components_frames_rows components_frames_resources(const struct expanded *ex) {
    struct components_frames_rows rows = {};
    EACH (resource, ex->root.resources)
        PUSH(&rows, ((struct components_frames_row){resource->name, resource->span,
                                                    components_frames_requested(ex, resource->name)}));
    return rows;
}

// components_frames.rs:975-983
static struct components_frames_rows components_frames_mutations(const struct expanded *ex) {
    struct components_frames_rows rows = {};
    EACH (mutation, ex->root.mutations)
        PUSH(&rows, ((struct components_frames_row){mutation->name, mutation->span,
                                                    components_frames_requested(ex, mutation->name)}));
    return rows;
}

// Whether two declared types of `indices` are equal: one `Ty`, or one action's parameter list.
static bool components_frames_same_ty(const void *context, size_t i, size_t j) {
    const struct types_ty_list *list = context;
    return types_ty_equal(&list->at[i], &list->at[j]);
}
static bool components_frames_same_actions(const void *context, size_t i, size_t j) {
    const struct types_ty_list_list *list = context;
    return types_ty_list_equal(list->at[i], list->at[j]);
}

// components_frames.rs:926-951
static struct size_list_option components_frames_indices(struct components_frames_rows full,
                                                         struct components_frames_rows selected,
                                                         struct size_list_list instances, const void *context,
                                                         bool (*same)(const void *context, size_t i,
                                                                      size_t j)) {
    struct components_frames_ids by_id = {};
    for (uint32_t i = 0; i < full.count; i++) {
        const struct components_frames_row *row = &full.at[i];
        bool fresh = false;
        struct size_option *entry =
            components_frames_ids_entry(&by_id, components_frames_key_of(*row, row->owner), &fresh);
        // A shared key is usable only if every type agrees: route-list resources can repeat one declaration.
        if (fresh)
            *entry = (struct size_option){true, i};
        else if (entry->some && !same(context, i, entry->value))
            entry->some = false;
    }
    struct size_list ids = {};
    for (uint32_t r = 0; r < selected.count; r++) {
        const struct components_frames_row *row = &selected.at[r];
        const struct size_list owners = instances.at[row->owner];
        if (!owners.count)
            return (struct size_list_option){};
        size_t first = 0;
        for (uint32_t k = 0; k < owners.count; k++) {
            const struct size_option *found =
                components_frames_ids_get(by_id, components_frames_key_of(*row, owners.at[k]));
            if (!found || !found->some)
                return (struct size_list_option){};
            if (!k)
                first = found->value;
            else if (!same(context, found->value, first))
                return (struct size_list_option){};
        }
        PUSH(&ids, first);
    }
    return (struct size_list_option){true, ids};
}

// components_frames.rs:1009
static struct types_ty_list components_frames_pick(struct types_ty_list items, struct size_list ids) {
    struct types_ty_list picked = {};
    for (uint32_t i = 0; i < ids.count; i++)
        PUSH(&picked, types_ty_clone(&items.at[ids.at[i]]));
    return picked;
}
static struct types_ty_list_list components_frames_pick_actions(struct types_ty_list_list actions,
                                                                struct size_list ids) {
    struct types_ty_list_list picked = {};
    for (uint32_t i = 0; i < ids.count; i++)
        PUSH(&picked, types_ty_list_clone(actions.at[ids.at[i]]));
    return picked;
}

// components_frames.rs:1010: the ids are exactly 0 to n-1 in order.
static bool components_frames_kept(struct size_list ids, size_t n) {
    if (ids.count != n)
        return false;
    for (uint32_t i = 0; i < ids.count; i++)
        if (ids.at[i] != i)
            return false;
    return true;
}

// components_frames.rs:809-858
// Count reachable calls without expanding slot fills. A keyed call and its
// descendants can need frames even when the file contains only one call.
struct slice_size_map_slice_set_pair components_frames_reachable_component_uses(const struct ast_file *file) {
    struct slice_ast_component_ref_map by_name = {};
    EACH (c, file->components)
        slice_ast_component_ref_map_put(&by_name, c->name, c);
    struct slice_set visited = {};
    struct slice_list stack = {};
    if (file->components.count)
        PUSH(&stack, file->components.at[0].name);
    if (file->routes.some) {
        struct slice_syntax_span_pair_list routes = routes_decl_components(&file->routes.value);
        EACH (route, routes)
            PUSH(&stack, route->first);
    }
    struct slice_size_map counts = {};
    struct slice_list pending = {};
    while (stack.count) {
        struct slice name = *POP(&stack);
        if (!slice_set_add(&visited, name))
            continue;
        const struct ast_component *const *found = slice_ast_component_ref_map_get(by_name, name);
        if (!found)
            continue;
        const struct ast_component *c = *found;
        struct slice_list targets = components_frames_direct_use_targets(c);
        EACH (target, targets) {
            (*slice_size_map_entry(&counts, *target, nullptr))++;
            PUSH(&stack, *target);
        }
        struct ast_node_ref_list walked = ast_node_walk(c->view);
        EACH (node, walked) {
            if (!ast_node_is_keyed_use(*node))
                continue;
            struct ast_node_list single = {(struct ast_node *)*node, 1, 1};
            struct ast_node_ref_list kept = ast_node_walk(single);
            EACH (child, kept)
                if ((*child)->kind == AST_NODE_USE)
                    PUSH(&pending, (*child)->use.name);
        }
    }
    struct slice_set keyed = {};
    while (pending.count) {
        struct slice name = *POP(&pending);
        if (!slice_set_add(&keyed, name))
            continue;
        const struct ast_component *const *found = slice_ast_component_ref_map_get(by_name, name);
        if (found)
            EXTEND(&pending, components_frames_direct_use_targets(*found));
    }
    return (struct slice_size_map_slice_set_pair){counts, keyed};
}

// components_frames.rs:863-897
// Link each selectively inlined use to the same child of the same checked
// instance. Retaining a use can remove a whole subtree from the traversal. With `pruned`, a
// slot's fill can lose a use in one of its copies only, so each one left can be any of them.
static struct size_list_list components_frames_checked_instances(const struct expanded *full,
                                                                 const struct expanded *selected,
                                                                 bool pruned) {
    struct components_frames_site_maps checked = components_frames_site_children(full);
    struct components_frames_site_maps remaining = components_frames_site_children(selected);
    struct size_list_list corresponding = {};
    for (uint32_t i = 0; i < selected->instances.count; i++)
        PUSH(&corresponding, (struct size_list){});
    PUSH(&corresponding.at[0], 0);
    for (uint32_t parent = 0; parent < remaining.count; parent++) {
        EACH (entry, remaining.at[parent]) {
            struct size_list originals = {};
            EACH (owner, corresponding.at[parent]) {
                const struct size_list *found = components_frames_sites_get(checked.at[*owner], entry->key);
                if (found)
                    EXTEND(&originals, *found);
            }
            bool paired = corresponding.at[parent].count == 1 && entry->value.count == originals.count;
            for (uint32_t i = 0; i < entry->value.count; i++) {
                size_t child = entry->value.at[i];
                if (paired)
                    PUSH(&corresponding.at[child], originals.at[i]);
                else if (pruned)
                    corresponding.at[child] = size_list_clone(originals);
            }
        }
    }
    return corresponding;
}

// components_frames.rs:899-904
bool components_frames_has_lifted(const struct expanded *ex) {
    const uint32_t *state = LAST(ex->state_instances);
    const uint32_t *action = LAST(ex->action_instances);
    if ((state && *state != 0) || (action && *action != 0) || ex->requests.count)
        return true;
    EACH (resource, ex->root.resources)
        if (slice_contains(resource->name, TEXT("#")))
            return true;
    return false;
}

// components_frames.rs:908-1028
bool components_frames_project_types(const struct expanded *full, const struct types *types,
                                     const struct expanded *selected, bool pruned, struct types_option *out) {
    *out = (struct types_option){};
    if (!components_frames_has_lifted(full) && !components_frames_has_lifted(selected))
        return true;
    struct size_list_list instances = components_frames_checked_instances(full, selected, pruned);
    const struct component_types *root = &types->components.at[0];
    struct size_list_option slots =
        components_frames_indices(components_frames_states(full), components_frames_states(selected),
                                  instances, &root->slots, components_frames_same_ty);
    if (!slots.some)
        return false;
    struct size_list_option action_ids =
        components_frames_indices(components_frames_actions(full), components_frames_actions(selected),
                                  instances, &root->actions, components_frames_same_actions);
    if (!action_ids.some)
        return false;
    struct size_list_option request_ids =
        components_frames_indices(components_frames_resources(full), components_frames_resources(selected),
                                  instances, &root->resources, components_frames_same_ty);
    if (!request_ids.some)
        return false;
    struct size_list_option mutation_ids =
        components_frames_indices(components_frames_mutations(full), components_frames_mutations(selected),
                                  instances, &root->mutations, components_frames_same_ty);
    if (!mutation_ids.some)
        return false;
    for (uint32_t i = 0; i < action_ids.value.count && i < selected->root.actions.count; i++)
        if (root->actions.at[action_ids.value.at[i]].count != selected->root.actions.at[i].params.count)
            return false;
    if (components_frames_kept(slots.value, root->slots.count)
        && components_frames_kept(action_ids.value, root->actions.count)
        && components_frames_kept(request_ids.value, root->resources.count)
        && components_frames_kept(mutation_ids.value, root->mutations.count))
        return true;
    struct types projected = types_clone(types);
    struct component_types *target = &projected.components.at[0];
    target->slots = components_frames_pick(root->slots, slots.value);
    target->actions = components_frames_pick_actions(root->actions, action_ids.value);
    target->resources = components_frames_pick(root->resources, request_ids.value);
    target->mutations = components_frames_pick(root->mutations, mutation_ids.value);
    *out = (struct types_option){true, projected};
    return true;
}

// components_frames.rs:1033-1046
bool components_frames_is_non_literal_symbol_expr(const struct expr *value,
                                                  struct slice_types_ty_ref_map props,
                                                  struct slice_expr_ref_map derives) {
    if (value->kind != EXPR_MEMBER)
        return false;
    const struct expr *base = value->member.base;
    return base->kind == EXPR_IDENT && slice_types_ty_ref_map_has(props, base->ident.name)
           && !slice_expr_ref_map_has(derives, base->ident.name);
}

// components_frames.rs:1050-1063
bool components_frames_is_numeric_only_sides_expr(const struct expr *value,
                                                  struct slice_types_ty_ref_map props,
                                                  struct slice_set read_names) {
    struct expr_ref_list operands = expr_walk(value);
    for (uint32_t i = 0; i < operands.count; i++)
        if (operands.at[i]->kind == EXPR_STR || operands.at[i]->kind == EXPR_TEMPLATE)
            return false;
    if (!read_names.count)
        return false;
    EACH (name, read_names) {
        const struct types_ty **ty = slice_types_ty_ref_map_get(props, *name);
        if (!ty || (*ty)->kind != TYPES_TY_NUMBER)
            return false;
    }
    return true;
}

// components_frames.rs:1065-1067
struct expr_ref_list components_frames_style_results(const struct expr *value) {
    struct expr_ref_list results = {};
    struct expr_ref_slice_list_pair_list scoped = components_frames_scoped_style_results(value);
    EACH (pair, scoped)
        PUSH(&results, pair->first);
    return results;
}

// components_frames.rs:1071-1096
// Only the result arms supply a style value. Keep their local bindings separate from props and
// derives with the same name.
static struct expr_ref_slice_list_pair_list components_frames_scoped_style_results(const struct expr *value) {
    struct expr_ref_slice_list_pair_list results = {};
    struct expr_ref_slice_list_pair_list pending = {};
    PUSH(&pending, ((struct expr_ref_slice_list_pair){value, {}}));
    while (pending.count) {
        struct expr_ref_slice_list_pair item = *POP(&pending);
        const struct expr *node = item.first;
        struct slice_list bound = item.second;
        switch (node->kind) {
        case EXPR_TERNARY:
            PUSH(&pending, ((struct expr_ref_slice_list_pair){node->ternary.no, slice_list_clone(bound)}));
            PUSH(&pending, ((struct expr_ref_slice_list_pair){node->ternary.yes, bound}));
            break;
        case EXPR_MATCH:
            PUSH(&pending, ((struct expr_ref_slice_list_pair){node->match.none, slice_list_clone(bound)}));
            PUSH(&bound, node->match.var);
            PUSH(&pending, ((struct expr_ref_slice_list_pair){node->match.some, bound}));
            break;
        case EXPR_LET:
            PUSH(&bound, node->let.name);
            PUSH(&pending, ((struct expr_ref_slice_list_pair){node->let.body, bound}));
            break;
        default:
            PUSH(&results, ((struct expr_ref_slice_list_pair){node, bound}));
        }
    }
    return results;
}

// components_frames.rs:1098-1127
struct slice_set_option components_frames_style_prop_reads(const struct expr *value,
                                                           struct slice_expr_ref_map derives) {
    struct slice_set names = {};
    struct slice_set seen = {};
    struct expr_ref_list pending = {};
    PUSH(&pending, value);
    while (pending.count) {
        const struct expr *current = *POP(&pending);
        struct expr_ref_slice_list_pair_list results = components_frames_scoped_style_results(current);
        EACH (result, results) {
            struct expr_ref_list operands = expr_walk(result->first);
            for (uint32_t i = 0; i < operands.count; i++) {
                const struct expr *operand = operands.at[i];
                if (operand->kind != EXPR_IDENT)
                    continue;
                struct slice name = operand->ident.name;
                // A matched payload can carry a caller's string; web publication needs the call to resolve its colors.
                if (slice_list_has(result->second, name))
                    return (struct slice_set_option){};
                const struct expr **derive = slice_expr_ref_map_get(derives, name);
                if (!derive)
                    slice_set_add(&names, name);
                else if (slice_set_add(&seen, name))
                    PUSH(&pending, *derive);
            }
        }
    }
    return (struct slice_set_option){true, names};
}

// components_frames.rs:1137-1142
static struct ast_attr_list_option components_frames_bundled_style(void *context, struct slice name) {
    const struct ast_file *file = context;
    EACH_BACK (style, file->styles)
        if (slice_equal(style->name, name))
            return (struct ast_attr_list_option){true, style->attrs};
    return (struct ast_attr_list_option){};
}

// components_frames.rs:1134 and 1149: the first `font-family` attribute, if any.
static const struct ast_attr *components_frames_font_family_attr(struct ast_attr_list attrs) {
    EACH (attr, attrs)
        if (slice_is(attr->name, "font-family"))
            return attr;
    return nullptr;
}

// components_frames.rs:1158-1163
static struct measure_kind_slice_list_pair_option components_frames_family_token(void *context,
                                                                                 struct slice name) {
    const struct slice_slice_list_map *tokens = context;
    const struct slice_list *stacks = slice_slice_list_map_get(*tokens, slice_trim(name));
    if (!stacks)
        return (struct measure_kind_slice_list_pair_option){};
    return (struct measure_kind_slice_list_pair_option){true,
                                                        {MEASURE_KIND_FAMILY, slice_list_clone(*stacks)}};
}

// components_frames.rs:1164-1169
static bool components_frames_declared_font(void *context, struct slice name) {
    const struct ast_file *file = context;
    EACH (font, file->fonts)
        if (slice_equal_ignore_case(font->name, name))
            return true;
    return false;
}

// components_frames.rs:1129-1172
bool components_frames_bundled_family(const struct ast_file *file, struct slice_slice_list_map family_tokens,
                                      struct ast_attr_list attrs) {
    struct slice_ast_attr_list_pair_option class = {};
    struct lower_error error = {};
    if (!components_frames_font_family_attr(attrs)) {
        if (!class_rows(attrs, components_frames_bundled_style, (void *)file,
                        (struct generated_style_id_expr_pair_list){}, &class, &error))
            return true;
    }
    struct ast_attr_list rows = attrs;
    if (class.some)
        rows = class.value.second;
    const struct ast_attr *family = components_frames_font_family_attr(rows);
    if (family && !lower_lowerer_literal_family_arms(&family->value))
        return true;
    struct font_use_unit_list fonts = {};
    if (!fonts_font_uses_unit(rows, components_frames_family_token, &family_tokens,
                              components_frames_declared_font, (void *)file, &fonts, &error))
        return true;
    return fonts.count != 0;
}
