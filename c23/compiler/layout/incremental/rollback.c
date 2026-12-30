// layout/api/src/incremental/rollback.rs
#include "../layout.h"

static struct node_key_option_x2 txn_undo_edited_nodes(const struct txn_undo *self);
static bool layout_job_drain_turn_releases(struct layout_job *self);
static bool layout_job_restore_patched(struct layout_job *self);
static bool layout_job_wide_order_undo(struct simple_tree *tree, const struct txn_undo *item);
static void layout_job_restore_observation(struct layout_job *self, struct node_key key,
                                           struct observed_node *old);
static void layout_job_restore_root(struct layout_job *self, struct node_key key,
                                    struct space_id_solver_fragment_id_triple_option old);
static void layout_job_restore_epoch_if_live(struct layout_job *self, struct node_key key,
                                             struct epoch epoch);
static void layout_job_undo_record(struct layout_job *self, struct txn_undo item, struct ancestor_undo *walk);
static void layout_job_evict_stale(struct layout_job *self, struct node_key_option_x2 edited, int order,
                                   struct node_key_epoch_pair_option *last);

// rollback.rs:10-23
static struct node_key_option_x2 txn_undo_edited_nodes(const struct txn_undo *self) {
    switch (self->kind) {
    case TXN_UNDO_INSERT: {
        bool has_parent = !node_key_equal(self->insert.parent, NO_NODE);
        return (struct node_key_option_x2){{{has_parent, self->insert.parent}, {}}};
    }
    case TXN_UNDO_FIELDS: {
        struct node_key_epoch_pair_option parent = self->fields.snapshot->parent_epoch;
        return (struct node_key_option_x2){{{true, self->fields.key}, {parent.some, parent.value.first}}};
    }
    case TXN_UNDO_TEXT_FIELD:
        return (struct node_key_option_x2){{{true, self->text_field.key}, {}}};
    case TXN_UNDO_EPOCH:
        return (struct node_key_option_x2){{{true, self->epoch.key}, {}}};
    case TXN_UNDO_LEAF:
        return (struct node_key_option_x2){{{true, self->leaf.key}, {}}};
    case TXN_UNDO_OBSERVED:
        return (struct node_key_option_x2){{{true, self->observed.key}, {}}};
    case TXN_UNDO_ACCEPTED_ROOT:
        return (struct node_key_option_x2){{{true, self->accepted_root.key}, {}}};
    case TXN_UNDO_REPARENT:
        return (struct node_key_option_x2){{self->reparent->old_parent, {true, self->reparent->new_parent}}};
    case TXN_UNDO_REMOVE:
        return (struct node_key_option_x2){{self->remove->removed.parent, {}}};
    default:
        return (struct node_key_option_x2){};
    }
}

// rollback.rs:29-81
bool layout_job_commit_txn(struct layout_job *self, struct job_budget *budget) {
    self->state.placed.count = 0;
    if (!self->state.txn.active)
        return true;
    self->state.txn.ending = (struct txn_end_option){true, {.kind = TXN_END_COMMIT}};
    struct node_key_epoch_pair_option last_evicted = {};
    while (job_budget_charge(budget, 1)) {
        for (int i = 0; i < 32; i++) {
            // A turn that asked for no layout after an edit retired one.
            if (layout_job_retire_one(self, true))
                continue;
            struct node_key *last_removed = LAST(self->state.txn.removed_on_commit);
            if (last_removed) {
                // A removed boundary is taken off the boxes above it first, 64 a record.
                struct node_key key = *last_removed;
                if (!layout_job_forget_patched(self, key))
                    continue;
                POP(&self->state.txn.removed_on_commit);
                job_state_discard_node_caches(&self->state, key);
                struct space_id_solver_fragment_id_triple_option root =
                    layout_pages_pages_space_id_solver_fragment_id_triple_remove(&self->state.accepted_roots,
                                                                                 node_key_slot(key));
                if (root.some) {
                    fragment_arena_release_space(&self->state.arena, root.value.first);
                    fragment_arena_release(&self->state.arena, root.value.third);
                }
                continue;
            }
            struct txn_undo_option item = incremental_chunked_txn_undo_pop(&self->state.txn.undo);
            if (item.some) {
                if (item.value.kind == TXN_UNDO_CALCULATION) {
                    layout_job_end_use(self, item.value.calculation.first, item.value.calculation.second,
                                       true);
                    continue;
                }
                layout_job_evict_stale(self, txn_undo_edited_nodes(&item.value), -1, &last_evicted);
                txn_undo_release(item.value, &self->state.arena);
                continue;
            }
            // The records of a resize wait for the next edit.
            if (job_state_keep_resize_of_turn(&self->state))
                continue;
            // A box of an edit no layout was asked for.
            if (incremental_chunked_node_key_pop(&self->state.txn.dirty).some)
                continue;
            if (self->tree.leaves && self->tree.leaves->retire_saved(self->tree.leaves->self))
                continue;
            if (layout_job_drain_turn_releases(self)) {
                layout_job_clear_txn(self);
                return true;
            }
            break;
        }
    }
    return false;
}

