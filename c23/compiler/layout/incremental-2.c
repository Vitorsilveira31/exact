// layout/api/src/incremental.rs
#include "layout.h"

static void layout_job_retire_child(struct layout_job *self, struct fragment_id fragment);
static void layout_job_save_fields(struct layout_job *self, struct node_key key, bool touches_parent);

// A box that an ancestor's change crossed is marked dirty in the turn.
static void layout_job_mark_crossed(void *context, struct node_key node) {
    txn_state_mark_dirty(context, node);
}

// The lengths that a shared box style counts as attached to the job.
struct shared_style_change {
    struct style_box_style *style;
    struct node_key key;
};

// The lengths of `layout_job_txn_insert_shared`: the new style is attached.
static void insert_shared_counts(void *context, struct simple_tree *tree,
                                 void (*count)(void *, struct use, struct calculations_lengths),
                                 void *count_context) {
    (void)tree;
    count(count_context, (struct use){.kind = USE_ATTACHED},
          (struct calculations_lengths){.kind = CALCULATIONS_LENGTHS_BOX, .box = context});
}

// The lengths of `layout_job_txn_set_shared_style`: the new style is attached, the old one detached.
static void shared_style_counts(void *context, struct simple_tree *tree,
                                void (*count)(void *, struct use, struct calculations_lengths),
                                void *count_context) {
    struct shared_style_change *change = context;
    count(count_context, (struct use){.kind = USE_ATTACHED},
          (struct calculations_lengths){.kind = CALCULATIONS_LENGTHS_BOX, .box = change->style});
    count(count_context, (struct use){.kind = USE_DETACHED},
          (struct calculations_lengths){.kind = CALCULATIONS_LENGTHS_BOX,
                                        .box = simple_tree_style(tree, change->key)});
}

// The text style counterpart of `shared_style_change`, for `layout_job_txn_set_text_style`.
struct text_style_change {
    const struct style_text_style *style;
    struct node_key key;
};

// The lengths of `layout_job_txn_set_text_style`: the new text style is attached, the old one detached.
static void text_style_counts(void *context, struct simple_tree *tree,
                              void (*count)(void *, struct use, struct calculations_lengths),
                              void *count_context) {
    struct text_style_change *change = context;
    count(count_context, (struct use){.kind = USE_ATTACHED},
          (struct calculations_lengths){.kind = CALCULATIONS_LENGTHS_TEXT, .text = change->style});
    count(count_context, (struct use){.kind = USE_DETACHED},
          (struct calculations_lengths){.kind = CALCULATIONS_LENGTHS_TEXT,
                                        .text = simple_tree_text_style(tree, change->key)});
}

// incremental.rs:658-662
void layout_job_retire_layout(struct layout_job *self, struct fragment_id root) {
    fragment_arena_retain(&self->state.arena, root);
    struct retiring walk[] = {
        {.kind = RETIRING_HELD, .held = root},
        {.kind = RETIRING_FRAGMENT, .fragment = root},
    };
    EXTEND(&self->state.txn.retiring, LIST_AT(struct retiring_list, walk));
}

// incremental.rs:667-706
bool layout_job_retire_one(struct layout_job *self, bool report) {
    struct retiring *popped = POP(&self->state.txn.retiring);
    if (!popped)
        return false;
    // Copied before any push, which can reuse the slot that was popped.
    struct retiring item = *popped;
    if (item.kind == RETIRING_HELD) {
        fragment_arena_release(&self->state.arena, item.held);
        return true;
    }
    if (!report)
        return true;
    switch (item.kind) {
    case RETIRING_FRAGMENT: {
        const struct fragment *f = fragment_arena_borrow(&self->state.arena, item.fragment);
        struct placed_child_list_option inline_slice = child_list_inline_slice(&f->children);
        struct fragment_id_option ids[4] = {};
        if (inline_slice.some)
            for (uint32_t i = 0; i < 4 && i < inline_slice.value.count; i++)
                ids[i] = (struct fragment_id_option){true, inline_slice.value.at[i].fragment};
        struct node_key_u32_pair retired = {f->node, f->index};
        PUSH(&self->state.txn.retired, retired);
        if (!inline_slice.some && !child_list_is_empty(&f->children)) {
            struct retiring chunks = {.kind = RETIRING_CHILDREN,
                                      .children = child_list_released(&f->children)};
            PUSH(&self->state.txn.retiring, chunks);
        }
        for (uint32_t i = 0; i < 4; i++) {
            if (ids[i].some)
                layout_job_retire_child(self, ids[i].value);
        }
        break;
    }
    case RETIRING_CHILDREN: {
        struct released children = item.children;
        struct child_list_chunk *chunk = released_take_last_chunk(&children);
        if (!chunk)
            UNREACHABLE("a queued list has a chunk");
        if (!released_is_empty(&children)) {
            struct retiring rest = {.kind = RETIRING_CHILDREN, .children = children};
            PUSH(&self->state.txn.retiring, rest);
        }
        EACH (child, chunk->values) {
            layout_job_retire_child(self, child->fragment);
        }
        break;
    }
    case RETIRING_BOUNDARY:
        layout_job_save_patched_for_txn(self, item.boundary);
        if (!layout_job_forget_patched(self, item.boundary)) {
            struct retiring again = {.kind = RETIRING_BOUNDARY, .boundary = item.boundary};
            PUSH(&self->state.txn.retiring, again);
        }
        break;
    case RETIRING_HELD:
        break;
    }
    return true;
}

