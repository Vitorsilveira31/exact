// layout/flex/src/simple_inline/support.rs
#include "../layout-flex.h"

static bool support_stands_in_an_edit(const struct simple_item *it, const struct step_context *ctx,
                                      struct cold_context *cold);
static bool support_read_stands(const struct simple_item *it, size_t axis, const struct container_metrics *m,
                                const struct step_context *ctx, struct cold_context *cold);
static bool support_keeps_content_height(const struct container_metrics *m, const struct step_context *ctx,
                                         struct cold_context *cold);
static bool support_nested_child_unsolvable(struct layout_tree *tree, size_t a,
                                            const struct style_box_style *cs, struct node_key_list kids);
static bool support_child_is_simple(struct layout_tree *tree, const struct style_box_style *parent, size_t a,
                                    struct node_key ch, const struct node_info *cinfo, uint8_t allowed);

// support.rs:578-584
struct layout_flex_support_prebuilt_guard layout_flex_support_prebuilt_guard_new(
    const struct fragment_arena *arena, struct fragment_id_option_list *ids) {
    return (struct layout_flex_support_prebuilt_guard){arena, ids, 0};
}

// support.rs:586-592
void layout_flex_support_prebuilt_guard_set(struct layout_flex_support_prebuilt_guard *self, size_t idx,
                                            struct fragment_id id) {
    struct fragment_id_option old = self->ids->at[idx];
    self->ids->at[idx] = (struct fragment_id_option){true, id};
    if (old.some)
        fragment_arena_release(self->arena, old.value);
    else
        self->held++;
}

// support.rs:594-600
struct fragment_id_option layout_flex_support_prebuilt_guard_take(
    struct layout_flex_support_prebuilt_guard *self, size_t idx) {
    struct fragment_id_option id = self->ids->at[idx];
    self->ids->at[idx] = (struct fragment_id_option){};
    if (id.some)
        self->held--;
    return id;
}

// support.rs:604-613
void layout_flex_support_prebuilt_guard_drop(struct layout_flex_support_prebuilt_guard *self) {
    if (!self->held)
        return;
    for (uint32_t i = 0; i < self->ids->count; i++) {
        struct fragment_id_option *slot = &self->ids->at[i];
        if (!slot->some)
            continue;
        struct fragment_id id = slot->value;
        *slot = (struct fragment_id_option){};
        fragment_arena_release(self->arena, id);
    }
}

// support.rs:628-641
bool simple_box_resolve_container(struct simple_box *self, const struct style_box_style *s,
                                  const struct constraint_space *space, const struct calc_table *calc) {
    return simple_box_resolve(self, s, space->percent_basis, constraint_space_padding_basis(space),
                              space->ignore_own_bounds, calc);
}

// support.rs:644-674
bool simple_box_resolve(struct simple_box *self, const struct style_box_style *s,
                        struct layout_unit_option_x2 basis, struct layout_unit_option inline_,
                        struct bool_x2 ignore_bounds, const struct calc_table *calc) {
    struct layout_unit_x4_layout_unit_x2_pair edges_out;
    enum unit_diagnostic error;
    if (!resolve_pad_and_edges(&s->padding, s->border, inline_, calc, &edges_out, &error))
        return false;
    self->padding = edges_out.first;
    self->edges = edges_out.second;
    self->min = self->edges;
    for (size_t a = 0; a < 2; a++) {
        struct layout_unit edges = self->edges.at[a];
        struct layout_unit_option_option size =
            geometry_resolve_border_axis(s->size.at[a], basis.at[a], s->box_sizing, edges, calc);
        if (size.some)
            self->size.at[a] = size.value;
        else if (a == 0 && style_box_style_fits_content(s))
            self->size.at[a] = (struct layout_unit_option){};
        else
            return false;
        if (!ignore_bounds.at[a]) {
            if (!length_value_is_zero_px(s->min_size.at[a])) {
                struct layout_unit_option min_basis =
                    basis.at[a].some ? basis.at[a] : (struct layout_unit_option){true, LAYOUT_UNIT_ZERO};
                struct layout_unit_option_option min =
                    geometry_resolve_border_axis(s->min_size.at[a], min_basis, s->box_sizing, edges, calc);
                if (!min.some)
                    return false;
                self->min.at[a] = min.value.some ? min.value.value : edges;
            }
            if (!length_value_is_auto(s->max_size.at[a])) {
                struct layout_unit_option_option max_resolved =
                    geometry_resolve_border_axis(s->max_size.at[a], basis.at[a], s->box_sizing, edges, calc);
                if (!max_resolved.some)
                    return false;
                self->max.at[a] = max_resolved.value;
            }
        }
    }
    return true;
}

