// engine/core/src/order_tree.rs
#include "core.h"

// A descent recorded while the locator visits the blocks of a row, from the row's leaf upwards.
struct order_tree_run_path {
    struct u64_size_pair at[ORDER_TREE_LEVELS];
    size_t depth;
};

static struct order_tree_path_option b_tree_path_to(struct b_tree *self, uint32_t n);
static bool b_tree_rebalance(struct b_tree *self, uint64_t id, struct core_fault *error);
static void b_tree_structural_change(struct b_tree *self);

static void locate_nothing(void *context, uint64_t block, size_t at) {
    (void)context;
    (void)block;
    (void)at;
}

static void remove_run_visit(void *context, uint64_t block, size_t at) {
    struct order_tree_run_path *path = context;
    path->at[path->depth++] = (struct u64_size_pair){block, at};
}

// order_tree.rs:584-588
size_t b_tree_child_index(const struct b_tree *self, uint64_t parent, uint64_t id) {
    const struct order_tree_block *block = b_tree_block(self, parent);
    struct order_tree_target child = {ORDER_TREE_TARGET_CHILD, .child = id};
    for (uint32_t i = 0; i < block->entries.count; i++)
        if (order_tree_target_equal(block->entries.at[i].target, child))
            return i;
    order_tree_orphan();
}

// order_tree.rs:589-591
bool b_tree_rank_rendered(const struct b_tree *self, struct slot_id id, uint32_t *out, struct core_fault *error) {
    struct order_tree_counts counts;
    TRY(b_tree_locate(self, id, locate_nothing, nullptr, &counts, error));
    *out = counts.rendered_count;
    return true;
}

// order_tree.rs:592-594
bool b_tree_rank_logical(const struct b_tree *self, struct slot_id id, uint32_t *out, struct core_fault *error) {
    struct order_tree_counts counts;
    TRY(b_tree_locate(self, id, locate_nothing, nullptr, &counts, error));
    *out = counts.logical_count;
    return true;
}

// order_tree.rs:598-620
// The blocks from the root to the row at logical index `n`, each with the entry taken in it, and
// the widths of every entry before that row. `None` beyond the order's length, or where the order
// is deeper than a path records.
static struct order_tree_path_option b_tree_path_to(struct b_tree *self, uint32_t n) {
    struct order_tree_path path = {};
    uint64_t id = self->root;
    for (;;) {
        const struct order_tree_block *block = b_tree_block(self, id);
        bool taken = false;
        size_t index = 0;
        struct order_tree_target target = {};
        for (uint32_t i = 0; i < block->entries.count; i++) {
            const struct order_tree_entry *e = &block->entries.at[i];
            if (n < e->counts.logical_count) {
                taken = true;
                index = i;
                target = e->target;
                break;
            }
            n -= e->counts.logical_count;
            order_tree_counts_add(&path.before, e->counts);
        }
        if (!taken)
            return (struct order_tree_path_option){};
        if (path.depth >= ORDER_TREE_LEVELS)
            return (struct order_tree_path_option){};
        path.blocks.at[path.depth] = (struct u64_size_pair){id, index};
        path.depth++;
        if (target.kind == ORDER_TREE_TARGET_ROW)
            return (struct order_tree_path_option){true, path};
        id = target.child;
    }
}

// order_tree.rs:621-652
bool b_tree_select(const struct b_tree *self, uint32_t n, bool rendered, struct slot_id_u32_pair *out, struct core_fault *error) {
    uint32_t len = rendered ? b_tree_rendered_len(self) : b_tree_len(self);
    if (n >= len) {
        *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
        return false;
    }
    uint64_t id = self->root;
    for (;;) {
        const struct order_tree_block *block = b_tree_block(self, id);
        bool descended = false;
        for (uint32_t i = 0; i < block->entries.count; i++) {
            const struct order_tree_entry *entry = &block->entries.at[i];
            uint32_t width = rendered ? entry->counts.rendered_count : entry->counts.logical_count;
            if (n >= width) {
                n -= width;
                continue;
            }
            if (entry->target.kind == ORDER_TREE_TARGET_ROW) {
                *out = (struct slot_id_u32_pair){entry->target.row, n};
                return true;
            }
            id = entry->target.child;
            descended = true;
            break;
        }
        if (!descended) {
            *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
            return false;
        }
    }
}

// order_tree.rs:653-655
bool b_tree_select_rendered(const struct b_tree *self, uint32_t n, struct slot_id_u32_pair *out, struct core_fault *error) {
    return b_tree_select(self, n, true, out, error);
}