// incremental.rs:711-718
// Queues a child of a retired fragment. A box moved to another root is laid out there from
// nothing, so what a boundary of the retired layout held must not be compared with it.
static void layout_job_retire_child(struct layout_job *self, struct fragment_id fragment) {
    struct node_key node = fragment_arena_borrow(&self->state.arena, fragment)->node;
    const struct fragment_id_node_key_list_pair *live =
        layout_pages_pages_fragment_id_node_key_list_pair_get(&self->state.patched_live, node_key_slot(node));
    if (live) {
        fragment = live->first;
        struct retiring boundary = {.kind = RETIRING_BOUNDARY, .boundary = node};
        PUSH(&self->state.txn.retiring, boundary);
    }
    struct retiring queued = {.kind = RETIRING_FRAGMENT, .fragment = fragment};
    PUSH(&self->state.txn.retiring, queued);
}

// incremental.rs:726-781
struct node_key layout_job_txn_insert_shared(struct layout_job *self, struct node_key_option parent,
                                             struct style_box_style *style) {
    layout_job_begin_edit(self);
    layout_job_use_calculations(self, insert_shared_counts, style);
    bool grew_slots = simple_tree_will_grow_slots(&self->tree);
    struct node_key undo_parent = NO_NODE;
    struct epoch undo_parent_epoch = {};
    if (parent.some) {
        struct bookmark *mark = bookmarks_get_mut(&self->state.bookmarks, parent.value);
        if (mark)
            bookmark_changed(mark, simple_tree_children(&self->tree, parent.value).count, SIZE_MAX);
        undo_parent = parent.value;
        undo_parent_epoch = simple_tree_epoch(&self->tree, parent.value);
    }
    struct node_key key =
        simple_tree_insert_box(&self->tree, parent, style, layout_job_mark_crossed, &self->state.txn);
    if (self->state.txn.active) {
        struct node_key_node_cache_option_leaf_memo_option_triple *displaced = nullptr;
        if (!grew_slots) {
            if ((size_t)key.index < self->state.txn.initial_slots)
                node_marks_insert(&self->state.txn.recycled, key);
            if (self->state.txn.removed_on_commit.count) {
                // Removal advanced the generation once. Keep both generations out of overflow.
                struct node_key old = key;
                old.generation = key.generation - 1;
                struct node_cache_option cache =
                    layout_pages_pages_node_cache_remove(&self->state.caches, node_key_slot(old));
                struct leaf_memo_option memo =
                    layout_pages_pages_leaf_memo_remove(&self->state.leaf_memos, node_key_slot(old));
                if (cache.some || memo.some) {
                    struct node_key_node_cache_option_leaf_memo_option_triple entry = {old, cache, memo};
                    displaced = BOX(entry);
                }
            }
        }
        incremental_chunked_txn_undo_push(
            &self->state.txn.undo,
            (struct txn_undo){.kind = TXN_UNDO_INSERT,
                              .insert = {key, grew_slots, displaced, undo_parent, undo_parent_epoch}});
    }
    txn_state_mark_dirty(&self->state.txn, key);
    if (parent.some)
        txn_state_mark_dirty(&self->state.txn, parent.value);
    return key;
}

