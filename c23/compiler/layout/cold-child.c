// layout/api/src/cold_child.rs
#include "layout.h"

static struct bool_x2 cold_child_has_tracks(const struct style_box_style *s);
static struct scroll_geometry *cold_child_scrollport_alone(const struct style_box_style *style,
                                                           struct layout_size size);
static struct u64_option cold_context_kept_run(struct cold_context *self, const struct step_context *ctx,
                                               struct node_key_node_info_ref_pair arg2,
                                               const struct constraint_space *space,
                                               size_t (*children)(void *context), void *context);
static bool cold_context_reuse_at(struct cold_context *self, const struct fragment_arena *arena,
                                  struct fragment_id_size_pair arg2, struct node_key_node_info_ref_pair child,
                                  const struct constraint_space *space, struct fragment_id *out,
                                  struct fragment_id_option *error);
static bool cold_context_find_child(struct cold_context *self, const struct step_context *ctx,
                                    struct fragment_id_size_pair_option slot,
                                    struct node_key_node_info_ref_pair child,
                                    const struct constraint_space *space, struct fragment_id_bool_pair *out,
                                    struct fragment_id_option *error);

// cold_child.rs:20-30
struct child_summary child_summary_new(const struct fragment *f, const struct style_box_style *style) {
    return (struct child_summary){
        .size = f->size,
        .overflow = fragment_overflow_for_parent(f, style),
        .baselines = f->baselines,
        .self_collapsing = f->self_collapsing,
        .end_margin_strut = f->end_margin_strut,
        .bfc_block_offset = f->bfc_block_offset,
        .proof = f->proof,
    };
}

// cold_child.rs:35-41
struct layout_rect cold_child_border_box(struct layout_size size) {
    return (struct layout_rect){.width = size.width, .height = size.height};
}

// cold_child.rs:45-52
bool cold_child_rect_fits_in_box(struct layout_rect ov, struct layout_point off, struct layout_size size) {
    int64_t x = (int64_t)off.x.value + ov.x.value;
    int64_t y = (int64_t)off.y.value + ov.y.value;
    return x >= 0 && y >= 0 && x + ov.width.value <= size.width.value
           && y + ov.height.value <= size.height.value;
}

struct changed_children {
    struct cold_context *self;
    struct layout_tree *tree;
    struct node_key_list kids;
    bool (*changed)(void *context, size_t);
    void *context;
};

static bool changed_child_read(void *context, size_t i, struct fragment_id id, const struct fragment *child,
                               struct epoch laid_out) {
    struct changed_children *c = context;
    struct node_key node = c->kids.at[i];
    if (!node_key_equal(child->node, node) || child->provisional.some)
        return false;
    // `stands`, with the cheaper questions first.
    if (!epoch_equal(child->key.second, c->tree->epoch(c->tree->self, node))
        || epoch_compare(c->tree->style_epoch(c->tree->self, node), laid_out) > 0
        || cold_context_outdated(c->self, node, id)) {
        if (!c->changed(c->context, i))
            return false;
    }
    return true;
}

// cold_child.rs:58-81
bool cold_context_each_changed_child(struct cold_context *self, const struct step_context *ctx,
                                     struct fragment_id parent, struct node_key_list kids,
                                     bool (*changed)(void *context, size_t), void *context) {
    struct changed_children c = {self, ctx->tree, kids, changed, context};
    return fragment_arena_with_children(ctx->arena, parent, kids, changed_child_read, &c);
}

// cold_child.rs:84-91
static struct bool_x2 cold_child_has_tracks(const struct style_box_style *s) {
    bool grid = s->display == STYLE_DISPLAY_GRID || s->display == STYLE_DISPLAY_GRID_LANES;
    const struct grid_auto_repeat_option_x2 *repeats = &s->grid_container.auto_repeat;
    return (struct bool_x2){{
        grid && (s->grid.columns.count > 0 || repeats->at[0].some),
        grid && (s->grid.rows.count > 0 || repeats->at[1].some),
    }};
}

// cold_child.rs:96-99
struct bool_x2 cold_child_sized_by_tracks(const struct style_box_style *s) {
    struct bool_x2 tracks = cold_child_has_tracks(s);
    return (struct bool_x2){{tracks.at[0], tracks.at[1] && s->display == STYLE_DISPLAY_GRID}};
}

