// layout/api/src/receipt.rs
#include "layout.h"

static void receipt_diff_job_visit_one_sided(struct receipt_diff_job *self,
                                             struct size_receipt_children_pair arg1,
                                             struct fragment_storage *store,
                                             struct diff_overrides_option *patches);

// Operations::CHUNK
enum : size_t { RECEIPT_CHUNK = 128 };

// `chunk.get(from..).unwrap_or(&[])`
static struct placed_child_list receipt_tail(struct placed_child_list chunk, size_t from) {
    if (from > chunk.count)
        return (struct placed_child_list){};
    return (struct placed_child_list){.at = chunk.at + from, .count = chunk.count - (uint32_t)from};
}

struct receipt_begin_step {
    const struct fragment_arena *arena;
    struct fragment_id_option base;
    struct fragment_id root;
    bool resized;
    struct diff_overrides_option *patches;
};

struct receipt_patch_step {
    struct receipt_diff_job *diff;
    struct diff_overrides_option *patches;
};

static struct layout_receipt_receipt_diff_job_box_result_option receipt_begin_step(
    void *context, struct job_budget *budget) {
    struct receipt_begin_step *c = context;
    struct layout_receipt out = {};
    struct receipt_diff_job *error = nullptr;
    struct layout_receipt_receipt_diff_job_box_result result = {};
    result.ok =
        receipt_diff_job_begin(c->arena, c->base, c->root, c->resized, c->patches, budget, &out, &error);
    if (result.ok)
        result.value = out;
    else
        result.error = error;
    return (struct layout_receipt_receipt_diff_job_box_result_option){true, result};
}

static struct layout_receipt_option receipt_patch_step(void *context, struct job_budget *budget) {
    struct receipt_patch_step *c = context;
    return receipt_diff_job_step_patched(c->diff, budget, c->patches);
}

// receipt.rs:399-407
struct fragment_id layout_job_published_child(struct layout_job *self, struct fragment_id child) {
    struct layout_pages_pages_fragment_id_node_key_list_pair *live = &self->state.patched_live;
    if (layout_pages_pages_fragment_id_node_key_list_pair_is_empty(live))
        return child;
    const struct fragment *f = fragment_arena_borrow(layout_job_arena(self), child);
    struct fragment_id_option patched = receipt_boundary_patch(live, f);
    return patched.some ? patched.value : child;
}

