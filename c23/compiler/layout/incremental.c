// layout/api/src/incremental.rs
#include "layout.h"

const struct node_key NO_NODE = {.index = UINT32_MAX, .generation = UINT32_MAX};

enum : size_t {
    // The records one chunk of a turn's list holds.
    CHUNK = 64,
    // Reuse small turn buffers. A retirement can still be waiting for its next receipt.
    KEPT = 64,
    // The levels a revalidation walks above a box for one charge, and the boxes of a held
    // boundary's chain a commit or a rollback takes back or puts back for one record.
    // Each of the five charged walks keeps its place across the checkpoint, so none
    // grows a poll with the depth of the tree; a refusal of the chain is one walk with
    // no charge, in the poll that asks the root (LLP 1186 §3.4). A tree less deep takes
    // no charge for a walk.
    LEVELS = 64,
};

static void incremental_release_empty_node_key(struct node_key_list *buffer);
static void incremental_release_empty_node_key_u32_pair(struct node_key_u32_pair_list *buffer);
static void incremental_release_empty_retiring(struct retiring_list *buffer);

// The count of a box above a held boundary starts at zero.
static uint32_t incremental_zero_count(void *context) {
    (void)context;
    return 0;
}

// incremental.rs:130-156
void txn_undo_release(struct txn_undo self, const struct fragment_arena *arena) {
    switch (self.kind) {
    case TXN_UNDO_OBSERVED:
        if (self.observed.old)
            observed_node_release_all(self.observed.old, arena);
        break;
    case TXN_UNDO_REMOVE:
        if (self.remove->observed)
            observed_node_release_all(self.remove->observed, arena);
        if (self.remove->accepted_root.some) {
            fragment_arena_release_space(arena, self.remove->accepted_root.value.first);
            fragment_arena_release(arena, self.remove->accepted_root.value.third);
        }
        break;
    case TXN_UNDO_ACCEPTED_ROOT:
        if (self.accepted_root.old) {
            fragment_arena_release_space(arena, self.accepted_root.old->first);
            fragment_arena_release(arena, self.accepted_root.old->third);
        }
        break;
    case TXN_UNDO_PATCHED_LIVE:
        if (self.patched_live.old)
            fragment_arena_release(arena, self.patched_live.old->first);
        break;
    case TXN_UNDO_RECORDED:
        deferred_resize_release(self.recorded, arena);
        break;
    case TXN_UNDO_ACCEPTED_LEGACY:
        if (self.accepted_legacy.some)
            fragment_arena_release(arena, self.accepted_legacy.value);
        break;
    case TXN_UNDO_PATCHED_FRAGMENT:
        fragment_arena_release(arena, self.patched_fragment.second);
        break;
    default:
        break;
    }
}

// incremental.rs:178-183
struct incremental_chunked_node_key incremental_chunked_node_key_default(void) {
    return (struct incremental_chunked_node_key){};
}

// incremental.rs:178-183
struct incremental_chunked_txn_undo incremental_chunked_txn_undo_default(void) {
    return (struct incremental_chunked_txn_undo){};
}

// incremental.rs:187-193
void incremental_chunked_node_key_push(struct incremental_chunked_node_key *self, struct node_key value) {
    if (self->top.count == CHUNK)
        PUSH(&self->full, REPLACE(&self->top, (struct node_key_list){}));
    PUSH(&self->top, value);
}

// incremental.rs:187-193
void incremental_chunked_txn_undo_push(struct incremental_chunked_txn_undo *self, struct txn_undo value) {
    if (self->top.count == CHUNK)
        PUSH(&self->full, REPLACE(&self->top, (struct txn_undo_list){}));
    PUSH(&self->top, value);
}

// incremental.rs:195-200
struct node_key_option incremental_chunked_node_key_pop(struct incremental_chunked_node_key *self) {
    if (!self->top.count) {
        struct node_key_list *chunk = POP(&self->full);
        if (!chunk)
            return (struct node_key_option){};
        self->top = *chunk;
    }
    struct node_key *popped = POP(&self->top);
    return popped ? (struct node_key_option){true, *popped} : (struct node_key_option){};
}

// incremental.rs:195-200
struct txn_undo_option incremental_chunked_txn_undo_pop(struct incremental_chunked_txn_undo *self) {
    if (!self->top.count) {
        struct txn_undo_list *chunk = POP(&self->full);
        if (!chunk)
            return (struct txn_undo_option){};
        self->top = *chunk;
    }
    struct txn_undo *popped = POP(&self->top);
    return popped ? (struct txn_undo_option){true, *popped} : (struct txn_undo_option){};
}