// incremental.rs:783-794
static void layout_job_save_fields(struct layout_job *self, struct node_key key, bool touches_parent) {
    if (!txn_state_saves_fields(&self->state.txn, key))
        return;
    struct node_key_epoch_pair_option parent_epoch = {};
    if (touches_parent) {
        struct node_key_option parent = simple_tree_parent(&self->tree, key);
        if (parent.some)
            parent_epoch = (struct node_key_epoch_pair_option){
                true, {parent.value, simple_tree_epoch(&self->tree, parent.value)}};
    }
    struct node_fields_snapshot *snapshot = BOX(simple_tree_snapshot_fields(&self->tree, key, parent_epoch));
    incremental_chunked_txn_undo_push(&self->state.txn.undo,
                                      (struct txn_undo){.kind = TXN_UNDO_FIELDS, .fields = {key, snapshot}});
}

// Whether two styles place their grid items alike, as the restyling of a grid item asks.
static bool grid_item_layout_equal(const struct style_box_style *a, const struct style_box_style *b) {
    return style_grid_line_x2_x2_equal(&a->grid_item.placement, &b->grid_item.placement)
           && grid_alignment_equal(a->grid_item.align_self, b->grid_item.align_self)
           && a->align_self == b->align_self;
}

// incremental.rs:801-866
void layout_job_txn_set_shared_style(struct layout_job *self, struct node_key key,
                                     struct style_box_style *style) {
    if (style_box_style_equal(simple_tree_style(&self->tree, key), style))
        return;
    self->state.placed.count = 0;
    bool waiting_root = false;
    EACH (resize, self->state.deferred.waiting) {
        if (node_key_equal(resize->root, key)) {
            waiting_root = true;
            break;
        }
    }
    if (!waiting_root) {
        struct asking_simple_tree asking = layout_job_asking(self);
        asking_simple_tree_apply_waiting(&asking);
    }
    const struct observed_node *observed =
        layout_pages_pages_node_cache_observation(&self->state.caches, key);
    struct node_key_option placed_by = {};
    struct layout_size_option prev_size = {};
    if (observed) {
        placed_by = observed_node_parent(observed);
        struct fragment_id_option accepted = observed_node_accepted(observed);
        if (accepted.some)
            prev_size = (struct layout_size_option){
                true, fragment_arena_borrow(&self->state.arena, accepted.value)->size};
    }
    layout_job_ensure_txn_turn(self);
    bookmarks_restyle(&self->state.bookmarks, &self->state.arena, &self->tree, key, style);
    struct shared_style_change change = {style, key};
    layout_job_use_calculations(self, shared_style_counts, &change);
    // An item with new lines or spans can move the others and change the implicit tracks, and
    // one with a new alignment can take or leave the grid's baseline. Its grid counts as
    // restyled, so that no patch keeps the cells and baselines of its earlier layout.
    if (!grid_item_layout_equal(simple_tree_style(&self->tree, key), style)) {
        struct node_key_option grid = simple_tree_parent(&self->tree, key);
        if (grid.some) {
            layout_job_save_fields(self, grid.value, false);
            simple_tree_touch_style(&self->tree, grid.value);
        }
    }
    if (style->display == STYLE_DISPLAY_NONE)
        layout_job_leaves_containing_blocks(self, key);
    layout_job_save_fields(self, key, true);
    enum style_change_kind change_kind = simple_tree_set_shared_style_inner(
        &self->tree, key, style, prev_size, layout_job_mark_crossed, &self->state.txn);
    if (change_kind != STYLE_CHANGE_KIND_SELF_ONLY)
        layout_job_child_changed(self, key);
    if (change_kind != STYLE_CHANGE_KIND_PLACEMENT_ONLY)
        txn_state_mark_dirty(&self->state.txn, key);
    if (change_kind != STYLE_CHANGE_KIND_SELF_ONLY) {
        struct node_key_option parent = simple_tree_parent(&self->tree, key);
        if (parent.some) {
            txn_state_mark_dirty(&self->state.txn, parent.value);
            // A static parent passes an absolute box through unchanged. The
            // containing block reads its offsets and must place it again
            // even if both boxes return their previous sizes.
            enum style_position position = simple_tree_style(&self->tree, key)->position;
            if (position == STYLE_POSITION_ABSOLUTE || position == STYLE_POSITION_FIXED) {
                if (placed_by.some && !node_key_equal(placed_by.value, parent.value))
                    txn_state_mark_dirty(&self->state.txn, placed_by.value);
            }
        }
    }
}

