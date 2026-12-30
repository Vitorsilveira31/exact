// layout/api/src/incremental/children.rs
#include "../layout.h"

static bool children_only_fixed_padding(const struct style_box_style *old,
                                        const struct style_box_style *next);
static const struct children_scroll_rows *job_state_rows_at(struct job_state *self, struct layout_tree *tree,
                                                            const struct bookmark *mark, struct node_key node,
                                                            const struct constraint_space *next);

// The fragment with `id`. The arena holds every fragment a live id names.
static const struct fragment *arena_fragment(const struct fragment_arena *arena, struct fragment_id id) {
    const struct fragment_u32_pair *pair =
        layout_pages_pages_fragment_u32_pair_get(&arena->store->fragments, fragment_id_slot(id));
    if (!pair)
        UNREACHABLE("unknown fragment");
    return &pair->first;
}

// children.rs:61-63
const struct bookmark *layout_pages_pages_bookmark_box_marks_get(struct layout_pages_pages_bookmark_box *self,
                                                                 struct node_key node) {
    return layout_pages_pages_bookmark_box_find(self, node_key_slot(node));
}

// children.rs:64-66
struct bookmark *layout_pages_pages_bookmark_box_marks_get_mut(struct layout_pages_pages_bookmark_box *self,
                                                               struct node_key node) {
    return layout_pages_pages_bookmark_box_find_mut(self, node_key_slot(node));
}

// children.rs:67-72
struct bookmark_option layout_pages_pages_bookmark_box_marks_insert(
    struct layout_pages_pages_bookmark_box *self, struct node_key node, struct bookmark mark) {
    struct bookmark *old = layout_pages_pages_bookmark_box_find_mut(self, node_key_slot(node));
    if (old)
        return (struct bookmark_option){true, REPLACE(old, mark)};
    struct bookmark *prior = layout_pages_pages_bookmark_box_own_insert(self, node_key_slot(node), BOX(mark));
    if (!prior)
        return (struct bookmark_option){};
    return (struct bookmark_option){true, *prior};
}

// children.rs:73-77
void layout_pages_pages_bookmark_box_overlay(struct layout_pages_pages_bookmark_box *self,
                                             struct node_key node, size_t child) {
    struct bookmark *mark = layout_pages_pages_bookmark_box_find_mut(self, node_key_slot(node));
    if (mark)
        size_set_add(&mark->overlays, child);
}

// children.rs:78-80
struct bookmark_option layout_pages_pages_bookmark_box_marks_remove(
    struct layout_pages_pages_bookmark_box *self, struct node_key node) {
    struct bookmark *mark = layout_pages_pages_bookmark_box_own_remove(self, node_key_slot(node));
    if (!mark)
        return (struct bookmark_option){};
    return (struct bookmark_option){true, *mark};
}

// children.rs:81-90
// The table's bookmarks and overlays are only freed, which the arena does with no effect a caller sees.
void layout_pages_pages_bookmark_box_retire(struct layout_pages_pages_bookmark_box *self,
                                            const struct fragment_arena *arena) {
    (void)self;
    (void)arena;
}

// children.rs:91-93
bool layout_pages_pages_bookmark_box_marks_is_empty(struct layout_pages_pages_bookmark_box *self) {
    return layout_pages_pages_bookmark_box_own_is_empty(self);
}

// children.rs:97-99
const struct bookmark *bookmarks_get(const struct bookmarks *self, struct node_key node) {
    if (!self->value)
        return nullptr;
    return self->value->get(self->value->self, node);
}

// children.rs:100-102
struct bookmark *bookmarks_get_mut(struct bookmarks *self, struct node_key node) {
    if (!self->value)
        return nullptr;
    return self->value->get_mut(self->value->self, node);
}

// children.rs:104-121
void bookmarks_keep(struct bookmarks *self, const struct fragment_arena *arena, struct node_key node,
                    struct fragment_id fragment, uint64_t serial,
                    struct scroll_content_baselines_pair *rows) {
    struct bookmark mark = bookmark_new(fragment, serial);
    if (rows)
        mark.scroll = BOX((struct children_scroll_rows){rows->first, rows->second,
                                                        arena_fragment(arena, fragment)->key.second});
    bookmarks_insert(self, arena, node, mark);
}

// children.rs:122-131
void bookmarks_insert(struct bookmarks *self, const struct fragment_arena *arena, struct node_key node,
                      struct bookmark mark) {
    if (!self->value) {
        struct layout_pages_pages_bookmark_box *table = BOX(layout_pages_pages_bookmark_box_default());
        self->value = BOX(layout_pages_pages_bookmark_box_as_children_marks(table));
    }
    // The overlays of a replaced bookmark are only freed by the arena, so nothing is done with them here.
    self->value->insert(self->value->self, node, mark);
    (void)arena;
}

// children.rs:133-137
void bookmarks_overlay(struct bookmarks *self, struct node_key node, size_t child) {
    if (self->value)
        self->value->overlay(self->value->self, node, child);
}