// cold_child.rs:103-105
bool cold_child_childless_needs_tracks(const struct style_box_style *s) {
    struct bool_x2 tracks = cold_child_has_tracks(s);
    return cold_child_sized_by_tracks(s).at[1]
           || (style_box_style_is_scroll_container(s) && (tracks.at[0] || tracks.at[1]));
}

// cold_child.rs:111-121
struct child_summary_option fragment_arena_read_child(const struct fragment_arena *self,
                                                      struct fragment_id id,
                                                      const struct style_box_style *style) {
    const struct fragment *f = fragment_arena_get(self, id);
    bool contained = out_of_flows_deref(&f->out_of_flow).count == 0 && !f->exclusions_out.some;
    struct child_summary child = child_summary_new(f, style);
    if (!contained) {
        fragment_arena_release(self, id);
        return (struct child_summary_option){};
    }
    return (struct child_summary_option){true, child};
}

// cold_child.rs:125-136
bool fragment_arena_holds_overflow(const struct fragment_arena *self, struct layout_tree *tree,
                                   const struct child_list *list, struct layout_unit height) {
    struct placed_child_list children = child_list_iter(list);
    EACH (c, children) {
        const struct fragment *f = fragment_arena_get(self, c->fragment);
        struct layout_rect overflow = fragment_overflow_for_parent(f, tree->style(tree->self, f->node));
        int64_t above = (int64_t)c->offset.y.value + overflow.y.value;
        if (!(above >= 0 && above + overflow.height.value <= height.value))
            return false;
    }
    return true;
}

// cold_child.rs:141-153
struct fragment_id fragment_arena_insert_box(const struct fragment_arena *self,
                                             struct space_id_epoch_pair_option key,
                                             const struct constraint_space *space,
                                             const struct node_info *info, struct fragment fragment) {
    if (key.some) {
        fragment.key = key.value;
        return fragment_arena_insert(self, fragment);
    }
    return fragment_arena_insert_in_space(self, space, info->deps, info->hints, info->epoch, fragment);
}

// cold_child.rs:159-189
struct fragment_id fragment_arena_insert_childless(
    const struct fragment_arena *self, struct node_key_node_info_ref_pair arg1,
    const struct constraint_space *space, struct layout_size size, struct layout_sides padding,
    struct baselines baselines, struct layout_unit_option bfc_block_offset, enum height_proof proof) {
    const struct node_info *info = arg1.second;
    const struct style_box_style *style = info->style;
    struct scroll_geometry *scroll =
        style_box_style_is_scroll_container(style) ? cold_child_scrollport_alone(style, size) : nullptr;
    return fragment_arena_insert_leaf_in_space(self, space, info->deps, info->hints, info->epoch, arg1.first,
                                               size, scroll, padding, style->border, baselines,
                                               bfc_block_offset, proof);
}

// cold_child.rs:196-198
// The scroll geometry of a box whose scrollport is its whole content. Out of line, so the layout
// of the many boxes that do not scroll reads less code.
static struct scroll_geometry *cold_child_scrollport_alone(const struct style_box_style *style,
                                                           struct layout_size size) {
    return scroll_content_finish(scroll_content_default(), style, size, (struct bool_x2){});
}

// cold_child.rs:204-225
struct cold_obs cold_obs_layout(struct node_key_solver_u64_triple arg0,
                                struct node_key_solver_u64_triple arg1, struct fragment_id fragment) {
    return (struct cold_obs){
        .parent = arg0.first,
        .parent_solver = arg0.second,
        .parent_run = arg0.third,
        .child = arg1.first,
        .child_solver = arg1.second,
        .child_run = {arg1.third != 0, arg1.third},
        .fragment = fragment,
    };
}

// cold_child.rs:234-252
struct u64_bool_pair cold_context_start_run(struct cold_context *self, const struct step_context *ctx,
                                            struct node_key_node_info_ref_pair node,
                                            const struct constraint_space *space,
                                            size_t (*children)(void *context), void *context) {
    if (!cold_context_recording_obs(self))
        return (struct u64_bool_pair){0, false};
    if (cold_context_records_anew(self))
        return (struct u64_bool_pair){cold_context_alloc_serial(self), false};
    struct u64_option kept = cold_context_kept_run(self, ctx, node, space, children, context);
    if (kept.some)
        return (struct u64_bool_pair){kept.value, true};
    return (struct u64_bool_pair){cold_context_alloc_serial(self), false};
}

