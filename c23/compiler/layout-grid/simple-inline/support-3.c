// layout/grid/src/simple_inline/support.rs
#include "../layout-grid.h"

static struct layout_unit_layout_unit_layout_unit_triple_option support_intrinsic_inline_bounds(
    const struct style_box_style *style, const struct calc_table *calc);
static struct layout_unit_layout_unit_pair_option support_simple_leaf_intrinsic(
    struct layout_tree *tree, struct node_key node, const struct style_box_style *style,
    struct env_revision env, struct layout_unit enough, struct layout_pages_pages_leaf_memo *leaf_memos);
static struct layout_unit_x4_layout_sides_layout_unit_x2_triple_option support_box_pad_edges(
    const struct style_box_style *cs, struct layout_unit_option basis_x, const struct calc_table *calc);

// Ord::min and Ord::max of a LayoutUnit.
static struct layout_unit support_unit_min(struct layout_unit a, struct layout_unit b) {
    return layout_unit_compare(a, b) <= 0 ? a : b;
}

static struct layout_unit support_unit_max(struct layout_unit a, struct layout_unit b) {
    return layout_unit_compare(a, b) > 0 ? a : b;
}

// `v.min(max).max(min)`
static struct layout_unit support_unit_clamp(struct layout_unit v, struct layout_unit min,
                                             struct layout_unit max) {
    return support_unit_max(support_unit_min(v, max), min);
}

// support.rs:799-856
struct frame_answer_layout_refusal_result_option support_try_answer_empty_grid(
    const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget) {
    if (kind->kind != QUESTION_KIND_LAYOUT && kind->kind != QUESTION_KIND_MEASURE)
        return (struct frame_answer_layout_refusal_result_option){};
    const struct constraint_space *sp = &kind->layout;
    if (!ctx->key.some)
        return (struct frame_answer_layout_refusal_result_option){};
    struct space_id_epoch_pair key = ctx->key.value;
    if (!support_is_simple_space(sp))
        return (struct frame_answer_layout_refusal_result_option){};
    struct node_info info = ctx->tree->node_info(ctx->tree->self, ctx->node);
    const struct style_box_style *s = info.style;
    if (s->display != STYLE_DISPLAY_GRID || !writing_equal(s->writing, (struct writing){})
        || style_box_style_uses_ratio(s) || s->block || style_box_style_is_scroll_container(s)
        || style_box_style_uses_intrinsic_keyword(s, 0) || style_box_style_uses_intrinsic_keyword(s, 1)
        || s->grid.columns.count != 0 || s->grid.rows.count != 0 || s->grid_container.auto_repeat.at[0].some
        || s->grid_container.auto_repeat.at[1].some || s->grid_container.projected_subgrid
        || !length_value_is_zero_px(s->gap.at[0]) || !length_value_is_zero_px(s->gap.at[1])
        || info.children.count != 0 || info.has_text || info.has_leaf || info.deps.nan_lengths != 0
        || !job_budget_charge(budget, 1))
        return (struct frame_answer_layout_refusal_result_option){};
    struct box_geometry geom;
    enum unit_diagnostic error;
    if (!box_geometry_new(s, kind, ctx->tree->calc_table(ctx->tree->self), &geom, &error))
        return (struct frame_answer_layout_refusal_result_option){};
    // With no tracks, an indefinite axis contributes only its minimum.
    struct layout_unit_x2 extent;
    for (size_t axis = 0; axis < 2; axis++) {
        struct layout_unit base =
            geom.basis.at[axis].some ? geom.basis.at[axis].value : geom.limits.at[axis].at[0];
        extent.at[axis] = layout_unit_add_add(base, geom.edges.at[axis]);
    }
    struct layout_size size = types_physical_size(geom.writing, extent);
    struct fragment fragment = fragment_default();
    fragment.node = ctx->node;
    fragment.key = key;
    fragment.size = size;
    fragment.padding = geom.padding;
    fragment.border = s->border;
    fragment.overflow = cold_child_border_box(size);
    fragment.proof = geom.definite_block ? HEIGHT_PROOF_DEFINITE : HEIGHT_PROOF_MEASURED;
    fragment.provisional = ctx->provisional;
    struct frame_answer answer = {.kind = FRAME_ANSWER_LAYOUT,
                                  .layout = fragment_arena_insert(ctx->arena, fragment)};
    struct frame_answer_layout_refusal_result result = {.ok = true, .value = answer};
    return (struct frame_answer_layout_refusal_result_option){.some = true, .value = result};
}