// children.rs:140-157
void bookmarks_restyle(struct bookmarks *self, const struct fragment_arena *arena, struct simple_tree *tree,
                       struct node_key key, const struct style_box_style *next) {
    struct bookmark *mark = bookmarks_get_mut(self, key);
    if (!mark)
        return;
    if (mark->scroll && epoch_equal(mark->scroll->epoch, simple_tree_epoch(tree, key))
        && children_only_fixed_padding(simple_tree_style(tree, key), next)) {
        mark->scroll->epoch = tree->turn;
        return;
    }
    bookmarks_remove(self, arena, key);
}

// children.rs:158-165
void bookmarks_remove(struct bookmarks *self, const struct fragment_arena *arena, struct node_key node) {
    (void)arena;
    if (!self->value)
        return;
    struct bookmark_option mark = self->value->remove(self->value->self, node);
    if (!mark.some)
        return;
    if (bookmarks_is_empty(self))
        self->value = nullptr;
}

// children.rs:166-170
void bookmarks_clear(struct bookmarks *self, const struct fragment_arena *arena) {
    struct children_marks *table = self->value;
    self->value = nullptr;
    if (table)
        table->retire(table->self, arena);
}

// children.rs:171-173
bool bookmarks_is_empty(const struct bookmarks *self) {
    return !self->value || self->value->is_empty(self->value->self);
}

// children.rs:176-186
static bool children_only_fixed_padding(const struct style_box_style *old,
                                        const struct style_box_style *next) {
    for (size_t edge = 0; edge < 4; edge++) {
        if ((edge == 1 || edge == 3) && length_value_equal(old->padding.at[edge], next->padding.at[edge]))
            continue;
        if (!length_value_is_nonneg_finite_px(old->padding.at[edge])
            || !length_value_is_nonneg_finite_px(next->padding.at[edge]))
            return false;
    }
    return style_box_style_eq_ignoring(old, next, false, true);
}

// children.rs:189-198
struct bookmark bookmark_new(struct fragment_id fragment, uint64_t serial) {
    return (struct bookmark){
        .fragment = fragment, .serial = serial, .first = SIZE_MAX, .end = 0, .scroll = nullptr};
}

// children.rs:199-202
void bookmark_changed(struct bookmark *self, size_t first, size_t end) {
    self->first = first < self->first ? first : self->first;
    self->end = end > self->end ? end : self->end;
}

// children.rs:205-207
struct size_size_pair bookmark_dirty_range(const struct bookmark *self) {
    return (struct size_size_pair){self->first, self->end};
}

// children.rs:229-232
void completed_children_keep(struct completed_children self) {
    bookmarks_keep(self.bookmarks, self.arena, self.node, self.fragment, self.serial, nullptr);
}

// children.rs:236-240
void completed_children_keep_scroll(struct completed_children self, struct scroll_content content,
                                    struct baselines baselines) {
    bookmarks_keep(self.bookmarks, self.arena, self.node, self.fragment, self.serial,
                   BOX((struct scroll_content_baselines_pair){content, baselines}));
}

// children.rs:244-259
void active_frame_finished_children(const struct active_frame *self, struct bookmarks *bookmarks,
                                    const struct fragment_arena *arena, struct fragment_id fragment) {
    if (self->run_serial != 0)
        self->solver->finished_children(
            self->solver->self,
            (struct completed_children){arena, bookmarks, self->node, fragment, self->run_serial});
}

// children.rs:269-284
struct fragment_id_option step_context_previous_child(const struct step_context *self,
                                                      struct node_key child) {
    if (!self->prior.some)
        return (struct fragment_id_option){};
    const struct child_answers *prior = &self->prior.value;
    const struct observed_node *obs = layout_pages_pages_node_cache_observation(prior->caches, child);
    if (!obs)
        return (struct fragment_id_option){};
    struct node_key_option parent = observed_node_parent(obs);
    if (!parent.some || !node_key_equal(parent.value, self->node) || obs->parent_run != prior->serial
        || observe_held_below(obs->held) || obs->missed != MISSED_NOTHING || obs->standing != 0
        || observed_node_several_layouts(obs))
        return (struct fragment_id_option){};
    struct fragment_id_option id = observed_node_accepted(obs);
    if (!id.some)
        return (struct fragment_id_option){};
    const struct fragment *f = arena_fragment(self->arena, id.value);
    if (!epoch_equal(f->key.second, self->tree->epoch(self->tree->self, child)))
        return (struct fragment_id_option){};
    return id;
}