// support.rs:677-679
struct layout_unit simple_box_clamp(const struct simple_box *self, size_t axis, struct layout_unit v) {
    struct layout_unit high = self->max.at[axis].some ? self->max.at[axis].value : LAYOUT_UNIT_MAX;
    struct layout_unit low = MIN_OF(layout_unit_compare, v, high);
    return MAX_OF(layout_unit_compare, low, self->min.at[axis]);
}

// support.rs:706-709
struct layout_unit container_metrics_clamp(const struct container_metrics *self, size_t axis,
                                           struct layout_unit v) {
    struct layout_unit high = self->c_max.at[axis].some ? self->c_max.at[axis].value : LAYOUT_UNIT_MAX;
    struct layout_unit low = MIN_OF(layout_unit_compare, v, high);
    return MAX_OF(layout_unit_compare, low, self->c_min.at[axis]);
}

// support.rs:713-732
struct layout_unit_x2_layout_rect_baselines_height_proof_bool_tuple support_prebuilt_info(
    const struct fragment_arena *arena, struct fragment_id id, const struct style_box_style *cs) {
    bool clips = cs->overflow.at[0] != OVERFLOW_VISIBLE || cs->overflow.at[1] != OVERFLOW_VISIBLE;
    const struct fragment *f = fragment_arena_borrow(arena, id);
    return (struct layout_unit_x2_layout_rect_baselines_height_proof_bool_tuple){
        .first = {.at = {f->size.width, f->size.height}},
        .second = clips ? fragment_overflow_for_parent(f, cs) : f->overflow,
        .third = f->baselines,
        .fourth = f->proof,
        .fifth = out_of_flows_deref(&f->out_of_flow).count == 0,
    };
}

// support.rs:739-741
bool simple_item_placed_apart(const struct simple_item *self) {
    return (self->sides & 15) != 0;
}

// support.rs:747-758
struct i64_option simple_item_cross_shift(const struct simple_item *self, struct layout_unit_option baseline,
                                          size_t before, int64_t free) {
    if (self->align == STYLE_ALIGN_ITEMS_BASELINE) {
        if (!baseline.some)
            return (struct i64_option){};
        struct layout_unit around = simple_item_around_baseline(self).at[0];
        return (struct i64_option){true, layout_unit_raw(layout_unit_sub_sub(baseline.value, around))};
    }
    bool before_auto = simple_item_auto_side(self, before);
    bool after_auto = simple_item_auto_side(self, before ^ 2);
    if (before_auto)
        return (struct i64_option){true, (free > 0 ? free : 0) / (1 + (int64_t)after_auto)};
    if (after_auto)
        return (struct i64_option){true, 0};
    return (struct i64_option){true, alignment_cross_offset(self->align, false, free)};
}

// support.rs:761-765
struct layout_unit_x2 simple_item_around_baseline(const struct simple_item *self) {
    struct layout_unit baseline = self->baselines.first.some ? self->baselines.first.value : self->cross_used;
    struct layout_unit below = layout_unit_sub_sub(self->cross_used, baseline);
    return (struct layout_unit_x2){.at = {layout_unit_add_add(baseline, self->margin.at[0]),
                                          layout_unit_add_add(below, self->margin.at[2])}};
}