// support.rs:859-872
static struct layout_unit_layout_unit_layout_unit_triple_option support_intrinsic_inline_bounds(
    const struct style_box_style *style, const struct calc_table *calc) {
    enum unit_diagnostic error;
    struct layout_unit_x2 boxed;
    if (!resolve_box_edges(style, (struct layout_unit_option){}, calc, &boxed, &error))
        return (struct layout_unit_layout_unit_layout_unit_triple_option){};
    struct layout_unit edges = boxed.at[0];
    struct layout_unit_option minimum;
    if (!resolve_minimum(style->min_size.at[0], (struct layout_unit_option){}, calc, &minimum, &error))
        return (struct layout_unit_layout_unit_layout_unit_triple_option){};
    struct layout_unit min =
        minimum.some ? style_box_style_specified_border_size(style, minimum.value, 0, edges) : edges;
    struct layout_unit_option maximum;
    if (!resolve_length(style->max_size.at[0], (struct layout_unit_option){}, calc, &maximum, &error))
        return (struct layout_unit_layout_unit_layout_unit_triple_option){};
    struct layout_unit max = maximum.some
                                 ? style_box_style_specified_border_size(style, maximum.value, 0, edges)
                                 : LAYOUT_UNIT_MAX;
    return (struct layout_unit_layout_unit_layout_unit_triple_option){
        true, {edges, min, support_unit_max(max, min)}};
}

// support.rs:877-885
struct layout_unit_option_option support_own_minimum(const struct style_box_style *style,
                                                     const struct calc_table *calc) {
    struct layout_unit_layout_unit_layout_unit_triple_option bounds =
        support_intrinsic_inline_bounds(style, calc);
    if (!bounds.some)
        return (struct layout_unit_option_option){};
    struct layout_unit edges = bounds.value.first;
    struct layout_unit min = bounds.value.second;
    struct layout_unit max = bounds.value.third;
    enum unit_diagnostic error;
    struct layout_unit_option preferred;
    if (!resolve_length(style->size.at[0], (struct layout_unit_option){}, calc, &preferred, &error))
        return (struct layout_unit_option_option){};
    if (!preferred.some && style_box_style_automatic_content_minimum(style, 0))
        return (struct layout_unit_option_option){true, {}};
    struct layout_unit_option border = {};
    if (preferred.some)
        border = (struct layout_unit_option){
            true, style_box_style_specified_border_size(style, preferred.value, 0, edges)};
    struct layout_unit own = border.some ? border.value : min;
    return (struct layout_unit_option_option){true, {true, support_unit_clamp(own, min, max)}};
}

// support.rs:888-908
static struct layout_unit_layout_unit_pair_option support_simple_leaf_intrinsic(
    struct layout_tree *tree, struct node_key node, const struct style_box_style *style,
    struct env_revision env, struct layout_unit enough, struct layout_pages_pages_leaf_memo *leaf_memos) {
    if (leaf_sizing_is_replaced(style->leaf_sizing) || style->leaf_sizing.kind == LEAF_SIZING_BLOCK
        || tree->text_style(tree->self, node)->properties.some)
        return (struct layout_unit_layout_unit_pair_option){};
    struct measure_leaf_mut_option src = tree->leaf_source(tree->self, node);
    if (!src.some)
        return (struct layout_unit_layout_unit_pair_option){};
    if (src.value->natural_block_is_final(src.value->self))
        return memo_measure_leaf_over(tree, node, src.value, env, enough, leaf_memos);
    struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option cached =
        leaf_measure_leaf_cached(tree, node, src.value, env, (struct layout_unit_option_x2){}, leaf_memos);
    if (!cached.some)
        return (struct layout_unit_layout_unit_pair_option){};
    return (struct layout_unit_layout_unit_pair_option){true, {cached.value.first, cached.value.second}};
}

