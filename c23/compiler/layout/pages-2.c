// layout/api/src/pages.rs
#include "layout.h"

enum : uint32_t { PAGES_ABSENT = 4294967295u };

static void page_index_drop_empty_front(struct page_index *self);
static void sparse_index_free_node(struct sparse_index *self, uint32_t dead);

// pages.rs:950-959
uint32_t page_index_take_sparse(struct page_index *self, unsigned __int128 number) {
    if (!self->sparse)
        return PAGES_ABSENT;
    uint32_t slot = sparse_index_remove(self->sparse, number);
    if (self->sparse->root == PAGES_ABSENT)
        self->sparse = nullptr;
    return slot;
}

// pages.rs:966-979
void page_index_remove(struct page_index *self, unsigned __int128 number) {
    struct size_option pos = page_index_dense_position(self, number);
    if (!pos.some) {
        page_index_take_sparse(self, number);
        return;
    }
    struct dense_chunk *chunk = &self->dense.at[pos.value / PAGES_PER_CHUNK];
    uint32_t *slot = &chunk->slots.at[pos.value % PAGES_PER_CHUNK];
    chunk->live -= *slot != PAGES_ABSENT;
    *slot = PAGES_ABSENT;
    if (chunk->live == 0 && chunk->slots.count == PAGES_PER_CHUNK)
        chunk->slots = (struct u32_list){};
    page_index_drop_empty_front(self);
}

// pages.rs:984-995
void page_index_demote_first(struct page_index *self) {
    size_t first = self->dense_base * PAGES_PER_CHUNK;
    struct dense_chunk front = self->dense.at[0];
    REMOVE(&self->dense, 0, 1);
    self->dense_base += 1;
    if (!self->sparse)
        self->sparse = BOX(sparse_index_default());
    struct sparse_index *sparse = self->sparse;
    for (uint32_t at = 0; at < front.slots.count; at++) {
        uint32_t slot = front.slots.at[at];
        if (slot != PAGES_ABSENT)
            sparse_index_insert(sparse, first + at, slot);
    }
    page_index_drop_empty_front(self);
}

// pages.rs:997-1003
static void page_index_drop_empty_front(struct page_index *self) {
    size_t drop_n = 0;
    while (drop_n < self->dense.count && self->dense.at[drop_n].slots.count == 0)
        drop_n++;
    if (drop_n != 0) {
        REMOVE(&self->dense, 0, drop_n);
        self->dense_base += drop_n;
    }
}

// pages.rs:1006-1011
void page_index_retire(struct page_index self, const struct fragment_arena *arena) {
    fragment_arena_retire_values_dense_chunk(arena, self.dense);
    if (self.sparse)
        fragment_arena_retire_list_dir_node_list(arena, self.sparse->chunks);
}

// pages.rs:1029-1033
uint32_t dir_node_parent(struct dir_node self) {
    return self.kind == DIR_NODE_LEAF ? self.leaf.parent : self.branch.parent;
}

// pages.rs:1043-1049
struct sparse_index sparse_index_default(void) {
    return (struct sparse_index){.root = PAGES_ABSENT};
}

// pages.rs:1053-1056
struct dir_node sparse_index_node(const struct sparse_index *self, uint32_t index) {
    size_t i = index;
    return self->chunks.at[i / PAGES_PER_CHUNK].at[i % PAGES_PER_CHUNK];
}

// pages.rs:1058-1061
void sparse_index_write(struct sparse_index *self, uint32_t index, struct dir_node node) {
    size_t i = index;
    self->chunks.at[i / PAGES_PER_CHUNK].at[i % PAGES_PER_CHUNK] = node;
}

// pages.rs:1063-1077
void sparse_index_set_parent(struct sparse_index *self, uint32_t index, uint32_t new_parent) {
    struct dir_node node = sparse_index_node(self, index);
    if (node.kind == DIR_NODE_LEAF)
        node.leaf.parent = new_parent;
    else
        node.branch.parent = new_parent;
    sparse_index_write(self, index, node);
}

// pages.rs:1079-1089
uint32_t sparse_index_alloc(struct sparse_index *self, struct dir_node node) {
    uint32_t index = self->entries;
    if (self->chunks.count == index / PAGES_PER_CHUNK)
        PUSH(&self->chunks, {});
    PUSH(LAST(self->chunks), node);
    self->entries += 1;
    return index;
}

// pages.rs:1093-1137
// Reclaim a removed node in O(1) by moving the last node into its slot and releasing empty tail
// chunks.
static void sparse_index_free_node(struct sparse_index *self, uint32_t dead) {
    self->entries -= 1;
    uint32_t last = self->entries;
    struct dir_node moved = *POP(LAST(self->chunks));
    if (LAST(self->chunks)->count == 0)
        POP(&self->chunks);
    if (dead == last)
        return;
    sparse_index_write(self, dead, moved);
    uint32_t parent = dir_node_parent(moved);
    if (parent == PAGES_ABSENT) {
        self->root = dead;
    } else {
        struct dir_node parent_node = sparse_index_node(self, parent);
        if (parent_node.kind == DIR_NODE_BRANCH) {
            if (parent_node.branch.children.at[0] == last)
                parent_node.branch.children.at[0] = dead;
            else
                parent_node.branch.children.at[1] = dead;
            sparse_index_write(self, parent, parent_node);
        }
    }
    if (moved.kind == DIR_NODE_BRANCH) {
        sparse_index_set_parent(self, moved.branch.children.at[0], dead);
        sparse_index_set_parent(self, moved.branch.children.at[1], dead);
    }
}

