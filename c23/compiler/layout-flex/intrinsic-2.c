// layout/flex/src/intrinsic.rs
#include "layout-flex.h"

static bool intrinsic_padding_reads_width(const struct style_box_style *s);

// intrinsic.rs:319-324
bool intrinsic_empty_grid_ok(const struct style_box_style *s) {
    return s->grid.columns.count == 0 && !s->grid_container.auto_repeat.at[0].some
           && !s->grid_container.projected_subgrid && length_value_is_zero_px(s->gap.at[0]);
}

// intrinsic.rs:329-369
struct min_max_sizes_option intrinsic_try_answer_simple_intrinsic(struct node_key node,
                                                                  const struct intrinsic_input *input,
                                                                  const struct step_context *ctx,
                                                                  struct cold_context *cold,
                                                                  struct job_budget *budget) {
    if (!writing_equal(input->writing, (struct writing){}) || input->orthogonal_flow
        || !layout_unit_option_x2_equal(&input->stretch_fit, &(struct layout_unit_option_x2){})
        || (input->definite_block.some
            && ctx->tree->hints(ctx->tree->self, node).intrinsic_depends_on_block != 0)
        // Its answer would be the max-content width twice.
        || (!input->max_content_only
            && ctx->tree->style(ctx->tree->self, node)->size.at[0].kind == LENGTH_VALUE_KEYWORD
            && ctx->tree->style(ctx->tree->self, node)->size.at[0].keyword == SIZE_KEYWORD_MAX_CONTENT))
        return (struct min_max_sizes_option){};
    struct layout_unit enough = cold_context_take_enough(cold, input);
    uint32_t cost = 0;
    struct min_max_sizes_option simple =
        intrinsic_simple_flex_intrinsic(node, input->env, input->percent_basis.at[0],
                                        input->ignore_inline_bounds, enough, ctx, cold, budget, &cost, 48);
    if (!simple.some)
        return (struct min_max_sizes_option){};
    job_budget_charge(budget, cost);
    struct min_max_sizes sizes = simple.value;
    if (input->max_content_only) {
        // The answer holds a lower bound.
        sizes.min_content = LAYOUT_UNIT_ZERO;
    }
    return (struct min_max_sizes_option){true, sizes};
}

// intrinsic.rs:373-377
// Whether a side's padding depends on the containing block's width, which the width probes below
// do not have.
static bool intrinsic_padding_reads_width(const struct style_box_style *s) {
    return s->padding.at[1].kind != LENGTH_VALUE_PX || s->padding.at[3].kind != LENGTH_VALUE_PX;
}

// intrinsic.rs:380-387
struct layout_unit_x3_option intrinsic_inline_box(const struct style_box_style *s,
                                                  struct layout_unit_option basis,
                                                  const struct calc_table *calc) {
    struct layout_unit_x4 pad = {};
    enum unit_diagnostic error = {};
    if (!resolve_nonneg_edges(&s->padding, basis, calc, &pad, &error))
        return (struct layout_unit_x3_option){};
    struct layout_unit edges = layout_unit_add_add(
        layout_unit_add_add(layout_unit_add_add(pad.at[3], pad.at[1]), s->border.left), s->border.right);
    struct layout_unit_option floor =
        basis.some ? basis : (struct layout_unit_option){true, LAYOUT_UNIT_ZERO};
    struct layout_unit_option_option min =
        geometry_resolve_border_axis(s->min_size.at[0], floor, s->box_sizing, edges, calc);
    if (!min.some)
        return (struct layout_unit_x3_option){};
    struct layout_unit_option_option max =
        geometry_resolve_border_axis(s->max_size.at[0], basis, s->box_sizing, edges, calc);
    if (!max.some)
        return (struct layout_unit_x3_option){};
    struct layout_unit min_edge = min.value.some ? min.value.value : edges;
    struct layout_unit max_edge = max.value.some ? max.value.value : LAYOUT_UNIT_MAX;
    return (struct layout_unit_x3_option){true, {.at = {edges, min_edge, max_edge}}};
}

