// layout/api/src/incremental/children.rs
#include "../layout.h"

// An intrinsic question that a box's record holds, with whether the parent asked for it exactly.
struct asks_held {
    enum solver solver;
    struct intrinsic_answer held;
    bool exact;
};
LIST(asks_held_list, struct asks_held);

// children.rs:727-773
struct bool_option layout_job_asks_as_wide(struct layout_job *self, struct node_key above) {
    for (;;) {
        const struct observed_node *obs =
            layout_pages_pages_node_cache_observation(&self->state.caches, above);
        if (!obs)
            return (struct bool_option){};
        // Its layout read its own widths, which its record does not hold. The record of such a
        // box mostly holds no width question at all, which also ends the walk below.
        if (observed_node_own_widths(obs))
            return (struct bool_option){};
        struct asks_held_list held = {};
        EACH (e, observed_questions_iter(&obs->questions)) {
            if (e->kind == OBSERVED_ENTRY_INTRINSIC)
                PUSH(&held, (struct asks_held){e->intrinsic.first,
                                               intrinsic_answer_clone(e->intrinsic.second), true});
            else if (e->kind == OBSERVED_ENTRY_ALLOWS)
                PUSH(&held,
                     (struct asks_held){e->allows.first, intrinsic_answer_clone(e->allows.second), false});
        }
        if (!held.count)
            return (struct bool_option){};
        EACH (h, held) {
            // Widths that depend on a height are not known alone.
            struct min_max_sizes_option now_option =
                layout_job_widths_alone(self, above, h->solver, intrinsic_answer_input(&h->held), false);
            if (!now_option.some)
                return (struct bool_option){};
            struct min_max_sizes now = now_option.value;
            bool same =
                h->exact ? intrinsic_answer_agrees(&h->held, now) : intrinsic_answer_allows(&h->held, now);
            if (!same) {
                // The parent can have read the content of a box that has a width of its own.
                if (layout_job_has_one_question_of_widths(self, above))
                    return (struct bool_option){true, false};
                return (struct bool_option){};
            }
        }
        for (;;) {
            const struct observed_node *at =
                layout_pages_pages_node_cache_observation(&self->state.caches, above);
            struct node_key_option next = at ? observed_node_parent(at) : (struct node_key_option){};
            if (!next.some || style_box_style_hides_content_width(simple_tree_style(&self->tree, above)))
                return (struct bool_option){true, true};
            above = next.value;
            const struct observed_node *up =
                layout_pages_pages_node_cache_observation(&self->state.caches, above);
            if (up && observed_node_unrecorded_widths(up))
                break;
        }
    }
}

// children.rs:779-803
bool layout_job_hides_widths(struct layout_job *self, struct node_key node, struct node_key above,
                             struct layout_checkpoints *slices) {
    struct node_key_option next = {!self->state.txn.other_dirty, node};
    size_t walked = 0;
    while (next.some && !node_key_equal(next.value, above)) {
        struct node_key at = next.value;
        if (style_box_style_hides_content_width(simple_tree_style(&self->tree, at)))
            return true;
        next = simple_tree_parent(&self->tree, at);
        if (next.some && style_box_style_has_fixed_columns(simple_tree_style(&self->tree, next.value)))
            return true;
        walked++;
        if (walked % INCREMENTAL_LEVELS == 0)
            layout_checkpoints_charge(slices);
    }
    return false;
}

// children.rs:827-861
bool layout_job_keeps_widths(struct layout_job *self, struct node_key node) {
    const struct observed_node *obs = layout_pages_pages_node_cache_observation(&self->state.caches, node);
    struct fragment_id_option accepted = obs ? observed_node_accepted(obs) : (struct fragment_id_option){};
    const struct leaf_memo *memo =
        layout_pages_pages_leaf_memo_get(&self->state.leaf_memos, node_key_slot(node));
    if (!memo || !accepted.some)
        return false;
    struct leaf_memo old = *memo;
    if (self->state.txn.other_dirty || epoch_equal(old.epoch, simple_tree_epoch(&self->tree, node))
        || !epoch_equal(old.epoch, fragment_arena_get(&self->state.arena, accepted.value)->key.second)
        || old.max_w == NO_LEAF_UNIT)
        return false;
    struct measure_leaf *source = simple_tree_measured_leaf(&self->tree, node);
    if (!source)
        return false;
    if (old.min_w == NO_LEAF_UNIT && old.epoch.value < self->state.memos_from.value)
        return false;
    struct layout_tree tree = simple_tree_as_layout_tree(&self->tree);
    if (old.min_w == NO_LEAF_UNIT) {
        struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_option measured = {};
        enum leaf_failure failure;
        bool ok = leaf_measure_leaf_natural(&tree, node, source, old.env, &self->state.leaf_memos, &measured,
                                            &failure);
        return ok && measured.some && measured.value.second.value == old.max_w
               && measured.value.third.value == old.nat_h;
    }
    // Below zero, a leaf is asked for both.
    struct layout_unit every = layout_unit_from_raw(-1);
    struct layout_unit_layout_unit_pair_option sizes =
        memo_measure_leaf_over(&tree, node, source, old.env, every, &self->state.leaf_memos);
    if (!sizes.some || sizes.value.first.value != old.min_w || sizes.value.second.value != old.max_w)
        return false;
    const struct leaf_memo *now =
        layout_pages_pages_leaf_memo_get(&self->state.leaf_memos, node_key_slot(node));
    return now && now->nat_h == old.nat_h;
}