// incremental.rs:868-907
void layout_job_txn_set_leaf(struct layout_job *self, struct node_key key, struct measure_leaf *source) {
    layout_job_begin_edit(self);
    bookmarks_remove(&self->state.bookmarks, &self->state.arena, key);
    // Its epoch tells it from the memo of the new source: see `keeps_widths`.
    if (epoch_equal(simple_tree_epoch(&self->tree, key), simple_tree_own_turn(&self->tree)))
        layout_pages_pages_leaf_memo_remove(&self->state.leaf_memos, node_key_slot(key));
    // Replacing a source can withdraw the guarantee under which flex reused
    // its natural answer as final. Its parent must establish a new contract.
    struct measure_leaf *prior = simple_tree_measured_leaf(&self->tree, key);
    struct bool_option contract_changed = {};
    if (prior && source)
        contract_changed = (struct bool_option){true, prior->natural_block_is_final(prior->self)
                                                          != source->natural_block_is_final(source->self)};
    // A posted replacement under the same contract changes only the source and epoch.
    if (contract_changed.some && !contract_changed.value && self->state.txn.active
        && !txn_state_inserted(&self->state.txn, key)) {
        struct epoch epoch = simple_tree_epoch(&self->tree, key);
        struct leaf_table *leaves = self->tree.leaves;
        if (!leaves)
            UNREACHABLE("called `Option::unwrap()` on a `None` value");
        if (!leaves->save(leaves->self, key))
            UNREACHABLE("assertion failed: self.tree.leaves.as_mut().unwrap().save(key)");
        incremental_chunked_txn_undo_push(&self->state.txn.undo,
                                          (struct txn_undo){.kind = TXN_UNDO_LEAF, .leaf = {key, epoch}});
        txn_state_queue(&self->state.txn, key);
    } else {
        layout_job_save_fields(self, key, true);
        txn_state_mark_dirty(&self->state.txn, key);
    }
    bool added = source != nullptr;
    bool local_only = simple_tree_replace_measured_leaf_local(&self->tree, key, source);
    if (!local_only) {
        layout_job_changed_leaf_membership(self, key, added);
    } else if (contract_changed.some && contract_changed.value) {
        struct node_key_option parent = simple_tree_parent(&self->tree, key);
        if (parent.some) {
            bookmarks_remove(&self->state.bookmarks, &self->state.arena, parent.value);
            layout_job_touch_local_with_undo(self, parent.value);
            txn_state_mark_dirty(&self->state.txn, parent.value);
        }
    }
}

// incremental.rs:910-938
void layout_job_txn_set_text_style(struct layout_job *self, struct node_key key,
                                   struct style_text_style style) {
    style.font.font = font_instance_at_size(style.font.font, style.font.size);
    if (style_text_style_equal(simple_tree_text_style(&self->tree, key), &style))
        return;
    layout_job_begin_edit(self);
    struct text_style_change change = {&style, key};
    layout_job_use_calculations(self, text_style_counts, &change);
    bookmarks_remove(&self->state.bookmarks, &self->state.arena, key);
    layout_pages_pages_leaf_memo_remove(&self->state.leaf_memos, node_key_slot(key));
    if (txn_state_saves_fields(&self->state.txn, key)) {
        if (!simple_tree_has_measured_leaf(&self->tree, key)) {
            struct text_field_undo field = {.kind = TEXT_FIELD_UNDO_TEXT_STYLE,
                                            .text_style = simple_tree_stored_text_style(&self->tree, key)};
            incremental_chunked_txn_undo_push(
                &self->state.txn.undo,
                (struct txn_undo){.kind = TXN_UNDO_TEXT_FIELD,
                                  .text_field = {key, field, simple_tree_epoch(&self->tree, key)}});
        } else {
            layout_job_save_fields(self, key, false);
        }
    }
    simple_tree_set_text_style_inner(&self->tree, key, style, layout_job_mark_crossed, &self->state.txn);
    txn_state_mark_dirty(&self->state.txn, key);
}

// incremental.rs:941-958
void layout_job_txn_set_paragraph_limit(struct layout_job *self, struct node_key key,
                                        struct u32_option limit) {
    if (u32_option_equal(simple_tree_paragraph_limit(&self->tree, key), limit))
        return;
    layout_job_begin_edit(self);
    bookmarks_remove(&self->state.bookmarks, &self->state.arena, key);
    layout_pages_pages_leaf_memo_remove(&self->state.leaf_memos, node_key_slot(key));
    if (self->state.txn.active && !txn_state_inserted(&self->state.txn, key)) {
        struct text_field_undo field = {.kind = TEXT_FIELD_UNDO_PARAGRAPH_LIMIT,
                                        .paragraph_limit = simple_tree_paragraph_limit(&self->tree, key)};
        incremental_chunked_txn_undo_push(
            &self->state.txn.undo,
            (struct txn_undo){.kind = TXN_UNDO_TEXT_FIELD,
                              .text_field = {key, field, simple_tree_epoch(&self->tree, key)}});
    }
    simple_tree_set_paragraph_limit_local(&self->tree, key, limit);
    txn_state_mark_dirty(&self->state.txn, key);
}