// children.rs:301-341
// The rows that `mark` saved, where they answer the question `next` too.
static const struct children_scroll_rows *job_state_rows_at(struct job_state *self, struct layout_tree *tree,
                                                            const struct bookmark *mark, struct node_key node,
                                                            const struct constraint_space *next) {
    const struct children_scroll_rows *rows = mark->scroll;
    if (!rows)
        return nullptr;
    const struct observed_node *obs = layout_pages_pages_node_cache_observation(&self->caches, node);
    if (!obs)
        return nullptr;
    // A parent may keep its placement while this port publishes new rows.
    // The replacement can supply the next move only if it owns this bookmark.
    const struct fragment_id_node_key_list_pair *replacement =
        layout_pages_pages_fragment_id_node_key_list_pair_get(&self->patched_live, node_key_slot(node));
    struct fragment_id_option accepted = observed_node_accepted(obs);
    if (!accepted.some || !fragment_id_equal(accepted.value, mark->fragment)
        || obs->run_serial != mark->serial || observe_held_below(obs->held)
        || (replacement && !fragment_id_equal(replacement->first, mark->fragment)) || mark->first != SIZE_MAX
        || mark->overlays.count)
        return nullptr;
    if (!next->fixed.at[1].some || !next->fixed.at[1].value.second.value)
        return nullptr;
    const struct fragment *f = arena_fragment(&self->arena, mark->fragment);
    struct constraint_space prior = fragment_arena_space(&self->arena, f->key.first);
    prior.fixed.at[1] = next->fixed.at[1];
    prior.percent_basis.at[1] = next->percent_basis.at[1];
    if (prior.available.at[1].kind == AVAILABLE_DEFINITE && next->available.at[1].kind == AVAILABLE_DEFINITE)
        prior.available.at[1] = next->available.at[1];
    bool stand = epoch_equal(rows->epoch, tree->epoch(tree->self, node)) && !f->provisional.some
                 && child_list_len(&f->children) == tree->children(tree->self, node).count
                 && constraint_space_equal(&prior, next);
    return stand ? rows : nullptr;
}

// children.rs:345-356
bool job_state_keeps_rows(struct job_state *self, struct layout_tree *tree,
                          struct node_key_node_info_ref_pair arg2, const struct constraint_space *space) {
    const struct bookmark *mark = bookmarks_get(&self->bookmarks, arg2.first);
    if (!mark)
        return false;
    struct constraint_space next =
        constraint_space_normalize_for(space, arg2.second->deps, arg2.second->hints);
    return job_state_rows_at(self, tree, mark, arg2.first, &next) != nullptr;
}

// children.rs:359-370
bool job_state_asks_for_rows(struct job_state *self, struct node_key node, const struct question_kind *kind) {
    const struct bookmark *mark = bookmarks_get(&self->bookmarks, node);
    if (!mark || kind->kind != QUESTION_KIND_LAYOUT)
        return false;
    const struct constraint_space *next = &kind->layout;
    if (!mark->scroll || !fragment_arena_contains(&self->arena, mark->fragment))
        return false;
    const struct fragment *f = arena_fragment(&self->arena, mark->fragment);
    struct constraint_space last = fragment_arena_space(&self->arena, f->key.first);
    return layout_unit_definite_pair_option_equal(last.fixed.at[0], next->fixed.at[0])
           && available_equal(last.available.at[0], next->available.at[0]);
}

// children.rs:376-409
struct child_list_baselines_scroll_content_triple_option saved_children_resized_scroll(const struct saved_children *self) {
    const struct fragment_arena *arena = &self->state->arena;
    struct constraint_space next = fragment_arena_space(arena, self->space);
    const struct children_scroll_rows *rows =
        job_state_rows_at(self->state, self->tree, self->mark, self->node, &next);
    if (!rows)
        return (struct child_list_baselines_scroll_content_triple_option){};
    struct scroll_content content = rows->content;
    struct baselines baselines = rows->baselines;
    struct epoch epoch = rows->epoch;
    const struct fragment *f = arena_fragment(arena, self->mark->fragment);
    struct child_list children = child_list_clone(&f->children);
    struct layout_sides padding = f->padding;
    bool changed = !epoch_equal(f->key.second, epoch);
    if (changed) {
        const struct style_box_style *style = self->tree->style(self->tree->self, self->node);
        struct layout_unit_x4 edges;
        enum unit_diagnostic error;
        if (!resolve_nonneg_edges(&style->padding, next.percent_basis.at[0],
                                  self->tree->calc_table(self->tree->self), &edges, &error))
            return (struct child_list_baselines_scroll_content_triple_option){};
        struct layout_unit top = edges.at[0], right = edges.at[1], bottom = edges.at[2], left = edges.at[3];
        // Compare resolved deltas, since adding the two sides can saturate.
        // Each row stays inside the content width. Its trailing flow edge
        // includes the opposite padding, so its horizontal range is unchanged.
        struct layout_unit dx = layout_unit_sub_sub(left, padding.left);
        if (!layout_unit_equal(dx, layout_unit_sub_sub(padding.right, right)))
            return (struct child_list_baselines_scroll_content_triple_option){};
        struct layout_unit dy = layout_unit_sub_sub(top, padding.top);
        if (!scroll_content_adjust_vertical_padding(&content, dy,
                                                    layout_unit_sub_sub(bottom, padding.bottom)))
            return (struct child_list_baselines_scroll_content_triple_option){};
        child_list_shift_from(&children, arena, 0, (struct layout_point){dx, dy});
        if (baselines.first.some)
            baselines.first.value = layout_unit_add_add(baselines.first.value, dy);
        if (baselines.last.some)
            baselines.last.value = layout_unit_add_add(baselines.last.value, dy);
    }
    return (struct child_list_baselines_scroll_content_triple_option){true, {children, baselines, content}};
}
