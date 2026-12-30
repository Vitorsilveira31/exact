// engine/core/src/order_tree.rs
#include "core.h"

// Up to six entries need no order arena.
enum : size_t { ORDER_TREE_SMALL_LIMIT = 6 };

static void counted_order_tree_demote_if_empty(struct counted_order_tree *self);

// A fault that leaves the order as it was.
static bool order_tree_fault(struct core_fault *error, enum core_fault_kind kind) {
    *error = (struct core_fault){.kind = kind};
    return false;
}

// order_tree.rs:34-37
void order_tree_counts_add(struct order_tree_counts *self, struct order_tree_counts b) {
    self->logical_count += b.logical_count;
    self->rendered_count += b.rendered_count;
}

// order_tree.rs:38-41
void order_tree_counts_subtract(struct order_tree_counts *self, struct order_tree_counts b) {
    self->logical_count -= b.logical_count;
    self->rendered_count -= b.rendered_count;
}

// order_tree.rs:44-46
// A block that no entry of its parent names: the order's own links are broken.
[[noreturn]] void order_tree_orphan(void) {
    UNREACHABLE("parent link");
}

// order_tree.rs:71-84
bool order_tree_copy_entries(struct order_tree_entry_list entries, bool for_insert,
                             struct order_tree_entry_list *out, struct core_fault *error) {
    // Reserved capacity does not change the entries, so the copy grows as it is filled.
    (void)for_insert;
    (void)error;
    struct order_tree_entry_list copy = {};
    EXTEND(&copy, entries);
    *out = copy;
    return true;
}

// order_tree.rs:86-90
bool order_tree_split_entries(struct order_tree_entry_list *entries, size_t at,
                              struct order_tree_entry_list *out, struct core_fault *error) {
    if (at > entries->count)
        panic(format("range start index {} out of range for slice of length {}", at, entries->count));
    struct order_tree_entry_list right = {};
    TRY(order_tree_copy_entries(SUBLIST(*entries, at, entries->count), false, &right, error));
    if (at < entries->count)
        entries->count = (uint32_t)at;
    *out = right;
    return true;
}

// order_tree.rs:93-99
struct order_tree_counts order_tree_block_counts(const struct order_tree_block *self) {
    struct order_tree_counts c = {};
    EACH (e, self->entries)
        order_tree_counts_add(&c, e->counts);
    return c;
}

// order_tree.rs:109-116
struct slot_id_u32_pair_list small_entries(const struct small *self) {
    switch (self->kind) {
    case SMALL_ONE:
        return (struct slot_id_u32_pair_list){(struct slot_id_u32_pair *)&self->one, 1, 0};
    case SMALL_SLICE:
        return self->slice.first;
    }
    UNREACHABLE("small kind");
}

// order_tree.rs:117-124
uint32_t small_rendered(const struct small *self) {
    switch (self->kind) {
    case SMALL_ONE:
        return self->one.second;
    case SMALL_SLICE:
        return self->slice.second;
    }
    UNREACHABLE("small kind");
}

// order_tree.rs:125-133
bool small_try_clone(const struct small *self, struct small *out, struct core_fault *error) {
    (void)error;
    if (self->kind != SMALL_SLICE) {
        *out = small_clone(self);
        return true;
    }
    *out = (struct small){.kind = SMALL_SLICE, .slice = {COPY(self->slice.first), self->slice.second}};
    return true;
}

// order_tree.rs:146-155
bool b_tree_new(const struct order_pool *pool, struct b_tree *out, struct core_fault *error) {
    struct storage_storage storage = {};
    TRY(order_pool_allocate(pool, &storage, error));
    *out = (struct b_tree){.storage = storage, .root = 0, .next = 1};
    return true;
}

// order_tree.rs:177-181
struct counted_order_tree counted_order_tree_new(struct order_pool pool) {
    struct small empty = {.kind = SMALL_SLICE};
    return (struct counted_order_tree){.repr = {.kind = ORDER_TREE_REPR_SMALL, .small = {empty, pool}}};
}

// order_tree.rs:196-201
uint32_t counted_order_tree_len(const struct counted_order_tree *self) {
    if (self->repr.kind == ORDER_TREE_REPR_SMALL)
        return small_entries(&self->repr.small.first).count;
    return self->repr.tree->at[0].counts.logical_count;
}

// order_tree.rs:202-204
bool counted_order_tree_is_empty(const struct counted_order_tree *self) {
    return counted_order_tree_len(self) == 0;
}

// order_tree.rs:205-210
uint32_t counted_order_tree_rendered_len(const struct counted_order_tree *self) {
    if (self->repr.kind == ORDER_TREE_REPR_SMALL)
        return small_rendered(&self->repr.small.first);
    return self->repr.tree->at[0].counts.rendered_count;
}

