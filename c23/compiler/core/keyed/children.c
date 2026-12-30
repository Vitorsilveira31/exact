// engine/core/src/keyed/children.rs
#include "../core.h"

static bool core_session_stage_insert(struct core_session *self, struct slot_id p, uint32_t index,
                                      struct slot_id id, struct core_fault *error);

// The order of a parent's children that a collection makes when it is first changed in a turn.
struct children_make {
    const struct order_pool *orders;
    const struct directory_directory_collection_group *items;
    struct slot_id p;
};

static bool children_make_order(void *context, struct counted_order_tree *out, struct core_fault *error) {
    const struct children_make *make = context;
    const struct keyed_collection *collection = keyed_collections_lookup(make->items, make->p);
    if (!collection) {
        *out = counted_order_tree_new(order_pool_clone(make->orders));
        return true;
    }
    struct counted_order_tree order = {};
    TRY(counted_order_tree_try_clone(&collection->order, &order, error));
    uint32_t index;
    TRY(counted_order_tree_insert_in_turn(&order, counted_order_tree_len(&order), make->p, 0, &index, error));
    *out = order;
    return true;
}

// Opens a batch for `p` unless the last batch is already for `p`.
static void stage_open_batch(struct core_session *self, struct slot_id p) {
    const struct splice_batch *last = LAST(self->scratch.splices);
    if (last && slot_id_equal(last->parent, p))
        return;
    PUSH(&self->scratch.splices, ((struct splice_batch){
                                     .base = core_session_scene_base(self),
                                     .parent = p,
                                     .edits = {.kind = STAGED_EDITS_MANY},
                                 }));
}

// children.rs:7-20
bool core_turn_document_order(const struct core_turn *self, struct slot_id id, struct u32_list *out,
                              struct core_fault *error) {
    struct u32_list order = {};
    struct slot_id_option parent = {};
    for (;;) {
        TRY(layout_seam_parent(&self->session->layout, id, &parent, error));
        if (!parent.some)
            break;
        const struct counted_order_tree *children =
            keyed_collections_child_order(&self->session->keyed, parent.value);
        if (!children) {
            *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
            return false;
        }
        uint32_t rank;
        TRY(counted_order_tree_rank_rendered(children, id, &rank, error));
        PUSH(&order, rank);
        id = parent.value;
    }
    REVERSE(&order);
    *out = order;
    return true;
}

// children.rs:26-30
// A declared parent with no other children can use the source order
// directly. Its trailing site marker contributes no rendered width.
const struct counted_order_tree *keyed_collections_child_order(const struct keyed_collections *self,
                                                               struct slot_id p) {
    const struct counted_order_tree *order =
        directory_directory_counted_order_tree_get(&self->parents, slot_id_bits(p));
    if (order)
        return order;
    const struct keyed_collection *collection = keyed_collections_get(self, p);
    return collection ? &collection->order : nullptr;
}

// children.rs:31-42
bool keyed_collections_children(struct keyed_collections *self, struct slot_id p,
                                struct counted_order_tree **out, struct core_fault *error) {
    struct children_make make = {&self->orders, &self->items, p};
    return directory_directory_counted_order_tree_get_or_insert_with(&self->parents, slot_id_bits(p),
                                                                     children_make_order, &make, out, error);
}

// children.rs:44-50
struct splice_edit children_cut(uint32_t index, uint32_t remove) {
    return (struct splice_edit){.kind = SPLICE_EDIT_REPLACE, .replace = {index, remove, {}}};
}

// children.rs:52-67
bool core_session_stage_children_1(struct core_session *self, struct slot_id p, struct splice_edit_x1 edits,
                                   struct core_fault *error) {
    stage_open_batch(self, p);
    struct splice_batch *batch = LAST(self->scratch.splices);
    return staged_edits_append_1(&batch->edits, edits, error);
}

// children.rs:52-67
bool core_session_stage_children_2(struct core_session *self, struct slot_id p, struct splice_edit_x2 edits,
                                   struct core_fault *error) {
    stage_open_batch(self, p);
    struct splice_batch *batch = LAST(self->scratch.splices);
    return staged_edits_append_2(&batch->edits, edits, error);
}

static void add_orders_recomposed(void *context, struct table_counters *counters) {
    counters->orders_recomposed += *(const uint64_t *)context;
}