// support.rs:913-979
struct min_max_sizes_option support_item_widths(const struct step_context *ctx, struct node_key node,
                                                struct env_revision env, struct layout_unit enough,
                                                struct cold_context *cold, struct job_budget *budget) {
    struct layout_tree *tree = ctx->tree;
    const struct calc_table *calc = tree->calc_table(tree->self);
    struct node_info info = tree->node_info(tree->self, node);
    const struct style_box_style *s = info.style;
    // A height, or padding and borders that make one, gives a width by the ratio.
    bool ratio_neutral = !style_box_style_uses_ratio(s);
    if (!ratio_neutral) {
        bool auto_height = s->size.at[1].kind == LENGTH_VALUE_AUTO
                           && s->min_size.at[1].kind == LENGTH_VALUE_AUTO
                           && s->max_size.at[1].kind == LENGTH_VALUE_AUTO;
        if (auto_height) {
            struct layout_unit_x2 boxed;
            enum unit_diagnostic error;
            if (!resolve_box_edges(s, (struct layout_unit_option){}, calc, &boxed, &error))
                return (struct min_max_sizes_option){};
            ratio_neutral = layout_unit_equal(boxed.at[1], LAYOUT_UNIT_ZERO);
        }
    }
    if (!writing_equal(s->writing, (struct writing){}) || !ratio_neutral || s->block
        || style_box_style_uses_intrinsic_keyword(s, 0) || info.has_text || info.deps.nan_lengths != 0)
        return (struct min_max_sizes_option){};
    struct layout_unit_layout_unit_layout_unit_triple_option bounds =
        support_intrinsic_inline_bounds(s, calc);
    if (!bounds.some)
        return (struct min_max_sizes_option){};
    struct layout_unit edges = bounds.value.first;
    struct layout_unit min = bounds.value.second;
    struct layout_unit max = bounds.value.third;
    enum unit_diagnostic error;
    struct layout_unit_option width;
    if (!resolve_length(s->size.at[0], (struct layout_unit_option){}, calc, &width, &error))
        return (struct min_max_sizes_option){};
    struct min_max_sizes content;
    if (width.some) {
        content = min_max_sizes_fixed(style_box_style_specified_border_size(s, width.value, 0, edges));
    } else if (info.children.count != 0) {
        // A height around the grid can break a column's lines and widen it.
        if (natural_holds_wrapping_column(tree, ctx->arena, node))
            return (struct min_max_sizes_option){};
        bool widest = layout_unit_equal(enough, LAYOUT_UNIT_MAX);
        struct intrinsic_input input = {.epoch = info.epoch, .env = env, .max_content_only = widest};
        struct step_context child = step_context_cold_child(ctx, node);
        struct min_max_sizes_option sizes =
            cold_context_try_widths(cold, s->display, input, enough, &child, 0, budget);
        if (!sizes.some)
            return (struct min_max_sizes_option){};
        return (struct min_max_sizes_option){true, widest ? min_max_sizes_fixed(sizes.value.max_content)
                                                          : sizes.value};
    } else if (info.has_leaf) {
        struct layout_unit leaf_enough =
            layout_unit_compare(max, enough) <= 0 ? LAYOUT_UNIT_MAX : layout_unit_sub_sub(enough, edges);
        struct layout_unit_layout_unit_pair_option leaf =
            support_simple_leaf_intrinsic(tree, node, s, env, leaf_enough, cold->leaf_memos);
        if (!leaf.some)
            return (struct min_max_sizes_option){};
        content.min_content = layout_unit_add_add(leaf.value.first, edges);
        content.max_content = layout_unit_add_add(leaf.value.second, edges);
    } else if (cold_child_sized_by_tracks(s).at[0]) {
        return (struct min_max_sizes_option){};
    } else {
        content = min_max_sizes_fixed(edges);
    }
    return (struct min_max_sizes_option){true,
                                         {.min_content = support_unit_clamp(content.min_content, min, max),
                                          .max_content = support_unit_clamp(content.max_content, min, max)}};
}