// order_tree.rs:223-237
bool counted_order_tree_rank_rendered(const struct counted_order_tree *self, struct slot_id id, uint32_t *out,
                                      struct core_fault *error) {
    if (self->repr.kind == ORDER_TREE_REPR_TREE)
        return b_tree_rank_rendered(&self->repr.tree->at[0], id, out, error);
    uint32_t before = 0;
    EACH (e, small_entries(&self->repr.small.first)) {
        if (slot_id_equal(e->first, id)) {
            *out = before;
            return true;
        }
        before += e->second;
    }
    return order_tree_fault(error, CORE_FAULT_STALE_BASE);
}

// order_tree.rs:238-248
bool counted_order_tree_rank_logical(const struct counted_order_tree *self, struct slot_id id, uint32_t *out,
                                     struct core_fault *error) {
    if (self->repr.kind == ORDER_TREE_REPR_TREE)
        return b_tree_rank_logical(&self->repr.tree->at[0], id, out, error);
    struct slot_id_u32_pair_list entries = small_entries(&self->repr.small.first);
    for (uint32_t i = 0; i < entries.count; i++) {
        if (slot_id_equal(entries.at[i].first, id)) {
            *out = i;
            return true;
        }
    }
    return order_tree_fault(error, CORE_FAULT_STALE_BASE);
}

// order_tree.rs:249-265
bool counted_order_tree_select_rendered(const struct counted_order_tree *self, uint32_t n,
                                        struct slot_id_u32_pair *out, struct core_fault *error) {
    if (self->repr.kind == ORDER_TREE_REPR_TREE)
        return b_tree_select_rendered(&self->repr.tree->at[0], n, out, error);
    if (n >= small_rendered(&self->repr.small.first))
        return order_tree_fault(error, CORE_FAULT_OUT_OF_BOUNDS);
    EACH (e, small_entries(&self->repr.small.first)) {
        if (n < e->second) {
            *out = (struct slot_id_u32_pair){e->first, n};
            return true;
        }
        n -= e->second;
    }
    return order_tree_fault(error, CORE_FAULT_OUT_OF_BOUNDS);
}

// order_tree.rs:266-275
bool counted_order_tree_select_logical(const struct counted_order_tree *self, uint32_t n, struct slot_id *out,
                                       struct core_fault *error) {
    if (self->repr.kind == ORDER_TREE_REPR_TREE)
        return b_tree_select_logical(&self->repr.tree->at[0], n, out, error);
    struct slot_id_u32_pair_list entries = small_entries(&self->repr.small.first);
    if (n >= entries.count)
        return order_tree_fault(error, CORE_FAULT_OUT_OF_BOUNDS);
    *out = entries.at[n].first;
    return true;
}

// order_tree.rs:329-372
bool counted_order_tree_insert_in_turn(struct counted_order_tree *self, uint32_t index, struct slot_id handle,
                                       uint32_t rendered_width, uint32_t *out, struct core_fault *error) {
    if (self->repr.kind == ORDER_TREE_REPR_TREE)
        return b_tree_insert_in_turn(&self->repr.tree->at[0], index, handle, rendered_width, out, error);
    struct small *small = &self->repr.small.first;
    struct slot_id_u32_pair_list entries = small_entries(small);
    EACH (e, entries) {
        if (e->first.slot == handle.slot)
            return order_tree_fault(error, CORE_FAULT_STALE_BASE);
    }
    uint32_t rendered = small_rendered(small);
    if (UINT32_MAX - rendered < rendered_width)
        return order_tree_fault(error, CORE_FAULT_INTEGER_OVERFLOW);
    uint32_t next_rendered = rendered + rendered_width;
    size_t pos = index;
    if (pos > entries.count)
        return order_tree_fault(error, CORE_FAULT_OUT_OF_BOUNDS);
    if (!entries.count) {
        *small = (struct small){.kind = SMALL_ONE, .one = {handle, rendered_width}};
        *out = 0;
        return true;
    }
    if (entries.count < ORDER_TREE_SMALL_LIMIT) {
        struct slot_id_u32_pair_list next = {};
        EXTEND(&next, SUBLIST(entries, 0, pos));
        PUSH(&next, {handle, rendered_width});
        EXTEND(&next, SUBLIST(entries, pos, entries.count));
        uint32_t before = 0;
        for (size_t i = 0; i < pos; i++)
            before += entries.at[i].second;
        *small = (struct small){.kind = SMALL_SLICE, .slice = {next, next_rendered}};
        *out = before;
        return true;
    }
    struct b_tree tree = {};
    TRY(b_tree_new(&self->repr.small.second, &tree, error));
    EACH (e, entries) {
        uint32_t ignored = 0;
        TRY(b_tree_insert_in_turn(&tree, b_tree_len(&tree), e->first, e->second, &ignored, error));
    }
    uint32_t before = 0;
    TRY(b_tree_insert_in_turn(&tree, index, handle, rendered_width, &before, error));
    self->repr =
        (struct order_tree_repr){.kind = ORDER_TREE_REPR_TREE, .tree = BOX((struct b_tree_x1){{tree}})};
    *out = before;
    return true;
}