// receipt.rs:545-597
struct node_key_u32_pair_receipt_visit_pair_option_x2 receipt_walk_below(
    struct receipt_walk *self, struct fragment_id_fragment_ref_pair old,
    struct fragment_id_fragment_ref_pair new, size_t idx) {
    const struct child_list *before = &old.second->children;
    const struct child_list *after = &new.second->children;
    bool plain = !receipt_patched_below(*self->patches, old.second);
    size_t at = self->lists->count;
    struct node_key_u32_pair parent = receipt_key(new.second);
    struct node_key_u32_pair_receipt_visit_pair_option_x2 found = {};
    struct placed_child_list_option few_olds = child_list_inline_slice(before);
    struct placed_child_list_option few_news = child_list_inline_slice(after);
    size_t len;
    if (few_olds.some && few_news.some && few_olds.value.count == few_news.value.count && idx == 0) {
        found = receipt_walk_pairs(self, (struct placed_child_list_x2){{few_olds.value, few_news.value}},
                                   (struct node_key_u32_pair_bool_pair){parent, plain}, &idx);
        len = few_olds.value.count;
    } else {
        size_t before_len = child_list_len(before), after_len = child_list_len(after);
        len = before_len > after_len ? before_len : after_len;
    }
    bool shares = plain && len > INLINE_LIST_CAP;
    while (idx < len && self->room > 0 && !found.at[0].some && !found.at[1].some) {
        if (shares && idx % CHUNK_SIZE == 0 && child_list_chunk_ptr_eq(before, after, idx / CHUNK_SIZE)) {
            idx += CHUNK_SIZE;
            self->room -= 1;
            continue;
        }
        size_t from = idx % CHUNK_SIZE;
        struct placed_child_list olds = receipt_tail(child_list_chunk_slice(before, idx / CHUNK_SIZE), from);
        struct placed_child_list news = receipt_tail(child_list_chunk_slice(after, idx / CHUNK_SIZE), from);
        found = receipt_walk_pairs(self, (struct placed_child_list_x2){{olds, news}},
                                   (struct node_key_u32_pair_bool_pair){parent, plain}, &idx);
        if (olds.count == 0 || news.count == 0) {
            struct node_key_u32_pair_receipt_visit_pair_option old_box = {};
            struct node_key_u32_pair_receipt_visit_pair_option new_box = {};
            if (olds.count) {
                struct placed_child c = olds.at[0];
                struct fragment_id_fragment_ref_pair old_ref =
                    receipt_resolve_old(self->store, self->patches, c.fragment);
                old_box = (struct node_key_u32_pair_receipt_visit_pair_option){
                    true, receipt_unpaired(old_ref, receipt_place(parent, c, idx))};
            }
            if (news.count) {
                struct placed_child c = news.at[0];
                struct fragment_id_fragment_ref_pair new_ref = {c.fragment,
                                                                receipt_frag(self->store, c.fragment)};
                new_box = (struct node_key_u32_pair_receipt_visit_pair_option){
                    true, receipt_unpaired(new_ref, receipt_place(parent, c, idx))};
            }
            found = (struct node_key_u32_pair_receipt_visit_pair_option_x2){{old_box, new_box}};
            idx += 1;
            self->room -= 1;
        }
    }
    if (idx < len) {
        // Under what the boxes below left, which is compared before it.
        struct receipt_children rest = {.ids = {{{true, old.first}, {true, new.first}}}, .index = idx};
        INSERT(self->lists, at, rest);
    }
    return found;
}

// receipt.rs:611-626
struct receipt_diff_job receipt_diff_job_new(const struct fragment_arena *arena,
                                             struct fragment_id_option base, struct fragment_id root) {
    if (base.some)
        fragment_arena_retain(arena, base.value);
    fragment_arena_retain(arena, root);
    return (struct receipt_diff_job){
        .arena = fragment_arena_clone(arena),
        .base = base,
        .root = root,
        .unmatched = unmatched_default(),
        .finished = false,
    };
}

// receipt.rs:630-669
struct layout_receipt_node_key_list_pair receipt_diff_job_diff_with_patches(
    const struct fragment_arena *arena, struct fragment_id_option base, struct fragment_id root,
    struct layout_pages_pages_fragment_id_node_key_list_pair *live, struct layout_pages_pages_u32 *above,
    bool resized, struct layout_checkpoints *slices) {
    struct node_key_list consumed = {};
    struct diff_overrides_option patches = {};
    if (!layout_pages_pages_fragment_id_node_key_list_pair_is_empty(live))
        patches = (struct diff_overrides_option){true, {live, above, &consumed}};
    struct receipt_begin_step begin_context = {arena, base, root, resized, &patches};
    struct layout_receipt first = {};
    struct receipt_diff_job *diff = nullptr;
    bool begun = layout_checkpoints_advance_layout_receipt_receipt_diff_job_box_result(
        slices, receipt_begin_step, &begin_context, &first, &diff);
    struct layout_receipt receipt = first;
    if (!begun) {
        struct receipt_patch_step step = {diff, &patches};
        receipt = layout_checkpoints_advance_layout_receipt(slices, receipt_patch_step, &step);
        receipt_diff_job_drop(diff);
    }
    if (resized)
        arena->store->receipt_len = receipt.ops.count < RECEIPT_CHUNK ? receipt.ops.count : RECEIPT_CHUNK;
    return (struct layout_receipt_node_key_list_pair){receipt, consumed};
}

