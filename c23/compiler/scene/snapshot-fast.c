// scene/src/snapshot_fast.rs
#include "scene.h"

enum : uint32_t { WHOLE_UNSET = 4294967295u };
enum : uint32_t { WHOLE_ROOT = 4294967294u };
enum : size_t { IN_PLACE_LIMIT = 32 };

static struct u32_option snapshot_snapshot_match_in_place(const struct snapshot_snapshot *self,
                                                          const struct scene_revision *r,
                                                          const struct scene_node *node);
static struct in_place_option snapshot_snapshot_check_unordered(const struct snapshot_snapshot *self,
                                                                const struct scene_revision *r);

// Lists `node` under `parent` in `parent_idx`; false when `node` is unknown or already listed.
static bool whole_list(const struct compact_map *index, struct u32_list *parent_idx, uint32_t node,
                       uint32_t parent) {
    struct u32_option at = compact_map_get(index, node);
    if (!at.some)
        return false;
    uint32_t *slot = &parent_idx->at[at.value];
    if (*slot != WHOLE_UNSET)
        return false;
    *slot = parent;
    return true;
}

// snapshot_fast.rs:13-73
struct compact_map_u32_list_pair_option fast_validate_whole_tree(struct u32_list roots,
                                                                 struct scene_item_list items) {
    if ((size_t)items.count > WHOLE_ROOT)
        return (struct compact_map_u32_list_pair_option){};
    struct compact_map node_idx = {};
    struct u32_list ids = {};
    EACH (item, items)
        PUSH(&ids, item->node.node);
    compact_map_reset_for_whole(&node_idx, items.count, ids);
    for (uint32_t idx = 0; idx < items.count; idx++)
        if (compact_map_insert(&node_idx, items.at[idx].node.node, idx).some)
            return (struct compact_map_u32_list_pair_option){};
    struct u32_list parent_idx = {};
    for (uint32_t i = 0; i < items.count; i++)
        PUSH(&parent_idx, WHOLE_UNSET);
    for (uint32_t i = 0; i < roots.count; i++)
        if (!whole_list(&node_idx, &parent_idx, roots.at[i], WHOLE_ROOT))
            return (struct compact_map_u32_list_pair_option){};
    for (uint32_t parent = 0; parent < items.count; parent++) {
        const struct scene_item *item = &items.at[parent];
        for (uint32_t k = 0; k < item->children.count; k++)
            if (!whole_list(&node_idx, &parent_idx, item->children.at[k], parent))
                return (struct compact_map_u32_list_pair_option){};
    }
    for (uint32_t i = 0; i < parent_idx.count; i++)
        if (parent_idx.at[i] == WHOLE_UNSET)
            return (struct compact_map_u32_list_pair_option){};
    // Each node now has exactly one listing. Following parent links must reach
    // a root or a path already proved to reach one, never the same walk again.
    struct u32_list seen_from = {};
    for (uint32_t i = 0; i < items.count; i++) {
        const struct scene_item *item = &items.at[i];
        if (!item->children.count || parent_idx.at[i] == WHOLE_ROOT)
            continue;
        if (!seen_from.count)
            for (uint32_t k = 0; k < items.count; k++)
                PUSH(&seen_from, WHOLE_UNSET);
        uint32_t start = i, at = i;
        for (;;) {
            uint32_t mark = seen_from.at[at];
            if (mark != WHOLE_UNSET) {
                if (mark == start)
                    return (struct compact_map_u32_list_pair_option){};
                break;
            }
            seen_from.at[at] = start;
            uint32_t p = parent_idx.at[at];
            if (p == WHOLE_ROOT)
                break;
            at = p;
        }
    }
    return (struct compact_map_u32_list_pair_option){true, {node_idx, parent_idx}};
}

// snapshot_fast.rs:81-111
void snapshot_snapshot_install_parents(struct snapshot_snapshot *self, struct scene_item_list items,
                                       struct u32_list parents, size_t roots,
                                       const struct compact_map *index) {
    size_t count = (size_t)items.count - roots;
    struct u32_u32_pair_list links = {};
    uint32_t n = items.count < parents.count ? items.count : parents.count;
    for (uint32_t i = 0; i < n; i++)
        if (parents.at[i] != WHOLE_ROOT)
            PUSH(&links, ((struct u32_u32_pair){items.at[i].node.node, items.at[parents.at[i]].node.node}));
    // A fully dense index rules out the empty marker as a parent number.
    struct size_option len = compact_map_dense_span(index, count);
    if (len.some) {
        struct u32_list dense = {};
        for (size_t k = 0; k < len.value; k++)
            PUSH(&dense, UINT32_MAX);
        EACH (link, links)
            dense.at[link->first] = link->second;
        self->parents = compact_map_from_dense(dense, count);
    } else {
        struct u32_list eligible = {};
        EACH (link, links)
            if (link->second != UINT32_MAX)
                PUSH(&eligible, link->first);
        compact_map_reset_for_whole(&self->parents, count, eligible);
        EACH (link, links)
            compact_map_insert(&self->parents, link->first, link->second);
    }
}

