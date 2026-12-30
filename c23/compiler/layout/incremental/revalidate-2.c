// layout/api/src/incremental/revalidate.rs
#include "../layout.h"

static void held_answers_install_into(struct held_answers self, struct observed_questions *target,
                                      bool moved);

// The entry of `roots` for `node`, or null.
static const struct node_key_constraint_space_solver_triple *root_of(
    struct node_key_constraint_space_solver_triple_list roots, struct node_key node) {
    EACH (root, roots)
        if (node_key_equal(root->first, node))
            return root;
    return nullptr;
}

static bool node_list_has(struct node_key_list list, struct node_key node) {
    EACH (item, list)
        if (node_key_equal(*item, node))
            return true;
    return false;
}

// A max-heap of (depth, node) pairs: the greatest pair comes out first, as in Rust's `BinaryHeap`.
static void heap_push(struct size_node_key_pair_list *heap, struct size_node_key_pair item) {
    PUSH(heap, item);
    size_t pos = heap->count - 1;
    while (pos > 0) {
        size_t parent = (pos - 1) / 2;
        if (size_node_key_pair_compare(heap->at[pos], heap->at[parent]) <= 0)
            break;
        SWAP(&heap->at[pos], &heap->at[parent]);
        pos = parent;
    }
}

static bool heap_pop(struct size_node_key_pair_list *heap, struct size_node_key_pair *out) {
    if (!heap->count)
        return false;
    struct size_node_key_pair item = heap->at[--heap->count];
    if (heap->count) {
        SWAP(&item, &heap->at[0]);
        size_t pos = 0;
        for (;;) {
            size_t child = 2 * pos + 1;
            if (child >= heap->count)
                break;
            if (child + 1 < heap->count
                && size_node_key_pair_compare(heap->at[child], heap->at[child + 1]) < 0)
                child++;
            if (size_node_key_pair_compare(heap->at[pos], heap->at[child]) >= 0)
                break;
            SWAP(&heap->at[pos], &heap->at[child]);
            pos = child;
        }
    }
    *out = item;
    return true;
}

struct summary_context {
    const struct style_box_style *style;
};

static bool summary_equal(void *context, const struct fragment *a, const struct fragment *b) {
    return observe_parent_summary_eq(((struct summary_context *)context)->style, a, b);
}

static bool height_differs(void *context, const struct fragment *a, const struct fragment *b) {
    (void)context;
    return !layout_unit_equal(a->size.height, b->size.height);
}

static bool same_leaf_geometry(void *context, const struct fragment *a, const struct fragment *b) {
    (void)context;
    if (!node_key_equal(a->node, b->node) || a->index != b->index || a->scroll || b->scroll)
        return false;
    if (!child_list_is_empty(&a->children) || !child_list_is_empty(&b->children))
        return false;
    struct receipt_geometry geometry_a = receipt_geometry_from_fragment_ref(a);
    struct receipt_geometry geometry_b = receipt_geometry_from_fragment_ref(b);
    return receipt_geometry_equal(&geometry_a, &geometry_b);
}

