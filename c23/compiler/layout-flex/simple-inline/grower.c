// layout/flex/src/simple_inline/grower.rs
#include "../layout-flex.h"

enum : uint8_t { GROWER_LEVELS = 16 };

static bool grower_adds_up(struct layout_tree *tree, struct node_key node, uint8_t levels);

static bool grower_px(struct length_value v) {
    return v.kind == LENGTH_VALUE_PX;
}

static bool grower_px_or_auto(struct length_value v) {
    return grower_px(v) || length_value_is_auto(v);
}

// grower.rs:12-18
bool grower_lays_out_once(struct layout_tree *tree, struct node_key_list kids, struct node_key node) {
    const struct style_box_style *s = tree->style(tree->self, node);
    uint32_t growing = 0;
    EACH (ch, kids)
        growing += support_grows(tree, *ch) ? 1 : 0;
    return s->flex_grow >= 1.0f && growing == 1 && length_value_is_auto(s->size.at[1])
           && length_value_is_auto(s->max_size.at[1]) && grower_adds_up(tree, node, GROWER_LEVELS);
}

// grower.rs:22-57
// Whether `node` is a column whose content height `content_height` can add up: no item reads the
// height the column is given.
static bool grower_adds_up(struct layout_tree *tree, struct node_key node, uint8_t levels) {
    const struct style_box_style *s = tree->style(tree->self, node);
    if (!(s->display == STYLE_DISPLAY_FLEX && style_flex_direction_is_column(s->flex_direction)
          && s->flex_wrap == STYLE_FLEX_WRAP_NOWRAP && s->writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB
          && !style_box_style_uses_ratio(s) && grower_px_or_auto(s->min_size.at[1]) && grower_px(s->gap.at[1])
          && layout_unit_equal(style_box_style_gutter_extent(s, 1), LAYOUT_UNIT_ZERO)))
        return false;
    struct node_key_list kids = tree->children(tree->self, node);
    EACH (ch, kids) {
        struct node_info info = tree->node_info(tree->self, *ch);
        const struct style_box_style *cs = info.style;
        if (cs->display == STYLE_DISPLAY_NONE || !natural_in_flow(cs))
            continue;
        // The heights of a vertical box are its inline sizes.
        if (cs->writing.mode != TYPES_WRITING_MODE_HORIZONTAL_TB
            || !(grower_px_or_auto(cs->flex_basis) && grower_px_or_auto(cs->size.at[1])
                 && grower_px_or_auto(cs->min_size.at[1]) && grower_px_or_auto(cs->max_size.at[1])))
            return false;
        bool automatic = length_value_is_auto(cs->flex_basis) && length_value_is_auto(cs->size.at[1]);
        bool fits;
        if (cs->flex_grow == 0.0f)
            fits = !automatic || !natural_info_may_read_basis(&info, 1);
        else if (automatic)
            fits = levels > 0 && length_value_is_auto(cs->max_size.at[1])
                   && grower_adds_up(tree, *ch, levels - 1);
        else
            fits = !style_box_style_uses_ratio(cs) && !style_box_style_automatic_content_minimum(cs, 1)
                   && layout_unit_equal(style_box_style_gutter_extent(cs, 1), LAYOUT_UNIT_ZERO);
        if (!fits)
            return false;
    }
    return true;
}