// pages.rs:1141-1161
// A sparse lookup stops at a leaf even for an absent page.
struct u32_u128_u32_triple sparse_index_leaf(const struct sparse_index *self, unsigned __int128 number) {
    uint32_t cur = self->root;
    for (;;) {
        struct dir_node node = sparse_index_node(self, cur);
        if (node.kind == DIR_NODE_LEAF)
            return (struct u32_u128_u32_triple){cur, node.leaf.number, node.leaf.slot};
        size_t side = (number & node.branch.mask) != 0;
        cur = node.branch.children.at[side];
    }
}

// pages.rs:1164-1170
struct size_option sparse_index_get(const struct sparse_index *self, unsigned __int128 number) {
    if (self->root == PAGES_ABSENT)
        return (struct size_option){};
    struct u32_u128_u32_triple leaf = sparse_index_leaf(self, number);
    if (leaf.second == number)
        return (struct size_option){true, leaf.third};
    return (struct size_option){};
}

// pages.rs:1172-1181
void sparse_index_update(struct sparse_index *self, unsigned __int128 number, uint32_t new_slot) {
    size_t i = sparse_index_leaf(self, number).first;
    struct dir_node *node = &self->chunks.at[i / PAGES_PER_CHUNK].at[i % PAGES_PER_CHUNK];
    node->leaf.slot = new_slot;
}

// The highest bit set in `x`, which must not be zero.
static unsigned __int128 highest_bit(unsigned __int128 x) {
    uint64_t high = (uint64_t)(x >> 64);
    if (high)
        return (unsigned __int128)1 << (127 - __builtin_clzll(high));
    return (unsigned __int128)1 << (63 - __builtin_clzll((uint64_t)x));
}

// pages.rs:1183-1241
void sparse_index_insert(struct sparse_index *self, unsigned __int128 number, uint32_t slot) {
    struct dir_node leaf = {.kind = DIR_NODE_LEAF,
                            .leaf = {.number = number, .slot = slot, .parent = PAGES_ABSENT}};
    if (self->root == PAGES_ABSENT) {
        self->root = sparse_index_alloc(self, leaf);
        return;
    }
    unsigned __int128 found = sparse_index_leaf(self, number).second;
    unsigned __int128 split = highest_bit(found ^ number);
    bool has_parent = false;
    uint32_t parent = PAGES_ABSENT;
    size_t parent_side = 0;
    uint32_t cur = self->root;
    for (;;) {
        struct dir_node node = sparse_index_node(self, cur);
        if (node.kind != DIR_NODE_BRANCH || node.branch.mask < split)
            break;
        size_t side = (number & node.branch.mask) != 0;
        has_parent = true;
        parent = cur;
        parent_side = side;
        cur = node.branch.children.at[side];
    }
    uint32_t new_leaf = sparse_index_alloc(self, leaf);
    struct u32_x2 children = (number & split) != 0 ? (struct u32_x2){.at = {cur, new_leaf}}
                                                   : (struct u32_x2){.at = {new_leaf, cur}};
    uint32_t branch_parent = has_parent ? parent : PAGES_ABSENT;
    struct dir_node branch = {.kind = DIR_NODE_BRANCH,
                              .branch = {.mask = split, .parent = branch_parent, .children = children}};
    uint32_t branch_index = sparse_index_alloc(self, branch);
    sparse_index_set_parent(self, new_leaf, branch_index);
    sparse_index_set_parent(self, cur, branch_index);
    if (!has_parent) {
        self->root = branch_index;
        return;
    }
    struct dir_node parent_node = sparse_index_node(self, parent);
    if (parent_node.kind == DIR_NODE_BRANCH) {
        parent_node.branch.children.at[parent_side] = branch_index;
        sparse_index_write(self, parent, parent_node);
    }
}

// pages.rs:1243-1305
uint32_t sparse_index_remove(struct sparse_index *self, unsigned __int128 number) {
    uint32_t cur = self->root;
    if (cur == PAGES_ABSENT)
        return PAGES_ABSENT;
    bool has_parent = false, has_grand = false;
    uint32_t parent = PAGES_ABSENT, grand = PAGES_ABSENT;
    size_t parent_side = 0, grand_side = 0;
    for (;;) {
        struct dir_node node = sparse_index_node(self, cur);
        if (node.kind == DIR_NODE_BRANCH) {
            size_t side = (number & node.branch.mask) != 0;
            grand = parent;
            grand_side = parent_side;
            has_grand = has_parent;
            parent = cur;
            parent_side = side;
            has_parent = true;
            cur = node.branch.children.at[side];
            continue;
        }
        if (node.leaf.number != number)
            return PAGES_ABSENT;
        uint32_t slot = node.leaf.slot;
        if (!has_parent) {
            self->root = PAGES_ABSENT;
            sparse_index_free_node(self, cur);
            return slot;
        }
        struct dir_node parent_node = sparse_index_node(self, parent);
        uint32_t sibling = parent_node.branch.children.at[1 - parent_side];
        sparse_index_set_parent(self, sibling, has_grand ? grand : PAGES_ABSENT);
        if (has_grand) {
            struct dir_node grand_node = sparse_index_node(self, grand);
            if (grand_node.kind == DIR_NODE_BRANCH) {
                grand_node.branch.children.at[grand_side] = sibling;
                sparse_index_write(self, grand, grand_node);
            }
        } else {
            self->root = sibling;
        }
        // Free the higher index first so moving `entries - 1` never relocates
        // the lower dead index.
        sparse_index_free_node(self, cur > parent ? cur : parent);
        sparse_index_free_node(self, cur < parent ? cur : parent);
        return slot;
    }
}