// The queue of a turn that is not a plain run of source replacements: every dirty box is read from
// the last, and queued unless it left the tree or is a new child that its dirty parent will ask.
static bool validate_queue_all(struct layout_job *self,
                               struct node_key_constraint_space_solver_triple_list roots,
                               struct layout_checkpoints *slices, bool posts,
                               struct size_node_key_pair_list *heap, struct layout_refusal *error) {
    // The queue orders the edited boxes by depth and box, whatever order they enter it in.
    for (;;) {
        struct node_key_option popped = incremental_chunked_node_key_pop(&self->state.txn.dirty);
        if (!popped.some)
            break;
        struct node_key node = popped.value;
        if (incremental_chunked_node_key_len(&self->state.txn.dirty) % 32 == 0)
            layout_checkpoints_charge(slices);
        if (!simple_tree_own_contains(&self->tree, node))
            continue;
        if (posts && layout_job_isolates(self, node, slices)) {
            self->state.txn.walked = (struct node_key_bool_pair_option){true, {node, false}};
            struct leaf_table *leaves = self->tree.leaves;
            struct measure_leaf *old_leaf =
                leaves->saved(leaves->self, incremental_chunked_node_key_len(&self->state.txn.dirty));
            struct layout_unit_x3_option size = {};
            enum leaf_failure failure;
            if (!old_leaf->text_offer(old_leaf->self, (struct layout_unit_option){}, &size, &failure)) {
                *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_LEAF, .leaf = failure};
                return false;
            }
            if (size.some) {
                layout_checkpoints_charge(slices);
                struct measure_leaf *new_leaf = simple_tree_measured_leaf(&self->tree, node);
                struct layout_unit_x3_option offer = {};
                if (!new_leaf->text_offer(new_leaf->self, (struct layout_unit_option){true, size.value.at[0]},
                                          &offer, &failure)) {
                    *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_LEAF, .leaf = failure};
                    return false;
                }
                if (layout_unit_x3_option_equal(offer, size))
                    continue;
            }
        }
        // A newly mounted child has no accepted question to revalidate.
        // Its dirty parent will ask for the first answer in source order.
        struct node_key_option parent = simple_tree_parent(&self->tree, node);
        if (txn_state_inserted(&self->state.txn, node)
            && epoch_equal(simple_tree_epoch(&self->tree, node), simple_tree_own_turn(&self->tree))
            && !layout_pages_pages_node_cache_observation(&self->state.caches, node) && parent.some
            && node_marks_contains(&self->state.txn.dirty_set, parent.value)
            && epoch_equal(simple_tree_epoch(&self->tree, parent.value), simple_tree_own_turn(&self->tree))
            && !root_of(roots, node))
            continue;
        // Every push marks the node for the whole flush, even after it
        // leaves the heap. Rollback or retirement clears abandoned marks.
        if (node_marks_insert(&self->state.txn.scratch_queued, node)) {
            size_t depth = layout_job_depth_of(self, node, slices);
            heap_push(heap, (struct size_node_key_pair){depth, node});
        }
    }
    return true;
}

// The root branch of the flush: a root is laid out again as a root, and its receipt is diffed.
static bool validate_root_node(struct layout_job *self, struct node_key node,
                               const struct node_key_constraint_space_solver_triple *root, size_t roots_count,
                               bool resized, struct layout_checkpoints *slices,
                               struct revalidation_result *out, struct size_node_key_pair_list *heap,
                               struct layout_refusal *error) {
    layout_job_touch_local_with_undo(self, node);
    struct fragment_id_option old_root = {};
    const struct space_id_solver_fragment_id_triple *old_entry =
        layout_pages_pages_space_id_solver_fragment_id_triple_get(&self->state.accepted_roots,
                                                                  node_key_slot(node));
    if (old_entry)
        old_root = (struct fragment_id_option){true, old_entry->third};
    struct constraint_space root_space = root->second;
    root_space.layout_root = true;
    self->state.deferred.collecting =
        resized ? (struct node_key_option){true, node} : (struct node_key_option){};
    self->state.deferred.resizes = resized;
    struct question_kind kind = {.kind = QUESTION_KIND_LAYOUT, .layout = root_space};
    struct frame_answer answer = {};
    bool ran = layout_job_run_isolated(self, node, root->third, kind, (struct u64_option){}, slices, out,
                                       &answer, error);
    self->state.deferred.collecting = (struct node_key_option){};
    self->state.deferred.resizes = false;
    if (!ran)
        return false;
    if (answer.kind != FRAME_ANSWER_LAYOUT)
        UNREACHABLE("a root is answered with a layout");
    struct fragment_id new_frag = answer.layout;
    struct held_fragment held = {self->state.arena, new_frag};
    out->nodes_revalidated += 1;
    out->full_roots += 1;
    struct layout_receipt_node_key_list_pair diff =
        receipt_diff_job_diff_with_patches(&self->state.arena, old_root, new_frag, &self->state.patched_live,
                                           &self->state.patched_above, resized, slices);
    struct layout_receipt receipt = diff.first;
    struct node_key_list consumed = diff.second;
    if (!layout_pages_pages_fragment_id_node_key_list_pair_is_empty(&self->state.patched_live)) {
        PUSH(&consumed, node);
        layout_job_consume_patched_live(self, consumed, slices);
    }
    struct space_id space_id;
    if (!simple_tree_has_measured_leaf(&self->tree, node)
        && !(root->third == SOLVER_GRID && root->second.available.at[1].kind == AVAILABLE_MIN_CONTENT)) {
        space_id = fragment_arena_retain_fragment_space(&self->state.arena, new_frag);
    } else {
        space_id = fragment_arena_intern_space_for(&self->state.arena, &root_space,
                                                   simple_tree_deps(&self->tree, node),
                                                   simple_tree_hints(&self->tree, node));
    }
    layout_job_save_accepted_root_for_txn(self, node);
    fragment_arena_retain(&self->state.arena, new_frag);
    struct space_id_solver_fragment_id_triple_option replaced =
        layout_pages_pages_space_id_solver_fragment_id_triple_insert(
            &self->state.accepted_roots, node_key_slot(node),
            (struct space_id_solver_fragment_id_triple){space_id, root->third, new_frag});
    if (replaced.some) {
        fragment_arena_release_space(&self->state.arena, replaced.value.first);
        fragment_arena_release(&self->state.arena, replaced.value.third);
    }
    if (roots_count == 1) {
        layout_job_save_legacy_accepted_for_txn(self);
        fragment_arena_retain(&self->state.arena, new_frag);
        struct fragment_id_option old = self->state.accepted;
        self->state.accepted = (struct fragment_id_option){true, new_frag};
        if (old.some)
            fragment_arena_release(&self->state.arena, old.value);
    }
    layout_job_record_root(self, node, root->third, space_id, new_frag);
    receipts_receive(&out->receipts, &self->state.arena, heap->count,
                     (struct node_key_bool_layout_receipt_triple){node, true, receipt});
    held_fragment_drop(&held);
    return true;
}

