// engine/core-plan/src/visibility.rs
#include "core-plan.h"

static struct bool_list visibility_holds_other_content(const struct plan *p,
                                                       bool (*leaf)(void *context, uint32_t), void *context);

// visibility.rs:8-10
bool visibility_selected(struct slice_size_map used) {
    return slice_size_map_has(used, VISIBILITY_KEY);
}

// visibility.rs:12-14
bool visibility_declaration(struct bindings_row b) {
    return b.kind == BINDING_KIND_STYLE && b.id == VISIBILITY_ID;
}

// visibility.rs:22-28
bool visibility_at(const struct plan *p, uint32_t id) {
    struct nodes_row node = plan_node(p, id);
    bool declared = false;
    EACH (b, sites_node_bindings(p, &node))
        declared |= visibility_declaration(*b);
    if (declared)
        return true;
    if (node.node_type != GENERATED_NODE_TYPE_TEXT || !node.parent.some)
        return false;
    struct nodes_row parent = plan_node(p, node.parent.value);
    EACH (b, sites_node_bindings(p, &parent))
        if (visibility_declaration(*b))
            return true;
    return false;
}

// visibility.rs:32-34
bool visibility_passive_hidden_text(const struct plan *p, const struct nodes_row *n) {
    return n->node_type == GENERATED_NODE_TYPE_TEXT && visibility_passive(p, n, false);
}

// visibility.rs:39-54
bool mounts_mounts_hidden_content(const struct mounts_mounts *self, bool (*leaf)(void *context, uint32_t),
                                  void *context, uint32_t arg2) {
    const struct plan *p = self->plan;
    struct nodes_row node = plan_node(p, arg2);
    bool hidden;
    if (node.node_type == GENERATED_NODE_TYPE_VIEW) {
        // The elements that hold other content are computed on first use.
        hidden =
            visibility_passive(p, &node, false) && !visibility_holds_other_content(p, leaf, context).at[arg2];
    } else {
        hidden = visibility_passive_hidden_text(p, &node) && leaf(context, arg2);
    }
    return hidden && mounts_mounts_independent(self, &node);
}

// visibility.rs:58-71
// The elements that hold more than passive text, so none of them is a measurement box.
static struct bool_list visibility_holds_other_content(const struct plan *p,
                                                       bool (*leaf)(void *context, uint32_t), void *context) {
    struct bool_list other = {};
    for (uint32_t i = 0; i < p->nodes.count; i++)
        PUSH(&other, false);
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        const struct nodes_row *n = &p->nodes.at[i];
        if (!n->parent.some)
            continue;
        other.at[n->parent.value] |=
            n->node_type != GENERATED_NODE_TYPE_TEXT || !leaf(context, i) || !visibility_passive(p, n, true);
    }
    EACH (id, sites_mount_parents(p))
        other.at[*id] = true;
    return other;
}

// visibility.rs:73-97
bool visibility_passive(const struct plan *p, const struct nodes_row *n, bool inherited) {
    if (n->handlers.len != 0)
        return false;
    bool hidden = false, text = false;
    EACH (b, sites_node_bindings(p, n)) {
        if (visibility_declaration(*b)) {
            struct slice_option direct = bindings_row_direct_text(*b, p);
            if (hidden || !direct.some || !slice_is(direct.value, "hidden"))
                return false;
            hidden = true;
        } else if ((inherited || n->node_type == GENERATED_NODE_TYPE_VIEW)
                   && (bindings_row_is_style(*b, GENERATED_STYLE_ID_USER_SELECT)
                       || bindings_row_is_style(*b, GENERATED_STYLE_ID_LAYOUT_TRANSITION))) {
            return false;
        } else if (b->kind == BINDING_KIND_PROP) {
            struct generated_prop_id_option prop = generated_prop_id_from_wire(b->id);
            if (prop.some && prop.value == GENERATED_PROP_ID_TEXT)
                text = true;
            else if (!prop.some
                     || (prop.value != GENERATED_PROP_ID_TEST_ID
                         && prop.value != GENERATED_PROP_ID_ACCESSIBILITY_LABEL
                         && prop.value != GENERATED_PROP_ID_FONT_SHORTHAND))
                return false;
        }
    }
    return (inherited || hidden) && (text || n->node_type == GENERATED_NODE_TYPE_VIEW);
}