// grower.rs:62-106
struct layout_unit_option grower_content_height(struct layout_tree *tree, const struct fragment_arena *arena,
                                                struct fragment_id id) {
    const struct calc_table *calc = tree->calc_table(tree->self);
    const struct fragment *f = fragment_arena_get(arena, id);
    const struct style_box_style *s = tree->style(tree->self, f->node);
    struct layout_unit edge_top = layout_unit_add_add(f->padding.top, f->border.top);
    struct layout_unit edge_bottom = layout_unit_add_add(f->padding.bottom, f->border.bottom);
    struct layout_unit edge_left = layout_unit_add_add(f->padding.left, f->border.left);
    struct layout_unit edge_right = layout_unit_add_add(f->padding.right, f->border.right);
    struct layout_unit vertical = layout_unit_add_add(edge_top, edge_bottom);
    struct layout_unit width = layout_unit_sub_sub(layout_unit_sub_sub(f->size.width, edge_left), edge_right);
    int64_t sum = layout_unit_raw(vertical);
    int64_t items = 0;
    bool shrinks = false;
    size_t children = child_list_len(&f->children);
    for (size_t i = 0; i < children; i++) {
        struct fragment_id child = child_list_get(&f->children, i).value.fragment;
        const struct fragment *c = fragment_arena_get(arena, child);
        const struct style_box_style *cs = tree->style(tree->self, c->node);
        if (cs->display == STYLE_DISPLAY_NONE || !natural_in_flow(cs))
            continue;
        items += 1;
        shrinks |= cs->flex_shrink > 0.0f;
        const struct length_value margins[2] = {cs->margin.at[0], cs->margin.at[2]};
        for (size_t m = 0; m < 2; m++) {
            struct layout_unit_option margin = {};
            enum unit_diagnostic error = {};
            if (!resolve_length(margins[m], (struct layout_unit_option){true, width}, calc, &margin, &error))
                return (struct layout_unit_option){};
            sum += margin.some ? layout_unit_raw(margin.value) : 0;
        }
        struct layout_unit height = c->size.height;
        if (cs->flex_grow != 0.0f) {
            struct layout_unit c_top = layout_unit_add_add(c->padding.top, c->border.top);
            struct layout_unit c_bottom = layout_unit_add_add(c->padding.bottom, c->border.bottom);
            struct layout_unit c_vertical = layout_unit_add_add(c_top, c_bottom);
            struct layout_unit_option_option flex_basis = geometry_resolve_border_axis(
                cs->flex_basis, (struct layout_unit_option){}, cs->box_sizing, c_vertical, calc);
            if (!flex_basis.some)
                return (struct layout_unit_option){};
            struct layout_unit_option_option size = geometry_resolve_border_axis(
                cs->size.at[1], (struct layout_unit_option){}, cs->box_sizing, c_vertical, calc);
            if (!size.some)
                return (struct layout_unit_option){};
            struct layout_unit_option base_option = flex_basis.value.some ? flex_basis.value : size.value;
            struct layout_unit base;
            if (base_option.some) {
                base = base_option.value;
            } else {
                struct layout_unit_option content = grower_content_height(tree, arena, child);
                if (!content.some)
                    return (struct layout_unit_option){};
                base = content.value;
            }
            struct layout_unit_option_option max_size = geometry_resolve_border_axis(
                cs->max_size.at[1], (struct layout_unit_option){}, cs->box_sizing, c_vertical, calc);
            if (!max_size.some)
                return (struct layout_unit_option){};
            if (max_size.value.some)
                base = MIN_OF(layout_unit_compare, base, max_size.value.value);
            struct layout_unit_option_option min_size = geometry_resolve_border_axis(
                cs->min_size.at[1], (struct layout_unit_option){}, cs->box_sizing, c_vertical, calc);
            if (!min_size.some)
                return (struct layout_unit_option){};
            height = min_size.value.some ? MAX_OF(layout_unit_compare, base, min_size.value.value) : base;
        }
        sum += layout_unit_raw(height);
    }
    struct layout_unit_option gap = {};
    enum unit_diagnostic error = {};
    if (!resolve_length(s->gap.at[1], (struct layout_unit_option){}, calc, &gap, &error) || !gap.some)
        return (struct layout_unit_option){};
    int64_t gaps = items - 1 > 0 ? items - 1 : 0;
    sum += layout_unit_raw(gap.value) * gaps;
    // Items that shrank fill the column.
    if (shrinks && sum >= layout_unit_raw(f->size.height))
        return (struct layout_unit_option){};
    return (struct layout_unit_option){true, layout_sum_saturate_to_unit(layout_sum_from_raw(sum))};
}