// The non-root branch of the flush: the node is revalidated alone at its boundary when the parent's
// recorded questions allow it, and otherwise its asker is queued above it.
static bool validate_node(struct layout_job *self, struct node_key node, size_t depth,
                          struct bool_option walked, struct layout_checkpoints *slices,
                          struct revalidation_result *out, struct size_node_key_pair_list *heap,
                          struct observed_entry_list *answers, struct layout_refusal *error) {
    // Check if we can revalidate in isolation at this boundary.
    struct node_key_option isolated = {};
    const struct observed_node *candidate =
        layout_pages_pages_node_cache_observation(&self->state.caches, node);
    if (candidate) {
        struct node_key_option parent = observed_node_parent(candidate);
        if (parent.some) {
            struct fragment_id_option accepted_here = observed_node_accepted(candidate);
            bool refused = (walked.some && walked.value) || candidate->missed != MISSED_NOTHING
                           || observed_questions_is_empty(&candidate->questions)
                           || !simple_tree_own_contains(&self->tree, parent.value)
                           || simple_tree_style(&self->tree, node)->display == STYLE_DISPLAY_NONE
                           || node_marks_contains(&self->state.txn.scratch_queued, parent.value)
                           // A flex parent may consume sizing keywords that are
                           // invalid when this child is asked as a root.
                           || simple_tree_has_unread_keywords(&self->tree, node)
                           // Its parent measured no content of a box without children.
                           || (simple_tree_children(&self->tree, node).count != 0 && accepted_here.some
                               && child_list_is_empty(
                                   &fragment_arena_get(&self->state.arena, accepted_here.value)->children))
                           || layout_job_was_kept_at_its_height(self, node);
            if (!refused)
                isolated = (struct node_key_option){true, parent.value};
        }
    }
    struct node_key_option parent = {};
    if (isolated.some && (walked.some || layout_job_isolates(self, node, slices)))
        parent = isolated;
    if (!parent.some) {
        struct node_key_option asker = layout_job_asker(self, node, slices);
        layout_job_touch_local_with_undo(self, node);
        if (asker.some && simple_tree_own_contains(&self->tree, asker.value)) {
            struct node_key p = asker.value;
            if (walked.some && walked.value)
                self->state.txn.walked =
                    (struct node_key_bool_pair_option){true, {p, layout_job_height_follows(self, node, p)}};
            layout_job_queue_above(self, (struct size_node_key_pair){depth, node}, p, heap, slices);
        }
        return true;
    }

    // Try isolated revalidation of every question `parent` observed from `node`.
    layout_job_touch_local_with_undo(self, node);
    out->nodes_revalidated += 1;
    struct epoch node_epoch = simple_tree_epoch(&self->tree, node);
    bool has_layout_diff = false;
    struct fragment_id layout_diff_old = {}, layout_diff_new = {};
    uint64_t layout_run_serial = 0;
    const struct observed_node *obs = layout_pages_pages_node_cache_observation(&self->state.caches, node);
    struct fragment_id_option accepted = observed_node_accepted(obs);
    const struct observed_node *above =
        layout_pages_pages_node_cache_observation(&self->state.caches, parent.value);
    bool several = observed_node_several_layouts(obs) || (above && observed_node_several_layouts(above));
    // The runs of several questions share a serial: the children's records
    // then hold what they all ask.
    struct u64_option joins = {};
    if (observed_questions_len(&obs->questions) > 1) {
        self->state.pass_serial = self->state.pass_serial + 1;
        if (!self->state.pass_serial)
            self->state.pass_serial = 1;
        joins = (struct u64_option){true, self->state.pass_serial};
    }
    struct held_answers updated = held_answers_new(&self->state.arena, &obs->questions, answers);
    struct summary_context summary = {};
    for (uint32_t i = 0; i < answers->count; i++) {
        struct observed_entry *ans = &answers->at[i];
        enum solver solver = observed_entry_solver(ans);
        struct question_kind qkind = {};
        if (ans->kind == OBSERVED_ENTRY_BOX) {
            struct constraint_space_option space = observed_entry_space(ans, &self->state.arena);
            if (ans->box.first == CACHE_KIND_LAYOUT)
                qkind = (struct question_kind){.kind = QUESTION_KIND_LAYOUT, .layout = space.value};
            else
                qkind = (struct question_kind){.kind = QUESTION_KIND_MEASURE, .measure = space.value};
        } else {
            struct intrinsic_answer *old_answer =
                ans->kind == OBSERVED_ENTRY_INTRINSIC ? ans->intrinsic.second : ans->allows.second;
            struct intrinsic_input input = intrinsic_answer_input(old_answer);
            input.epoch = node_epoch;
            qkind = (struct question_kind){.kind = QUESTION_KIND_INTRINSIC, .intrinsic = input};
        }
        struct frame_answer new_ans = {};
        if (!layout_job_run_isolated(self, node, solver, qkind, joins, slices, out, &new_ans, error)) {
            held_answers_drop(&updated);
            return false;
        }
        const struct style_box_style *style = simple_tree_style(&self->tree, node);
        struct observed_entry old_ans = *ans;
        if (old_ans.kind == OBSERVED_ENTRY_BOX && new_ans.kind == FRAME_ANSWER_LAYOUT) {
            struct fragment_id old_frag = old_ans.box.fourth;
            struct fragment_id new_frag = new_ans.layout;
            bool layout = old_ans.box.first == CACHE_KIND_LAYOUT;
            summary.style = style;
            bool equal =
                fragment_arena_with_pair(&self->state.arena, old_frag, new_frag, summary_equal, &summary);
            if (layout && self->state.last_root_run_serial != 0)
                layout_run_serial = self->state.last_root_run_serial;
            // One layout answered two questions, and now two do. The parent
            // knows which it places.
            bool placed = layout && accepted.some && fragment_id_equal(old_frag, accepted.value);
            bool differs = placed && has_layout_diff && !fragment_id_equal(layout_diff_new, new_frag);
            if (!equal || differs) {
                if (placed
                    && fragment_arena_with_pair(&self->state.arena, old_frag, new_frag, height_differs,
                                                nullptr)) {
                    bool follows = layout_job_height_follows(self, node, parent.value);
                    self->state.txn.walked =
                        (struct node_key_bool_pair_option){true, {parent.value, follows}};
                }
                fragment_arena_release(&self->state.arena, new_frag);
                break;
            }
            struct space_id space = observe_asked_space(old_ans.box.third, &self->state.arena, old_frag);
            struct observe_asked asked = observe_asked_new(&self->state.arena, space, new_frag);
            if (placed) {
                has_layout_diff = true;
                layout_diff_old = old_frag;
                layout_diff_new = new_frag;
            }
            *ans = (struct observed_entry){.kind = OBSERVED_ENTRY_BOX,
                                           .box = {old_ans.box.first, solver, asked, new_frag}};
        } else if (old_ans.kind == OBSERVED_ENTRY_INTRINSIC && new_ans.kind == FRAME_ANSWER_INTRINSIC) {
            struct intrinsic_answer *old_answer = old_ans.intrinsic.second;
            if (!intrinsic_answer_agrees(old_answer, new_ans.intrinsic))
                break;
            struct intrinsic_input input = intrinsic_answer_input(old_answer);
            input.epoch = node_epoch;
            *ans = (struct observed_entry){
                .kind = OBSERVED_ENTRY_INTRINSIC,
                .intrinsic = {solver, BOX(intrinsic_answer_new(solver, input, new_ans.intrinsic))},
            };
        } else if (old_ans.kind == OBSERVED_ENTRY_ALLOWS && new_ans.kind == FRAME_ANSWER_INTRINSIC) {
            struct intrinsic_answer *old_answer = old_ans.allows.second;
            if (!intrinsic_answer_allows(old_answer, new_ans.intrinsic))
                break;
            struct intrinsic_input input = intrinsic_answer_input(old_answer);
            input.epoch = node_epoch;
            struct intrinsic_answer limits = intrinsic_answer_new(solver, input, old_answer->sizes);
            *ans = (struct observed_entry){.kind = OBSERVED_ENTRY_ALLOWS, .allows = {solver, BOX(limits)}};
        } else if (new_ans.kind == FRAME_ANSWER_LAYOUT) {
            fragment_arena_release(&self->state.arena, new_ans.layout);
            break;
        } else {
            break;
        }
        updated.held += 1;
    }

    if (updated.held == answers->count) {
        // Boundary holds! Nothing outside `node` can move or resize.
        out->short_circuits += 1;
        bool has_patched_inside =
            layout_pages_pages_u32_contains_key(&self->state.patched_above, node_key_slot(node));
        if (has_layout_diff) {
            struct fragment_id old_frag = layout_diff_old, new_frag = layout_diff_new;
            // A measured leaf can change its text without changing
            // any geometry. It still accepts its new fragment below.
            bool unchanged = !has_patched_inside
                             && (fragment_id_equal(old_frag, new_frag)
                                 || (simple_tree_has_measured_leaf(&self->tree, node)
                                     && !layout_pages_pages_fragment_id_node_key_list_pair_contains_key(
                                         &self->state.patched_live, node_key_slot(node))
                                     && fragment_arena_with_pair(&self->state.arena, old_frag, new_frag,
                                                                 same_leaf_geometry, nullptr)));
            if (!unchanged) {
                struct layout_receipt_node_key_list_pair diff = receipt_diff_job_diff_with_patches(
                    &self->state.arena, (struct fragment_id_option){true, old_frag}, new_frag,
                    &self->state.patched_live, &self->state.patched_above, false, slices);
                struct layout_receipt receipt = diff.first;
                struct node_key_list consumed = diff.second;
                bool emitted = receipt.ops.count != 0;
                // An equal leaf still owns its current answer. Only a
                // difference from the published subtree needs a substitute
                // in the next receipt comparison.
                bool keep = emitted || consumed.count != 0
                            || layout_pages_pages_fragment_id_node_key_list_pair_contains_key(
                                &self->state.patched_live, node_key_slot(node))
                            || several || !simple_tree_has_measured_leaf(&self->tree, node);
                if (emitted)
                    receipts_receive(&out->receipts, &self->state.arena, heap->count,
                                     (struct node_key_bool_layout_receipt_triple){node, false, receipt});
                layout_job_consume_patched_live(self, consumed, slices);
                if (keep)
                    layout_job_record_patched_live(self, node, new_frag,
                                                   (struct node_key_option){true, parent.value}, slices);
            }
        }
        // The record as it was keeps its references for a rollback.
        bool moved = txn_state_saves_observed(&self->state.txn, node);
        struct observed_node *record =
            layout_pages_pages_node_cache_observation_mut(&self->state.caches, node);
        if (moved) {
            struct observed_node *old = BOX(observed_node_clone(record));
            incremental_chunked_txn_undo_push(
                &self->state.txn.undo, (struct txn_undo){.kind = TXN_UNDO_OBSERVED, .observed = {node, old}});
        }
        // Replay replaces each answer in order, including the standing prefix.
        held_answers_install_into(updated, &record->questions, moved);
        if (layout_run_serial != 0) {
            observed_node_set_run(record, layout_run_serial, true);
            observed_node_set_mixed(record, false);
        }
        if (has_layout_diff) {
            fragment_arena_retain(&self->state.arena, layout_diff_new);
            struct fragment_id_option old =
                observed_node_replace_accepted(record, (struct fragment_id_option){true, layout_diff_new});
            if (old.some && !moved)
                fragment_arena_release(&self->state.arena, old.value);
        } else {
            struct fragment_id_option kept = observed_node_accepted(record);
            if (kept.some && moved)
                fragment_arena_retain(&self->state.arena, kept.value);
        }
        layout_job_mark_patched_ancestors(self, node, (struct node_key_option){true, parent.value}, slices);
    } else {
        held_answers_drop(&updated);
        if (layout_run_serial != 0 && simple_tree_children(&self->tree, node).count != 0)
            layout_pages_pages_u64_insert(&self->state.txn.isolated, node_key_slot(node), layout_run_serial);
        layout_job_queue_above(self, (struct size_node_key_pair){depth, node}, parent.value, heap, slices);
        if (!self->state.txn.walked.some)
            self->state.txn.walked = (struct node_key_bool_pair_option){true, {parent.value, false}};
    }
    return true;
}