// `v.min(high).max(low)`: the lower bound wins when the bounds cross.
static struct layout_unit intrinsic_clamp(struct layout_unit v, struct layout_unit low,
                                          struct layout_unit high) {
    return MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, v, high), low);
}

// intrinsic.rs:395-490
struct layout_unit_option intrinsic_content_width_over(
    struct node_key node, struct env_revision_layout_unit_option_pair arg1, struct layout_unit enough,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth) {
    struct env_revision env = arg1.first;
    struct layout_unit_option basis = arg1.second;
    bool widest = layout_unit_equal(enough, LAYOUT_UNIT_MAX);
    struct layout_tree *tree = ctx->tree;
    struct node_info info = tree->node_info(tree->self, node);
    const struct style_box_style *s = info.style;
    if (intrinsic_padding_reads_width(s))
        return (struct layout_unit_option){};
    // The widths of a box without a percentage in it follow no width around it, and a resize
    // asks for them again.
    bool resized = cold_context_resizes(cold) && !subtree_deps_reads_basis(info.deps, 0, false);
    if (widest) {
        bool keeps = s->display == STYLE_DISPLAY_FLEX || resized;
        if (keeps) {
            struct bool_min_max_sizes_pair_option cached = width_memos_get(cold->intrinsic_memos, node);
            if (cached.some)
                return (struct layout_unit_option){true, cached.value.second.max_content};
        }
    } else if (!writing_equal(s->writing, (struct writing){}) || style_box_style_uses_ratio(s)
               || s->block != nullptr
               || (style_box_style_uses_intrinsic_keyword(s, 0) && !style_box_style_fits_content(s))
               || style_box_style_has_intrinsic_bounds(s, 0) || leaf_sizing_is_replaced(s->leaf_sizing)) {
        return (struct layout_unit_option){};
    }
    bool empty = info.children.count == 0;
    if (widest || empty) {
        const struct calc_table *calc = tree->calc_table(tree->self);
        struct layout_unit_x3_option box = intrinsic_inline_box(s, (struct layout_unit_option){}, calc);
        if (!box.some)
            return (struct layout_unit_option){};
        struct layout_unit edges = box.value.at[0];
        struct layout_unit min = box.value.at[1];
        struct layout_unit max = box.value.at[2];
        if (!style_box_style_fits_content(s)) {
            struct layout_unit_option_option fixed = geometry_resolve_border_axis(
                s->size.at[0], (struct layout_unit_option){}, s->box_sizing, edges, calc);
            if (!fixed.some)
                return (struct layout_unit_option){};
            if (fixed.value.some)
                return (struct layout_unit_option){true, intrinsic_clamp(fixed.value.value, min, max)};
        }
        if (empty) {
            if (s->display == STYLE_DISPLAY_GRID && (info.has_leaf || !intrinsic_empty_grid_ok(s)))
                return (struct layout_unit_option){};
            if (!info.has_leaf)
                return (struct layout_unit_option){true, intrinsic_clamp(edges, min, max)};
            struct measure_leaf_mut_option src = tree->leaf_source(tree->self, node);
            if (!src.some || !src.value)
                return (struct layout_unit_option){};
            struct layout_pages_pages_leaf_memo *memos = cold->leaf_memos;
            struct layout_unit leaf_enough =
                layout_unit_compare(max, enough) <= 0 ? LAYOUT_UNIT_MAX : layout_unit_sub_sub(enough, edges);
            struct layout_unit_layout_unit_pair_option measured =
                memo_measure_leaf_over(tree, node, src.value, env, leaf_enough, memos);
            if (!measured.some)
                return (struct layout_unit_option){};
            return (struct layout_unit_option){
                true, intrinsic_clamp(layout_unit_add_add(measured.value.first, edges), min, max)};
        }
    }
    if (depth == 0)
        return (struct layout_unit_option){};
    struct min_max_sizes sizes = {};
    if (s->display == STYLE_DISPLAY_FLEX) {
        struct min_max_sizes_option flex = intrinsic_simple_flex_intrinsic(
            node, env, (struct layout_unit_option){}, false, enough, ctx, cold, budget, nullptr, depth);
        if (!flex.some)
            return (struct layout_unit_option){};
        sizes = flex.value;
    } else if ((s->display == STYLE_DISPLAY_GRID || s->display == STYLE_DISPLAY_BLOCK) && !info.has_leaf) {
        struct intrinsic_input input = {
            .writing = {},
            .epoch = info.epoch,
            .env = env,
            .percent_basis = {.at = {basis, {}}},
            .ignore_preferred_inline_size = !widest,
            .max_content_only = widest,
        };
        struct step_context child = step_context_cold_child(ctx, node);
        struct min_max_sizes_option tried =
            cold_context_try_widths(cold, s->display, input, enough, &child, 0, budget);
        if (!tried.some)
            return (struct layout_unit_option){};
        sizes = tried.value;
        if (widest && resized) {
            // The question left out its least width.
            struct min_max_sizes fixed = min_max_sizes_fixed(sizes.max_content);
            width_memos_insert(cold->intrinsic_memos, node, true, fixed);
        }
    } else {
        return (struct layout_unit_option){};
    }
    return (struct layout_unit_option){true, widest ? sizes.max_content : sizes.min_content};
}