// support.rs:983-1000
struct i64_option support_minimum_contribution(const struct step_context *ctx, struct node_key node,
                                               struct env_revision env, int64_t enough,
                                               struct cold_context *cold, struct job_budget *budget) {
    const struct style_box_style *cs = ctx->tree->style(ctx->tree->self, node);
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    struct layout_unit_option margin = support_signed_h_margin(cs, calc);
    if (!margin.some)
        return (struct i64_option){};
    int64_t margins = layout_unit_raw(margin.value);
    struct layout_unit_option_option own = support_own_minimum(cs, calc);
    if (!own.some)
        return (struct i64_option){};
    struct layout_unit minimum;
    if (own.value.some) {
        minimum = own.value.value;
    } else {
        struct min_max_sizes_option widths =
            support_item_widths(ctx, node, env, tracks_unit(enough - margins), cold, budget);
        if (!widths.some)
            return (struct i64_option){};
        minimum = widths.value.min_content;
    }
    return (struct i64_option){true, layout_unit_raw(minimum) + margins};
}

// support.rs:1003-1039
struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option
support_solve_childless_item(struct layout_tree *tree, struct node_key node,
                             const struct style_box_style *style, struct item_geometry *geometry,
                             bool is_leaf, struct layout_pages_pages_leaf_memo *memos) {
    const struct calc_table *calc = tree->calc_table(tree->self);
    if (is_leaf)
        return support_solve_leaf_grid_item(tree, node, style, &geometry->space, geometry->fit_inline, memos,
                                            calc);
    if (geometry->fit_inline) {
        if (cold_child_sized_by_tracks(style).at[0])
            return (
                struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option){};
        // An empty item's min-content and max-content sizes both consist
        // of its padding and border. Fit them before distributing free space.
        enum unit_diagnostic error;
        struct layout_unit_x2 boxed;
        if (!resolve_box_edges(style, constraint_space_padding_basis(&geometry->space), calc, &boxed, &error))
            return (
                struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option){};
        struct layout_unit edges = boxed.at[0];
        struct min_max_sizes sizes = {.min_content = edges, .max_content = edges};
        if (!item_geometry_resolve_inline_fit(geometry, style, (struct writing){},
                                              (struct min_max_sizes_option){true, sizes}, calc, &error))
            return (
                struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option){};
    }
    return support_solve_empty_grid_item(style, &geometry->space, calc);
}

// support.rs:1042-1050
static struct layout_unit_x4_layout_sides_layout_unit_x2_triple_option support_box_pad_edges(
    const struct style_box_style *cs, struct layout_unit_option basis_x, const struct calc_table *calc) {
    struct layout_sides border = style_box_style_padding_edge_inset(cs);
    enum unit_diagnostic error;
    struct layout_unit_x4_layout_unit_x2_pair padded;
    if (!resolve_pad_and_edges(&cs->padding, border, basis_x, calc, &padded, &error))
        return (struct layout_unit_x4_layout_sides_layout_unit_x2_triple_option){};
    return (struct layout_unit_x4_layout_sides_layout_unit_x2_triple_option){
        true, {padded.first, border, padded.second}};
}