// receipt.rs:673-724
bool receipt_diff_job_begin(const struct fragment_arena *arena, struct fragment_id_option base,
                            struct fragment_id root, bool resized, struct diff_overrides_option *patches,
                            struct job_budget *budget, struct layout_receipt *out,
                            struct receipt_diff_job **error) {
    struct fragment_storage *store = arena->store;
    if (!base.some) {
        struct layout_receipt_option fresh = {};
        if (!patches->some)
            fresh = receipt_emit_fresh_tree(store, root, budget);
        if (fresh.some) {
            *out = fresh.value;
            return true;
        }
        *error = BOX(receipt_diff_job_new(arena, base, root));
        return false;
    }
    struct operations ops = {};
    struct receipt_children_list lists = {};
    ops.direct = receipt_is_direct(store, *budget);
    job_budget_charge(budget, 1);
    // The receipt's reserved capacity only saves time, so it is not reserved.
    (void)resized;
    struct fragment_id_fragment_ref_pair old_box = {base.value, receipt_frag(store, base.value)};
    struct fragment_id_fragment_ref_pair new_box = {root, receipt_frag(store, root)};
    struct node_key_u32_pair_receipt_visit_pair_option_x2 unpaired = {};
    if (receipt_compare_box(old_box, new_box, *patches, &ops)) {
        struct receipt_walk walk = {store, patches, &ops, &lists, 256};
        unpaired = receipt_walk_below(&walk, old_box, new_box, 0);
    }
    bool done = lists.count == 0 && ops.chunks.count == 0;
    if (done && !unpaired.at[0].some && !unpaired.at[1].some) {
        *out = (struct layout_receipt){base, root, ops.tail};
        return true;
    }
    struct receipt_diff_job *diff = BOX(receipt_diff_job_new(arena, base, root));
    diff->started = true;
    EXTEND(&diff->lists, lists);
    diff->ops = ops;
    receipt_diff_job_meet(diff, unpaired, arena->store, patches);
    *error = diff;
    return false;
}

// receipt.rs:727-742
void receipt_diff_job_meet(struct receipt_diff_job *self,
                           struct node_key_u32_pair_receipt_visit_pair_option_x2 boxes,
                           struct fragment_storage *store, struct diff_overrides_option *patches) {
    for (size_t side = 0; side < 2; side++) {
        struct node_key_u32_pair_receipt_visit_pair_option found = boxes.at[side];
        if (!found.some)
            continue;
        struct node_key_u32_pair k = found.value.first;
        struct receipt_visit visit = found.value.second;
        struct receipt_visit_option_x2_option pair =
            unmatched_take(&self->unmatched, k, (struct fragment_id_option){});
        if (pair.some) {
            pair.value.at[side] = (struct receipt_visit_option){true, visit};
            receipt_diff_job_own_compare(self, pair.value, store, patches);
        } else {
            unmatched_insert(&self->unmatched, k, (struct receipt_edge){visit, side});
        }
    }
}