// The box that asked `node`, as its record says: the closure `asker` of the walk.
static struct node_key_option layout_job_asked_by(struct layout_job *self, struct node_key node) {
    const struct observed_node *obs = layout_pages_pages_node_cache_observation(&self->state.caches, node);
    return obs ? observed_node_parent(obs) : (struct node_key_option){};
}

// children.rs:866-891
bool layout_job_contained(struct layout_job *self, struct node_key node, struct layout_checkpoints *slices) {
    size_t walked = 0;
    struct node_key_option above = layout_job_asked_by(self, node);
    while (above.some) {
        enum style_position position = simple_tree_style(&self->tree, node)->position;
        bool positioned = position == STYLE_POSITION_ABSOLUTE || position == STYLE_POSITION_FIXED;
        struct node_key_option next = simple_tree_parent(&self->tree, node);
        while (positioned && !(next.some && node_key_equal(next.value, above.value))) {
            if (!next.some)
                return false;
            struct node_key between = next.value;
            if (style_box_style_contains_positioned(simple_tree_style(&self->tree, between), position))
                return false;
            next = simple_tree_parent(&self->tree, between);
            walked++;
            if (walked % INCREMENTAL_LEVELS == 0)
                layout_checkpoints_charge(slices);
        }
        node = above.value;
        walked++;
        if (walked % INCREMENTAL_LEVELS == 0)
            layout_checkpoints_charge(slices);
        above = layout_job_asked_by(self, node);
    }
    return true;
}

// children.rs:895-911
struct node_key_option layout_job_asker(struct layout_job *self, struct node_key node,
                                        struct layout_checkpoints *slices) {
    struct node_key_option asked_by = layout_job_asked_by(self, node);
    if (asked_by.some && !self->state.txn.moved)
        return asked_by;
    enum style_position position = simple_tree_style(&self->tree, node)->position;
    bool positioned = position == STYLE_POSITION_ABSOLUTE || position == STYLE_POSITION_FIXED;
    struct node_key_option parent = simple_tree_parent(&self->tree, node);
    if (!parent.some)
        return (struct node_key_option){};
    struct node_key above = parent.value;
    while (positioned
           && !style_box_style_contains_positioned(simple_tree_style(&self->tree, above), position)) {
        layout_checkpoints_charge(slices);
        struct node_key_option next = simple_tree_parent(&self->tree, above);
        if (!next.some)
            break;
        above = next.value;
    }
    return (struct node_key_option){true, above};
}

// children.rs:916-943
bool layout_job_asked_above(struct layout_job *self, struct node_key_observed_node_ref_bool_triple arg1,
                            bool isolating, struct node_key_observed_node_ref_bool_triple *out, bool *error) {
    struct node_key node = arg1.first;
    const struct observed_node *obs = arg1.second;
    bool several = arg1.third;
    struct node_key_option parent = observed_node_parent(obs);
    if (!parent.some) {
        *error = layout_pages_pages_space_id_solver_fragment_id_triple_contains_key(
            &self->state.accepted_roots, node_key_slot(node));
        return false;
    }
    const struct observed_node *above =
        layout_pages_pages_node_cache_observation(&self->state.caches, parent.value);
    if (!above) {
        *error = false;
        return false;
    }
    if (!simple_tree_own_contains(&self->tree, parent.value)) {
        *error = false;
        return false;
    }
    // A parent whose epoch moved on still answers when its accepted layout is of the new epoch.
    struct epoch parent_epoch = simple_tree_epoch(&self->tree, parent.value);
    bool same_epoch = epoch_equal(parent_epoch, obs->parent_epoch);
    if (!same_epoch && obs->parent_run != 0) {
        struct fragment_id_option id = observed_node_accepted(above);
        same_epoch =
            id.some
            && epoch_equal(fragment_arena_get(&self->state.arena, id.value)->key.second, parent_epoch);
    }
    if (!same_epoch || above->run_serial != obs->parent_run
        || (isolating && (obs->missed != MISSED_NOTHING || observed_node_mixed(above)))) {
        *error = false;
        return false;
    }
    bool above_several = observed_node_several_layouts(above);
    if (isolating && (several || above_several) && !layout_job_placed(self, node, obs, parent.value, above)) {
        *error = false;
        return false;
    }
    *out = (struct node_key_observed_node_ref_bool_triple){parent.value, above, above_several};
    return true;
}