// rollback.rs:83-88
static bool layout_job_drain_turn_releases(struct layout_job *self) {
    txn_state_reclaim_marks(&self->state.txn, &self->state.arena);
    bool burst = job_state_trim_post_burst(&self->state);
    bool commit = self->state.txn.ending.some && self->state.txn.ending.value.kind == TXN_END_COMMIT;
    return simple_tree_trim_post_burst(&self->tree, burst, commit)
           && layout_job_drain_releases(self, RELEASE_PER_CHARGE) == 0;
}

// rollback.rs:92-174
struct size_option layout_job_rollback_txn(struct layout_job *self, struct job_budget *budget) {
    self->state.placed.count = 0;
    if (!self->state.txn.active)
        return (struct size_option){true, 0};
    size_t replayed;
    if (self->state.txn.ending.some && self->state.txn.ending.value.kind == TXN_END_ROLLBACK) {
        replayed = self->state.txn.ending.value.rollback;
    } else {
        // A refused burst can reach its peak before any committed layout sees it.
        size_t caches = layout_pages_pages_node_cache_len(&self->state.caches);
        if (caches > self->state.caches_peak)
            self->state.caches_peak = caches;
        layout_job_cancel(self);
        self->state.txn.retired.count = 0;
        self->state.memos_from = (struct epoch){UINT64_MAX};
        deferred_deferred_drop_turn(&self->state.deferred, &self->state.arena);
        if (self->state.spare_work)
            self->state.spare_work->memos_of = (struct epoch_env_revision_pair){};
        // What an abandoned revalidation kept goes with the turn's releases.
        layout_job_retire_isolated(self);
        size_t count = incremental_chunked_txn_undo_len(&self->state.txn.undo);
        self->state.txn.ending = (struct txn_end_option){true, {.kind = TXN_END_ROLLBACK, .rollback = count}};
        replayed = count;
    }
    struct ancestor_undo *suspended = TAKE(&self->state.txn.ancestor_undo);
    struct ancestor_undo local = {};
    struct ancestor_undo *walk = suspended ? suspended : &local;
    struct node_key_epoch_pair_option last_evicted = {};
    while (job_budget_charge(budget, 1)) {
        size_t ancestors = INCREMENTAL_LEVELS;
        for (int record = 0; record < 32; record++) {
            if (!ancestor_undo_advance(walk, &self->tree, &ancestors))
                break;
            // A removed box's children are restored 64 a record, before it is.
            struct txn_undo *top = incremental_chunked_txn_undo_last_mut(&self->state.txn.undo);
            if (top && top->kind == TXN_UNDO_REMOVE
                && simple_tree_restore_children(&self->tree, &top->remove->removed))
                continue;
            // A held boundary is put back on the boxes above it 64 a record.
            if (!layout_job_restore_patched(self))
                continue;
            top = incremental_chunked_txn_undo_last_mut(&self->state.txn.undo);
            if (top) {
                bool wide = layout_job_wide_order_undo(&self->tree, top);
                if (wide && (record != 0 || ancestors < INCREMENTAL_LEVELS))
                    break;
                struct txn_undo item = incremental_chunked_txn_undo_pop(&self->state.txn.undo).value;
                struct node_key_option_x2 edited = txn_undo_edited_nodes(&item);
                if (item.kind == TXN_UNDO_INSERT && item.insert.displaced)
                    last_evicted = (struct node_key_epoch_pair_option){};
                layout_job_undo_record(self, item, walk);
                layout_job_evict_stale(self, edited, 1, &last_evicted);
                if (wide)
                    break;
            } else if (incremental_chunked_node_key_pop(&self->state.txn.dirty).some) {
                // A box the turn edited and no layout read.
            } else if (layout_job_retire_one(self, false)) {
                // The walks of the layouts the turn retired, dropped unread.
            } else if (self->tree.calc.expressions.count > self->state.txn.calculations) {
                POP(&self->tree.calc.expressions);
            } else {
                if (layout_job_drain_turn_releases(self)) {
                    layout_job_clear_txn(self);
                    return (struct size_option){true, replayed};
                }
                break;
            }
        }
    }
    if (!suspended && ancestor_undo_pending(&local))
        suspended = BOX(local);
    self->state.txn.ancestor_undo = suspended;
    return (struct size_option){};
}