// receipt.rs:744-800
void receipt_diff_job_own_compare(struct receipt_diff_job *self, struct receipt_visit_option_x2 pair,
                                  struct fragment_storage *store, struct diff_overrides_option *patches) {
    bool has_children;
    if (pair.at[0].some && pair.at[1].some) {
        struct receipt_visit a = pair.at[0].value;
        struct receipt_visit b = pair.at[1].value;
        if (fragment_id_equal(a.id, b.id) && layout_receipt_placement_equal(&a.place, &b.place)
            && !patches->some)
            return;
        const struct fragment *new_frag = receipt_frag(store, b.id);
        struct node_key_u32_pair k = receipt_key(new_frag);
        const struct fragment *old_frag = new_frag;
        if (!fragment_id_equal(a.id, b.id)) {
            const struct fragment *prev = receipt_frag(store, a.id);
            struct node_key_u32_pair old_key = receipt_key(prev);
            if (!node_key_u32_pair_equal(old_key, k)) {
                struct node_key_u32_pair_receipt_visit_pair_option_x2 boxes = {};
                boxes.at[0] = (struct node_key_u32_pair_receipt_visit_pair_option){true, {old_key, a}};
                boxes.at[1] = (struct node_key_u32_pair_receipt_visit_pair_option){true, {k, b}};
                receipt_diff_job_meet(self, boxes, store, patches);
                return;
            }
            old_frag = prev;
        }
        if (!node_key_u32_pair_option_equal(a.place.parent, b.place.parent)
            || !layout_point_equal(a.place.offset, b.place.offset))
            operations_push(&self->ops,
                            (struct receipt_op){
                                .kind = RECEIPT_OP_REPLACE,
                                .replace = {.key = k, .parent = b.place.parent, .offset = b.place.offset}});
        if (a.place.ordinal != b.place.ordinal)
            operations_push(&self->ops,
                            (struct receipt_op){.kind = RECEIPT_OP_REORDER,
                                                .reorder = {.key = k, .ordinal = b.place.ordinal}});
        has_children =
            receipt_compare_box((struct fragment_id_fragment_ref_pair){a.id, old_frag},
                                (struct fragment_id_fragment_ref_pair){b.id, new_frag}, *patches, &self->ops);
    } else if (pair.at[1].some) {
        const struct fragment *f = receipt_frag(store, pair.at[1].value.id);
        operations_push(&self->ops, receipt_insert(f, pair.at[1].value.place));
        has_children = !child_list_is_empty(&f->children);
    } else if (pair.at[0].some) {
        const struct fragment *f = receipt_frag(store, pair.at[0].value.id);
        operations_push(&self->ops,
                        (struct receipt_op){.kind = RECEIPT_OP_REMOVE, .remove = {.key = receipt_key(f)}});
        has_children = !child_list_is_empty(&f->children);
    } else {
        UNREACHABLE("a comparison with no box");
    }
    if (has_children) {
        struct fragment_id_option_x2 ids = {};
        for (size_t side = 0; side < 2; side++)
            if (pair.at[side].some)
                ids.at[side] = (struct fragment_id_option){true, pair.at[side].value.id};
        PUSH(&self->lists, ((struct receipt_children){.ids = ids, .index = 0}));
    }
}

// receipt.rs:803-830
// Visits the next child of a box that only the tree of `side` has.
static void receipt_diff_job_visit_one_sided(struct receipt_diff_job *self,
                                             struct size_receipt_children_pair arg1,
                                             struct fragment_storage *store,
                                             struct diff_overrides_option *patches) {
    size_t side = arg1.first;
    struct receipt_children list = arg1.second;
    const struct fragment *parent = receipt_frag(store, list.ids.at[side].value);
    size_t idx = list.index;
    struct placed_child child = child_list_get(&parent->children, idx).value;
    if (idx + 1 < child_list_len(&parent->children))
        PUSH(&self->lists, ((struct receipt_children){.ids = list.ids, .index = idx + 1}));
    struct fragment_id_fragment_ref_pair found;
    if (side == 0)
        found = receipt_resolve_old(store, patches, child.fragment);
    else
        found = (struct fragment_id_fragment_ref_pair){child.fragment, receipt_frag(store, child.fragment)};
    struct node_key_u32_pair_receipt_visit_pair_option_x2 boxes = {};
    boxes.at[side] = (struct node_key_u32_pair_receipt_visit_pair_option){
        true, receipt_unpaired(found, receipt_place(receipt_key(parent), child, idx))};
    if (self->unmatched.counts.at[1 - side] == 0) {
        struct receipt_visit_option_x2 visits = {};
        for (size_t i = 0; i < 2; i++)
            if (boxes.at[i].some)
                visits.at[i] = (struct receipt_visit_option){true, boxes.at[i].value.second};
        receipt_diff_job_own_compare(self, visits, store, patches);
    } else {
        receipt_diff_job_meet(self, boxes, store, patches);
    }
}