// grower.rs:112-191
struct bool_option grower_lay_out_grower(size_t idx, struct simple_item *it, struct simple_line *line,
                                         struct layout_flex_support_prebuilt_guard *guard,
                                         const struct container_metrics *m, struct env_revision env,
                                         const struct step_context *ctx, const struct calc_table *calc,
                                         struct cold_context *cold, struct job_budget *budget,
                                         uint8_t depth) {
    struct layout_tree *tree = ctx->tree;
    const struct fragment_arena *arena = ctx->arena;
    struct fragment_id_option prev = cold->prev;
    const struct style_box_style *cs = tree->style(tree->self, it->node);
    int64_t siblings = line->hyp_sum - layout_unit_raw(it->hypothetical);
    if (!m->c_inner.at[1].some)
        return (struct bool_option){};
    int64_t left = layout_unit_raw(m->c_inner.at[1].value) - siblings;
    // Content that was taller than that the last time most likely still is.
    bool outgrew = false;
    if (prev.some) {
        struct fragment_id_epoch_pair_option earlier =
            fragment_arena_prev_child_at(arena, prev.value, idx, it->node);
        if (earlier.some) {
            struct layout_unit height = fragment_arena_get(arena, earlier.value.first)->size.height;
            outgrew = layout_unit_raw(height) > left + layout_unit_raw(it->edges.at[1]);
        }
    }
    struct layout_unit_option content = {};
    struct size_size_size_size_tuple mark = cold_context_obs_mark(cold);
    bool ran = false;
    if (left >= layout_unit_raw(it->hypothetical) && !outgrew) {
        it->target = geometry_unit(left);
        struct constraint_space space =
            support_child_layout_space(env, m, it, true, (struct layout_unit_option){});
        struct fragment_id_option id = patch_resolve_flex_child_container(
            it, idx, &space, prev, (struct fragment_id_option){}, ctx, calc, cold, budget, depth);
        if (!id.some)
            return (struct bool_option){};
        bool settled = simple_item_read_layout(it, arena, id.value, cs);
        layout_flex_support_prebuilt_guard_set(guard, idx, id.value);
        ran = it->obs_serial != 0;
        if (!settled)
            return (struct bool_option){};
        content = grower_content_height(tree, arena, id.value);
    }
    bool settled =
        content.some
        && layout_unit_compare(content.value, layout_unit_add_add(it->target, it->edges.at[1])) <= 0;
    if (!content.some) {
        struct node_info info = tree->node_info(tree->self, it->node);
        simple_item_set_reads_definite_main(it, natural_info_may_read_basis(&info, 1));
        struct layout_unit_option cross = opt_u_get(it->cross_known);
        if (!cross.some)
            return (struct bool_option){};
        struct constraint_space space = support_child_layout_space(env, m, it, false, cross);
        space.percent_basis = m->item_basis;
        struct fragment_id_option again = guard->ids->at[idx];
        struct fragment_id_option id =
            patch_resolve_flex_child_container(it, idx, &space, prev, again, ctx, calc, cold, budget, depth);
        if (!id.some)
            return (struct bool_option){};
        // An earlier layout has its records. Those of the run just given up would replace them.
        if (ran && it->obs_serial == 0)
            cold_context_truncate_obs(cold, mark);
        bool laid_out = simple_item_read_layout(it, arena, id.value, cs);
        layout_flex_support_prebuilt_guard_set(guard, idx, id.value);
        if (!laid_out || it->prebuilt_proof == HEIGHT_PROOF_UNPROVED)
            return (struct bool_option){};
        content = (struct layout_unit_option){true, it->prebuilt_size.at[1]};
    }
    struct layout_unit height;
    if (settled) {
        height = it->target;
    } else {
        if (!content.some)
            return (struct bool_option){};
        height = layout_unit_sub_sub(content.value, it->edges.at[1]);
        height = MAX_OF(layout_unit_compare, height, LAYOUT_UNIT_ZERO);
    }
    if (style_box_style_automatic_content_minimum(cs, 1)) {
        simple_item_set_needs_auto_min(it, false);
        it->min_content_main = settled ? LAYOUT_UNIT_ZERO : height;
    }
    if (!simple_item_basis_definite(it))
        it->base = height;
    struct layout_unit hyp = MAX_OF(layout_unit_compare, it->base, it->min_content_main);
    line->hyp_sum = siblings + layout_unit_raw(hyp);
    if (!layout_unit_equal(hyp, it->base))
        line->grow_clamped += 1;
    it->hypothetical = hyp;
    it->target = hyp;
    return (struct bool_option){true, settled};
}