// order_tree.rs:656-658
bool b_tree_select_logical(const struct b_tree *self, uint32_t n, struct slot_id *out, struct core_fault *error) {
    struct slot_id_u32_pair found;
    TRY(b_tree_select(self, n, false, &found, error));
    *out = found.first;
    return true;
}

// order_tree.rs:659-664
bool b_tree_allocate(struct b_tree *self, struct order_tree_block b, uint64_t *out,
                     struct core_fault *error) {
    uint64_t id = self->next;
    TRY(storage_storage_put_block(&self->storage, id, b, error));
    self->next += 1;
    *out = id;
    return true;
}

// order_tree.rs:665-673
bool b_tree_adopt(struct b_tree *self, uint64_t id, struct order_tree_entry_list entries,
                  struct core_fault *error) {
    EACH (e, entries) {
        if (e->target.kind == ORDER_TREE_TARGET_ROW) {
            TRY(storage_storage_locate(&self->storage, e->target.row.slot, id, error));
        } else {
            struct order_tree_block *child;
            TRY(b_tree_edit(self, e->target.child, &child, error));
            child->parent = (struct u64_option){true, id};
        }
    }
    return true;
}

// order_tree.rs:674-679
struct order_tree_entry b_tree_child(const struct b_tree *self, uint64_t id) {
    return (struct order_tree_entry){
        .target = {ORDER_TREE_TARGET_CHILD, .child = id},
        .counts = order_tree_block_counts(b_tree_block(self, id)),
    };
}

// order_tree.rs:680-781
static bool b_tree_rebalance(struct b_tree *self, uint64_t id, struct core_fault *error) {
    for (;;) {
        const struct order_tree_block *b = b_tree_block(self, id);
        size_t len = b->entries.count;
        struct u64_option parent = b->parent;
        bool has_first = len > 0;
        struct order_tree_target first = {};
        if (has_first)
            first = b->entries.at[0].target;
        if (len > FANOUT) {
            struct order_tree_entry_list left_entries, right_entries;
            {
                struct order_tree_block *block;
                TRY(b_tree_edit(self, id, &block, error));
                TRY(order_tree_split_entries(&block->entries, ORDER_TREE_MIN, &right_entries, error));
                TRY(order_tree_copy_entries(block->entries, false, &left_entries, error));
            }
            if (!parent.some && has_first && first.kind == ORDER_TREE_TARGET_ROW)
                TRY(b_tree_adopt(self, id, left_entries, error));
            {
                struct order_tree_block *block;
                TRY(b_tree_edit(self, id, &block, error));
                block->entries = left_entries;
            }
            struct order_tree_block fresh = {.parent = parent};
            uint64_t sibling;
            TRY(b_tree_allocate(self, fresh, &sibling, error));
            TRY(b_tree_adopt(self, sibling, right_entries, error));
            {
                struct order_tree_block *block;
                TRY(b_tree_edit(self, sibling, &block, error));
                block->entries = right_entries;
            }
            struct order_tree_entry left = b_tree_child(self, id);
            struct order_tree_entry right = b_tree_child(self, sibling);
            if (parent.some) {
                size_t i = b_tree_child_index(self, parent.value, id);
                struct order_tree_block *block;
                TRY(b_tree_edit(self, parent.value, &block, error));
                block->entries.at[i] = left;
                INSERT(&block->entries, i + 1, right);
                id = parent.value;
            } else {
                struct order_tree_entry_list entries;
                TRY(order_tree_copy_entries(LIST_OF(struct order_tree_entry_list, left, right), false,
                                            &entries, error));
                uint64_t root;
                TRY(b_tree_allocate(self, (struct order_tree_block){.entries = entries}, &root, error));
                struct order_tree_block *block;
                TRY(b_tree_edit(self, id, &block, error));
                block->parent = (struct u64_option){true, root};
                TRY(b_tree_edit(self, sibling, &block, error));
                block->parent = (struct u64_option){true, root};
                self->root = root;
                id = root;
            }
            b_tree_structural_change(self);
        } else if (parent.some) {
            size_t i = b_tree_child_index(self, parent.value, id);
            if (len < ORDER_TREE_MIN) {
                size_t a = i > 0 ? i - 1 : 0;
                const struct order_tree_block *pblock = b_tree_block(self, parent.value);
                size_t count = pblock->entries.count;
                if (a >= count)
                    panic(format("index out of bounds: the len is {} but the index is {}", count, a));
                struct order_tree_target lt = pblock->entries.at[a].target;
                if (a + 1 >= count)
                    panic(format("index out of bounds: the len is {} but the index is {}", count, a + 1));
                struct order_tree_target rt = pblock->entries.at[a + 1].target;
                if (lt.kind != ORDER_TREE_TARGET_CHILD || rt.kind != ORDER_TREE_TARGET_CHILD)
                    UNREACHABLE("internal error: entered unreachable code");
                uint64_t left = lt.child;
                uint64_t right = rt.child;
                struct order_tree_block *block;
                TRY(b_tree_edit(self, left, &block, error));
                struct order_tree_entry_list merged = TAKE(&block->entries);
                uint32_t boundary = merged.count;
                TRY(b_tree_edit(self, right, &block, error));
                EXTEND(&merged, block->entries);
                block->entries.count = 0;
                if (merged.count <= FANOUT) {
                    TRY(b_tree_adopt(self, left, SUBLIST(merged, boundary, merged.count), error));
                    TRY(b_tree_edit(self, left, &block, error));
                    block->entries = merged;
                    TRY(storage_storage_remove(&self->storage, right, error));
                    TRY(b_tree_edit(self, parent.value, &block, error));
                    REMOVE(&block->entries, a + 1, 1);
                    b_tree_structural_change(self);
                } else {
                    uint32_t middle = merged.count / 2;
                    struct order_tree_entry_list r;
                    TRY(order_tree_split_entries(&merged, middle, &r, error));
                    // Only entries crossing the old boundary change leaf or parent.
                    if (middle < boundary)
                        TRY(b_tree_adopt(self, right, SUBLIST(r, 0, boundary - middle), error));
                    else
                        TRY(b_tree_adopt(self, left, SUBLIST(merged, boundary, merged.count), error));
                    TRY(b_tree_edit(self, left, &block, error));
                    block->entries = merged;
                    TRY(b_tree_edit(self, right, &block, error));
                    block->entries = r;
                    struct order_tree_entry right_child = b_tree_child(self, right);
                    TRY(b_tree_edit(self, parent.value, &block, error));
                    block->entries.at[a + 1] = right_child;
                }
                struct order_tree_entry left_child = b_tree_child(self, left);
                TRY(b_tree_edit(self, parent.value, &block, error));
                block->entries.at[a] = left_child;
            } else {
                struct order_tree_entry child = b_tree_child(self, id);
                struct order_tree_block *block;
                TRY(b_tree_edit(self, parent.value, &block, error));
                block->entries.at[i] = child;
            }
            id = parent.value;
        } else {
            if (len == 1 && has_first && first.kind == ORDER_TREE_TARGET_CHILD) {
                uint64_t child = first.child;
                const struct order_tree_block *only = b_tree_block(self, child);
                bool leaf =
                    only->entries.count > 0 && only->entries.at[0].target.kind == ORDER_TREE_TARGET_ROW;
                if (leaf)
                    storage_storage_keep_block(&self->storage, child);
                else
                    TRY(storage_storage_remove(&self->storage, id, error));
                self->root = child;
                struct order_tree_block *block;
                TRY(b_tree_edit(self, child, &block, error));
                block->parent = (struct u64_option){};
            }
            self->counts = order_tree_block_counts(b_tree_block(self, self->root));
            return true;
        }
    }
}