// incremental.rs:201-206
struct node_key *incremental_chunked_node_key_last_mut(struct incremental_chunked_node_key *self) {
    if (self->top.count)
        return LAST(self->top);
    struct node_key_list *chunk = LAST(self->full);
    return chunk ? LAST(*chunk) : nullptr;
}

// incremental.rs:201-206
struct txn_undo *incremental_chunked_txn_undo_last_mut(struct incremental_chunked_txn_undo *self) {
    if (self->top.count)
        return LAST(self->top);
    struct txn_undo_list *chunk = LAST(self->full);
    return chunk ? LAST(*chunk) : nullptr;
}

// incremental.rs:207-209
size_t incremental_chunked_node_key_len(const struct incremental_chunked_node_key *self) {
    return self->full.count * CHUNK + self->top.count;
}

// incremental.rs:207-209
size_t incremental_chunked_txn_undo_len(const struct incremental_chunked_txn_undo *self) {
    return self->full.count * CHUNK + self->top.count;
}

// incremental.rs:210-212
bool incremental_chunked_node_key_is_empty(const struct incremental_chunked_node_key *self) {
    return !self->top.count && !self->full.count;
}

// incremental.rs:214-220
void incremental_chunked_node_key_settle(struct incremental_chunked_node_key *self) {
    // An emptied list gives back the directory a bulk turn grew.
    if (self->full.room > CHUNK) {
        self->full = (struct node_key_list_list){};
        self->top = (struct node_key_list){};
    }
}

// incremental.rs:214-220
void incremental_chunked_txn_undo_settle(struct incremental_chunked_txn_undo *self) {
    // An emptied list gives back the directory a bulk turn grew.
    if (self->full.room > CHUNK) {
        self->full = (struct txn_undo_list_list){};
        self->top = (struct txn_undo_list){};
    }
}

// incremental.rs:301-305
void retiring_release(struct retiring self, const struct fragment_arena *arena) {
    if (self.kind == RETIRING_HELD)
        fragment_arena_release(arena, self.held);
}

// incremental.rs:322-326
static void incremental_release_empty_node_key(struct node_key_list *buffer) {
    if (!buffer->count && buffer->room > KEPT)
        *buffer = (struct node_key_list){};
}

// incremental.rs:322-326
static void incremental_release_empty_node_key_u32_pair(struct node_key_u32_pair_list *buffer) {
    if (!buffer->count && buffer->room > KEPT)
        *buffer = (struct node_key_u32_pair_list){};
}

// incremental.rs:322-326
static void incremental_release_empty_retiring(struct retiring_list *buffer) {
    if (!buffer->count && buffer->room > KEPT)
        *buffer = (struct retiring_list){};
}

// incremental.rs:330-334
void txn_state_abandon_removal(struct txn_state *self) {
    // Leaves an unfinished removal as a record of the turn, for its job's retirement.
    struct incremental_removing_option removing = TAKE(&self->removing);
    if (removing.some)
        incremental_chunked_txn_undo_push(
            &self->undo, (struct txn_undo){.kind = TXN_UNDO_REMOVE, .remove = removing.value.undo});
}

// incremental.rs:336-338
bool txn_state_saves_observed(struct txn_state *self, struct node_key key) {
    // Whether the turn still has to save the record of `key`, once.
    return self->active && !txn_state_inserted(self, key) && node_marks_insert(&self->observed_saved, key);
}

// incremental.rs:339-341
bool txn_state_inserted(struct txn_state *self, struct node_key key) {
    return key.index >= self->initial_slots || node_marks_contains(&self->recycled, key);
}

// incremental.rs:344-346
bool txn_state_saves_fields(struct txn_state *self, struct node_key key) {
    // Not for a box of this turn, unless its parent went: that parent comes back with the
    // counts the box gave it then.
    return self->active && (self->moved || !txn_state_inserted(self, key));
}

// incremental.rs:348-351
void txn_state_mark_dirty(struct txn_state *self, struct node_key node) {
    self->other_dirty = true;
    txn_state_queue(self, node);
}

// incremental.rs:352-356
void txn_state_queue(struct txn_state *self, struct node_key node) {
    if (node_marks_insert(&self->dirty_set, node))
        incremental_chunked_node_key_push(&self->dirty, node);
}