// children.rs:70-120
// Sort references, leaving the turn buffer in journal order. Each parent
// gets one composition, in the order its edits were staged.
bool core_session_apply_splices(struct core_session *self, uint64_t epoch, struct reader_projection *reader,
                                struct scene_delta_pending *pending, struct core_fault *error) {
    struct splice_batch_list *batches = &self->scratch.splices;
    struct scene_base base = scene_delta_scene_splice_base(&self->scene);
    for (uint32_t i = 0; i < batches->count; i++) {
        if (!scene_base_equal(batches->at[i].base, base)) {
            *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
            return false;
        }
    }
    if (batches->count == 0)
        return true;
    if (batches->count == 1)
        return scene_delta_pending_splice(pending, &batches->at[0], reader, epoch, error);
    struct u64_size_pair_list keys = {};
    for (uint32_t i = 0; i < batches->count; i++)
        PUSH(&keys, ((struct u64_size_pair){slot_id_bits(batches->at[i].parent), i}));
    SORT(&keys, u64_size_pair_order);
    for (uint32_t start = 0; start < keys.count;) {
        uint32_t end = start + 1;
        while (end < keys.count && keys.at[end].first == keys.at[start].first)
            end++;
        struct splice_edit_list_list slices = {};
        for (uint32_t k = start; k < end; k++)
            PUSH(&slices, staged_edits_deref(&batches->at[keys.at[k].second].edits));
        const struct splice_batch *first = &batches->at[keys.at[start].second];
        TRY(scene_delta_pending_splice_batches(pending, base, first->parent, slices, reader, epoch, error));
        start = end;
    }
    return true;
}

// children.rs:124-175
// Whether the turn's splices leave some parent's child order other than the reader's,
// each parent's batches composed from the order the turn began with
// (`1190/quiet-head`). A parent whose children grow or shrink has changed.
bool core_session_orders_changed(const struct core_session *self, uint64_t epoch, bool *out, struct core_fault *error) {
    const struct splice_batch_list *batches = &self->scratch.splices;
    struct u64_size_pair_list parents = {};
    for (uint32_t i = 0; i < batches->count; i++)
        PUSH(&parents, ((struct u64_size_pair){slot_id_bits(batches->at[i].parent), i}));
    SORT(&parents, u64_size_pair_order);
    for (uint32_t start = 0; start < parents.count;) {
        uint32_t end = start + 1;
        while (end < parents.count && parents.at[end].first == parents.at[start].first)
            end++;
        int64_t growth = 0;
        for (uint32_t k = start; k < end; k++) {
            struct splice_edit_list edits = staged_edits_deref(&batches->at[parents.at[k].second].edits);
            EACH (edit, edits)
                if (edit->kind == SPLICE_EDIT_REPLACE)
                    growth += (int64_t)edit->replace.insert.count - (int64_t)edit->replace.remove;
        }
        if (growth != 0) {
            *out = true;
            return true;
        }
        const struct splice_batch *head = &batches->at[parents.at[start].second];
        struct scene_base base = head->base;
        struct slot_id parent = head->parent;
        struct child_order start_order = reader_projection_child_order(&self->scene.reader, parent);
        struct pending_splices net = pending_splices_new(base, parent, child_order_clone(&start_order));
        uint64_t work = 0;
        for (uint32_t k = start; k < end; k++) {
            struct splice_edit_list edits = staged_edits_deref(&batches->at[parents.at[k].second].edits);
            work += edits.count;
            struct turn_splices turn = {.base = base, .parent = parent, .edits = edits, .head = epoch};
            net.base = base;
            struct pending_splices next;
            TRY(splices_coalesce_splices(&net, turn, &next, error));
            net = next;
        }
        bool kept = pending_splices_keeps(&net, &start_order, &work);
        table_work_table_work_count(&self->table, add_orders_recomposed, &work);
        if (!kept) {
            *out = true;
            return true;
        }
        start = end;
    }
    *out = false;
    return true;
}