// order_tree.rs:782-789
static void b_tree_structural_change(struct b_tree *self) {
    (void)self;
}

// order_tree.rs:790-869
bool b_tree_insert_in_turn(struct b_tree *self, uint32_t index, struct slot_id handle,
                           uint32_t rendered_width, uint32_t *out, struct core_fault *error) {
    // A row already placed is refused before anything else. An order of several blocks
    // learns it where it places the row's locator, which changes nothing for a slot that
    // has one; an order of one block, and an insertion refused for another reason, read
    // the slot's place first, so each refusal is the one it was.
    uint32_t len = b_tree_len(self);
    uint32_t rendered_len = b_tree_rendered_len(self);
    bool grows = len < UINT32_MAX && rendered_width <= UINT32_MAX - rendered_len;
    bool single = storage_storage_single(&self->storage);
    bool placed_by_locator = !single && grows && index <= len;
    if (!placed_by_locator && storage_storage_location(&self->storage, handle.slot).some) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
        return false;
    }
    if (!grows) {
        *error = (struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW};
        return false;
    }
    if (index > len) {
        *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
        return false;
    }
    bool end = index == len;
    struct order_tree_path path = {};
    uint64_t leaf = self->root;
    size_t pos = index;
    if (!single) {
        struct order_tree_path_option found = b_tree_path_to(self, index - (uint32_t)end);
        if (!found.some) {
            *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
            return false;
        }
        path = found.value;
        leaf = path.blocks.at[path.depth - 1].first;
        pos = path.blocks.at[path.depth - 1].second + (size_t)end;
    }
    struct order_tree_counts counts = {1, rendered_width};
    if (placed_by_locator) {
        bool fresh;
        TRY(storage_storage_locate_new(&self->storage, handle.slot, leaf, &fresh, error));
        if (!fresh) {
            *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
            return false;
        }
    }
    struct order_tree_block *block;
    TRY(storage_storage_edit(&self->storage, leaf, true, &block, error));
    struct order_tree_target target = {ORDER_TREE_TARGET_ROW, .row = handle};
    struct order_tree_entry entry = {target, counts};
    INSERT(&block->entries, pos, entry);
    bool fits = block->entries.count <= FANOUT;
    // At a single leaf the logical index is the entry offset. A keyed
    // append often leaves just the zero-width marker after that offset.
    uint32_t suffix = 0;
    if (single && !end)
        for (size_t k = pos + 1; k < block->entries.count; k++)
            suffix += block->entries.at[k].counts.rendered_count;
    if (!fits) {
        TRY(b_tree_rebalance(self, leaf, error));
        return b_tree_rank_rendered(self, handle, out, error);
    }
    // No block splits, so each block above the leaf counts the row under the child it
    // already holds, as rebalancing recounts it, and no entry changes its block.
    size_t above = path.depth > 0 ? path.depth - 1 : 0;
    for (size_t k = above; k-- > 0;) {
        struct u64_size_pair step = path.blocks.at[k];
        struct order_tree_block *parent;
        TRY(b_tree_edit(self, step.first, &parent, error));
        if (step.second >= parent->entries.count) {
            *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
            return false;
        }
        order_tree_counts_add(&parent->entries.at[step.second].counts, counts);
    }
    uint32_t rendered = single || end ? b_tree_rendered_len(self) - suffix : path.before.rendered_count;
    order_tree_counts_add(&self->counts, counts);
    *out = rendered;
    return true;
}

