// layout/block/src/resume.rs
#include "layout-block.h"

enum : size_t { BASELINE_SCAN = 16 };

static bool resume_plain_flow(const struct style_box_style *s, const struct constraint_space *space);
static bool resume_has_edge_baselines(const struct fragment_arena *arena, struct layout_tree *tree,
                                      struct node_key_list children, const struct child_list *list);
static struct layout_unit_option resume_y_in_flow(struct placed_child placed,
                                                  const struct style_box_style *style,
                                                  const struct calc_table *calc);

static bool resume_all_auto(const struct length_value *values, size_t count) {
    for (size_t i = 0; i < count; i++)
        if (values[i].kind != LENGTH_VALUE_AUTO)
            return false;
    return true;
}

static bool resume_any_auto(const struct length_value *values, size_t count) {
    for (size_t i = 0; i < count; i++)
        if (values[i].kind == LENGTH_VALUE_AUTO)
            return true;
    return false;
}

// resume.rs:13-25
static bool resume_plain_flow(const struct style_box_style *s, const struct constraint_space *space) {
    if (s->display != STYLE_DISPLAY_BLOCK || !writing_equal(s->writing, (struct writing){})
        || s->aspect_ratio.some || s->block)
        return false;
    struct content_alignment_alignment alignment = content_alignment_alignment_new(s);
    return !content_alignment_alignment_is_active(&alignment) && geometry_plain_justify_items(s)
           && !space->fragmentainer.some && !space->incoming_break.some && !space->exclusions.some
           && !space->clearance_floor.some && writing_equal(space->writing, (struct writing){});
}

// resume.rs:27-41
bool resume_container(const struct geometry_metrics *metrics, const struct style_box_style *s,
                      const struct constraint_space *space, bool separate) {
    return separate && !style_box_style_is_scroll_container(s) && resume_plain_flow(s, space)
           && geometry_metrics_inner(metrics, 0).some && !metrics->grows.at[0] && !metrics->size.at[1].some
           && layout_unit_equal(geometry_metrics_block_bounds(metrics).at[1], LAYOUT_UNIT_MAX)
           && layout_unit_equal(metrics->min.at[1], metrics->edges.at[1]);
}

// resume.rs:43-68
bool resume_scroll_container(struct layout_tree *tree, struct node_key node,
                             const struct geometry_metrics *metrics, const struct style_box_style *s,
                             const struct constraint_space *space) {
    // In forward flow the leading edge clips each child's bounds. The
    // trailing edge enters only at publication, once the port has a height.
    return style_box_style_is_scroll_container(s)
           && resume_plain_flow(s, space)
           // In an orthogonal flow, percentage padding reads the basis of percentage heights.
           && !space->orthogonal_flow && layout_sides_equal(s->scrollbar_gutter, (struct layout_sides){})
           && !content_block_limits_any(constraint_space_content_block_limits(space, s))
           && metrics->definite.at[0] && metrics->definite.at[1] && space->fixed.at[0].some
           && space->fixed.at[0].value.second.value && space->fixed.at[1].some
           && space->fixed.at[1].value.second.value
           && tree->children(tree->self, node).count <= CHUNK_SIZE * 64
           && tree->deps(tree->self, node).viewport == 0
           // The parent has fixed the port's height. Check descendants at each row.
           && (!subtree_deps_reads_basis(tree->deps(tree->self, node), 1, false)
               || style_box_style_only_height_reads_block_basis(s, tree->calc_table(tree->self)));
}