// incremental.rs:961-980
void layout_job_txn_set_text(struct layout_job *self, struct node_key key, struct slice text) {
    if (slice_equal(simple_tree_text(&self->tree, key), text))
        return;
    layout_job_begin_edit(self);
    bookmarks_remove(&self->state.bookmarks, &self->state.arena, key);
    layout_pages_pages_leaf_memo_remove(&self->state.leaf_memos, node_key_slot(key));
    if (txn_state_saves_fields(&self->state.txn, key)) {
        struct text_field_undo field = {.kind = TEXT_FIELD_UNDO_TEXT,
                                        .text = simple_tree_stored_text(&self->tree, key)};
        incremental_chunked_txn_undo_push(
            &self->state.txn.undo,
            (struct txn_undo){.kind = TXN_UNDO_TEXT_FIELD,
                              .text_field = {key, field, simple_tree_epoch(&self->tree, key)}});
    }
    simple_tree_set_text_inner(&self->tree, key, text, layout_job_mark_crossed, &self->state.txn);
    txn_state_mark_dirty(&self->state.txn, key);
}

// incremental.rs:982-1045
void layout_job_txn_reparent(struct layout_job *self, struct node_key key, struct node_key parent,
                             size_t index) {
    layout_job_begin_edit(self);
    struct node_key_option old_parent = simple_tree_parent(&self->tree, key);
    struct size_option old_index = simple_tree_child_index(&self->tree, key);
    if (old_parent.some && old_index.some) {
        struct bookmark *mark = bookmarks_get_mut(&self->state.bookmarks, old_parent.value);
        if (mark) {
            size_t i = old_index.value;
            bool same = node_key_equal(old_parent.value, parent);
            size_t other = same ? index : i;
            size_t first = i < other ? i : other;
            size_t end = same ? (i > index ? i : index) + 1 : SIZE_MAX;
            bookmark_changed(mark, first, end);
        }
    }
    if (!(old_parent.some && node_key_equal(old_parent.value, parent))) {
        self->state.txn.moved = true;
        // Another root may record its layouts, and it would reuse these answers.
        if (self->state.deferred.roots.count)
            layout_job_drop_answers_below(self, key);
        layout_job_forget_parent_run(self, key, old_parent);
        layout_job_leaves_containing_blocks(self, key);
        struct bookmark *mark = bookmarks_get_mut(&self->state.bookmarks, parent);
        if (mark)
            bookmark_changed(mark, index, SIZE_MAX);
    }
    struct epoch_option old_parent_epoch = {};
    if (old_parent.some)
        old_parent_epoch = (struct epoch_option){true, simple_tree_epoch(&self->tree, old_parent.value)};
    struct epoch new_parent_epoch = simple_tree_epoch(&self->tree, parent);
    if (self->state.txn.active) {
        struct reparent_undo undo = {key, old_parent, old_index, old_parent_epoch, parent, new_parent_epoch};
        incremental_chunked_txn_undo_push(
            &self->state.txn.undo, (struct txn_undo){.kind = TXN_UNDO_REPARENT, .reparent = BOX(undo)});
    }
    // A root given a parent: its layout as a root is retired, so that being a
    // root again later is a first layout and not a change from this one.
    if (!old_parent.some
        && layout_pages_pages_space_id_solver_fragment_id_triple_contains_key(&self->state.accepted_roots,
                                                                              node_key_slot(key))) {
        layout_job_save_accepted_root_for_txn(self, key);
        struct space_id_solver_fragment_id_triple_option root =
            layout_pages_pages_space_id_solver_fragment_id_triple_remove(&self->state.accepted_roots,
                                                                         node_key_slot(key));
        if (root.some) {
            layout_job_retire_layout(self, root.value.third);
            fragment_arena_release_space(&self->state.arena, root.value.first);
            fragment_arena_release(&self->state.arena, root.value.third);
        }
    }
    simple_tree_reparent_inner(&self->tree, key, parent, index, layout_job_mark_crossed, &self->state.txn);
    txn_state_mark_dirty(&self->state.txn, parent);
    if (old_parent.some && !node_key_equal(old_parent.value, parent))
        txn_state_mark_dirty(&self->state.txn, old_parent.value);
}