// order_tree.rs:373-385
static void counted_order_tree_demote_if_empty(struct counted_order_tree *self) {
    if (self->repr.kind != ORDER_TREE_REPR_TREE)
        return;
    struct b_tree *t = &self->repr.tree->at[0];
    if (b_tree_len(t) != 0)
        return;
    struct order_pool pool = storage_storage_shared_pool(&t->storage);
    self->repr =
        (struct order_tree_repr){.kind = ORDER_TREE_REPR_SMALL, .small = {{.kind = SMALL_SLICE}, pool}};
}

// order_tree.rs:395-424
bool counted_order_tree_remove_in_turn(struct counted_order_tree *self, struct slot_id h,
                                       struct u32_u32_pair *out, struct core_fault *error) {
    if (self->repr.kind == ORDER_TREE_REPR_TREE) {
        struct b_tree *t = &self->repr.tree->at[0];
        struct u32_order_tree_counts_pair removed = {};
        TRY(b_tree_remove_run(t, LIST_OF(struct slot_id_list, h), &removed, error));
        counted_order_tree_demote_if_empty(self);
        *out = (struct u32_u32_pair){removed.first, removed.second.rendered_count};
        return true;
    }
    struct small *small = &self->repr.small.first;
    struct slot_id_u32_pair_list entries = small_entries(small);
    size_t pos = 0;
    while (pos < entries.count && !slot_id_equal(entries.at[pos].first, h))
        pos++;
    if (pos == entries.count)
        return order_tree_fault(error, CORE_FAULT_STALE_BASE);
    uint32_t before = 0;
    for (size_t i = 0; i < pos; i++)
        before += entries.at[i].second;
    uint32_t width = entries.at[pos].second;
    if (entries.count == 1) {
        *small = (struct small){.kind = SMALL_SLICE};
    } else if (entries.count == 2) {
        *small = (struct small){.kind = SMALL_ONE, .one = entries.at[1 - pos]};
    } else {
        struct slot_id_u32_pair_list next = {};
        EXTEND(&next, SUBLIST(entries, 0, pos));
        EXTEND(&next, SUBLIST(entries, pos + 1, entries.count));
        *small = (struct small){.kind = SMALL_SLICE, .slice = {next, small_rendered(small) - width}};
    }
    *out = (struct u32_u32_pair){before, width};
    return true;
}

// order_tree.rs:425-437
// Remove the adjacent prefix of these unit-width rows in one leaf.
bool counted_order_tree_remove_rows(struct counted_order_tree *self, struct slot_id_list rows,
                                    struct u32_size_pair *out, struct core_fault *error) {
    if (self->repr.kind == ORDER_TREE_REPR_TREE) {
        struct b_tree *t = &self->repr.tree->at[0];
        struct u32_order_tree_counts_pair removed = {};
        TRY(b_tree_remove_run(t, rows, &removed, error));
        counted_order_tree_demote_if_empty(self);
        *out = (struct u32_size_pair){removed.first, removed.second.logical_count};
        return true;
    }
    if (!rows.count)
        panic(format("index out of bounds: the len is {} but the index is {}", rows.count, 0));
    struct u32_u32_pair removed = {};
    TRY(counted_order_tree_remove_in_turn(self, rows.at[0], &removed, error));
    *out = (struct u32_size_pair){removed.first, 1};
    return true;
}

// order_tree.rs:455-488
bool counted_order_tree_move_in_turn(struct counted_order_tree *self, struct slot_id h, uint32_t dest,
                                     struct u32_u32_u32_triple *out, struct core_fault *error) {
    if (dest >= counted_order_tree_len(self))
        return order_tree_fault(error, CORE_FAULT_OUT_OF_BOUNDS);
    if (self->repr.kind == ORDER_TREE_REPR_SMALL) {
        struct slot_id_u32_pair_list entries = small_entries(&self->repr.small.first);
        size_t pos = 0;
        while (pos < entries.count && !slot_id_equal(entries.at[pos].first, h))
            pos++;
        if (pos == entries.count)
            return order_tree_fault(error, CORE_FAULT_STALE_BASE);
        uint32_t from = 0;
        for (size_t i = 0; i < pos; i++)
            from += entries.at[i].second;
        uint32_t width = entries.at[pos].second;
        size_t to_pos = dest;
        struct slot_id_u32_pair moved = entries.at[pos];
        if (pos < to_pos) {
            for (size_t i = pos; i < to_pos; i++)
                entries.at[i] = entries.at[i + 1];
            entries.at[to_pos] = moved;
        } else if (to_pos < pos) {
            for (size_t i = pos; i > to_pos; i--)
                entries.at[i] = entries.at[i - 1];
            entries.at[to_pos] = moved;
        }
        uint32_t to = 0;
        for (size_t i = 0; i < dest; i++)
            to += entries.at[i].second;
        *out = (struct u32_u32_u32_triple){from, to, width};
        return true;
    }
    struct u32_u32_pair removed = {};
    TRY(counted_order_tree_remove_in_turn(self, h, &removed, error));
    uint32_t to = 0;
    TRY(counted_order_tree_insert_in_turn(self, dest, h, removed.second, &to, error));
    *out = (struct u32_u32_u32_triple){removed.first, to, removed.second};
    return true;
}