// resume.rs:70-94
bool resume_independent_height(struct layout_tree *tree, struct node_key node,
                               const struct style_box_style *s, bool quirks) {
    if (tree->hints(tree->self, node).unproven_natural_height == 0
        && !subtree_deps_reads_basis(tree->deps(tree->self, node), 1, false))
        return true;
    // A plain auto-height section offers its children an indefinite height.
    // Quirks mode can forward the port's percentage basis through that section.
    return !quirks && s->display == STYLE_DISPLAY_BLOCK && s->position == STYLE_POSITION_STATIC
           && resume_all_auto(s->size.at, 2) && !style_box_style_uses_intrinsic_keyword(s, 0)
           && length_value_is_auto(s->min_size.at[1]) && length_value_is_auto(s->max_size.at[1])
           && !s->aspect_ratio.some && !s->block && s->overflow.at[0] == OVERFLOW_VISIBLE
           && s->overflow.at[1] == OVERFLOW_VISIBLE && s->leaf_sizing.kind == LEAF_SIZING_INTRINSIC
           && !tree->has_measured_leaf(tree->self, node) && tree->children(tree->self, node).count != 0;
}

// resume.rs:97-99
bool resume_child_style_ok(const struct style_box_style *s) {
    return resume_reusable_row(s, false);
}

// resume.rs:102-109
bool resume_reusable_row(const struct style_box_style *s, bool scroll) {
    bool display = s->display == STYLE_DISPLAY_BLOCK || s->display == STYLE_DISPLAY_FLEX
                   || s->display == STYLE_DISPLAY_GRID;
    bool position = s->position == STYLE_POSITION_STATIC || (scroll && s->position == STYLE_POSITION_STICKY)
                    || (scroll && s->position == STYLE_POSITION_RELATIVE && resume_all_auto(s->inset.at, 4));
    return display && position && !resume_any_auto(s->margin.at, 4) && geometry_plain_placement(s);
}

// resume.rs:112-124
bool resume_child_placed_ok(const struct fragment *f, const struct style_box_style *cs, struct layout_sides m,
                            struct layout_unit x, struct layout_unit inner_w, struct layout_unit left) {
    if (out_of_flows_deref(&f->out_of_flow).count || f->provisional.some || f->exclusions_out.some)
        return false;
    struct child_summary summary = child_summary_new(f, cs);
    return resume_child_fits(&summary, m, x, inner_w, left);
}

// resume.rs:128-145
bool resume_child_fits(const struct child_summary *f, struct layout_sides m, struct layout_unit x,
                       struct layout_unit inner_w, struct layout_unit left) {
    // A descendant's negative margin moves the box, or ends the content inside it.
    if (f->self_collapsing || f->proof == HEIGHT_PROOF_UNPROVED
        || layout_unit_compare(m.top, LAYOUT_UNIT_ZERO) < 0
        || layout_unit_compare(m.bottom, LAYOUT_UNIT_ZERO) < 0
        || (f->bfc_block_offset.some && layout_unit_compare(f->bfc_block_offset.value, LAYOUT_UNIT_ZERO) < 0)
        || !layout_unit_equal(f->end_margin_strut.negative, LAYOUT_UNIT_ZERO))
        return false;
    struct layout_rect r = f->overflow;
    return layout_unit_compare(r.y, LAYOUT_UNIT_ZERO) >= 0
           && (int64_t)layout_unit_raw(r.y) + layout_unit_raw(r.height) <= layout_unit_raw(f->size.height)
           && (int64_t)layout_unit_raw(x) + layout_unit_raw(r.x) >= layout_unit_raw(left)
           && (int64_t)layout_unit_raw(x) + layout_unit_raw(r.x) + layout_unit_raw(r.width)
                  <= (int64_t)layout_unit_raw(left) + layout_unit_raw(inner_w);
}

// resume.rs:186-213
static bool resume_has_edge_baselines(const struct fragment_arena *arena, struct layout_tree *tree,
                                      struct node_key_list children, const struct child_list *list) {
    size_t len = child_list_len(list);
    if (len <= BASELINE_SCAN * 2)
        return true;
    bool has_first = false;
    for (size_t i = 0; i < BASELINE_SCAN && !has_first; i++) {
        struct placed_child_option p = child_list_get(list, i);
        has_first = p.some && fragment_arena_get(arena, p.value.fragment)->baselines.first.some;
    }
    if (!has_first)
        return false;
    for (size_t i = len; i-- > len - BASELINE_SCAN;) {
        struct placed_child_option p = child_list_get(list, i);
        if (!p.some || i >= children.count)
            continue;
        enum style_display disp = tree->style(tree->self, children.at[i])->display;
        struct layout_unit_option last =
            layout_block_alignment_baseline(disp, fragment_arena_get(arena, p.value.fragment)->baselines);
        if (last.some)
            return true;
    }
    return false;
}