// incremental.rs:358-370
void txn_state_reclaim_marks(struct txn_state *self, const struct fragment_arena *arena) {
    struct node_marks *marks[] = {
        &self->scratch_queued, &self->dirty_set,   &self->recycled,
        &self->observed_saved, &self->roots_saved, &self->patched_saved,
    };
    for (size_t i = 0; i < sizeof marks / sizeof *marks; i++)
        node_marks_reclaim(marks[i], arena);
    pending_questions_retire(&self->pending_obs, arena);
}

// incremental.rs:372-395
void txn_state_clear(struct txn_state *self) {
    self->ending = (struct txn_end_option){};
    self->validating = false;
    incremental_chunked_txn_undo_settle(&self->undo);
    incremental_chunked_node_key_settle(&self->dirty);
    self->other_dirty = false;
    self->removed_on_commit.count = 0;
    incremental_release_empty_node_key(&self->removed_on_commit);
    incremental_release_empty_node_key_u32_pair(&self->retired);
    incremental_release_empty_retiring(&self->retiring);
    if (self->scratch_heap.room > KEPT)
        self->scratch_heap = (struct size_node_key_pair_list){};
    pending_questions_clear(&self->pending_obs, KEPT);
    self->legacy_saved = false;
    self->active = false;
    self->moved = false;
    self->framed = false;
    self->turn_begun = false;
    self->flushed_since_turn = false;
}

// incremental.rs:399-408
void job_state_discard_node_caches(struct job_state *self, struct node_key key) {
    layout_pages_pages_leaf_memo_remove(&self->leaf_memos, node_key_slot(key));
    layout_pages_pages_declined_remove(&self->declined, node_key_slot(key));
    // A flex or grid item's anonymous text box has no removal record of its own.
    struct node_key nodes[] = {key, node_key_anonymous_text(key)};
    for (size_t i = 0; i < sizeof nodes / sizeof *nodes; i++) {
        struct node_cache_option cache =
            layout_pages_pages_node_cache_remove(&self->caches, node_key_slot(nodes[i]));
        if (cache.some)
            node_cache_drop(&cache.value);
        inline_cache_slot_evict_node(&self->inline_cache, nodes[i], &self->arena);
        fragment_arena_clear_natural(&self->arena, nodes[i]);
    }
}

// incremental.rs:412-426
void layout_job_clear_txn(struct layout_job *self) {
    if (self->tree.removed.some) {
        struct node_key_list *removed = &self->tree.removed.value;
        removed->count = 0;
        incremental_release_empty_node_key(removed);
    }
    if (!self->writes.count && self->writes.room > KEPT)
        self->writes = (struct simple_tree_write_list){};
    txn_state_clear(&self->state.txn);
    self->state.txn.run_before = self->state.pass_serial;
    simple_tree_clear_shared_dependencies(&self->tree);
    if (self->tree.leaves)
        self->tree.leaves->clear_saved(self->tree.leaves->self, KEPT);
}

// incremental.rs:430-432
void layout_job_retire_isolated(struct layout_job *self) {
    // Hands the answers a revalidation kept for the boxes above them to the arena,
    // which frees them a page a step: boxes whose keys share no page hold a page
    // each, and no call frees them all (LLP 1186 §3.3).
    struct layout_pages_pages_u64 isolated = TAKE(&self->state.txn.isolated);
    layout_pages_pages_u64_retire(isolated, &self->state.arena);
}

// incremental.rs:433-437
struct calc_id layout_job_intern_calc(struct layout_job *self, struct calc_expression expr) {
    struct calc_id added = calc_table_insert(&self->tree.calc, expr);
    return layout_job_interned(self, added);
}

// incremental.rs:441-469
struct length_value layout_job_add_length(struct layout_job *self, struct length_value value,
                                          struct layout_unit added, struct layout_unit least) {
    const struct calc_table *calc = &self->tree.calc;
    if (layout_unit_equal(added, (struct layout_unit){}))
        return value;
    struct layout_unit_option own = {};
    if (value.kind == LENGTH_VALUE_PX) {
        enum unit_diagnostic refused;
        if (!resolve_length(value, (struct layout_unit_option){}, calc, &own, &refused))
            own = (struct layout_unit_option){};
    } else if (value.kind == LENGTH_VALUE_CALC && isinf(calc_table_get(calc, value.calc).fraction)) {
        struct calc_id sum = calc_table_add_to_comparison(&self->tree.calc, value.calc, added, least);
        return (struct length_value){.kind = LENGTH_VALUE_CALC, .calc = layout_job_interned(self, sum)};
    }
    struct calc_expression_option summed = length_value_sum(value, calc);
    if (!summed.some && !length_value_is_auto(value))
        return value;
    struct calc_expression sum = summed.some ? summed.value : (struct calc_expression){};
    // The own pixels count as no less than `least`. `auto` counts as none.
    double px = sum.px;
    if (own.some) {
        struct layout_unit larger = own.value.value > least.value ? own.value : least;
        px = layout_unit_to_f64(larger);
    }
    sum.px = px + layout_unit_to_f64(added);
    // Single precision holds no 1/64 px from 262,144 px on.
    struct length_value rounded = {.kind = LENGTH_VALUE_PX, .px = (float)sum.px};
    if (calc_expression_option_equal(length_value_sum(rounded, calc),
                                     (struct calc_expression_option){true, sum}))
        return rounded;
    return (struct length_value){.kind = LENGTH_VALUE_CALC, .calc = layout_job_intern_calc(self, sum)};
}

