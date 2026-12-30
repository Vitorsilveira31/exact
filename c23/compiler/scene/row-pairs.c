// scene/src/row_pairs.rs
#include "scene.h"

// row_pairs.rs:25-35
struct u32_scene_node_ref_map row_pairs_fast_map_with_capacity_u32_scene_node_ref(size_t cap) {
    (void)cap;
    return (struct u32_scene_node_ref_map){};
}

// row_pairs.rs:25-35
struct u32_size_map row_pairs_fast_map_with_capacity_u32_size(size_t cap) {
    (void)cap;
    return (struct u32_size_map){};
}

// row_pairs.rs:25-35
struct u64_size_map row_pairs_fast_map_with_capacity_u64_size(size_t cap) {
    (void)cap;
    return (struct u64_size_map){};
}

// row_pairs.rs:38-48
struct u32_set row_pairs_fast_set_with_capacity(size_t cap) {
    (void)cap;
    return (struct u32_set){};
}

// row_pairs.rs:117-119
struct size_range row_slot_shape_range(struct row_slot self) {
    return (struct size_range){self.shape_start, self.shape_end};
}

// row_pairs.rs:327-349
struct rev_nodes_option rev_nodes_build(struct scene_node_list nodes) {
    bool sorted = true;
    for (uint32_t i = 1; i < nodes.count && sorted; i++)
        sorted = nodes.at[i - 1].node < nodes.at[i].node;
    if (sorted) {
        uint32_t min = nodes.count ? nodes.at[0].node : UINT32_MAX;
        uint32_t max = nodes.count ? nodes.at[nodes.count - 1].node : 0;
        return (struct rev_nodes_option){true, {.kind = REV_NODES_SORTED, .sorted = {nodes, min, max}}};
    }
    if (nodes.count <= 8) {
        for (uint32_t i = 0; i < nodes.count; i++)
            for (uint32_t j = 0; j < i; j++)
                if (nodes.at[j].node == nodes.at[i].node)
                    return (struct rev_nodes_option){};
        return (struct rev_nodes_option){true, {.kind = REV_NODES_INLINE, .inline_ = nodes}};
    }
    struct u32_scene_node_ref_map map = row_pairs_fast_map_with_capacity_u32_scene_node_ref(nodes.count);
    for (uint32_t i = 0; i < nodes.count; i++) {
        bool fresh = false;
        const struct scene_node **slot = u32_scene_node_ref_map_entry(&map, nodes.at[i].node, &fresh);
        if (!fresh)
            return (struct rev_nodes_option){};
        *slot = &nodes.at[i];
    }
    return (struct rev_nodes_option){true, {.kind = REV_NODES_HEAP, .heap = map}};
}

// row_pairs.rs:352-364
const struct scene_node *rev_nodes_get(const struct rev_nodes *self, uint32_t id) {
    switch (self->kind) {
    case REV_NODES_SORTED: {
        if (id < self->sorted.min || id > self->sorted.max)
            return nullptr;
        size_t lo = 0, hi = self->sorted.nodes.count;
        while (lo < hi) {
            size_t mid = lo + (hi - lo) / 2;
            uint32_t node = self->sorted.nodes.at[mid].node;
            if (node == id)
                return &self->sorted.nodes.at[mid];
            if (node < id)
                lo = mid + 1;
            else
                hi = mid;
        }
        return nullptr;
    }
    case REV_NODES_INLINE: {
        EACH (n, self->inline_)
            if (n->node == id)
                return n;
        return nullptr;
    }
    case REV_NODES_HEAP: {
        const struct scene_node **found = u32_scene_node_ref_map_get(self->heap, id);
        return found ? *found : nullptr;
    }
    }
    UNREACHABLE("rev_nodes kind");
}

// row_pairs.rs:367-369
bool rev_nodes_contains_key(const struct rev_nodes *self, uint32_t id) {
    return rev_nodes_get(self, id) != nullptr;
}

// row_pairs.rs:375-391
struct replace_list row_pairs_collect_from_revision(const struct scene_tables *held,
                                                    const struct scene_revision *rev,
                                                    struct u32_list list_parents,
                                                    struct u32_size_pair_list_option held_pos) {
    struct row_pairs_positions_option positions = {};
    if (held_pos.some)
        positions = (struct row_pairs_positions_option){
            true,
            {.kind = ROW_PAIRS_POSITIONS_SORTED, .sorted = held_pos.value},
        };
    return row_pairs_collect_inner(held, rev, list_parents, positions);
}

// row_pairs.rs:394-410
struct replace_list row_pairs_collect_indexed(const struct scene_tables *held,
                                              const struct scene_revision *rev, struct u32_list list_parents,
                                              struct size_option (*lookup)(void *context, uint32_t),
                                              void *context) {
    struct row_pairs_positions_option positions = {
        true,
        {.kind = ROW_PAIRS_POSITIONS_INDEX, .index = lookup, .index_context = context},
    };
    return row_pairs_collect_inner(held, rev, list_parents, positions);
}