// order_tree.rs:489-495
bool counted_order_tree_try_clone(const struct counted_order_tree *self, struct counted_order_tree *out,
                                  struct core_fault *error) {
    if (self->repr.kind == ORDER_TREE_REPR_SMALL) {
        struct small small = {};
        TRY(small_try_clone(&self->repr.small.first, &small, error));
        out->repr = (struct order_tree_repr){.kind = ORDER_TREE_REPR_SMALL,
                                             .small = {small, order_pool_clone(&self->repr.small.second)}};
        return true;
    }
    struct b_tree_x1 *tree = BOX((struct b_tree_x1){{b_tree_clone(&self->repr.tree->at[0])}});
    out->repr = (struct order_tree_repr){.kind = ORDER_TREE_REPR_TREE, .tree = tree};
    return true;
}

// order_tree.rs:496-515
struct slot_id_list counted_order_tree_iter(const struct counted_order_tree *self) {
    struct slot_id_list out = {};
    if (self->repr.kind == ORDER_TREE_REPR_SMALL) {
        EACH (e, small_entries(&self->repr.small.first))
            PUSH(&out, e->first);
        return out;
    }
    struct b_tree *t = &self->repr.tree->at[0];
    struct order_tree_tree_cursor cursor = {.tree = t, .depth = 1, .remaining = b_tree_len(t)};
    cursor.blocks.at[0] = b_tree_block_index(t, t->root);
    struct slot_id_option next = order_tree_tree_cursor_next(&cursor);
    while (next.some) {
        PUSH(&out, next.value);
        next = order_tree_tree_cursor_next(&cursor);
    }
    return out;
}

// order_tree.rs:519-521
uint32_t b_tree_len(const struct b_tree *self) {
    return self->counts.logical_count;
}

// order_tree.rs:522-524
uint32_t b_tree_rendered_len(const struct b_tree *self) {
    return self->counts.rendered_count;
}

// order_tree.rs:535-543
size_t b_tree_block_index(const struct b_tree *self, uint64_t id) {
    return storage_storage_index(&self->storage, id);
}

// order_tree.rs:544-546
const struct order_tree_block *b_tree_block(const struct b_tree *self, uint64_t id) {
    return storage_storage_block(&self->storage, b_tree_block_index(self, id));
}

// order_tree.rs:547-549
bool b_tree_edit(struct b_tree *self, uint64_t id, struct order_tree_block **out, struct core_fault *error) {
    return storage_storage_edit(&self->storage, id, false, out, error);
}

// order_tree.rs:550-583
bool b_tree_locate(const struct b_tree *self, struct slot_id handle, void (*visit)(void *context, uint64_t, size_t), void *context, struct order_tree_counts *out, struct core_fault *error) {
    uint64_t leaf = self->root;
    if (!storage_storage_single(&self->storage)) {
        struct u64_option found = storage_storage_location(&self->storage, handle.slot);
        if (!found.some)
            return order_tree_fault(error, CORE_FAULT_STALE_BASE);
        leaf = found.value;
    }
    uint64_t id = leaf;
    struct order_tree_target target = {.kind = ORDER_TREE_TARGET_ROW, .row = handle};
    struct order_tree_counts before = {};
    // Each block on the way up is read once: the entry that leads down and the
    // widths before it.
    for (;;) {
        const struct order_tree_block *b = b_tree_block(self, id);
        size_t i = 0;
        while (i < b->entries.count && !order_tree_target_equal(b->entries.at[i].target, target))
            i++;
        if (i == b->entries.count) {
            if (id == leaf)
                return order_tree_fault(error, CORE_FAULT_STALE_BASE);
            order_tree_orphan();
        }
        visit(context, id, i);
        for (size_t j = 0; j < i; j++)
            order_tree_counts_add(&before, b->entries.at[j].counts);
        if (!b->parent.some) {
            *out = before;
            return true;
        }
        target = (struct order_tree_target){.kind = ORDER_TREE_TARGET_CHILD, .child = id};
        id = b->parent.value;
    }
}