// order_tree.rs:870-905
bool b_tree_remove_run(struct b_tree *self, struct slot_id_list rows, struct u32_order_tree_counts_pair *out,
                       struct core_fault *error) {
    struct order_tree_run_path path = {};
    struct order_tree_counts before;
    TRY(b_tree_locate(self, rows.at[0], remove_run_visit, &path, &before, error));
    uint64_t leaf = path.at[0].first;
    size_t index = path.at[0].second;
    struct order_tree_block *block;
    TRY(b_tree_edit(self, leaf, &block, error));
    uint32_t count = 1;
    for (uint32_t k = (uint32_t)index + 1, r = 1; k < block->entries.count && r < rows.count; k++, r++) {
        struct order_tree_target row = {ORDER_TREE_TARGET_ROW, .row = rows.at[r]};
        if (!order_tree_target_equal(block->entries.at[k].target, row))
            break;
        count++;
    }
    struct order_tree_counts removed = {};
    for (uint32_t k = 0; k < count; k++)
        order_tree_counts_add(&removed, block->entries.at[index + k].counts);
    REMOVE(&block->entries, index, count);
    bool underfull = block->entries.count < ORDER_TREE_MIN;
    if (leaf != self->root) {
        for (uint32_t k = 0; k < count; k++)
            TRY(storage_storage_forget_slot(&self->storage, rows.at[k].slot, error));
        if (underfull) {
            TRY(b_tree_rebalance(self, leaf, error));
            *out = (struct u32_order_tree_counts_pair){before.rendered_count, removed};
            return true;
        }
    }
    // The same children occupy the same entries up to the root.
    for (size_t k = 1; k < path.depth; k++) {
        struct u64_size_pair step = path.at[k];
        struct order_tree_block *parent;
        TRY(b_tree_edit(self, step.first, &parent, error));
        order_tree_counts_subtract(&parent->entries.at[step.second].counts, removed);
    }
    order_tree_counts_subtract(&self->counts, removed);
    *out = (struct u32_order_tree_counts_pair){before.rendered_count, removed};
    return true;
}

// order_tree.rs:917-939
struct slot_id_option order_tree_tree_cursor_next(struct order_tree_tree_cursor *self) {
    while (self->depth > 0) {
        size_t level = self->depth - 1;
        const struct order_tree_block *block =
            storage_storage_block(&self->tree->storage, self->blocks.at[level]);
        if (self->positions.at[level] >= block->entries.count) {
            self->depth -= 1;
            continue;
        }
        const struct order_tree_entry *entry = &block->entries.at[self->positions.at[level]];
        self->positions.at[level] += 1;
        if (entry->target.kind == ORDER_TREE_TARGET_ROW) {
            self->remaining -= 1;
            return (struct slot_id_option){true, entry->target.row};
        }
        self->blocks.at[self->depth] = b_tree_block_index(self->tree, entry->target.child);
        self->positions.at[self->depth] = 0;
        self->depth += 1;
    }
    return (struct slot_id_option){};
}
