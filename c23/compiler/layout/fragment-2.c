// layout/api/src/fragment.rs
#include "../core-layout/core-layout.h"

// The steps that free a list of more than eight values, one value a step. No value here has a
// drop with an effect, so a step only counts the values that are left.
struct steps_left {
    size_t left;
};

static bool steps_left_step(void *self) {
    struct steps_left *steps = self;
    if (!steps->left)
        return false;
    steps->left -= 1;
    return true;
}

// A list of at most eight values is dropped at once, which has no effect, so it has no steps.
static struct fragment_steps *steps_of_count(size_t count) {
    if (count <= 8)
        return nullptr;
    struct steps_left *left = BOX((struct steps_left){count});
    return BOX(((struct fragment_steps){left, steps_left_step}));
}

static void queue_if_any(const struct fragment_arena *self, struct fragment_steps *steps) {
    if (steps)
        fragment_arena_queue(self, steps);
}

static struct fragment_u32_pair fragment_with_one_ref(void *context) {
    return (struct fragment_u32_pair){*(struct fragment *)context, 1};
}

static struct u64_u32_pair natural_flag_fresh(void *context) {
    return *(struct u64_u32_pair *)context;
}

// fragment.rs:701-748
struct fragment_id fragment_arena_insert_leaf_in_space(
    const struct fragment_arena *self, const struct constraint_space *space, struct subtree_deps deps,
    struct subtree_hints hints, struct epoch epoch, struct node_key node, struct layout_size size,
    struct scroll_geometry *scroll, struct layout_sides padding, struct layout_sides border,
    struct baselines baselines, struct layout_unit_option bfc_block_offset, enum height_proof proof) {
    if (scroll)
        baselines = baselines_clamped(baselines, types_logical_size(space->writing, size).at[1]);
    struct fragment_storage *s = self->store;
    struct space_id space_id = fragment_storage_pack_space(s, space, deps, hints);
    if (s->next == UINT32_MAX)
        UNREACHABLE("fragment arena exhausted");
    struct fragment_id id = {s->next++};
    struct fragment f = fragment_default();
    f.node = node;
    f.key = (struct space_id_epoch_pair){space_id, epoch};
    f.size = size;
    f.overflow = (struct layout_rect){
        .x = LAYOUT_UNIT_ZERO,
        .y = LAYOUT_UNIT_ZERO,
        .width = size.width,
        .height = size.height,
    };
    f.scroll = scroll;
    f.padding = padding;
    f.border = border;
    f.baselines = baselines;
    f.bfc_block_offset = bfc_block_offset;
    f.proof = proof;
    layout_pages_pages_fragment_u32_pair_insert_fresh_with(&s->fragments, fragment_id_slot(id),
                                                           fragment_with_one_ref, &f);
    return id;
}

// fragment.rs:751-755
struct fragment_id fragment_arena_insert_with_children(const struct fragment_arena *self,
                                                       struct fragment_id id, struct child_list children) {
    struct fragment copy = fragment_clone(fragment_arena_borrow(self, id));
    copy.children = children;
    return fragment_arena_insert(self, copy);
}

// fragment.rs:756-758
struct fragment *fragment_arena_get(const struct fragment_arena *self, struct fragment_id id) {
    return BOX(fragment_clone(fragment_arena_borrow(self, id)));
}

// fragment.rs:762-766
const struct fragment *fragment_arena_borrow(const struct fragment_arena *self, struct fragment_id id) {
    const struct fragment_u32_pair *entry =
        layout_pages_pages_fragment_u32_pair_get(&self->store->fragments, fragment_id_slot(id));
    if (!entry)
        UNREACHABLE("unknown fragment");
    return &entry->first;
}

// fragment.rs:787-803
bool fragment_arena_with_children(const struct fragment_arena *self, struct fragment_id parent,
                                  struct node_key_list kids,
                                  bool (*read)(void *context, size_t, struct fragment_id,
                                               const struct fragment *, struct epoch),
                                  void *context) {
    struct fragment_storage *s = self->store;
    const struct fragment_u32_pair *p =
        layout_pages_pages_fragment_u32_pair_get(&s->fragments, fragment_id_slot(parent));
    if (!p)
        return false;
    if (child_list_len(&p->first.children) < kids.count)
        return false;
    struct epoch parent_epoch = p->first.key.second;
    struct placed_child_list placed = child_list_iter(&p->first.children);
    for (size_t i = 0; i < kids.count; i++) {
        struct fragment_id child_id = placed.at[i].fragment;
        const struct fragment_u32_pair *child =
            layout_pages_pages_fragment_u32_pair_get(&s->fragments, fragment_id_slot(child_id));
        if (!child)
            return false;
        if (!read(context, i, child_id, &child->first, parent_epoch))
            return false;
    }
    return true;
}