// snapshot_fast.rs:114-123
static struct u32_option snapshot_snapshot_match_in_place(const struct snapshot_snapshot *self,
                                                          const struct scene_revision *r,
                                                          const struct scene_node *node) {
    struct u32_option found = compact_map_get(&self->items.index, node->node);
    if (!found.some)
        return (struct u32_option){};
    uint32_t idx = found.value;
    const struct scene_item *held = &self->items.dense.at[idx];
    if (held->node.generation != node->generation)
        return (struct u32_option){};
    struct u32_list children = {};
    struct slice error = {};
    if (!sides_range_u32(r->children, node->children_offset, node->children_count, &children, &error))
        return (struct u32_option){};
    if (!u32_list_equal(held->children, children))
        return (struct u32_option){};
    return (struct u32_option){true, idx};
}

// Unchanged edges and generations let us reuse the held tree. Increasing
// dense positions also prove uniqueness without a set.
// snapshot_fast.rs:127-148
struct in_place_option snapshot_snapshot_in_place_indices(const struct snapshot_snapshot *self,
                                                          const struct scene_revision *r) {
    if (r->nodes.count <= IN_PLACE_LIMIT) {
        struct u32_x32 indices = {};
        for (uint32_t i = 0; i < r->nodes.count; i++) {
            struct u32_option idx = snapshot_snapshot_match_in_place(self, r, &r->nodes.at[i]);
            if (!idx.some)
                return (struct in_place_option){};
            for (uint32_t j = 0; j < i; j++)
                if (indices.at[j] == idx.value)
                    return (struct in_place_option){};
            indices.at[i] = idx.value;
        }
        return (struct in_place_option){true, {.kind = IN_PLACE_INLINE, .inline_ = indices}};
    }
    struct u32_option previous = {};
    for (uint32_t i = 0; i < r->nodes.count; i++) {
        struct u32_option idx = snapshot_snapshot_match_in_place(self, r, &r->nodes.at[i]);
        if (!idx.some)
            return (struct in_place_option){};
        if (previous.some && idx.value <= previous.value)
            return snapshot_snapshot_check_unordered(self, r);
        previous = idx;
    }
    return (struct in_place_option){true, {.kind = IN_PLACE_DYNAMIC}};
}

// snapshot_fast.rs:150-178
static struct in_place_option snapshot_snapshot_check_unordered(const struct snapshot_snapshot *self,
                                                                const struct scene_revision *r) {
    size_t words = (item_store_len(&self->items) + 63) / 64;
    uint64_t stack[64] = {};
    uint64_t *bits = stack;
    if (words > 64) {
        if (words <= r->nodes.count) {
            bits = allocate(words * sizeof *bits);
        } else {
            // A sparse edit must not allocate in proportion to the held tree.
            struct u32_list indices = {};
            for (uint32_t i = 0; i < r->nodes.count; i++) {
                struct u32_option idx = snapshot_snapshot_match_in_place(self, r, &r->nodes.at[i]);
                if (!idx.some)
                    return (struct in_place_option){};
                PUSH(&indices, idx.value);
            }
            SORT(&indices, u32_order);
            for (uint32_t i = 1; i < indices.count; i++)
                if (indices.at[i - 1] == indices.at[i])
                    return (struct in_place_option){};
            return (struct in_place_option){true, {.kind = IN_PLACE_DYNAMIC}};
        }
    }
    for (uint32_t i = 0; i < r->nodes.count; i++) {
        struct u32_option found = snapshot_snapshot_match_in_place(self, r, &r->nodes.at[i]);
        if (!found.some)
            return (struct in_place_option){};
        size_t idx = found.value;
        uint64_t *word = &bits[idx / 64];
        uint64_t bit = 1ull << (idx % 64);
        if (*word & bit)
            return (struct in_place_option){};
        *word |= bit;
    }
    return (struct in_place_option){true, {.kind = IN_PLACE_DYNAMIC}};
}

static void snapshot_snapshot_apply_node(struct snapshot_snapshot *self, const struct scene_node *node,
                                         uint32_t idx) {
    struct scene_node *held = &self->items.dense.at[idx].node;
    self->authored_inert -= (held->flags & AUTHOREDINERT) != 0;
    self->authored_inert += (node->flags & AUTHOREDINERT) != 0;
    *held = *node;
    held->children_offset = 0;
    held->children_count = 0;
}

// snapshot_fast.rs:180-200
void snapshot_snapshot_update_nodes(struct snapshot_snapshot *self, struct scene_node_list nodes,
                                    const struct in_place *in_place) {
    if (in_place->kind == IN_PLACE_INLINE) {
        for (uint32_t i = 0; i < nodes.count && i < IN_PLACE_LIMIT; i++)
            snapshot_snapshot_apply_node(self, &nodes.at[i], in_place->inline_.at[i]);
    } else {
        for (uint32_t i = 0; i < nodes.count; i++) {
            struct u32_option idx = compact_map_get(&self->items.index, nodes.at[i].node);
            if (!idx.some)
                UNREACHABLE("validated in-place node");
            snapshot_snapshot_apply_node(self, &nodes.at[i], idx.value);
        }
    }
}