// revalidate.rs:127-582
bool layout_job_validate(struct layout_job *self, struct node_key_constraint_space_solver_triple_list roots,
                         struct layout_checkpoints *slices, struct revalidation_result *out,
                         struct layout_refusal *error) {
    // The boxes of the layouts the turn's edits retired, 256 a charge at most.
    while (self->state.txn.retiring.count) {
        layout_checkpoints_charge(slices);
        for (uint32_t i = 0; i < 8; i++)
            layout_job_retire_one(self, true);
    }
    *out = (struct revalidation_result){.retired = TAKE(&self->state.txn.retired)};
    // Check if any root is newly added or changed its ConstraintSpace/Solver.
    EACH (root, roots) {
        layout_checkpoints_charge(slices);
        if (!simple_tree_own_contains(&self->tree, root->first))
            continue;
        bool changed = false;
        const struct space_id_solver_fragment_id_triple *old_root =
            layout_pages_pages_space_id_solver_fragment_id_triple_get(&self->state.accepted_roots,
                                                                      node_key_slot(root->first));
        if (!old_root) {
            changed = true;
        } else if (old_root->second != root->third) {
            changed = true;
        } else {
            struct constraint_space root_space = root->second;
            root_space.layout_root = true;
            constraint_space_normalize_in_place(&root_space, simple_tree_deps(&self->tree, root->first),
                                                simple_tree_hints(&self->tree, root->first));
            struct constraint_space old_space = fragment_arena_space(&self->state.arena, old_root->first);
            changed = !constraint_space_equal(&old_space, &root_space);
        }
        if (changed)
            txn_state_mark_dirty(&self->state.txn, root->first);
    }
    if (incremental_chunked_node_key_is_empty(&self->state.txn.dirty))
        return true;
    layout_job_ensure_txn_turn(self);
    struct observed_entry_list answers = TAKE(&self->state.txn.scratch_answers);
    struct size_node_key_pair_list heap = TAKE(&self->state.txn.scratch_heap);
    // Only a turn of distinct source replacements has a saved source for each
    // dirty node in the same order. A repeated post or another edit takes the full path.
    bool posts = !self->state.txn.other_dirty
                 && incremental_chunked_node_key_len(&self->state.txn.dirty)
                        == incremental_chunked_txn_undo_len(&self->state.txn.undo);
    self->state.txn.walked = (struct node_key_bool_pair_option){};
    self->state.txn.as_wide = AS_WIDE_NO;
    if (!self->state.txn.other_dirty && incremental_chunked_node_key_len(&self->state.txn.dirty) == 1) {
        struct node_key leaf = *incremental_chunked_node_key_last_mut(&self->state.txn.dirty);
        layout_job_keep_widths_beside(self, leaf);
        if (layout_checkpoints_unbounded(slices))
            self->state.txn.as_wide = AS_WIDE_ASK;
    }
    struct node_key_option single_root = {};
    bool resized = false;
    if (incremental_chunked_node_key_len(&self->state.txn.dirty) == 1 && !posts) {
        struct node_key node = incremental_chunked_node_key_pop(&self->state.txn.dirty).value;
        if (simple_tree_own_contains(&self->tree, node)) {
            if (root_of(roots, node)) {
                single_root = (struct node_key_option){true, node};
                resized = !simple_tree_parent(&self->tree, node).some
                          && layout_pages_pages_space_id_solver_fragment_id_triple_contains_key(
                              &self->state.accepted_roots, node_key_slot(node))
                          && !node_list_has(self->state.deferred.roots, node);
            } else if (node_marks_insert(&self->state.txn.scratch_queued, node)) {
                size_t depth = layout_job_depth_of(self, node, slices);
                heap_push(&heap, (struct size_node_key_pair){depth, node});
            }
        }
    } else if (!validate_queue_all(self, roots, slices, posts, &heap, error)) {
        return false;
    }
    node_marks_reclaim(&self->state.txn.dirty_set, &self->state.arena);
    deferred_edits_count(&self->state.deferred.edits, resized);
    // The rest of the flush: a single root goes first, then the heap, deepest first.
    bool drained = true;
    for (;;) {
        struct size_node_key_pair top = {};
        if (single_root.some) {
            top = (struct size_node_key_pair){0, single_root.value};
            single_root = (struct node_key_option){};
        } else if (!heap_pop(&heap, &top)) {
            break;
        }
        layout_checkpoints_charge(slices);
        struct bool_option walked = {};
        if (self->state.txn.walked.some && node_key_equal(self->state.txn.walked.value.first, top.second))
            walked = (struct bool_option){true, self->state.txn.walked.value.second};
        self->state.txn.walked = (struct node_key_bool_pair_option){};
        if (!simple_tree_own_contains(&self->tree, top.second))
            continue;
        const struct node_key_constraint_space_solver_triple *root = root_of(roots, top.second);
        if (root) {
            if (!validate_root_node(self, top.second, root, roots.count, resized, slices, out, &heap,
                                    error)) {
                drained = false;
                break;
            }
            continue;
        }
        if (!validate_node(self, top.second, top.first, walked, slices, out, &heap, &answers, error)) {
            drained = false;
            break;
        }
    }
    heap.count = 0;
    node_marks_reclaim(&self->state.txn.scratch_queued, &self->state.arena);
    self->state.txn.scratch_heap = heap;
    self->state.txn.scratch_answers = answers;
    self->state.txn.flushed_since_turn = true;
    layout_job_retire_isolated(self);
    out->spent += self->state.txn.spent_alone;
    self->state.txn.spent_alone = 0;
    return drained;
}

// revalidate.rs:587-589
void held_fragment_drop(struct held_fragment *self) {
    fragment_arena_release(&self->first, self->second);
}

// revalidate.rs:600-611
struct held_answers held_answers_new(const struct fragment_arena *arena,
                                     const struct observed_questions *questions,
                                     struct observed_entry_list *answers) {
    EXTEND(answers, observed_questions_as_slice(questions));
    return (struct held_answers){.arena = *arena, .answers = answers, .held = 0};
}

// revalidate.rs:613-622
// `moved`: the answers replaced still belong to the turn's record.
static void held_answers_install_into(struct held_answers self, struct observed_questions *target,
                                      bool moved) {
    self.held = 0;
    for (uint32_t i = 0; i < self.answers->count; i++) {
        struct observed_entry old = observed_questions_replace_at(target, i, self.answers->at[i]);
        if (!moved)
            observed_entry_release(&old, &self.arena);
    }
    self.answers->count = 0;
}

// revalidate.rs:625-630
void held_answers_drop(struct held_answers *self) {
    for (size_t i = 0; i < self->held; i++)
        observed_entry_release(&self->answers->at[i], &self->arena);
    self->answers->count = 0;
}