// resume.rs:216-226
// A placed child's offset without its relative inset, where that reads no percentage.
static struct layout_unit_option resume_y_in_flow(struct placed_child placed,
                                                  const struct style_box_style *style,
                                                  const struct calc_table *calc) {
    if (style->position != STYLE_POSITION_RELATIVE || resume_all_auto(style->inset.at, 4))
        return (struct layout_unit_option){true, placed.offset.y};
    const struct length_value *inset = style->inset.at;
    if (length_value_reads_basis(inset[0], calc) || length_value_reads_basis(inset[2], calc))
        return (struct layout_unit_option){};
    struct layout_point shift = {};
    enum unit_diagnostic error = {};
    if (!positioned_relative_offset(style->inset, (struct layout_unit_option_x2){}, (struct writing){}, calc,
                                    &shift, &error))
        return (struct layout_unit_option){};
    return (struct layout_unit_option){true, layout_unit_sub_sub(placed.offset.y, shift.y)};
}

// resume.rs:228-275
struct baselines_option resume_compute_baselines(const struct fragment_arena *arena, struct layout_tree *tree,
                                                 struct node_key_list children,
                                                 const struct child_list *list) {
    size_t len = children.count;
    if (child_list_len(list) != len)
        return (struct baselines_option){};
    struct baselines bl = {};
    if (len == 0)
        return (struct baselines_option){true, bl};
    size_t front_end = len <= BASELINE_SCAN * 2 ? len : BASELINE_SCAN;
    for (size_t i = 0; i < front_end; i++) {
        struct placed_child_option p = child_list_get(list, i);
        if (!p.some)
            return (struct baselines_option){};
        struct layout_unit_option first = fragment_arena_get(arena, p.value.fragment)->baselines.first;
        if (first.some) {
            const struct style_box_style *style = tree->style(tree->self, children.at[i]);
            struct layout_unit_option y = resume_y_in_flow(p.value, style, tree->calc_table(tree->self));
            if (!y.some)
                return (struct baselines_option){};
            bl.first = (struct layout_unit_option){true, layout_unit_add_add(y.value, first.value)};
            break;
        }
    }
    if (!bl.first.some && len > BASELINE_SCAN * 2)
        return (struct baselines_option){};
    size_t back_start = len <= BASELINE_SCAN * 2 ? 0 : len - BASELINE_SCAN;
    for (size_t i = len; i-- > back_start;) {
        struct placed_child_option p = child_list_get(list, i);
        if (!p.some)
            return (struct baselines_option){};
        enum style_display disp = tree->style(tree->self, children.at[i])->display;
        struct layout_unit_option last =
            layout_block_alignment_baseline(disp, fragment_arena_get(arena, p.value.fragment)->baselines);
        if (last.some) {
            const struct style_box_style *style = tree->style(tree->self, children.at[i]);
            struct layout_unit_option y = resume_y_in_flow(p.value, style, tree->calc_table(tree->self));
            if (!y.some)
                return (struct baselines_option){};
            bl.last = (struct layout_unit_option){true, layout_unit_add_add(y.value, last.value)};
            break;
        }
    }
    if (!bl.last.some && len > BASELINE_SCAN * 2)
        return (struct baselines_option){};
    return (struct baselines_option){true, bl};
}

// resume.rs:278-284
struct layout_sides_option resume_flow_margins(const struct style_box_style *style,
                                               struct layout_unit inner_w, const struct calc_table *calc) {
    if (!resume_child_style_ok(style))
        return (struct layout_sides_option){};
    struct layout_sides m = {};
    enum unit_diagnostic error = {};
    if (!geometry_block_margins(style, (struct layout_unit_option){true, inner_w}, calc, &m, &error))
        return (struct layout_sides_option){};
    if (layout_unit_compare(m.top, LAYOUT_UNIT_ZERO) < 0
        || layout_unit_compare(m.bottom, LAYOUT_UNIT_ZERO) < 0)
        return (struct layout_sides_option){};
    return (struct layout_sides_option){true, m};
}