static uint32_t zero_count(void *context) {
    (void)context;
    return 0;
}

// rollback.rs:183-212
// One part of putting back the held boundary the record at the top of the log saved, 64 boxes of
// a chain at most; whether the record is spent, as every record of another kind is. The boundary
// is first taken off the boxes it is counted on now, then given the fragment it held, and then
// counted on the boxes it was counted on, in their order: at every return its entry's chain is
// the boxes it is counted on, as a revalidation's walk leaves it, so a rollback polled a unit at
// a time puts back what one polled whole does.
static bool layout_job_restore_patched(struct layout_job *self) {
    struct txn_undo *top = incremental_chunked_txn_undo_last_mut(&self->state.txn.undo);
    if (!top)
        return true;
    struct node_key key;
    if (top->kind == TXN_UNDO_PATCHED_CHAIN) {
        const struct node_key_node_key_list_pair *boxed = top->patched_chain;
        struct fragment_id_node_key_list_pair *entry =
            layout_pages_pages_fragment_id_node_key_list_pair_get_mut(&self->state.patched_live,
                                                                      node_key_slot(boxed->first));
        if (!entry)
            UNREACHABLE("the entry its fragment was given to");
        struct node_key_list *live = &entry->second;
        const struct node_key_list chain = boxed->second;
        size_t start = live->count;
        for (size_t i = start; i < chain.count && i - start < INCREMENTAL_LEVELS; i++) {
            *layout_pages_pages_u32_get_or_insert_with(&self->state.patched_above, node_key_slot(chain.at[i]),
                                                       zero_count, nullptr) += 1;
            PUSH(live, chain.at[i]);
        }
        return live->count == chain.count;
    }
    if (top->kind != TXN_UNDO_PATCHED_LIVE)
        return true;
    key = top->patched_live.key;
    if (!layout_job_forget_patched(self, key))
        return false;
    top = incremental_chunked_txn_undo_last_mut(&self->state.txn.undo);
    if (!top || top->kind != TXN_UNDO_PATCHED_LIVE)
        UNREACHABLE("read above");
    struct fragment_id_node_key_list_pair *boxed = TAKE(&top->patched_live.old);
    if (!boxed)
        return true;
    struct node_key_list chain = boxed->second;
    struct fragment_id_node_key_list_pair live = {.first = boxed->first};
    layout_pages_pages_fragment_id_node_key_list_pair_insert(&self->state.patched_live, node_key_slot(key),
                                                             live);
    struct node_key_node_key_list_pair pair = {key, chain};
    *incremental_chunked_txn_undo_last_mut(&self->state.txn.undo) =
        (struct txn_undo){.kind = TXN_UNDO_PATCHED_CHAIN, .patched_chain = BOX(pair)};
    return false;
}

// rollback.rs:216-229
// Reordering a wide sibling list takes a charge of its own.
static bool layout_job_wide_order_undo(struct simple_tree *tree, const struct txn_undo *item) {
    switch (item->kind) {
    case TXN_UNDO_INSERT: {
        struct node_key_option parent = simple_tree_parent(tree, item->insert.key);
        return parent.some && simple_tree_children(tree, parent.value).count >= 128;
    }
    case TXN_UNDO_REPARENT: {
        const struct reparent_undo *r = item->reparent;
        // Moved in or detached from the parent it was given, or else attached to the parent it had.
        if (simple_tree_parent(tree, r->key).some)
            return simple_tree_children(tree, r->new_parent).count >= 128;
        return r->old_parent.some && simple_tree_children(tree, r->old_parent.value).count + 1 >= 128;
    }
    case TXN_UNDO_REMOVE: {
        struct node_key_option parent = item->remove->removed.parent;
        return parent.some && simple_tree_children(tree, parent.value).count + 1 >= 128;
    }
    default:
        return false;
    }
}

