// layout/block/src/simple_inline/intrinsic.rs
#include "../layout-block.h"

// The work of a question about `n` children: two units for each and two more.
static uint32_t intrinsic_work(uint32_t n) {
    return n > (UINT32_MAX - 2) / 2 ? UINT32_MAX : n * 2 + 2;
}

// `basis.map_or(fallback, Available::Definite)`.
static struct available intrinsic_available_or(struct layout_unit_option basis, struct available fallback) {
    return basis.some ? (struct available){.kind = AVAILABLE_DEFINITE, .definite = basis.value} : fallback;
}

// The question of one child, as the closure of the Rust does it.
struct intrinsic_child_find {
    enum style_display display;
    struct node_key node;
    struct intrinsic_input input;
    struct layout_unit enough;
    const struct step_context *ctx;
    uint8_t depth;
    struct job_budget *budget;
};

// intrinsic.rs:172-191
static struct min_max_sizes_option intrinsic_find_child(void *context, struct cold_context *cold) {
    struct intrinsic_child_find *f = context;
    switch (f->display) {
    case STYLE_DISPLAY_BLOCK:
        return intrinsic_try_answer_cold_block_intrinsic(f->node, &f->input, f->enough, f->ctx, cold,
                                                         f->budget, (uint8_t)(f->depth + 1));
    case STYLE_DISPLAY_FLEX:
    case STYLE_DISPLAY_GRID:
    case STYLE_DISPLAY_GRID_LANES: {
        struct step_context child_ctx = step_context_cold_child(f->ctx, f->node);
        return cold_context_try_widths(cold, f->display, f->input, f->enough, &child_ctx, f->depth,
                                       f->budget);
    }
    default:
        return (struct min_max_sizes_option){};
    }
}