// children.rs:948-991
bool layout_job_placed(struct layout_job *self, struct node_key node, const struct observed_node *obs,
                       struct node_key parent, const struct observed_node *above) {
    struct fragment_id_option layout_option = observed_node_accepted(obs);
    struct fragment_id_option list_option = observed_node_accepted(above);
    if (!layout_option.some || !list_option.some)
        return false;
    struct fragment_id layout = layout_option.value;
    struct fragment_id list = list_option.value;
    bool answers = false;
    EACH (e, observed_questions_iter(&obs->questions)) {
        if (e->kind == OBSERVED_ENTRY_BOX && e->box.first == CACHE_KIND_LAYOUT
            && fragment_id_equal(e->box.fourth, layout)) {
            answers = true;
            break;
        }
    }
    if (!answers)
        return false;
    struct size_option at = simple_tree_child_index(&self->tree, node);
    if (!at.some)
        return false;
    struct node_key_option node_parent = simple_tree_parent(&self->tree, node);
    if (!node_parent.some || !node_key_equal(node_parent.value, parent))
        return false;
    const struct fragment_id_node_key_list_pair *patched =
        layout_pages_pages_fragment_id_node_key_list_pair_get(&self->state.patched_live, node_key_slot(node));
    bool live = patched && fragment_id_equal(patched->first, layout);
    struct fragment *list_fragment = fragment_arena_get(&self->state.arena, list);
    // Hidden boxes before it are not in the list.
    size_t top = at.value < child_list_len(&list_fragment->children)
                     ? at.value
                     : child_list_len(&list_fragment->children);
    bool found = false;
    struct fragment_id slot = {};
    for (size_t i = top + 1, taken = 0; i > 0 && taken < SLOTS && !found; taken++) {
        i--;
        struct placed_child_option child = child_list_get(&list_fragment->children, i);
        if (child.some
            && node_key_equal(fragment_arena_get(&self->state.arena, child.value.fragment)->node, node)) {
            slot = child.value.fragment;
            found = true;
        }
    }
    if (!found)
        return false;
    // A text that kept its size is not in `patched_live`: it is placed where its last answer to the
    // same question was.
    if (fragment_id_equal(slot, layout) || live)
        return true;
    return simple_tree_has_measured_leaf(&self->tree, node)
           && space_id_equal(fragment_arena_get(&self->state.arena, slot)->key.first,
                             fragment_arena_get(&self->state.arena, layout)->key.first);
}

// children.rs:996-1012
void layout_job_leaves_containing_blocks(struct layout_job *self, struct node_key node) {
    struct node_key_option at = {true, node};
    while (at.some) {
        struct node_key key = at.value;
        at = simple_tree_parent(&self->tree, key);
        const struct style_box_style *style = simple_tree_style(&self->tree, key);
        bool last = style->contains_fixed && !node_key_equal(key, node);
        if ((!at.some || style_box_style_contains_positioned(style, STYLE_POSITION_ABSOLUTE))
            && layout_pages_pages_node_cache_observation(&self->state.caches, key)) {
            job_state_save_observed_for_txn(&self->state, key);
            observed_node_set_left(layout_pages_pages_node_cache_observation_mut(&self->state.caches, key));
        }
        if (last)
            break;
    }
}

// children.rs:1016-1024
void layout_job_forget_parent_run(struct layout_job *self, struct node_key node,
                                  struct node_key_option old_parent) {
    const struct observed_node *obs = layout_pages_pages_node_cache_observation(&self->state.caches, node);
    if (obs && node_key_option_equal(observed_node_parent(obs), old_parent)) {
        job_state_save_observed_for_txn(&self->state, node);
        struct observed_node *mut = layout_pages_pages_node_cache_observation_mut(&self->state.caches, node);
        observed_node_set_parent(mut, (struct node_key_option){});
        mut->parent_run = 0;
    }
}

// children.rs:1028-1038
void layout_job_changed_leaf_membership(struct layout_job *self, struct node_key child, bool added) {
    struct node_key_option up;
    while ((up = simple_tree_parent(&self->tree, child)).some) {
        struct node_key p = up.value;
        layout_job_child_changed(self, child);
        layout_job_touch_local_with_undo(self, p);
        txn_state_mark_dirty(&self->state.txn, p);
        if (simple_tree_deps(&self->tree, p).available_block != (uint32_t)added)
            break;
        child = p;
    }
}

// children.rs:1040-1050
void layout_job_child_changed(struct layout_job *self, struct node_key child) {
    if (bookmarks_is_empty(&self->state.bookmarks) || !simple_tree_own_contains(&self->tree, child))
        return;
    struct node_key_option parent = simple_tree_parent(&self->tree, child);
    if (!parent.some)
        return;
    struct bookmark *mark = bookmarks_get_mut(&self->state.bookmarks, parent.value);
    if (mark) {
        size_t i = simple_tree_child_index(&self->tree, child).value;
        bookmark_changed(mark, i, i + 1);
    }
}

// children.rs:1056-1063
struct job_work *job_state_abandoned(struct job_state *self) {
    struct job_work *work = TAKE(&self->current);
    if (!work)
        return nullptr;
    if (work->resuming.at) {
        struct node_key node = LAST(work->stack)->node;
        bookmarks_remove(&self->bookmarks, &self->arena, node);
    }
    return work;
}