// rollback.rs:232-250
static void layout_job_restore_observation(struct layout_job *self, struct node_key key,
                                           struct observed_node *old) {
    struct observed_node *current;
    if (old) {
        struct node_cache *cache =
            layout_pages_pages_node_cache_cache_for(&self->state.caches, &self->state.arena, key);
        current = cache->observed;
        cache->observed = old;
    } else {
        current = layout_pages_pages_node_cache_take_observation(&self->state.caches, key);
    }
    if (current)
        observed_node_release_all(current, &self->state.arena);
    // An edit held below the box leaves its epoch, so a later layout of the turn may have
    // cached answers at the epoch it has again.
    struct node_cache *cache = layout_pages_pages_node_cache_get_mut(&self->state.caches, node_key_slot(key));
    if (cache)
        node_cache_evict_older_epochs(cache, (struct epoch){UINT64_MAX});
}

// rollback.rs:253-262
static void layout_job_restore_root(struct layout_job *self, struct node_key key,
                                    struct space_id_solver_fragment_id_triple_option old) {
    struct space_id_solver_fragment_id_triple_option current;
    if (old.some)
        current = layout_pages_pages_space_id_solver_fragment_id_triple_insert(&self->state.accepted_roots,
                                                                               node_key_slot(key), old.value);
    else
        current = layout_pages_pages_space_id_solver_fragment_id_triple_remove(&self->state.accepted_roots,
                                                                               node_key_slot(key));
    if (current.some) {
        fragment_arena_release_space(&self->state.arena, current.value.first);
        fragment_arena_release(&self->state.arena, current.value.third);
    }
}

// rollback.rs:265-269
static void layout_job_restore_epoch_if_live(struct layout_job *self, struct node_key key,
                                             struct epoch epoch) {
    if (simple_tree_layout_tree_contains(&self->tree, key))
        simple_tree_set_epoch(&self->tree, key, epoch);
}