// receipt.rs:832-879
void receipt_diff_job_step_diff_batch(struct receipt_diff_job *self, struct fragment_storage *store,
                                      struct diff_overrides_option *patches, size_t limit) {
    if (!self->started) {
        self->started = true;
        struct receipt_visit_option_x2 roots = {};
        if (self->base.some)
            roots.at[0] = (struct receipt_visit_option){true, {self->base.value, {}}};
        roots.at[1] = (struct receipt_visit_option){true, {self->root, {}}};
        receipt_diff_job_own_compare(self, roots, store, patches);
    }
    size_t work = 0;
    while (work < limit) {
        // A list being walked is off the stack, and goes back with children left.
        struct receipt_children *top = POP(&self->lists);
        if (!top) {
            if (unmatched_is_empty(&self->unmatched))
                break;
            struct receipt_visit_option_x2_option pair = unmatched_next_edge(&self->unmatched);
            if (pair.some)
                receipt_diff_job_own_compare(self, pair.value, store, patches);
            work += 1 + 3 * unmatched_take_page_changes(&self->unmatched);
            continue;
        }
        struct receipt_children list = *top;
        if (list.ids.at[0].some && list.ids.at[1].some) {
            struct receipt_walk walk = {store, patches, &self->ops, &self->lists, limit - work};
            struct fragment_id_fragment_ref_pair old_box = {list.ids.at[0].value,
                                                            receipt_frag(store, list.ids.at[0].value)};
            struct fragment_id_fragment_ref_pair new_box = {list.ids.at[1].value,
                                                            receipt_frag(store, list.ids.at[1].value)};
            struct node_key_u32_pair_receipt_visit_pair_option_x2 boxes =
                receipt_walk_below(&walk, old_box, new_box, list.index);
            work = limit - walk.room;
            receipt_diff_job_meet(self, boxes, store, patches);
        } else {
            size_t side = list.ids.at[0].some ? 0 : 1;
            receipt_diff_job_visit_one_sided(self, (struct size_receipt_children_pair){side, list}, store,
                                             patches);
            work += 1;
        }
        work += 3 * unmatched_take_page_changes(&self->unmatched);
    }
}

// receipt.rs:880-887
struct layout_receipt receipt_diff_job_finish(struct receipt_diff_job *self, struct receipt_op_list ops) {
    self->finished = true;
    return (struct layout_receipt){self->base, self->root, ops};
}

// receipt.rs:906-938
struct layout_receipt_option receipt_diff_job_step_patched(struct receipt_diff_job *self,
                                                           struct job_budget *budget,
                                                           struct diff_overrides_option *patches) {
    if (self->finished)
        return (struct layout_receipt_option){};
    struct fragment_arena arena = fragment_arena_clone(&self->arena);
    struct fragment_storage *store = arena.store;
    // One charge per arena slot covers both walks, including page changes.
    // A later one-unit slice must never have to grow an oversized tail.
    self->ops.direct = self->ops.chunks.count == 0 && receipt_is_direct(store, *budget);
    if (!self->base.some && !patches->some && !self->started) {
        struct layout_receipt_option fresh = receipt_emit_fresh_tree(store, self->root, budget);
        if (fresh.some) {
            self->started = true;
            self->finished = true;
            return fresh;
        }
    }
    while (job_budget_charge(budget, 1)) {
        receipt_diff_job_step_diff_batch(self, store, patches, 256);
        if (self->lists.count == 0 && unmatched_is_empty(&self->unmatched)) {
            struct receipt_op_list_option ops = operations_collect_one(&self->ops);
            if (ops.some) {
                unmatched_retire(TAKE(&self->unmatched), &self->arena);
                return (struct layout_receipt_option){true, receipt_diff_job_finish(self, ops.value)};
            }
        }
    }
    return (struct layout_receipt_option){};
}

// receipt.rs:941-954
void receipt_diff_job_drop(struct receipt_diff_job *self) {
    if (!self->finished) {
        fragment_arena_retire_values_receipt_children(&self->arena, TAKE(&self->lists));
        unmatched_retire(TAKE(&self->unmatched), &self->arena);
        fragment_arena_retire_values_receipt_op_list(&self->arena, TAKE(&self->ops.chunks));
    }
    // The walk list is not recycled: its capacity only saves time.
    if (self->base.some)
        fragment_arena_release(&self->arena, self->base.value);
    fragment_arena_release(&self->arena, self->root);
}