// incremental.rs:472-476
struct calc_id layout_job_intern_calc_value(struct layout_job *self, struct calc_value value) {
    struct calc_id added = calc_table_insert_value(&self->tree.calc, value);
    return layout_job_interned(self, added);
}

// incremental.rs:481-489
bool job_state_save_observed_for_txn(struct job_state *self, struct node_key key) {
    if (!txn_state_saves_observed(&self->txn, key))
        return false;
    const struct observed_node *obs = layout_pages_pages_node_cache_observation(&self->caches, key);
    struct observed_node *old = obs ? BOX(observed_node_clone_retaining(obs, &self->arena)) : nullptr;
    incremental_chunked_txn_undo_push(&self->txn.undo,
                                      (struct txn_undo){.kind = TXN_UNDO_OBSERVED, .observed = {key, old}});
    return true;
}

// incremental.rs:493-508
void layout_job_save_accepted_root_for_txn(struct layout_job *self, struct node_key key) {
    if (!self->state.txn.active || !node_marks_insert(&self->state.txn.roots_saved, key))
        return;
    struct space_id_solver_fragment_id_triple *old = nullptr;
    const struct space_id_solver_fragment_id_triple *root =
        layout_pages_pages_space_id_solver_fragment_id_triple_get(&self->state.accepted_roots,
                                                                  node_key_slot(key));
    if (root) {
        fragment_arena_retain_space(&self->state.arena, root->first);
        fragment_arena_retain(&self->state.arena, root->third);
        old = BOX(*root);
    }
    incremental_chunked_txn_undo_push(&self->state.txn.undo, (struct txn_undo){.kind = TXN_UNDO_ACCEPTED_ROOT,
                                                                               .accepted_root = {key, old}});
}

// incremental.rs:510-519
void layout_job_save_patched_for_txn(struct layout_job *self, struct node_key key) {
    if (!self->state.txn.active || !node_marks_insert(&self->state.txn.patched_saved, key))
        return;
    struct fragment_id_node_key_list_pair *old = nullptr;
    const struct fragment_id_node_key_list_pair *live =
        layout_pages_pages_fragment_id_node_key_list_pair_get(&self->state.patched_live, node_key_slot(key));
    if (live) {
        fragment_arena_retain(&self->state.arena, live->first);
        struct fragment_id_node_key_list_pair copy = {live->first, node_key_list_clone(live->second)};
        old = BOX(copy);
    }
    incremental_chunked_txn_undo_push(
        &self->state.txn.undo, (struct txn_undo){.kind = TXN_UNDO_PATCHED_LIVE, .patched_live = {key, old}});
}

// incremental.rs:525-566
void layout_job_record_patched_live(struct layout_job *self, struct node_key node, struct fragment_id frag,
                                    struct node_key_option parent, struct layout_checkpoints *slices) {
    fragment_arena_retain(&self->state.arena, frag);
    struct fragment_id_node_key_list_pair *live = layout_pages_pages_fragment_id_node_key_list_pair_get_mut(
        &self->state.patched_live, node_key_slot(node));
    if (live) {
        struct txn_undo undo = {.kind = TXN_UNDO_PATCHED_FRAGMENT,
                                .patched_fragment = {node, REPLACE(&live->first, frag)}};
        struct txn_state *txn = &self->state.txn;
        if (txn->active && !node_marks_contains(&txn->patched_saved, node))
            incremental_chunked_txn_undo_push(&txn->undo, undo);
        else
            txn_undo_release(undo, &self->state.arena);
        return;
    }
    layout_job_save_patched_for_txn(self, node);
    layout_pages_pages_fragment_id_node_key_list_pair_insert(
        &self->state.patched_live, node_key_slot(node), (struct fragment_id_node_key_list_pair){frag, {}});
    size_t walked = 0;
    while (parent.some) {
        uint32_t *above = layout_pages_pages_u32_get_or_insert_with(
            &self->state.patched_above, node_key_slot(parent.value), incremental_zero_count, nullptr);
        *above += 1;
        struct fragment_id_node_key_list_pair *entry =
            layout_pages_pages_fragment_id_node_key_list_pair_get_mut(&self->state.patched_live,
                                                                      node_key_slot(node));
        PUSH(&entry->second, parent.value);
        const struct observed_node *obs =
            layout_pages_pages_node_cache_observation(&self->state.caches, parent.value);
        parent = obs ? observed_node_parent(obs) : (struct node_key_option){};
        walked++;
        if (walked % LEVELS == 0)
            layout_checkpoints_charge(slices);
    }
}