// children.rs:176-221
bool core_session_insert_child(struct core_session *self, struct slot_id p, struct slot_id id,
                               struct insert_point *before, struct core_fault *error) {
    TRY(txn_journal_before_keyed(&self->scratch.journal, &self->keyed, error));
    if (before && before->kind == INSERT_POINT_BEFORE && slot_id_equal(before->before, p)
        && !directory_directory_counted_order_tree_get(&self->keyed.parents, slot_id_bits(p))) {
        // The receipt appends each child to the source order just after mounting it.
        const struct keyed_collection *collection = keyed_collections_get(&self->keyed, p);
        if (!collection) {
            *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
            return false;
        }
        return core_session_stage_insert(self, p, counted_order_tree_len(&collection->order), id, error);
    }
    struct counted_order_tree *order;
    TRY(keyed_collections_children(&self->keyed, p, &order, error));
    uint32_t at;
    if (before && before->kind == INSERT_POINT_BEFORE)
        TRY(counted_order_tree_rank_logical(order, before->before, &at, error));
    else if (before && before->kind == INSERT_POINT_NEXT)
        at = before->next.at;
    else
        at = counted_order_tree_len(order);
    uint32_t index;
    TRY(counted_order_tree_insert_in_turn(order, at, id, 1, &index, error));
    // Mount appended the physical box. Only a following rendered sibling
    // changes its placement; a trailing zero-width site is already in place.
    struct slot_id_option following = {};
    if (before && before->kind == INSERT_POINT_NEXT) {
        following = before->next.following;
    } else if (index + 1 < counted_order_tree_rendered_len(order)) {
        struct slot_id_u32_pair selected;
        TRY(counted_order_tree_select_rendered(order, index + 1, &selected, error));
        following = (struct slot_id_option){true, selected.first};
    }
    if (before)
        *before = (struct insert_point){.kind = INSERT_POINT_NEXT, .next = {at + 1, following}};
    if (following.some)
        TRY(layout_seam_place_before(&self->layout, id, p, following, (struct bool_option){},
                                     &self->scratch.journal, self->layout_links.driver, error));
    return core_session_stage_insert(self, p, index, id, error);
}

// children.rs:223-250
static bool core_session_stage_insert(struct core_session *self, struct slot_id p, uint32_t index,
                                      struct slot_id id, struct core_fault *error) {
    struct splice_batch *batch = LAST(self->scratch.splices);
    struct splice_edit *previous = nullptr;
    if (batch && slot_id_equal(batch->parent, p))
        previous = staged_edits_last_mut(&batch->edits);
    if (previous && previous->kind == SPLICE_EDIT_REPLACE && previous->replace.remove == 0
        && index >= previous->replace.index
        && index - previous->replace.index == previous->replace.insert.count) {
        PUSH(&previous->replace.insert, id);
        return true;
    }
    struct slot_id_list inserted = {};
    PUSH(&inserted, id);
    struct splice_edit edit = {.kind = SPLICE_EDIT_REPLACE, .replace = {index, 0, inserted}};
    return core_session_stage_children_1(self, p, (struct splice_edit_x1){{edit}}, error);
}

// children.rs:251-295
bool core_session_place_child(struct core_session *self, struct slot_id p, struct slot_id id,
                              struct slot_id anchor, struct bool_option forward, struct core_fault *error) {
    struct counted_order_tree *order;
    TRY(keyed_collections_children(&self->keyed, p, &order, error));
    uint32_t old, target;
    TRY(counted_order_tree_rank_logical(order, id, &old, error));
    TRY(counted_order_tree_rank_logical(order, anchor, &target, error));
    uint32_t to = target - (uint32_t)(old < target);
    if (old == to)
        return true;
    uint32_t rendered;
    TRY(counted_order_tree_rank_rendered(order, anchor, &rendered, error));
    struct slot_id_option before = {};
    struct slot_id_u32_pair selected;
    struct core_fault ignored;
    if (counted_order_tree_select_rendered(order, rendered, &selected, &ignored))
        before = (struct slot_id_option){true, selected.first};
    struct u32_u32_u32_triple moved;
    TRY(counted_order_tree_move_in_turn(order, id, to, &moved, error));
    uint32_t from = moved.first, dest = moved.second, width = moved.third;
    if (from == dest)
        return true;
    TRY(layout_seam_place_before(&self->layout, id, p, before, forward, &self->scratch.journal,
                                 self->layout_links.driver, error));
    struct splice_edit_x2 edits = {{
        {.kind = SPLICE_EDIT_REQUIRE, .require = {from, id}},
        {.kind = SPLICE_EDIT_MOVE, .move = {from, width, dest}},
    }};
    return core_session_stage_children_2(self, p, edits, error);
}