// fragment.rs:809-819
struct fragment_id_epoch_pair_option fragment_arena_prev_child_at(const struct fragment_arena *self,
                                                                  struct fragment_id parent, size_t index,
                                                                  struct node_key node) {
    struct fragment_storage *s = self->store;
    const struct fragment_u32_pair *p =
        layout_pages_pages_fragment_u32_pair_get(&s->fragments, fragment_id_slot(parent));
    if (!p)
        return (struct fragment_id_epoch_pair_option){};
    struct placed_child_option placed = child_list_get(&p->first.children, index);
    if (!placed.some)
        return (struct fragment_id_epoch_pair_option){};
    struct fragment_id cid = placed.value.fragment;
    const struct fragment_u32_pair *c =
        layout_pages_pages_fragment_u32_pair_get(&s->fragments, fragment_id_slot(cid));
    if (!c)
        return (struct fragment_id_epoch_pair_option){};
    if (!node_key_equal(c->first.node, node) || c->first.provisional.some)
        return (struct fragment_id_epoch_pair_option){};
    return (struct fragment_id_epoch_pair_option){true, {cid, c->first.key.second}};
}

// fragment.rs:823-843
bool fragment_arena_reuse_child_at(const struct fragment_arena *self, struct fragment_id parent, size_t index,
                                   struct node_key_node_info_ref_pair arg3,
                                   const struct constraint_space *space, struct fragment_id *out,
                                   struct fragment_id_option *error) {
    struct fragment_storage *s = self->store;
    const struct fragment_u32_pair *p =
        layout_pages_pages_fragment_u32_pair_get(&s->fragments, fragment_id_slot(parent));
    if (!p) {
        *error = (struct fragment_id_option){};
        return false;
    }
    struct placed_child_option placed = child_list_get(&p->first.children, index);
    if (!placed.some) {
        *error = (struct fragment_id_option){};
        return false;
    }
    struct fragment_id id = placed.value.fragment;
    struct fragment_u32_pair *entry =
        layout_pages_pages_fragment_u32_pair_get_mut(&s->fragments, fragment_id_slot(id));
    if (!entry) {
        *error = (struct fragment_id_option){};
        return false;
    }
    struct fragment *child = &entry->first;
    if (!node_key_equal(child->node, arg3.first) || child->provisional.some) {
        *error = (struct fragment_id_option){};
        return false;
    }
    if (!epoch_equal(child->key.second, arg3.second->epoch)
        || !space_id_answers(child->key.first, space, arg3.second, &s->spaces)) {
        *error = (struct fragment_id_option){true, id};
        return false;
    }
    entry->second += 1;
    *out = id;
    return true;
}

// fragment.rs:846-856
bool fragment_arena_with_pair(const struct fragment_arena *self, struct fragment_id a, struct fragment_id b,
                              bool (*f)(void *context, const struct fragment *, const struct fragment *),
                              void *context) {
    struct fragment_storage *s = self->store;
    const struct fragment_u32_pair *pa =
        layout_pages_pages_fragment_u32_pair_get(&s->fragments, fragment_id_slot(a));
    if (!pa)
        UNREACHABLE("unknown fragment");
    const struct fragment_u32_pair *pb =
        layout_pages_pages_fragment_u32_pair_get(&s->fragments, fragment_id_slot(b));
    if (!pb)
        UNREACHABLE("unknown fragment");
    return f(context, &pa->first, &pb->first);
}

// fragment.rs:886-888
bool fragment_arena_contains(const struct fragment_arena *self, struct fragment_id id) {
    return layout_pages_pages_fragment_u32_pair_get(&self->store->fragments, fragment_id_slot(id)) != nullptr;
}

// fragment.rs:890-892
void fragment_arena_retain(const struct fragment_arena *self, struct fragment_id id) {
    fragment_storage_retain(self->store, id);
}

// fragment.rs:894-896
void fragment_arena_release(const struct fragment_arena *self, struct fragment_id id) {
    fragment_storage_release(self->store, id);
}