// support.rs:1053-1114
struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option
support_solve_empty_grid_item(const struct style_box_style *cs, const struct constraint_space *space,
                              const struct calc_table *calc) {
    struct layout_unit_x4_layout_sides_layout_unit_x2_triple_option boxed =
        support_box_pad_edges(cs, space->percent_basis.at[0], calc);
    if (!boxed.some)
        return (struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option){};
    struct layout_unit_x4 pad = boxed.value.first;
    struct layout_unit_x2 edges = boxed.value.third;
    struct layout_unit_x2 min = edges;
    struct layout_unit_x2 max = {.at = {LAYOUT_UNIT_MAX, LAYOUT_UNIT_MAX}};
    struct layout_unit_option_x2 size = {};
    enum unit_diagnostic error;
    for (size_t a = 0; a < 2; a++) {
        if (!space->ignore_own_bounds.at[a]) {
            struct layout_unit_x2 limits;
            if (!constraint_space_border_limits(space, cs, a, edges.at[a], calc, &limits, &error))
                return (struct
                        layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option){};
            min.at[a] = limits.at[0];
            max.at[a] = limits.at[1];
        }
        if (space->fixed.at[a].some) {
            size.at[a] = (struct layout_unit_option){true, space->fixed.at[a].value.first};
        } else if (!space->ignore_own_size.at[a]) {
            struct layout_unit_option border;
            if (!constraint_space_border_size(space, cs, a, cs->size.at[a], edges.at[a], calc, &border,
                                              &error))
                return (struct
                        layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option){};
            if (border.some)
                size.at[a] =
                    (struct layout_unit_option){true, support_unit_clamp(border.value, min.at[a], max.at[a])};
        }
    }
    struct bool_x2 definite;
    for (size_t a = 0; a < 2; a++)
        definite.at[a] =
            size.at[a].some && (!space->fixed.at[a].some || space->fixed.at[a].value.second.value);
    struct ratio_aspect_ratio_option preferred;
    if (!ratio_aspect_ratio_preferred(cs->aspect_ratio, &preferred, &error))
        return (struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option){};
    if (preferred.some) {
        struct ratio_aspect_ratio r = preferred.value;
        if (!size.at[0].some && size.at[1].some && !space->ignore_own_size.at[0]) {
            size.at[0] = (struct layout_unit_option){
                true,
                support_unit_clamp(style_box_style_transfer_border_size(cs, r, edges, 0, size.at[1].value),
                                   min.at[0], max.at[0])};
            definite.at[0] = definite.at[1];
        }
        if (!size.at[0].some && !size.at[1].some) {
            if (!space->ignore_own_bounds.at[0])
                min.at[0] = support_unit_max(min.at[0], support_unit_min(style_box_style_transfer_border_size(
                                                                             cs, r, edges, 0, min.at[1]),
                                                                         max.at[0]));
            if (!space->ignore_own_bounds.at[0] && !layout_unit_equal(max.at[1], LAYOUT_UNIT_MAX))
                max.at[0] = support_unit_min(max.at[0], support_unit_max(style_box_style_transfer_border_size(
                                                                             cs, r, edges, 0, max.at[1]),
                                                                         min.at[0]));
        }
        if (!size.at[0].some && space->available.at[0].kind == AVAILABLE_DEFINITE) {
            size.at[0] = (struct layout_unit_option){
                true, support_unit_clamp(space->available.at[0].definite, min.at[0], max.at[0])};
            definite.at[0] = true;
        }
        if (size.at[0].some && !size.at[1].some) {
            size.at[1] = (struct layout_unit_option){
                true,
                support_unit_clamp(style_box_style_transfer_border_size(cs, r, edges, 1, size.at[0].value),
                                   min.at[1], max.at[1])};
            definite.at[1] = definite.at[0];
        }
    }
    struct layout_unit w;
    if (size.at[0].some) {
        w = size.at[0].value;
    } else if (space->available.at[0].kind == AVAILABLE_DEFINITE && !space->ignore_own_size.at[0]) {
        w = support_unit_clamp(space->available.at[0].definite, min.at[0], max.at[0]);
    } else {
        w = support_unit_clamp(edges.at[0], min.at[0], max.at[0]);
    }
    struct layout_unit h =
        size.at[1].some ? size.at[1].value : support_unit_clamp(edges.at[1], min.at[1], max.at[1]);
    enum height_proof proof = size.at[1].some && layout_unit_equal(size.at[1].value, h) && definite.at[1]
                                  ? HEIGHT_PROOF_DEFINITE
                                  : HEIGHT_PROOF_MEASURED;
    return (struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option){
        true, {w, h, types_physical_sides(pad), {}, proof}};
}