// cold_child.rs:254-270
static struct u64_option cold_context_kept_run(struct cold_context *self, const struct step_context *ctx,
                                               struct node_key_node_info_ref_pair arg2,
                                               const struct constraint_space *space,
                                               size_t (*children)(void *context), void *context) {
    if (!self->prev.some)
        return (struct u64_option){};
    const struct fragment *f = fragment_arena_get(ctx->arena, self->prev.value);
    struct constraint_space kept = fragment_arena_space(ctx->arena, f->key.first);
    bool same = node_key_equal(f->node, arg2.first)
                && (epoch_equal(f->key.second, arg2.second->epoch)
                    || child_list_len(&f->children) == children(context))
                && out_of_flows_deref(&f->out_of_flow).count == 0
                && estimate_revision_option_equal(f->provisional, ctx->provisional)
                && constraint_space_answers(&kept, space, arg2.second);
    if (!same)
        return (struct u64_option){};
    return cold_context_prev_serial(self, arg2.first);
}

// cold_child.rs:276-288
bool cold_context_reuse_child(struct cold_context *self, const struct step_context *ctx,
                              struct fragment_id_size_pair_option slot,
                              struct node_key_node_info_ref_pair child, const struct constraint_space *space,
                              struct fragment_id_bool_pair *out, struct fragment_id_option *error) {
    // A first layout has neither, and asks this of every box.
    if (!slot.some && !cold_context_has_caches(self)) {
        *error = (struct fragment_id_option){};
        return false;
    }
    return cold_context_find_child(self, ctx, slot, child, space, out, error);
}

// cold_child.rs:293-303
struct fragment_id_option cold_context_reuse_slot(struct cold_context *self,
                                                  const struct fragment_arena *arena,
                                                  struct fragment_id_size_pair_option slot,
                                                  struct node_key_node_info_ref_pair child,
                                                  const struct constraint_space *space) {
    if (!slot.some)
        return (struct fragment_id_option){};
    struct fragment_id id;
    struct fragment_id_option error = {};
    if (!cold_context_reuse_at(self, arena, slot.value, child, space, &id, &error))
        return (struct fragment_id_option){};
    return (struct fragment_id_option){true, id};
}

// cold_child.rs:306-319
static bool cold_context_reuse_at(struct cold_context *self, const struct fragment_arena *arena,
                                  struct fragment_id_size_pair arg2, struct node_key_node_info_ref_pair child,
                                  const struct constraint_space *space, struct fragment_id *out,
                                  struct fragment_id_option *error) {
    struct fragment_id id;
    if (!fragment_arena_reuse_child_at(arena, arg2.first, arg2.second, child, space, &id, error))
        return false;
    if (cold_context_outdated(self, child.first, id)) {
        fragment_arena_release(arena, id);
        *error = (struct fragment_id_option){true, id};
        return false;
    }
    *out = id;
    return true;
}

// cold_child.rs:321-333
static bool cold_context_find_child(struct cold_context *self, const struct step_context *ctx,
                                    struct fragment_id_size_pair_option slot,
                                    struct node_key_node_info_ref_pair child,
                                    const struct constraint_space *space, struct fragment_id_bool_pair *out,
                                    struct fragment_id_option *error) {
    struct fragment_id id;
    struct fragment_id_option earlier = {};
    if (slot.some && cold_context_reuse_at(self, ctx->arena, slot.value, child, space, &id, &earlier)) {
        *out = (struct fragment_id_bool_pair){id, true};
        return true;
    }
    struct fragment_id_option cached = cold_context_lookup_cached(self, ctx, child, space);
    if (!cached.some) {
        *error = earlier;
        return false;
    }
    *out = (struct fragment_id_bool_pair){cached.value, false};
    return true;
}