// intrinsic.rs:11-219
struct min_max_sizes_option intrinsic_try_answer_cold_block_intrinsic(
    struct node_key node, const struct intrinsic_input *inp, struct layout_unit enough,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth) {
    if (depth >= cold_context_depth(cold))
        return (struct min_max_sizes_option){};
    if (budget->remaining < ((uint32_t)depth + 1) * 8) {
        cold_context_mark_transient_decline(cold);
        return (struct min_max_sizes_option){};
    }
    struct constraint_space sp = intrinsic_input_constraint_space(inp);
    if (!writing_equal(sp.writing, (struct writing){}) || sp.orthogonal_flow || sp.fragmentainer.some
        || sp.incoming_break.some || sp.exclusions.some)
        return (struct min_max_sizes_option){};
    struct layout_tree *tree = ctx->tree;
    struct node_info info = tree->node_info(tree->self, node);
    const struct style_box_style *s = info.style;
    if (s->display != STYLE_DISPLAY_BLOCK || !writing_equal(s->writing, (struct writing){})
        || s->block != nullptr || style_box_style_uses_ratio(s)
        || style_box_style_uses_intrinsic_keyword(s, 0) || info.has_text || info.has_leaf
        || info.deps.nan_lengths != 0 || info.deps.viewport != 0
        || tree->text_style(tree->self, node)->properties.some)
        return (struct min_max_sizes_option){};
    const struct calc_table *calc = tree->calc_table(tree->self);
    struct geometry_metrics metrics;
    enum unit_diagnostic error;
    if (!geometry_metrics_new(s, &sp, calc, &metrics, &error))
        return (struct min_max_sizes_option){};
    struct node_key_list kids = info.children;
    uint32_t needed = intrinsic_work(kids.count);
    if (budget->remaining < needed) {
        cold_context_mark_transient_decline(cold);
        return (struct min_max_sizes_option){};
    }
    struct layout_unit_option_x2 basis;
    basis.at[0] = geometry_metrics_inner(&metrics, 0);
    basis.at[1] = geometry_metrics_child_block_basis(&metrics, &sp);
    if (!basis.at[1].some)
        basis.at[1] = geometry_metrics_cell_height(&metrics, s, calc);
    struct available_x2 avail = {
        {intrinsic_available_or(basis.at[0], sp.available.at[0]),
         intrinsic_available_or(basis.at[1], (struct available){.kind = AVAILABLE_MAX_CONTENT})}};
    struct constraint_space child_max_sp = constraint_space_default();
    child_max_sp.available =
        (struct available_x2){{{.kind = AVAILABLE_MAX_CONTENT}, {.kind = AVAILABLE_MAX_CONTENT}}};
    child_max_sp.percent_basis = basis;
    child_max_sp.writing = (struct writing){};
    child_max_sp.env = sp.env;
    struct constraint_space child_ask_sp = constraint_space_default();
    child_ask_sp.available = avail;
    child_ask_sp.percent_basis = basis;
    child_ask_sp.writing = (struct writing){};
    child_ask_sp.env = sp.env;
    bool allow_leaf = cold_context_has_builtin_leaf(cold);
    struct min_max_sizes intrinsics = {};
    uint32_t visited = 0;

    EACH (kid, kids) {
        struct node_key ch = *kid;
        struct node_info cinfo = tree->node_info(tree->self, ch);
        const struct style_box_style *cs = cinfo.style;
        // A box that is not made has no position either.
        if (cs->display == STYLE_DISPLAY_CONTENTS)
            return (struct min_max_sizes_option){};
        if (cs->display == STYLE_DISPLAY_NONE || geometry_positioned(cs))
            continue;
        if (cs->block != nullptr || geometry_is_inline(cs) || cs->float_ != FLOAT_SIDE_NONE
            || !writing_equal(cs->writing, (struct writing){})
            || (cs->part.some && cs->part.value == BOX_PART_RENDERED_LEGEND)
            || cs->display == STYLE_DISPLAY_TABLE || style_box_style_uses_intrinsic_keyword(cs, 0)
            || (leaf_sizing_is_replaced(cs->leaf_sizing) && !style_box_style_has_given_sizes(cs))
            || cinfo.has_text || cinfo.deps.nan_lengths != 0 || cinfo.deps.viewport != 0)
            return (struct min_max_sizes_option){};
        struct layout_sides m;
        if (!geometry_sides(cs->margin, geometry_metrics_inner(&metrics, 0), calc, &m, &error))
            return (struct min_max_sizes_option){};
        struct layout_unit margins = layout_unit_add_add(m.left, m.right);
        struct layout_unit inner_enough = layout_unit_sub_sub(enough, metrics.edges.at[0]);
        inner_enough = layout_unit_sub_sub(inner_enough, margins);
        struct geometry_metrics cm;
        if (!geometry_metrics_new(cs, &child_max_sp, calc, &cm, &error))
            return (struct min_max_sizes_option){};
        struct min_max_sizes contribution;
        if (cinfo.children.count == 0) {
            if (cinfo.has_leaf) {
                if (!allow_leaf || style_box_style_uses_ratio(cs) || cs->leaf_sizing.kind == LEAF_SIZING_BLOCK
                    || tree->text_style(tree->self, ch)->properties.some)
                    return (struct min_max_sizes_option){};
                if (cm.size.at[0].some && !cm.grows.at[0]) {
                    contribution = min_max_sizes_fixed(cm.size.at[0].value);
                } else {
                    struct measure_leaf_mut_option leaf = tree->leaf_source(tree->self, ch);
                    struct measure_leaf *src = leaf.some ? leaf.value : nullptr;
                    if (!src)
                        return (struct min_max_sizes_option){};
                    struct layout_unit min_w, max_w;
                    if (layout_unit_compare(inner_enough, LAYOUT_UNIT_ZERO) >= 0
                        && src->natural_block_is_final(src->self)) {
                        struct min_max_sizes widest =
                            geometry_metrics_inline_contribution(&cm, min_max_sizes_fixed(LAYOUT_UNIT_MAX));
                        struct layout_unit leaf_enough =
                            layout_unit_compare(widest.min_content, inner_enough) <= 0
                                ? LAYOUT_UNIT_MAX
                                : layout_unit_sub_sub(inner_enough, cm.edges.at[0]);
                        struct layout_unit_layout_unit_pair_option over =
                            memo_measure_leaf_over(tree, ch, src, sp.env, leaf_enough, cold->leaf_memos);
                        if (!over.some)
                            return (struct min_max_sizes_option){};
                        min_w = over.value.first;
                        max_w = over.value.second;
                    } else {
                        struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option measured =
                            leaf_measure_leaf_cached(tree, ch, src, sp.env, (struct layout_unit_option_x2){},
                                                     cold->leaf_memos);
                        if (!measured.some)
                            return (struct min_max_sizes_option){};
                        min_w = measured.value.first;
                        max_w = measured.value.second;
                    }
                    contribution = geometry_metrics_inline_contribution(
                        &cm, (struct min_max_sizes){
                                 .min_content = inp->max_content_only ? LAYOUT_UNIT_ZERO : min_w,
                                 .max_content = max_w,
                             });
                }
            } else {
                if (!(cs->display == STYLE_DISPLAY_BLOCK || cs->display == STYLE_DISPLAY_FLEX
                      || cs->display == STYLE_DISPLAY_GRID || cs->display == STYLE_DISPLAY_GRID_LANES)
                    || cold_child_sized_by_tracks(cs).at[0] || style_box_style_uses_ratio(cs)
                    || cs->block != nullptr || tree->text_style(tree->self, ch)->properties.some)
                    return (struct min_max_sizes_option){};
                contribution = geometry_metrics_inline_contribution(&cm, (struct min_max_sizes){});
            }
        } else {
            if (cinfo.has_leaf)
                return (struct min_max_sizes_option){};
            struct layout_unit_option_x2 child_basis =
                constraint_space_normalize_for(&child_ask_sp, cinfo.deps, cinfo.hints).percent_basis;
            struct intrinsic_input child_inp = constraint_space_intrinsic_input(&child_ask_sp, cinfo.epoch);
            child_inp.percent_basis = child_basis;
            child_inp.max_content_only = inp->max_content_only;
            struct intrinsic_child_find find = {
                .display = cs->display,
                .node = ch,
                .input = child_inp,
                .enough = inner_enough,
                .ctx = ctx,
                .depth = depth,
                .budget = budget,
            };
            struct min_max_sizes_option v;
            if (!child_inp.percent_basis.at[0].some && !child_inp.percent_basis.at[1].some
                && cold_context_edits(cold)) {
                v = cold_context_kept_widths(cold, ch, inner_enough, inp->max_content_only,
                                             intrinsic_find_child, &find);
            } else {
                v = intrinsic_find_child(&find, cold);
            }
            if (!v.some)
                return (struct min_max_sizes_option){};
            struct min_max_sizes child_sizes = {
                .min_content = layout_unit_sub_sub(v.value.min_content, cm.edges.at[0]),
                .max_content = layout_unit_sub_sub(v.value.max_content, cm.edges.at[0]),
            };
            contribution = geometry_metrics_inline_contribution(&cm, child_sizes);
        }
        intrinsics.min_content = MAX_OF(layout_unit_compare, intrinsics.min_content,
                                        layout_unit_add_add(contribution.min_content, margins));
        intrinsics.max_content = MAX_OF(layout_unit_compare, intrinsics.max_content,
                                        layout_unit_add_add(contribution.max_content, margins));
        visited++;
    }

    job_budget_charge(budget, intrinsic_work(visited));
    struct min_max_sizes result;
    if (!geometry_metrics_inline_contribution_for(&metrics, s, &sp, calc, intrinsics, &result, &error))
        return (struct min_max_sizes_option){};
    return (struct min_max_sizes_option){true, result};
}