// resume.rs:287-300
struct layout_sum_margin_strut_pair_option resume_flow_after(const struct fragment_arena *arena,
                                                             struct placed_child placed,
                                                             const struct style_box_style *style,
                                                             struct layout_unit inner_w,
                                                             const struct calc_table *calc) {
    struct layout_sides_option margins = resume_flow_margins(style, inner_w, calc);
    if (!margins.some)
        return (struct layout_sum_margin_strut_pair_option){};
    const struct fragment *f = fragment_arena_get(arena, placed.fragment);
    if (f->self_collapsing)
        return (struct layout_sum_margin_strut_pair_option){};
    struct layout_sum cursor =
        layout_sum_add_unit(layout_sum_add_unit(LAYOUT_SUM_ZERO, placed.offset.y), f->size.height);
    struct margin_strut end = geometry_margin(f->end_margin_strut, margins.value.bottom);
    return (struct layout_sum_margin_strut_pair_option){true, {cursor, end}};
}

// resume.rs:303-342
struct layout_block_resume_resume_option layout_block_resume_resume_new(
    struct child_resume ctx, const struct constraint_space *space) {
    const struct style_box_style *parent = ctx.tree->style(ctx.tree->self, ctx.node);
    const struct calc_table *calc = ctx.tree->calc_table(ctx.tree->self);
    struct geometry_metrics metrics = {};
    enum unit_diagnostic error = {};
    if (!geometry_metrics_new(parent, space, calc, &metrics, &error))
        return (struct layout_block_resume_resume_option){};
    bool sep = !ctx.tree->parent(ctx.tree->self, ctx.node).some || space->new_formatting_context
               || geometry_separate(parent);
    if (!resume_container(&metrics, parent, space, sep))
        return (struct layout_block_resume_resume_option){};
    struct child_list list = ctx.children;
    struct node_key_list children = ctx.tree->children(ctx.tree->self, ctx.node);
    if (ctx.first > child_list_len(&list) || children.count == 0)
        return (struct layout_block_resume_resume_option){};
    bool same_len = children.count == child_list_len(&list);
    if (same_len && !resume_has_edge_baselines(ctx.arena, ctx.tree, children, &list))
        return (struct layout_block_resume_resume_option){};
    size_t end = same_len ? ctx.end : children.count;
    struct layout_unit_option inner = geometry_metrics_inner(&metrics, 0);
    if (!inner.some)
        return (struct layout_block_resume_resume_option){};
    struct layout_unit inner_w = inner.value;
    struct layout_sum cursor = LAYOUT_SUM_ZERO;
    struct margin_strut pending = {};
    if (ctx.first) {
        size_t prev_i = ctx.first - 1;
        if (prev_i >= children.count)
            return (struct layout_block_resume_resume_option){};
        const struct style_box_style *prev_style = ctx.tree->style(ctx.tree->self, children.at[prev_i]);
        struct placed_child_option prev = child_list_get(&list, prev_i);
        if (!prev.some)
            return (struct layout_block_resume_resume_option){};
        struct layout_sum_margin_strut_pair_option after =
            resume_flow_after(ctx.arena, prev.value, prev_style, inner_w, calc);
        if (!after.some)
            return (struct layout_block_resume_resume_option){};
        cursor = after.value.first;
        pending = after.value.second;
    } else {
        cursor = layout_sum_add_unit(LAYOUT_SUM_ZERO, metrics.start.y);
    }
    struct layout_block_resume_resume resume = {
        .list = list,
        .end = end,
        .same_len = same_len,
        .index = ctx.first,
        .cursor = cursor,
        .pending = pending,
        .asking = {},
    };
    return (struct layout_block_resume_resume_option){true, resume};
}