// cold_child.rs:338-353
struct fragment_id_u64_pair_option cold_context_ask_child(
    struct cold_context *self, const struct step_context *ctx, struct node_key_node_info_ref_pair arg2,
    struct constraint_space space, struct fragment_id_option prev, uint8_t used, struct job_budget *budget) {
    enum solver solver = style_display_child_solver(arg2.second->style->display);
    struct question_kind question = {.kind = QUESTION_KIND_LAYOUT, .layout = space};
    struct step_context child_ctx = step_context_cold_child(ctx, arg2.first);
    struct frame_answer_layout_refusal_result_option answer =
        cold_context_try_answer(self, solver, &question, &child_ctx, prev, used, budget);
    if (!answer.some)
        return (struct fragment_id_u64_pair_option){};
    if (answer.value.ok && answer.value.value.kind == FRAME_ANSWER_LAYOUT)
        return (struct fragment_id_u64_pair_option){
            true, {answer.value.value.layout, cold_context_last_serial(self)}};
    return (struct fragment_id_u64_pair_option){};
}

// cold_child.rs:359-378
struct fragment_id_u64_bool_triple_option cold_context_layout_child(
    struct cold_context *self, const struct step_context *ctx, struct node_key_node_info_ref_pair child,
    struct constraint_space space, struct fragment_id_size_pair_option slot, struct fragment_id_option prev,
    struct job_budget *budget) {
    struct fragment_id_bool_pair found;
    struct fragment_id_option earlier = {};
    if (cold_context_reuse_child(self, ctx, slot, child, &space, &found, &earlier)) {
        self->answers_taken += (uint32_t)(!found.second || self->prev_holds_taken);
        return (struct fragment_id_u64_bool_triple_option){true, {found.first, 0, found.second}};
    }
    struct fragment_id_option from = prev.some ? prev : earlier;
    struct fragment_id_u64_pair_option solved =
        cold_context_ask_child(self, ctx, child, space, from, 0, budget);
    struct fragment_id_u64_pair_option answer =
        cold_context_or_general(self, child, &space, solved, 0, budget);
    if (!answer.some)
        return (struct fragment_id_u64_bool_triple_option){};
    return (struct fragment_id_u64_bool_triple_option){true,
                                                       {answer.value.first, answer.value.second, false}};
}

// cold_child.rs:385-409
struct fragment_id_u64_bool_triple_option cold_context_layout_child_again(
    struct cold_context *self, const struct step_context *ctx, struct node_key_node_info_ref_pair child,
    struct constraint_space space, struct fragment_id_size_pair_option slot,
    struct fragment_id_bool_pair arg5, struct job_budget *budget) {
    struct fragment_id first = arg5.first;
    bool taken = arg5.second;
    if (cold_context_recording_obs(self) || cold_context_answers_generally(self))
        cold_context_keep_layout(self, child.first, style_display_child_solver(child.second->style->display),
                                 first);
    // The layout in `slot` can be an earlier turn's.
    struct fragment_id_bool_pair found;
    struct fragment_id_option earlier = {};
    if (cold_context_reuse_child(self, ctx, slot, child, &space, &found, &earlier)) {
        self->answers_taken += (uint32_t)(!found.second || self->prev_holds_taken);
        return (struct fragment_id_u64_bool_triple_option){true, {found.first, 0, found.second}};
    }
    bool outer_holds_taken = self->prev_holds_taken;
    bool outer_of_this_run = self->prev_of_this_run;
    self->prev_holds_taken = taken;
    self->prev_of_this_run = true;
    struct fragment_id_u64_pair_option solved =
        cold_context_ask_child(self, ctx, child, space, (struct fragment_id_option){true, first}, 0, budget);
    struct fragment_id_u64_pair_option answer =
        cold_context_or_general(self, child, &space, solved, 0, budget);
    self->prev_holds_taken = outer_holds_taken;
    self->prev_of_this_run = outer_of_this_run;
    if (!answer.some)
        return (struct fragment_id_u64_bool_triple_option){};
    return (struct fragment_id_u64_bool_triple_option){true,
                                                       {answer.value.first, answer.value.second, false}};
}

// cold_child.rs:416-429
struct step_context step_context_cold_child(const struct step_context *self, struct node_key node) {
    return (struct step_context){
        .tree = self->tree,
        .arena = self->arena,
        .node = node,
        .provisional = self->provisional,
    };
}

// cold_child.rs:434-447
struct layout_unit cold_child_leaf_baseline(struct layout_tree *tree, struct node_key node,
                                            struct layout_unit height, struct layout_unit top,
                                            struct layout_unit line) {
    line = layout_unit_add_add(line, top);
    if (layout_unit_compare(line, height) > 0
        && style_box_style_is_scroll_container(tree->style(tree->self, node)))
        return height;
    return line;
}