// support.rs:770-785
bool simple_item_read_layout(struct simple_item *self, const struct fragment_arena *arena,
                             struct fragment_id id, const struct style_box_style *s) {
    struct layout_unit_x2_layout_rect_baselines_height_proof_bool_tuple info =
        support_prebuilt_info(arena, id, s);
    self->prebuilt_size = info.first;
    self->prebuilt_overflow = info.second;
    self->baselines = info.third;
    self->prebuilt_proof = info.fourth;
    return info.fifth;
}

// support.rs:795-814
bool support_stands_at_its_size(const struct simple_item *it, size_t axis, const struct container_metrics *m,
                                const struct step_context *ctx, struct cold_context *cold) {
    if (axis == 1) {
        if (it->prebuilt_proof == HEIGHT_PROOF_UNPROVED)
            return false;
        if (!cold_context_answers_generally(cold))
            return support_stands_in_an_edit(it, ctx, cold);
        if (m->reads_height && natural_stretches_a_ratio(ctx->tree, ctx->arena, it->node, true))
            return false;
    }
    return !simple_item_holds_taken_answer(it) || support_read_stands(it, axis, m, ctx, cold);
}

// support.rs:820-826
// `stands_at_its_size` for a height in an edit, which does not tell a general answer it finds
// again from the cold solvers' own. Out of line, as a first layout does not ask.
static bool support_stands_in_an_edit(const struct simple_item *it, const struct step_context *ctx,
                                      struct cold_context *cold) {
    const struct style_box_style *s = ctx->tree->style(ctx->tree->self, it->node);
    return natural_stands_at_content_height(ctx->tree, ctx->arena, it->node)
           && !cold_context_may_change(cold, ctx->tree, it->node)
           && !(style_display_child_solver(it->child_display) == SOLVER_GRID
                && natural_own_reads_block_basis(s, false, ctx->tree->calc_table(ctx->tree->self)));
}

// support.rs:829-847
static bool support_read_stands(const struct simple_item *it, size_t axis, const struct container_metrics *m,
                                const struct step_context *ctx, struct cold_context *cold) {
    struct node_key node = it->node;
    const struct style_box_style *s = ctx->tree->style(ctx->tree->self, node);
    if (axis == 0) {
        // An edit takes answers from earlier runs, which need no proof without a column that
        // its given width can break or fit, or an image or a ratio that can follow it.
        return (!cold_context_answers_generally(cold)
                && ctx->tree->hints(ctx->tree->self, node).intrinsic_depends_on_block == 0)
               || item_natural_width_item(ctx->tree, ctx->arena, node, s);
    }
    return (m->a == 1 && !m->c_definite.at[1] && natural_wraps_as_column(s))
           || natural_height_item(ctx->tree, ctx->arena, node, s);
}

// support.rs:851-853
struct size_x2 support_sides_along(size_t axis) {
    return (struct size_x2){.at = {3 * (1 - axis), 1 + axis}};
}

// support.rs:857-860
struct bool_x2 support_scroll_axes(const struct style_box_style *s) {
    bool reversed = style_flex_direction_is_reverse(s->flex_direction);
    bool column = style_flex_direction_is_column(s->flex_direction);
    return (struct bool_x2){.at = {reversed && !column, reversed && column}};
}

// support.rs:863-867
bool support_root_container_is_simple(const struct node_info *info, const struct constraint_space *space) {
    return !info->has_text
           && (node_info_is_simple_flex(info)
               || (space->fixed.at[0].some && style_box_style_is_simple_flex_of_width(info->style)));
}

// support.rs:872-882
bool support_height_sets_width(const struct container_metrics *m, const struct step_context *ctx,
                               struct cold_context *cold, struct node_key item) {
    return (m->c_definite.at[1] || m->c_max.at[1].some)
           && natural_holds_wrapping_column(ctx->tree, ctx->arena, item)
           && (!support_keeps_content_height(m, ctx, cold)
               || natural_breaks_at_content_height(ctx->tree, ctx->arena, item));
}

