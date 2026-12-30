// layout/api/src/incremental/revalidate.rs
#include "../layout.h"

// observe.rs:246-250, 526; the closure `asked` of was_kept_at_its_height.
// The record can hold questions of earlier runs. The one that gave the accepted layout
// tells the height that it was made for.
static bool asked_at_height(const struct layout_job *self, const struct observed_node *obs) {
    struct fragment_id_option accepted = observed_node_accepted(obs);
    struct observed_entry_list entries = observed_questions_iter(&obs->questions);
    EACH (q, entries) {
        if (q->kind != OBSERVED_ENTRY_BOX || !accepted.some
            || !fragment_id_equal(accepted.value, q->box.fourth))
            continue;
        struct constraint_space_option space = observed_entry_space(q, &self->state.arena);
        if (space.some && space.value.fixed.at[1].some && space.value.fixed.at[1].value.second.value)
            return true;
    }
    return false;
}

// The closure `any` of height_follows: some question of the record fixes the height of its box.
static bool asks_fixed_height(const struct layout_job *self, const struct observed_node *obs) {
    struct observed_entry_list entries = observed_questions_iter(&obs->questions);
    EACH (q, entries) {
        struct constraint_space_option space = observed_entry_space(q, &self->state.arena);
        if (space.some && space.value.fixed.at[1].some)
            return true;
    }
    return false;
}

// revalidate.rs:12-27
bool layout_job_txn_revalidate_roots(struct layout_job *self,
                                     struct node_key_constraint_space_solver_triple_list roots,
                                     struct layout_checkpoints *slices, struct revalidation_result *out,
                                     struct layout_refusal *error) {
    self->state.placed.count = 0;
    self->state.txn.validating = true;
    bool ok = layout_job_validate(self, roots, slices, out, error);
    self->state.txn.validating = false;
    return ok;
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

// revalidate.rs:30-47
void layout_job_queue_above(struct layout_job *self, struct size_node_key_pair __arg1, struct node_key above,
                            struct size_node_key_pair_list *heap, struct layout_checkpoints *slices) {
    size_t depth = __arg1.first;
    struct node_key node = __arg1.second;
    layout_job_child_changed(self, node);
    layout_job_touch_local_with_undo(self, above);
    if (node_marks_insert(&self->state.txn.scratch_queued, above)) {
        struct node_key_option parent = simple_tree_parent(&self->tree, node);
        size_t depth_above = parent.some && node_key_equal(parent.value, above)
                                 ? depth - 1
                                 : layout_job_depth_of(self, above, slices);
        heap_push(heap, (struct size_node_key_pair){depth_above, above});
    }
}

// revalidate.rs:52-101
bool layout_job_was_kept_at_its_height(struct layout_job *self, struct node_key node) {
    // A turn of new texts alone leaves what stands. Without the hint nothing in a box follows
    // its height.
    while (self->state.txn.other_dirty
           && simple_tree_hints(&self->tree, node).intrinsic_depends_on_block != 0) {
        struct node_key_option parent_option = simple_tree_parent(&self->tree, node);
        if (!parent_option.some)
            return false;
        struct node_key parent = parent_option.value;
        const struct style_box_style *style = simple_tree_style(&self->tree, node);
        const struct style_box_style *above = simple_tree_style(&self->tree, parent);
        // A parent that cannot give a box a height has kept no layout at one: a block, and a
        // row that does not stretch the box.
        enum solver child = style_display_child_solver(above->display);
        bool gives = true;
        if (child == SOLVER_BLOCK)
            gives = false;
        else if (child == SOLVER_FLEX && !style_flex_direction_is_column(above->flex_direction)
                 && !types_writing_mode_is_vertical(above->writing.mode))
            gives = style_box_style_cross_alignment(style, above, 1).second
                    || length_value_is_percentage(style->size.at[1]);
        const struct observed_node *obs =
            layout_pages_pages_node_cache_observation(&self->state.caches, node);
        struct layout_tree view = simple_tree_as_layout_tree(&self->tree);
        if (gives && obs && !asked_at_height(self, obs)
            && !natural_stands_at_content_height(&view, &self->state.arena, node))
            return true;
        // Asked its width without the height it was given, it would be asked again at that one.
        if (child != SOLVER_BLOCK && obs && asked_at_height(self, obs)
            && observed_questions_widths_without_height(&obs->questions)
            && !natural_keeps_content_width(&view, &self->state.arena, node))
            return true;
        // From above, no search looks into a box that is out of the flow.
        if (!natural_in_flow(style))
            return false;
        node = parent;
    }
    return false;
}

// revalidate.rs:107-125
bool layout_job_height_follows(struct layout_job *self, struct node_key node, struct node_key above) {
    const struct style_box_style *style = simple_tree_style(&self->tree, above);
    uint32_t children = simple_tree_children(&self->tree, above).count;
    bool short_ = children < 8 || !simple_tree_has_measured_leaf(&self->tree, node);
    if (!(style->display == STYLE_DISPLAY_BLOCK
          || (style->display == STYLE_DISPLAY_FLEX
              && (children == 1 || (style_flex_direction_is_column(style->flex_direction) && short_)))))
        return false;
    if (!natural_in_flow(simple_tree_style(&self->tree, node)))
        return false;
    if (style->size.at[1].kind != LENGTH_VALUE_AUTO)
        return false;
    if (!(style->min_size.at[1].kind == LENGTH_VALUE_AUTO
          || (style->min_size.at[1].kind == LENGTH_VALUE_PX && style->min_size.at[1].px == 0.0f)))
        return false;
    if (style->max_size.at[1].kind != LENGTH_VALUE_AUTO)
        return false;
    const struct observed_node *obs = layout_pages_pages_node_cache_observation(&self->state.caches, above);
    return obs && !asks_fixed_height(self, obs);
}