// support.rs:1118-1151
struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option
support_solve_leaf_grid_item(struct layout_tree *tree, struct node_key ch, const struct style_box_style *cs,
                             struct constraint_space *space, bool fit_inline,
                             struct layout_pages_pages_leaf_memo *leaf_memos, const struct calc_table *calc) {
    struct measure_leaf_mut_option src = tree->leaf_source(tree->self, ch);
    if (!src.some)
        return (struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option){};
    struct layout_unit_x4_layout_sides_layout_unit_x2_triple_option boxed =
        support_box_pad_edges(cs, space->percent_basis.at[0], calc);
    if (!boxed.some)
        return (struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option){};
    struct layout_unit_x4 pad = boxed.value.first;
    struct layout_sides border = boxed.value.second;
    struct layout_unit_x2 edges = boxed.value.third;
    if (fit_inline) {
        if (space->available.at[0].kind != AVAILABLE_DEFINITE)
            return (
                struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option){};
        struct layout_unit offer = space->available.at[0].definite;
        struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_option natural;
        enum leaf_failure failure;
        if (!leaf_measure_leaf_natural(tree, ch, src.value, space->env, leaf_memos, &natural, &failure))
            return (
                struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option){};
        if (!natural.some)
            return (
                struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option){};
        struct layout_unit_option min_w = natural.value.first;
        struct layout_unit max_w = natural.value.second;
        struct layout_unit fitted = layout_unit_add_add(max_w, edges.at[0]);
        if (layout_unit_compare(fitted, offer) > 0) {
            if (!min_w.some) {
                struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option cached =
                    leaf_measure_leaf_cached(tree, ch, src.value, space->env,
                                             (struct layout_unit_option_x2){}, leaf_memos);
                if (!cached.some)
                    return (
                        struct
                        layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option){};
                min_w = (struct layout_unit_option){true, cached.value.first};
            }
            fitted = support_unit_max(offer, layout_unit_add_add(min_w.value, edges.at[0]));
        }
        struct layout_unit_x2 limits;
        enum unit_diagnostic error;
        if (!constraint_space_border_limits(space, cs, 0, edges.at[0], calc, &limits, &error))
            return (
                struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option){};
        space->fixed.at[0] = (struct layout_unit_definite_pair_option){
            .some = true,
            .value = {.first = support_unit_clamp(fitted, limits.at[0], limits.at[1]),
                      .second = {.value = true}}};
    }
    struct layout_unit_x2_layout_unit_option_height_proof_triple_option simple =
        simple_measure_simple_leaf(tree, ch, src.value, space, edges, leaf_memos);
    if (!simple.some)
        return (struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option){};
    struct layout_unit w = simple.value.first.at[0];
    struct layout_unit h = simple.value.first.at[1];
    struct layout_unit_option baseline = {};
    if (simple.value.second.some)
        baseline = (struct layout_unit_option){
            true, cold_child_leaf_baseline(tree, ch, h, layout_unit_add_add(pad.at[0], border.top),
                                           simple.value.second.value)};
    return (struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option){
        true, {w, h, types_physical_sides(pad), baseline, simple.value.third}};
}