// rollback.rs:273-374
// The cursor has reached the end of its paths and can hold the next repair.
static void layout_job_undo_record(struct layout_job *self, struct txn_undo item,
                                   struct ancestor_undo *walk) {
    switch (item.kind) {
    case TXN_UNDO_INSERT: {
        struct node_key key = item.insert.key;
        simple_tree_undo_insert(&self->tree, key, item.insert.grew_slots, walk);
        bookmarks_remove(&self->state.bookmarks, &self->state.arena, key);
        if (!node_key_equal(item.insert.parent, NO_NODE))
            layout_job_restore_epoch_if_live(self, item.insert.parent, item.insert.parent_epoch);
        job_state_discard_node_caches(&self->state, key);
        layout_job_restore_root(self, key, (struct space_id_solver_fragment_id_triple_option){});
        struct node_key_node_cache_option_leaf_memo_option_triple *saved = item.insert.displaced;
        if (saved) {
            if (saved->second.some)
                layout_pages_pages_node_cache_insert(&self->state.caches, node_key_slot(saved->first),
                                                     saved->second.value);
            if (saved->third.some)
                layout_pages_pages_leaf_memo_insert(&self->state.leaf_memos, node_key_slot(saved->first),
                                                    saved->third.value);
        }
        break;
    }
    case TXN_UNDO_RECORDED:
        PUSH(&self->state.deferred.waiting, *item.recorded);
        break;
    case TXN_UNDO_FIELDS: {
        struct node_key key = item.fields.key;
        struct node_key_epoch_pair_option parent_epoch = item.fields.snapshot->parent_epoch;
        layout_pages_pages_leaf_memo_remove(&self->state.leaf_memos, node_key_slot(key));
        simple_tree_restore_fields(&self->tree, key, *item.fields.snapshot, walk);
        if (parent_epoch.some)
            layout_job_restore_epoch_if_live(self, parent_epoch.value.first, parent_epoch.value.second);
        break;
    }
    case TXN_UNDO_TEXT_FIELD:
        layout_pages_pages_leaf_memo_remove(&self->state.leaf_memos, node_key_slot(item.text_field.key));
        simple_tree_restore_text_field(&self->tree, item.text_field.key, item.text_field.field,
                                       item.text_field.old_epoch, walk);
        break;
    case TXN_UNDO_LEAF:
        layout_pages_pages_leaf_memo_remove(&self->state.leaf_memos, node_key_slot(item.leaf.key));
        self->tree.leaves->restore(self->tree.leaves->self, item.leaf.key, true);
        simple_tree_set_epoch(&self->tree, item.leaf.key, item.leaf.epoch);
        break;
    case TXN_UNDO_EPOCH:
        layout_job_restore_epoch_if_live(self, item.epoch.key, item.epoch.old_epoch);
        break;
    case TXN_UNDO_REPARENT: {
        struct reparent_undo *r = item.reparent;
        struct node_key_size_pair_option former = {};
        if (r->old_parent.some && r->old_index.some)
            former = (struct node_key_size_pair_option){true, {r->old_parent.value, r->old_index.value}};
        if (!simple_tree_undo_reparent(&self->tree, r->key, former, walk)) {
            // Attached to its former parent by the record's next step.
            incremental_chunked_txn_undo_push(&self->state.txn.undo,
                                              (struct txn_undo){.kind = TXN_UNDO_REPARENT, .reparent = r});
            return;
        }
        if (r->old_parent.some && r->old_parent_epoch.some)
            simple_tree_set_epoch(&self->tree, r->old_parent.value, r->old_parent_epoch.value);
        layout_job_restore_epoch_if_live(self, r->new_parent, r->new_parent_epoch);
        break;
    }
    case TXN_UNDO_REMOVE: {
        struct remove_undo *rm = item.remove;
        struct node_key key = rm->removed.key;
        simple_tree_restore_removed(&self->tree, rm->removed, walk);
        if (rm->observed)
            layout_job_restore_observation(self, key, rm->observed);
        if (rm->accepted_root.some)
            layout_job_restore_root(self, key, rm->accepted_root);
        break;
    }
    case TXN_UNDO_OBSERVED:
        layout_job_restore_observation(self, item.observed.key, item.observed.old);
        break;
    case TXN_UNDO_OBSERVED_HEADER: {
        struct observed_node *obs =
            layout_pages_pages_node_cache_observation_mut(&self->state.caches, item.observed_header.key);
        if (obs) {
            obs->parent_epoch = item.observed_header.parent_epoch;
            obs->parent_run = item.observed_header.parent_run;
        }
        pending_questions_remove(&self->state.txn.pending_obs, item.observed_header.key);
        break;
    }
    case TXN_UNDO_ACCEPTED_ROOT: {
        struct space_id_solver_fragment_id_triple_option old = {};
        if (item.accepted_root.old) {
            old.some = true;
            old.value = *item.accepted_root.old;
        }
        layout_job_restore_root(self, item.accepted_root.key, old);
        break;
    }
    case TXN_UNDO_PATCHED_FRAGMENT: {
        struct fragment_id_node_key_list_pair *live =
            layout_pages_pages_fragment_id_node_key_list_pair_get_mut(
                &self->state.patched_live, node_key_slot(item.patched_fragment.first));
        if (!live)
            UNREACHABLE("a held boundary");
        struct fragment_id now = live->first;
        live->first = item.patched_fragment.second;
        fragment_arena_release(&self->state.arena, now);
        break;
    }
    case TXN_UNDO_CALCULATION:
        layout_job_end_use(self, item.calculation.first, item.calculation.second, false);
        break;
    // Put back a part at a time before it is taken off the log.
    case TXN_UNDO_PATCHED_LIVE:
    case TXN_UNDO_PATCHED_CHAIN:
        break;
    case TXN_UNDO_ACCEPTED_LEGACY: {
        struct fragment_id_option cur = TAKE(&self->state.accepted);
        if (cur.some)
            fragment_arena_release(&self->state.arena, cur.value);
        self->state.accepted = item.accepted_legacy;
        break;
    }
    }
}

// rollback.rs:376-393
static void layout_job_evict_stale(struct layout_job *self, struct node_key_option_x2 edited, int order,
                                   struct node_key_epoch_pair_option *last) {
    for (int i = 0; i < 2; i++) {
        if (!edited.at[i].some)
            continue;
        struct node_key key = edited.at[i].value;
        if (!simple_tree_layout_tree_contains(&self->tree, key))
            continue;
        struct epoch ep = simple_tree_epoch(&self->tree, key);
        if (last->some && node_key_equal(last->value.first, key) && epoch_equal(last->value.second, ep))
            continue;
        *last = (struct node_key_epoch_pair_option){true, {key, ep}};
        struct node_cache *cache =
            layout_pages_pages_node_cache_get_mut(&self->state.caches, node_key_slot(key));
        if (cache)
            node_cache_evict_epochs(cache, ep, order);
    }
}