// fragment.rs:900-907
void fragment_arena_retire_values_dense_chunk(const struct fragment_arena *self,
                                              struct dense_chunk_list values) {
    queue_if_any(self, fragment_steps_of_dense_chunk(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_driver_undo(const struct fragment_arena *self,
                                              struct driver_undo_list values) {
    queue_if_any(self, fragment_steps_of_driver_undo(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_i32_size_pair_placement_item_pair(
    const struct fragment_arena *self, struct i32_size_pair_placement_item_pair_list values) {
    queue_if_any(self, fragment_steps_of_i32_size_pair_placement_item_pair(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_i64_i64_pair(const struct fragment_arena *self,
                                               struct i64_i64_pair_list values) {
    queue_if_any(self, fragment_steps_of_i64_i64_pair(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_i64_option_i64_x2_pair_i64_x2_pair(
    const struct fragment_arena *self, struct i64_option_i64_x2_pair_i64_x2_pair_list values) {
    queue_if_any(self, fragment_steps_of_i64_option_i64_x2_pair_i64_x2_pair(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_mark_page_box(const struct fragment_arena *self,
                                                struct mark_page_box_list values) {
    queue_if_any(self, fragment_steps_of_mark_page_box(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_pages_page_epoch_u64_u8_triple_box(
    const struct fragment_arena *self, struct pages_page_epoch_u64_u8_triple_box_list values) {
    queue_if_any(self, fragment_steps_of_pages_page_epoch_u64_u8_triple_box(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_pages_page_leaf_memo_box(const struct fragment_arena *self,
                                                           struct pages_page_leaf_memo_box_list values) {
    queue_if_any(self, fragment_steps_of_pages_page_leaf_memo_box(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_pages_page_node_meta_box_box(
    const struct fragment_arena *self, struct pages_page_node_meta_box_box_list values) {
    queue_if_any(self, fragment_steps_of_pages_page_node_meta_box_box(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_pages_page_receipt_edge_box(
    const struct fragment_arena *self, struct pages_page_receipt_edge_box_list values) {
    queue_if_any(self, fragment_steps_of_pages_page_receipt_edge_box(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_pages_page_slot_id_box(const struct fragment_arena *self,
                                                         struct pages_page_slot_id_box_list values) {
    queue_if_any(self, fragment_steps_of_pages_page_slot_id_box(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_pages_page_u32_bool_min_max_sizes_pair_option_pair_box(
    const struct fragment_arena *self,
    struct pages_page_u32_bool_min_max_sizes_pair_option_pair_box_list values) {
    queue_if_any(self, fragment_steps_of_pages_page_u32_bool_min_max_sizes_pair_option_pair_box(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_pages_page_u64_box(const struct fragment_arena *self,
                                                     struct pages_page_u64_box_list values) {
    queue_if_any(self, fragment_steps_of_pages_page_u64_box(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_receipt_children(const struct fragment_arena *self,
                                                   struct receipt_children_list values) {
    queue_if_any(self, fragment_steps_of_receipt_children(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_receipt_op_list(const struct fragment_arena *self,
                                                  struct receipt_op_list_list values) {
    queue_if_any(self, fragment_steps_of_receipt_op_list(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_shaped_run_shared_shape_failure_result(
    const struct fragment_arena *self, struct shaped_run_shared_shape_failure_result_list values) {
    queue_if_any(self, fragment_steps_of_shaped_run_shared_shape_failure_result(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_size(const struct fragment_arena *self, struct size_list values) {
    queue_if_any(self, fragment_steps_of_size(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_size_size_pair(const struct fragment_arena *self,
                                                 struct size_size_pair_list values) {
    queue_if_any(self, fragment_steps_of_size_size_pair(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_size_x2_u64_pair(const struct fragment_arena *self,
                                                   struct size_x2_u64_pair_list values) {
    queue_if_any(self, fragment_steps_of_size_x2_u64_pair(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_slot_id(const struct fragment_arena *self, struct slot_id_list values) {
    queue_if_any(self, fragment_steps_of_slot_id(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_slot_id_f32_x2_pair(const struct fragment_arena *self,
                                                      struct slot_id_f32_x2_pair_list values) {
    queue_if_any(self, fragment_steps_of_slot_id_f32_x2_pair(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_slot_id_lines_id_pair(const struct fragment_arena *self,
                                                        struct slot_id_lines_id_pair_list values) {
    queue_if_any(self, fragment_steps_of_slot_id_lines_id_pair(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_slot_id_node_key_list_pair(const struct fragment_arena *self,
                                                             struct slot_id_node_key_list_pair_list values) {
    queue_if_any(self, fragment_steps_of_slot_id_node_key_list_pair(values));
}

// fragment.rs:900-907
void fragment_arena_retire_values_unit(const struct fragment_arena *self) {
    queue_if_any(self, fragment_steps_of_unit());
}

// fragment.rs:911-915
void fragment_arena_retire_list_dir_node_list(const struct fragment_arena *self,
                                              struct dir_node_list_list list) {
    queue_if_any(self, steps_of_count(list.count));
}

// fragment.rs:911-915
void fragment_arena_retire_list_pages_mark_list(const struct fragment_arena *self,
                                                struct pages_mark_list_list list) {
    queue_if_any(self, steps_of_count(list.count));
}

// fragment.rs:917-924
void fragment_arena_own(const struct fragment_arena *self, struct child_list_chunk *chunk) {
    if (child_list_chunk_retain(chunk, self->store)) {
        struct placed_child_list values = child_list_chunk_deref(chunk);
        EACH (child, values) {
            fragment_storage_retain(self->store, child->fragment);
        }
    }
}

// fragment.rs:926-930
void fragment_arena_disown(const struct fragment_arena *self, struct child_list_chunk *chunk) {
    if (child_list_chunk_release(chunk))
        fragment_arena_later(self,
                             (struct fragment_release){.kind = FRAGMENT_RELEASE_CHUNK, .chunk = {chunk, 0}});
}

// fragment.rs:932-934
void fragment_arena_retire_children(const struct fragment_arena *self, struct released list) {
    fragment_arena_later(self,
                         (struct fragment_release){.kind = FRAGMENT_RELEASE_CHILDREN, .children = list});
}

// fragment.rs:935-937
void fragment_arena_retire_steps(const struct fragment_arena *self, struct fragment_steps *steps) {
    fragment_arena_queue(self, steps);
}

// fragment.rs:938-940
void fragment_arena_queue(const struct fragment_arena *self, struct fragment_steps *steps) {
    fragment_arena_later(self, (struct fragment_release){.kind = FRAGMENT_RELEASE_ITEMS, .items = steps});
}

// fragment.rs:943-945
void fragment_arena_later(const struct fragment_arena *self, struct fragment_release work) {
    fragment_pending_push_back(&self->store->pending, work);
}

// fragment.rs:947-949
struct release_queue fragment_arena_release_queue(const struct fragment_arena *self) {
    return (struct release_queue){*self};
}

// fragment.rs:958-965
struct space_id fragment_arena_intern_space_for(const struct fragment_arena *self,
                                                const struct constraint_space *v, struct subtree_deps deps,
                                                struct subtree_hints hints) {
    return fragment_storage_pack_space(self->store, v, deps, hints);
}

// fragment.rs:967-969
struct space_id fragment_arena_intern_normalized_space(const struct fragment_arena *self,
                                                       const struct constraint_space *norm) {
    return fragment_storage_pack_normalized(self->store, norm);
}

// fragment.rs:971-973
struct constraint_space fragment_arena_space(const struct fragment_arena *self, struct space_id id) {
    return fragment_storage_space(self->store, id);
}

// fragment.rs:976-978
void fragment_arena_release_space(const struct fragment_arena *self, struct space_id id) {
    fragment_storage_release_space(self->store, id);
}

// fragment.rs:980-982
void fragment_arena_retain_space(const struct fragment_arena *self, struct space_id id) {
    fragment_storage_retain_space(self->store, id);
}

// fragment.rs:984-988
struct space_name fragment_arena_name_space(const struct fragment_arena *self, struct space_id id) {
    struct constraint_space space = fragment_storage_space(self->store, id);
    return fragment_storage_name_space(self->store, space);
}

// fragment.rs:989-991
void fragment_arena_retain_name(const struct fragment_arena *self, struct space_name name) {
    fragment_storage_retain_name(self->store, name);
}

// fragment.rs:992-994
void fragment_arena_release_name(const struct fragment_arena *self, struct space_name name) {
    fragment_storage_release_name(self->store, name);
}

// fragment.rs:995-997
struct space_id fragment_arena_named_space(const struct fragment_arena *self, struct space_name name) {
    const struct constraint_space *space = fragment_storage_named(self->store, name);
    struct space_id_option packed = space_id_of(space);
    return packed.some ? packed.value : space_id_named(name);
}

// fragment.rs:999-1004
struct space_id fragment_arena_retain_fragment_space(const struct fragment_arena *self,
                                                     struct fragment_id frag) {
    struct fragment_storage *s = self->store;
    const struct fragment_u32_pair *entry =
        layout_pages_pages_fragment_u32_pair_get(&s->fragments, fragment_id_slot(frag));
    if (!entry)
        UNREACHABLE("unknown fragment");
    struct space_id id = entry->first.key.first;
    fragment_storage_retain_space(s, id);
    return id;
}

// fragment.rs:1006-1054
size_t fragment_arena_drain_releases_direct(const struct fragment_arena *self, size_t limit) {
    struct fragment_storage *storage = self->store;
    if (fragment_pending_is_empty(&storage->pending))
        return 0;
    struct fragment_id_option next = {};
    size_t i = 0;
    while (i < limit) {
        i += 1;
        if (next.some) {
            next = fragment_storage_release_fragment(storage, next.value);
            continue;
        }
        // Most work is a fragment, whose name needs no drop.
        struct fragment_release *front = FIRST(storage->pending.first);
        if (front && front->kind == FRAGMENT_RELEASE_FRAGMENT) {
            struct fragment_id id = front->fragment;
            fragment_pending_pop_front(&storage->pending);
            next = fragment_storage_release_fragment(storage, id);
            continue;
        }
        struct fragment_release_option popped = fragment_pending_pop_front(&storage->pending);
        if (!popped.some)
            return i - 1;
        struct fragment_release work = popped.value;
        if (work.kind == FRAGMENT_RELEASE_CHUNK) {
            struct child_list_chunk *chunk = work.chunk.first;
            size_t from = work.chunk.second;
            struct placed_child_list values = child_list_chunk_deref(chunk);
            // limit - i cannot underflow: i was below limit before the increment above.
            size_t room = limit - i;
            size_t reach = from + 1 > SIZE_MAX - room ? SIZE_MAX : from + 1 + room;
            size_t to = values.count < reach ? values.count : reach;
            i += to - from - 1;
            for (size_t k = from; k < to; k++) {
                struct fragment_id_option last =
                    fragment_storage_release_fragment(storage, values.at[k].fragment);
                if (last.some)
                    fragment_storage_release(storage, last.value);
            }
            if (to < values.count)
                fragment_pending_push_back(&storage->pending, (struct fragment_release){
                                                                  .kind = FRAGMENT_RELEASE_CHUNK,
                                                                  .chunk = {chunk, to},
                                                              });
        } else if (work.kind == FRAGMENT_RELEASE_ITEMS) {
            bool more = work.items->step(work.items->self);
            if (more)
                fragment_pending_push_back(&storage->pending, work);
        } else {
            fragment_storage_release_one(storage, work);
        }
    }
    if (next.some)
        fragment_storage_release(storage, next.value);
    return limit;
}

// fragment.rs:1055-1057
struct exclusion_space_id_option fragment_arena_intern_exclusions(const struct fragment_arena *self,
                                                                  struct exclusion_space v) {
    return exclusion_space_interner_intern(&self->store->exclusions, v);
}

// fragment.rs:1058-1065
struct exclusion_space fragment_arena_exclusions(const struct fragment_arena *self,
                                                 struct exclusion_space_id id) {
    const struct exclusion_space *space = exclusion_space_interner_get(&self->store->exclusions, id);
    if (!space)
        UNREACHABLE("unknown exclusions");
    return exclusion_space_clone(space);
}

// fragment.rs:1066-1068
void fragment_arena_release_exclusions(const struct fragment_arena *self, struct exclusion_space_id id) {
    exclusion_space_interner_release(&self->store->exclusions, id);
}

// fragment.rs:1106-1108
void fragment_arena_release_lines(const struct fragment_arena *self, struct lines_id id) {
    fragment_storage_release_lines(self->store, id);
}

// fragment.rs:1174-1185
bool fragment_arena_retire_column_record(const struct fragment_arena *self) {
    struct fragment_storage *store = self->store;
    if (store->columns) {
        struct fragment_steps *steps = store->columns->retire(store->columns->self, store);
        if (steps) {
            fragment_pending_push_back(
                &store->pending, (struct fragment_release){.kind = FRAGMENT_RELEASE_ITEMS, .items = steps});
            return true;
        }
    }
    return store->lanes && store->lanes->pop_one(store->lanes->self);
}

// fragment.rs:1188-1197
struct bool_option fragment_arena_natural_flag(const struct fragment_arena *self, struct node_key node,
                                               uint64_t gen, uint8_t slot) {
    struct u64_u32_pair_option kept =
        layout_pages_pages_u64_u32_pair_get(&self->store->natural_flags, node_key_slot(node));
    uint32_t bits = kept.some && kept.value.first == gen ? kept.value.second : 0;
    uint32_t known = 1u << ((slot * 2) & 31);
    if (!(bits & known))
        return (struct bool_option){};
    return (struct bool_option){true, (bits & (known << 1)) != 0};
}

// fragment.rs:1200-1210
void fragment_arena_set_natural_flag(const struct fragment_arena *self, struct node_key node, uint64_t gen,
                                     uint8_t slot, bool value) {
    uint32_t known = 1u << ((slot * 2) & 31);
    uint32_t val = value ? known << 1 : 0;
    struct u64_u32_pair fresh = {gen, 0};
    struct u64_u32_pair *entry = layout_pages_pages_u64_u32_pair_get_or_insert_with(
        &self->store->natural_flags, node_key_slot(node), natural_flag_fresh, &fresh);
    if (entry->first != gen)
        *entry = (struct u64_u32_pair){gen, known | val};
    else
        entry->second = (entry->second & ~(known << 1)) | known | val;
}

// fragment.rs:1215-1232
bool fragment_arena_known(const struct fragment_arena *self, struct layout_tree *tree, struct node_key node,
                          uint8_t slot, bool (*find)(void *context), void *context) {
    struct u64_option gen = tree->natural_gen(tree->self);
    if (!gen.some)
        return find(context);
    struct bool_option kept = fragment_arena_natural_flag(self, node, gen.value, slot);
    if (kept.some)
        return kept.value;
    bool found = find(context);
    fragment_arena_set_natural_flag(self, node, gen.value, slot, found);
    return found;
}

// fragment.rs:1234-1236
void fragment_arena_clear_natural(const struct fragment_arena *self, struct node_key node) {
    layout_pages_pages_u64_u32_pair_remove(&self->store->natural_flags, node_key_slot(node));
}

// fragment.rs:1238-1240
bool fragment_arena_retire_natural_flag(const struct fragment_arena *self) {
    return layout_pages_pages_u64_u32_pair_pop(&self->store->natural_flags).some;
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_dense_chunk(struct dense_chunk_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_driver_undo(struct driver_undo_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_i32_size_pair_placement_item_pair(
    struct i32_size_pair_placement_item_pair_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_i64_i64_pair(struct i64_i64_pair_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_i64_option_i64_x2_pair_i64_x2_pair(
    struct i64_option_i64_x2_pair_i64_x2_pair_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_mark_page_box(struct mark_page_box_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_pages_page_epoch_u64_u8_triple_box(
    struct pages_page_epoch_u64_u8_triple_box_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_pages_page_leaf_memo_box(
    struct pages_page_leaf_memo_box_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_pages_page_node_meta_box_box(
    struct pages_page_node_meta_box_box_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_pages_page_receipt_edge_box(
    struct pages_page_receipt_edge_box_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_pages_page_slot_id_box(struct pages_page_slot_id_box_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_pages_page_u32_bool_min_max_sizes_pair_option_pair_box(
    struct pages_page_u32_bool_min_max_sizes_pair_option_pair_box_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_pages_page_u64_box(struct pages_page_u64_box_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_receipt_children(struct receipt_children_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_receipt_op_list(struct receipt_op_list_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_shaped_run_shared_shape_failure_result(
    struct shaped_run_shared_shape_failure_result_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_size(struct size_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_size_size_pair(struct size_size_pair_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_size_x2_u64_pair(struct size_x2_u64_pair_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_slot_id(struct slot_id_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_slot_id_f32_x2_pair(struct slot_id_f32_x2_pair_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_slot_id_lines_id_pair(struct slot_id_lines_id_pair_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_slot_id_node_key_list_pair(
    struct slot_id_node_key_list_pair_list values) {
    return steps_of_count(values.count);
}

// fragment.rs:1270-1278
struct fragment_steps *fragment_steps_of_unit(void) {
    // The skeleton gives no list for this type, so the values are taken to be none.
    return nullptr;
}

// fragment.rs:1282-1284
bool release_queue_is_empty(const struct release_queue *self) {
    return fragment_pending_is_empty(&self->value.store->pending);
}