// support.rs:887-907
// Whether the container's height is at least its content height, which its earlier layout at an
// automatic height found: every box in it then keeps its natural height.
static bool support_keeps_content_height(const struct container_metrics *m, const struct step_context *ctx,
                                         struct cold_context *cold) {
    if (!cold->prev.some || !m->c_inner.at[0].some || !m->c_inner.at[1].some)
        return false;
    struct layout_unit width = m->c_inner.at[0].value;
    struct layout_unit height = m->c_inner.at[1].value;
    const struct style_box_style *s = ctx->tree->style(ctx->tree->self, m->node);
    // An edit can replay this layout without the question that found the content height.
    if (cold_context_recording_obs(cold) && !cold->prev_of_this_run)
        return false;
    if (!length_value_is_auto(s->size.at[1]) || !length_value_is_auto(s->max_size.at[1]))
        return false;
    const struct fragment *f = fragment_arena_borrow(ctx->arena, cold->prev.value);
    bool fits = epoch_equal(f->key.second, ctx->tree->epoch(ctx->tree->self, m->node))
                && layout_unit_equal(f->size.width, layout_unit_add_add(width, m->c_edges.at[0]))
                && layout_unit_compare(f->size.height, layout_unit_add_add(height, m->c_edges.at[1])) <= 0
                && !fragment_arena_space(ctx->arena, f->key.first).fixed.at[1].some;
    return fits && !intrinsic_grows_by_percentage(ctx->tree, m->node);
}

// support.rs:910-916
bool support_block_has_only_abs_children(struct layout_tree *tree, struct node_key_list kids) {
    if (!kids.count)
        return false;
    for (uint32_t i = 0; i < kids.count; i++) {
        const struct style_box_style *cs = tree->style(tree->self, kids.at[i]);
        if (cs->display != STYLE_DISPLAY_NONE && cs->position != STYLE_POSITION_ABSOLUTE)
            return false;
    }
    return true;
}

// support.rs:919-933
static bool support_nested_child_unsolvable(struct layout_tree *tree, size_t a,
                                            const struct style_box_style *cs, struct node_key_list kids) {
    // A column item's automatic minimum is its content height, its flex base size: a
    // growing line keeps it, and a shrinking one declines.
    return a == 0 && cs->flex_grow > 0.f && length_value_is_auto_or_intrinsic(cs->size.at[a])
           && length_value_is_auto(cs->flex_basis) && style_box_style_automatic_content_minimum(cs, a)
           && !(cs->display == STYLE_DISPLAY_BLOCK && support_block_has_only_abs_children(tree, kids));
}

// support.rs:937-950
bool support_item_is_simple(struct layout_tree *tree, const struct style_box_style *parent, size_t a,
                            struct node_key ch, const struct node_info *info, uint8_t allowed) {
    if (info->style->position == STYLE_POSITION_ABSOLUTE)
        return parent->position != STYLE_POSITION_STATIC && abs_child_is_simple(tree, ch, info, allowed);
    return !style_box_style_uses_ratio(parent) && support_child_is_simple(tree, parent, a, ch, info, allowed);
}