// intrinsic.rs:496-517
static bool intrinsic_grows_walk(struct layout_tree *tree, struct node_key node, uint8_t *left) {
    if (!natural_may_read_basis(tree, node, 1))
        return false;
    const struct style_box_style *s = tree->style(tree->self, node);
    if (*left == 0 || length_value_reads_basis(s->gap.at[1], tree->calc_table(tree->self))
        || s->display == STYLE_DISPLAY_GRID)
        return true;
    *left -= 1;
    struct node_key_list children = tree->children(tree->self, node);
    EACH (ch, children) {
        const struct style_box_style *cs = tree->style(tree->self, *ch);
        if (cs->display == STYLE_DISPLAY_NONE || !natural_in_flow(cs))
            continue;
        const struct calc_table *calc = tree->calc_table(tree->self);
        struct length_value own[3] = {cs->size.at[1], cs->min_size.at[1], cs->flex_basis};
        bool fixed =
            length_value_is_nonneg_finite_px(cs->size.at[1])
            && (length_value_is_auto(cs->flex_basis) || !style_box_style_automatic_content_minimum(cs, 1));
        for (uint32_t i = 0; i < 3; i++) {
            if (length_value_reads_basis(own[i], calc) || length_value_is_stretch(own[i]))
                return true;
        }
        if (!fixed && intrinsic_grows_walk(tree, *ch, left))
            return true;
    }
    return false;
}

// intrinsic.rs:495-519
bool intrinsic_grows_by_percentage(struct layout_tree *tree, struct node_key node) {
    uint8_t left = 128;
    return intrinsic_grows_walk(tree, node, &left);
}

// intrinsic.rs:523-528
bool intrinsic_wraps_to_one_column(const struct style_box_style *s) {
    return style_flex_direction_is_column(s->flex_direction) && length_value_is_auto(s->size.at[1])
           && length_value_is_auto(s->max_size.at[1]) && length_value_is_auto(s->flex_basis);
}

// intrinsic.rs:533-544
bool intrinsic_image_width_is_simple(const struct style_box_style *s,
                                     const struct style_box_style *container) {
    bool in_row = !style_flex_direction_is_column(container->flex_direction);
    enum style_align_items aligned = style_box_style_alignment_in(s, container);
    bool stretched = aligned == STYLE_ALIGN_ITEMS_STRETCH || aligned == STYLE_ALIGN_ITEMS_NORMAL;
    return length_value_is_nonneg_finite_px(s->size.at[0])
           || ((length_value_is_auto(s->size.at[0]) || length_value_is_percentage(s->size.at[0]))
               && s->min_size.at[1].kind == LENGTH_VALUE_AUTO && s->max_size.at[1].kind == LENGTH_VALUE_AUTO
               && (length_value_is_nonneg_finite_px(s->size.at[1])
                   || (length_value_is_auto(s->size.at[1]) && !(in_row && stretched)))
               && !(in_row && !length_value_is_auto(s->flex_basis)));
}