// children.rs:298-359
// A list replacement retires old rows first. Stage their parent edits together
// before each subtree starts appending edits for its own children.
bool core_session_detach_leading_rows(struct core_session *self, struct slot_id parent,
                                      struct keyed_edit_list edits, bool positioned, size_t *out,
                                      struct core_fault *error) {
    if (!(edits.count >= 2 && edits.at[0].kind == KEYED_EDIT_DELETE
          && edits.at[1].kind == KEYED_EDIT_DELETE)) {
        *out = 0;
        return true;
    }
    size_t detached = 0;
    uint32_t start = 0, len = 0;
    struct slot_id ids[FANOUT] = {};
    for (uint32_t base = 0; base < edits.count; base += FANOUT) {
        const struct keyed_edit *chunk = edits.at + base;
        uint32_t chunk_len = edits.count - base < FANOUT ? edits.count - base : (uint32_t)FANOUT;
        uint32_t count = 0;
        for (uint32_t k = 0; k < chunk_len; k++) {
            const struct keyed_edit *edit = &chunk[k];
            if (edit->kind != KEYED_EDIT_DELETE)
                break;
            struct slot_id_option found = {};
            struct core_fault ignored;
            if (!layout_seam_parent(&self->layout, edit->delete, &found, &ignored) || !found.some
                || !slot_id_equal(found.value, parent))
                break;
            ids[count++] = edit->delete;
        }
        // Position bindings must still see each intermediate collection.
        if (!positioned) {
            struct keyed_collection *collection = keyed_collections_edit(&self->keyed, parent);
            struct slot_id_list rows = {ids, count, 0};
            while (rows.count) {
                struct u32_size_pair removed;
                TRY(counted_order_tree_remove_rows(&collection->order, rows, &removed, error));
                rows.at += removed.second;
                rows.count -= (uint32_t)removed.second;
            }
        }
        struct slot_id_list rows = {ids, count, 0};
        while (rows.count) {
            struct counted_order_tree *order;
            TRY(keyed_collections_children(&self->keyed, parent, &order, error));
            struct u32_size_pair removed;
            TRY(counted_order_tree_remove_rows(order, rows, &removed, error));
            uint32_t index = removed.first;
            size_t n = removed.second;
            if (len > 0 && index != start) {
                struct splice_edit cut = children_cut(start, len);
                TRY(core_session_stage_children_1(self, parent, (struct splice_edit_x1){{cut}}, error));
                len = 0;
            }
            // Check each handle at its original position before the cut.
            start = index;
            for (size_t k = 0; k < n; k++) {
                struct splice_edit require = {.kind = SPLICE_EDIT_REQUIRE,
                                              .require = {start + len, rows.at[k]}};
                TRY(core_session_stage_children_1(self, parent, (struct splice_edit_x1){{require}}, error));
                len++;
            }
            rows.at += n;
            rows.count -= (uint32_t)n;
        }
        detached += count;
        if (count < chunk_len)
            break;
    }
    if (len > 0)
        TRY(core_session_stage_children_1(self, parent, (struct splice_edit_x1){{children_cut(start, len)}},
                                          error));
    *out = detached;
    return true;
}

// children.rs:360-392
bool core_session_detach_order(struct core_session *self, struct slot_id id,
                               struct slot_id_option handled_parent, struct core_fault *error) {
    struct slot_id_option parent = {};
    struct core_fault ignored;
    if (!layout_seam_parent(&self->layout, id, &parent, &ignored))
        parent = (struct slot_id_option){};
    if (!parent.some && !keyed_collections_child_order(&self->keyed, id) && !core_session_window(self, id))
        return true;
    TRY(txn_journal_before_keyed(&self->scratch.journal, &self->keyed, error));
    directory_directory_window_window_remove(&self->keyed.windows, slot_id_bits(id));
    // Skip a parent whose order was staged as a run or will be cleared as it leaves.
    if (parent.some && !(handled_parent.some && slot_id_equal(handled_parent.value, parent.value))) {
        struct counted_order_tree *order;
        TRY(keyed_collections_children(&self->keyed, parent.value, &order, error));
        struct u32_u32_pair removed;
        TRY(counted_order_tree_remove_in_turn(order, id, &removed, error));
        struct splice_edit_x2 edits = {{
            {.kind = SPLICE_EDIT_REQUIRE, .require = {removed.first, id}},
            children_cut(removed.first, removed.second),
        }};
        TRY(core_session_stage_children_2(self, parent.value, edits, error));
    }
    const struct counted_order_tree *order = keyed_collections_child_order(&self->keyed, id);
    if (order) {
        uint32_t remove = counted_order_tree_rendered_len(order);
        if (remove > 0)
            TRY(core_session_stage_children_1(self, id, (struct splice_edit_x1){{children_cut(0, remove)}},
                                              error));
        directory_directory_counted_order_tree_remove(&self->keyed.parents, slot_id_bits(id));
        keyed_collections_detach(&self->keyed, id);
    }
    return true;
}