// support.rs:953-1045
static bool support_child_is_simple(struct layout_tree *tree, const struct style_box_style *parent, size_t a,
                                    struct node_key ch, const struct node_info *cinfo, uint8_t allowed) {
    const struct style_box_style *cs = cinfo->style;
    bool has_kids = cinfo->children.count != 0;
    bool is_grid = cs->display == STYLE_DISPLAY_GRID || cs->display == STYLE_DISPLAY_GRID_LANES;
    bool empty_grid = cs->display == STYLE_DISPLAY_GRID && !has_kids && !cinfo->has_leaf
                      && !style_box_style_is_scroll_container(cs) && !style_box_style_uses_ratio(cs)
                      && cs->grid.columns.count == 0 && cs->grid.rows.count == 0
                      && !cs->grid_container.auto_repeat.at[0].some
                      && !cs->grid_container.auto_repeat.at[1].some && !cs->grid_container.projected_subgrid
                      && length_value_is_zero_px(cs->gap.at[0]) && length_value_is_zero_px(cs->gap.at[1]);
    bool blockified_inline = cs->display == STYLE_DISPLAY_INLINE && !has_kids;
    bool block_or_flex = cs->display == STYLE_DISPLAY_BLOCK || cs->display == STYLE_DISPLAY_FLEX;
    enum style_align_items alignment = style_box_style_alignment_in(cs, parent);
    bool shares_baseline =
        alignment == STYLE_ALIGN_ITEMS_BASELINE ? a == 1 : alignment == STYLE_ALIGN_ITEMS_LAST_BASELINE;
    if ((!block_or_flex && !blockified_inline && !empty_grid && !(is_grid && has_kids))
        || !(node_info_is_plain_item(cinfo)
             || ((allowed & ALLOW_ORDER) != 0 && style_box_style_is_plain_once_ordered(cs)))
        || cinfo->has_text || cinfo->deps.nan_lengths != 0 || shares_baseline)
        return false;
    if (has_kids) {
        bool abs_ratio_ok =
            a == 1 && cs->display == STYLE_DISPLAY_FLEX && !length_value_is_auto(cs->size.at[0])
            && length_value_is_auto(cs->size.at[1]) && length_value_is_auto(cs->flex_basis)
            && length_value_is_auto(cs->min_size.at[1]) && length_value_is_auto(cs->max_size.at[1])
            && support_block_has_only_abs_children(tree, cinfo->children);
        bool scroll_ok = (cs->display == STYLE_DISPLAY_FLEX || cs->display == STYLE_DISPLAY_BLOCK)
                             ? style_box_style_has_no_gutter(cs)
                             : resolve_non_scrolling_overflow(cs);
        if (support_nested_child_unsolvable(tree, a, cs, cinfo->children) || cinfo->has_leaf
            || (style_box_style_uses_ratio(cs) && !abs_ratio_ok) || !scroll_ok
            || (length_value_is_auto(cs->flex_basis) && length_value_is_auto_or_intrinsic(cs->size.at[a])
                && cs->flex_grow == 0.f && a == 0
                && !(length_value_is_auto(cs->min_size.at[0]) || cs->min_size.at[0].kind == LENGTH_VALUE_PX)
                && !(cs->display == STYLE_DISPLAY_BLOCK
                     && support_block_has_only_abs_children(tree, cinfo->children))))
            return false;
        switch (cs->display) {
        case STYLE_DISPLAY_FLEX:
            return true;
        case STYLE_DISPLAY_BLOCK:
        case STYLE_DISPLAY_GRID:
        case STYLE_DISPLAY_GRID_LANES: {
            bool solver_ok = cs->display == STYLE_DISPLAY_BLOCK ? (allowed & ALLOW_BLOCK) != 0
                                                                : (allowed & ALLOW_GRID) != 0;
            if (!solver_ok)
                return false;
            bool known_min = !style_box_style_automatic_content_minimum(cs, 0);
            return a == 1 || !length_value_is_auto(cs->size.at[0]) || !length_value_is_auto(cs->flex_basis)
                   || (cs->flex_grow >= 1.f && cs->flex_shrink >= 1.f && known_min)
                   || (cs->display == STYLE_DISPLAY_GRID && cs->flex_grow == 0.f
                       && cs->min_size.at[0].kind == LENGTH_VALUE_PX)
                   || (cs->display == STYLE_DISPLAY_BLOCK
                       && ((cs->flex_grow == 0.f && cinfo->deps.calc.at[0] == 0)
                           || support_block_has_only_abs_children(tree, cinfo->children)));
        }
        default:
            return false;
        }
    }
    return support_simple_childless_box(tree, ch, cinfo, allowed);
}