// incremental.rs:572-594
bool layout_job_forget_patched(struct layout_job *self, struct node_key key) {
    struct job_state *state = &self->state;
    struct fragment_id_node_key_list_pair *live =
        layout_pages_pages_fragment_id_node_key_list_pair_get_mut(&state->patched_live, node_key_slot(key));
    if (!live)
        return true;
    for (size_t i = 0; i < LEVELS; i++) {
        struct node_key *above = POP(&live->second);
        if (!above)
            break;
        uint32_t *count = layout_pages_pages_u32_get_mut(&state->patched_above, node_key_slot(*above));
        if (count) {
            *count -= 1;
            if (*count == 0)
                layout_pages_pages_u32_remove(&state->patched_above, node_key_slot(*above));
        }
    }
    if (live->second.count)
        return false;
    struct fragment_id_node_key_list_pair_option removed =
        layout_pages_pages_fragment_id_node_key_list_pair_remove(&state->patched_live, node_key_slot(key));
    fragment_arena_release(&state->arena, removed.value.first);
    return true;
}

// incremental.rs:596-608
void layout_job_consume_patched_live(struct layout_job *self, struct node_key_list consumed,
                                     struct layout_checkpoints *slices) {
    for (uint32_t i = 0; i < consumed.count; i++) {
        struct node_key key = consumed.at[i];
        if (i % 32 == 0)
            layout_checkpoints_charge(slices);
        if (layout_pages_pages_fragment_id_node_key_list_pair_contains_key(&self->state.patched_live,
                                                                           node_key_slot(key))) {
            layout_job_save_patched_for_txn(self, key);
            while (!layout_job_forget_patched(self, key))
                layout_checkpoints_charge(slices);
        }
    }
}

// incremental.rs:610-622
void layout_job_save_legacy_accepted_for_txn(struct layout_job *self) {
    if (!self->state.txn.active || self->state.txn.legacy_saved)
        return;
    self->state.txn.legacy_saved = true;
    if (self->state.accepted.some)
        fragment_arena_retain(&self->state.arena, self->state.accepted.value);
    incremental_chunked_txn_undo_push(
        &self->state.txn.undo,
        (struct txn_undo){.kind = TXN_UNDO_ACCEPTED_LEGACY, .accepted_legacy = self->state.accepted});
}

// incremental.rs:624-631
void layout_job_ensure_txn_turn(struct layout_job *self) {
    if (!self->state.txn.turn_begun || self->state.txn.flushed_since_turn) {
        struct epoch turn = simple_tree_tree_mutations_begin_turn(&self->tree);
        self->state.memos_from = MIN_OF(epoch_compare, self->state.memos_from, turn);
        self->state.txn.turn_begun = true;
        self->state.txn.flushed_since_turn = false;
    }
}

// incremental.rs:634-638
void layout_job_begin_edit(struct layout_job *self) {
    // Before the turn's edit of a box below a root.
    self->state.placed.count = 0;
    struct asking_simple_tree asking = layout_job_asking(self);
    asking_simple_tree_apply_waiting(&asking);
    layout_job_ensure_txn_turn(self);
}

// incremental.rs:642-653
void layout_job_begin_txn(struct layout_job *self) {
    // Begin a transactional turn. All `txn_*` mutations and `txn_revalidate_roots`
    // calls until `commit_txn` or `rollback_txn` can be undone in O(touched).
    layout_job_cancel(self);
    layout_job_settle(self);
    self->state.refused = (struct node_key_layout_refusal_pair_option){};
    self->state.txn.run_before = self->state.pass_serial;
    self->state.txn.active = true;
    self->state.txn.turn_begun = false;
    self->state.txn.flushed_since_turn = false;
    self->state.txn.calculations = self->tree.calc.expressions.count;
    self->state.txn.initial_slots = simple_tree_slot_count(&self->tree);
}
