// layout/flex/src/simple_inline.rs
#include "layout-flex.h"

// The bound of a base size: `base >= (most - edge).max(ZERO)`.
struct base_fits {
    struct layout_unit base;
    struct layout_unit edge;
};

static bool base_fits_most(void *context, struct layout_unit most) {
    const struct base_fits *f = context;
    struct layout_unit held =
        MAX_OF(layout_unit_compare, layout_unit_sub_sub(most, f->edge), LAYOUT_UNIT_ZERO);
    return layout_unit_compare(f->base, held) >= 0;
}

// The children that a run answers for: the in-flow ones and the absolutely positioned ones.
struct child_count {
    size_t n, abs_count;
};

static size_t child_count_total(void *context) {
    const struct child_count *c = context;
    return c->n + c->abs_count;
}

// `edge(last)` of the Rust: the last item of the line when `last`, else the first.
static size_t line_edge(const struct simple_line *line, bool last) {
    return last ? line->end - 1 : line->start;
}

// `origin[1] + unit(line.offset) + line.baseline?`
static struct layout_unit_option line_baseline_y(struct layout_unit origin_y,
                                                 const struct simple_line *line) {
    if (!line->baseline.some)
        return (struct layout_unit_option){};
    struct layout_unit y = layout_unit_add_add(origin_y, geometry_unit(line->offset));
    return (struct layout_unit_option){true, layout_unit_add_add(y, line->baseline.value)};
}

static int64_t max64(int64_t a, int64_t b) {
    return a > b ? a : b;
}

// Whether the cross size of an item that is not yet known becomes definite with its line's
// size. Asked only when the item was laid out at its own size, as the Rust does: the answer
// is memoized in the arena.
static bool became_definite(struct simple_item *it, const struct step_context *ctx, struct cold_context *cold,
                            size_t b) {
    return !opt_u_is_some(it->cross_known)
           && support_reads_incoming_percent(ctx, cold, it->node, b, b == 1 && !opt_u_is_some(it->max.at[1]));
}

// layout/flex/src/simple_inline.rs:42-1244
struct fragment_id_option simple_inline_solve_simple_flex_items(
    struct node_key node, const struct node_info *info, const struct constraint_space *space,
    struct space_id_epoch_pair_option key, const struct step_context *ctx, struct cold_context *cold,
    struct job_budget *budget, uint8_t depth, const struct container_metrics *m,
    struct simple_item_list *items, struct layout_flex_support_prebuilt_guard *guard) {
    struct layout_tree *tree = ctx->tree;
    const struct style_box_style *s = info->style;
    struct node_key_list kids = info->children;
    const struct calc_table *calc = tree->calc_table(tree->self);
    size_t a = m->a, b = m->b;
    bool single_line = s->flex_wrap == STYLE_FLEX_WRAP_NOWRAP;
    struct layout_unit_option wrap_limit = m->c_inner.at[a];
    struct fragment_id_option prev = cold->prev;

    struct simple_line_list lines = {};
    PUSH(&lines, (struct simple_line){});
    // The widest item that fits its content to the width a row takes from its items.
    int64_t widest_fit = INT64_MIN;
    size_t n = 0;
    // An item to lay out once its siblings are measured.
    struct size_option grower = {};
    // Whether a definite height would leave every item as it is laid out here.
    bool proved = true;
    bool shares_baselines = false;
    bool stretches_container = false;

    for (uint32_t k = 0; k < kids.count; k++) {
        struct node_key ch = kids.at[k];
        struct node_info cinfo = tree->node_info(tree->self, ch);
        const struct style_box_style *cs = cinfo.style;
        if (cs->display == STYLE_DISPLAY_NONE || cs->position == STYLE_POSITION_ABSOLUTE)
            continue;
        if (cs->flex_outset)
            return (struct fragment_id_option){};
        enum style_align_items item_align = style_box_style_alignment_in(cs, s);
        struct subtree_deps cdeps = cinfo.deps;
        bool has_kids = cinfo.children.count != 0;
        struct measure_leaf *leaf_src = nullptr;
        if (!has_kids && cinfo.has_leaf) {
            struct measure_leaf_mut_option leaf = tree->leaf_source(tree->self, ch);
            if (leaf.some)
                leaf_src = leaf.value;
        }
        struct simple_box own = {};
        if (!simple_box_resolve(&own, cs, m->item_basis, m->item_basis.at[0],
                                (struct bool_x2){{false, false}}, calc))
            return (struct fragment_id_option){};
        struct layout_unit_x4 padding = own.padding;
        struct layout_unit_x2 edges = own.edges;
        struct layout_unit_x2 min = own.min;
        struct layout_unit_option_x2 max = own.max;
        struct layout_unit_option_x2 size = own.size;
        struct layout_unit_x4 margin = {
            {LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO}};
        uint8_t auto_margin = 0;
        if (!resolve_all_zero_edges(&cs->margin)) {
            struct layout_unit_option_x4 bases = {
                {m->item_basis.at[0], m->item_basis.at[0], m->item_basis.at[0], m->item_basis.at[0]}};
            struct layout_unit_option_x4 mv = {};
            enum unit_diagnostic err;
            if (!resolve_lengths_4(cs->margin, bases, calc, &mv, &err))
                return (struct fragment_id_option){};
            struct layout_unit_x4 mm = {};
            for (size_t side = 0; side < 4; side++) {
                if (length_value_is_auto(cs->margin.at[side]))
                    auto_margin |= (uint8_t)(1u << side);
                else
                    mm.at[side] = mv.at[side].some ? mv.at[side].value : LAYOUT_UNIT_ZERO;
            }
            margin = mm;
        }
        bool cross_auto =
            b == 0 ? (auto_margin & ((1 << 3) | (1 << 1))) != 0 : (auto_margin & ((1 << 0) | (1 << 2))) != 0;
        bool stretch = (item_align == STYLE_ALIGN_ITEMS_STRETCH || item_align == STYLE_ALIGN_ITEMS_NORMAL)
                       && length_value_is_auto(cs->size.at[b]) && !cross_auto;
        if (!stretch && item_align == STYLE_ALIGN_ITEMS_BASELINE)
            shares_baselines = true;
        struct ratio_aspect_ratio_option pref_ratio = {};
        if (!has_kids && leaf_src == nullptr && cs->aspect_ratio.some) {
            enum unit_diagnostic err;
            if (!ratio_aspect_ratio_preferred(cs->aspect_ratio, &pref_ratio, &err))
                return (struct fragment_id_option){};
        }
        if (pref_ratio.some && a == 1 && !m->c_definite.at[0] && !size.at[0].some)
            return (struct fragment_id_option){};
        struct simple_item *it = &items->at[n];
        it->node = ch;
        it->padding = types_physical_sides(padding);
        it->border = cs->border;
        it->edges = edges;
        it->margin = margin;
        it->min = min;
        it->max = (struct opt_u_x2){{opt_u_from_opt(max.at[0]), opt_u_from_opt(max.at[1])}};
        it->size = (struct opt_u_x2){{opt_u_from_opt(size.at[0]), opt_u_from_opt(size.at[1])}};
        it->align = item_align;
        it->child_display = cs->display == STYLE_DISPLAY_INLINE ? STYLE_DISPLAY_BLOCK : cs->display;
        it->flags = 0;
        it->tried = OPT_U_NONE;
        it->obs_flags = 0;
        it->obs_serial = 0;
        it->sides = auto_margin;
        simple_item_set_stretch(it, stretch);
        stretches_container |= stretch && has_kids;
        simple_item_set_is_leaf(it, leaf_src != nullptr);
        simple_item_set_is_container(it, has_kids);
        simple_item_set_has_ratio(it, pref_ratio.some);
        bool any_inset = false;
        for (size_t side = 0; side < 4; side++)
            any_inset |= cs->inset.at[side].kind != LENGTH_VALUE_AUTO;
        simple_item_set_has_rel_inset(it, cs->position == STYLE_POSITION_RELATIVE && any_inset);
        it->grow = cs->flex_grow;
        it->shrink = cs->flex_shrink;

        struct layout_unit_option explicit_basis = {};
        if (!length_value_is_auto(cs->flex_basis)) {
            struct layout_unit_option resolved = {};
            enum unit_diagnostic err;
            if (!resolve_length(cs->flex_basis, m->item_basis.at[a], calc, &resolved, &err))
                return (struct fragment_id_option){};
            if (resolved.some) {
                struct layout_unit clamped = MAX_OF(layout_unit_compare, resolved.value, LAYOUT_UNIT_ZERO);
                if (cs->box_sizing == STYLE_BOX_SIZING_BORDER_BOX)
                    clamped = MAX_OF(layout_unit_compare, layout_unit_sub_sub(clamped, edges.at[a]),
                                     LAYOUT_UNIT_ZERO);
                explicit_basis = (struct layout_unit_option){true, clamped};
            }
        }
        struct layout_unit_option specified = {};
        if (size.at[a].some)
            specified = (struct layout_unit_option){true, layout_unit_sub_sub(size.at[a].value, edges.at[a])};
        struct layout_unit_option offer = {};
        if (m->c_inner.at[b].some)
            offer = (struct layout_unit_option){true,
                                                geometry_unit((int64_t)layout_unit_raw(m->c_inner.at[b].value)
                                                              - simple_item_margin_sum(it, b))};
        struct layout_unit_option cross_known = size.at[b];
        if (!cross_known.some && offer.some && stretch && single_line && m->c_definite.at[b])
            cross_known = offer;
        if (cross_known.some)
            cross_known.value = simple_item_clamp(it, b, cross_known.value);
        // A column item that is not stretched, or whose line is not yet sized, fits its content
        // (CSS Sizing 3 §5.2.1): its intrinsic widths, read without a layout.
        if (!cross_known.some && offer.some && b == 0 && has_kids && !(stretch && single_line)) {
            struct layout_unit_option max_w =
                support_held_max_content_width(it, m, space->env, ctx, cold, budget, depth);
            bool fits = !(cs->size.at[0].kind == LENGTH_VALUE_KEYWORD
                          && cs->size.at[0].keyword == SIZE_KEYWORD_MAX_CONTENT);
            if (!max_w.some) {
                cold_context_note_misfit(cold, node);
                return (struct fragment_id_option){};
            }
            if (layout_unit_compare(max_w.value, offer.value) > 0 && fits) {
                struct env_revision_layout_unit_option_pair env_basis = {space->env, m->item_basis.at[0]};
                struct layout_unit_option min_w =
                    intrinsic_content_width_over(ch, env_basis, offer.value, ctx, cold, budget, depth);
                cross_known = (struct layout_unit_option){};
                if (min_w.some) {
                    simple_item_set_takes_widest(it, false);
                    simple_item_set_takes_offer(it, layout_unit_compare(min_w.value, offer.value) <= 0);
                    if (layout_unit_compare(min_w.value, offer.value) > 0)
                        it->nat_min_w = layout_unit_sub_sub(min_w.value, edges.at[0]);
                    cross_known = (struct layout_unit_option){
                        true,
                        simple_item_clamp(it, 0, MAX_OF(layout_unit_compare, min_w.value, offer.value))};
                }
            } else {
                cross_known = max_w;
            }
        } else if (!cross_known.some && !offer.some && b == 0 && has_kids
                   && style_box_style_fits_content(cs)) {
            cross_known = support_held_max_content_width(it, m, space->env, ctx, cold, budget, depth);
        }
        // A wrapped column fits an auto-width item before stretching the line.
        if (a == 1 && !single_line && !cross_known.some && (has_kids || pref_ratio.some))
            return (struct fragment_id_option){};
        it->cross_known = opt_u_from_opt(cross_known);
        // A percentage basis that does not resolve is `content`, which leaves the item's own
        // size out (CSS Flexbox 1 §7.2.3).
        if (!explicit_basis.some && !length_value_is_auto(cs->flex_basis) && size.at[a].some)
            return (struct fragment_id_option){};
        struct layout_unit_option opt_base = explicit_basis;
        if (!opt_base.some && length_value_is_auto(cs->flex_basis))
            opt_base = specified;
        if (!opt_base.some && pref_ratio.some && cross_known.some)
            opt_base = (struct layout_unit_option){
                true, MAX_OF(layout_unit_compare,
                             layout_unit_sub_sub(
                                 support_ratio_transfer(pref_ratio.value, cs, edges, a, cross_known.value),
                                 edges.at[a]),
                             LAYOUT_UNIT_ZERO)};
        simple_item_set_basis_definite(it, opt_base.some);
        bool automatic_min = style_box_style_automatic_content_minimum(cs, a);
        struct layout_unit min_content_main =
            automatic_min ? LAYOUT_UNIT_ZERO : layout_unit_sub_sub(min.at[a], edges.at[a]);
        // The automatic minimum of a box with a ratio and both sizes is at least the size that
        // the other gives, and at most its own. Only between the two does its content count.
        if (automatic_min && (has_kids || leaf_src != nullptr) && cs->aspect_ratio.some
            && !leaf_sizing_ratio_from_host(cs->leaf_sizing)) {
            if (size.at[a].some && size.at[b].some) {
                struct ratio_aspect_ratio_option r = {};
                enum unit_diagnostic err;
                if (!ratio_aspect_ratio_preferred(cs->aspect_ratio, &r, &err))
                    return (struct fragment_id_option){};
                if (r.some) {
                    if (layout_unit_compare(support_ratio_transfer(r.value, cs, edges, a, size.at[b].value),
                                            size.at[a].value)
                        >= 0) {
                        automatic_min = false;
                        min_content_main = layout_unit_sub_sub(size.at[a].value, edges.at[a]);
                    } else if (!leaf_sizing_is_replaced(cs->leaf_sizing)) {
                        return (struct fragment_id_option){};
                    }
                }
            }
        }
        if (pref_ratio.some) {
            struct ratio_aspect_ratio r = pref_ratio.value;
            if (!opt_base.some && !cross_known.some
                && (layout_unit_compare(support_ratio_transfer(r, cs, edges, a, min.at[b]), edges.at[a]) > 0
                    || max.at[b].some))
                return (struct fragment_id_option){};
            if (automatic_min)
                min_content_main =
                    support_ratio_minimum(r, cs, edges, a, cross_known, min.at[b], max, size.at[a]);
            // A height given to the row later gives the box its width, or its least width.
            proved = proved && (a != 0 || !stretch || (opt_base.some && !automatic_min));
        }
        simple_item_set_needs_auto_min(it,
                                       automatic_min && (has_kids || (leaf_src != nullptr && opt_base.some)));

        // Sole flexible item skips intrinsic/base measurement altogether. A column as wide as its
        // content reads the natural width of an image.
        bool is_sole_flex = m->sole_flex.some && m->sole_flex.value.index == ch.index
                            && m->sole_flex.value.generation == ch.generation
                            && !(m->col_max_content && leaf_sizing_is_replaced(cs->leaf_sizing))
                            && !opt_base.some && !automatic_min && !pref_ratio.some && cs->flex_grow >= 1.0f
                            && cs->flex_shrink >= 1.0f;

        struct layout_unit base = LAYOUT_UNIT_ZERO;
        if (opt_base.some) {
            base = opt_base.value;
            struct base_fits fits = {base, edges.at[a]};
            if (automatic_min && (has_kids || leaf_src != nullptr)
                && !simple_item_minimum_within(it, a, base_fits_most, &fits)) {
                if (leaf_sizing_is_replaced(cs->leaf_sizing))
                    return (struct fragment_id_option){};
                // Beside other items, the minimum counts where a wrapping line breaks. For a
                // container, each edit inside would compare the widths of all it holds.
                bool one_line = single_line || (a == 0 && !has_kids && kids.count == 1);
                bool grows = one_line && distribution_factor(cs->flex_grow) > 0.0 && m->c_inner.at[a].some;
                if (grows)
                    lines.at[0].unmeasured = true;
                // The general solver's records let later edits stop at more boxes in the item.
                if (a == 1 && grows && !cold_context_edits(cold) && has_kids && m->c_definite.at[1]
                    && cross_known.some && grower_lays_out_once(tree, kids, ch)) {
                    simple_item_set_obs_content_main(it, true);
                    grower = (struct size_option){true, n};
                } else {
                    struct layout_unit_option auto_min =
                        line_auto_min_for_opt_base(base, it, grows, m, space->env, ctx, cold, budget, depth);
                    if (!auto_min.some)
                        return (struct fragment_id_option){};
                    min_content_main = auto_min.value;
                }
            }
        } else if (is_sole_flex) {
            base = min_content_main;
        } else if (a == 1 && has_kids && cs->flex_grow > 0.0f && single_line && m->c_definite.at[1]
                   && cross_known.some && grower_lays_out_once(tree, kids, ch)) {
            simple_item_set_obs_content_main(it, true);
            grower = (struct size_option){true, n};
            base = min_content_main;
        } else if (has_kids) {
            // Measure the tallest line before applying a percentage limit.
            if (a == 1 && natural_breaks_by_percentage(tree, &cinfo, calc))
                return (struct fragment_id_option){};
            simple_item_set_obs_content_main(it, true);
            if (a == 0 && cs->display == STYLE_DISPLAY_BLOCK
                && support_block_has_only_abs_children(tree, cinfo.children)) {
                // An abs-only Block child has zero in-flow content width.
                simple_item_set_needs_auto_min(it, false);
                base = LAYOUT_UNIT_ZERO;
            } else if (a == 0 && cs->flex_grow > 0.0f && !automatic_min) {
                struct layout_unit max_w = LAYOUT_UNIT_ZERO;
                if (cs->display == STYLE_DISPLAY_FLEX) {
                    struct layout_unit_option row =
                        support_row_item_content_width(it, m, space->env, ctx, cold, budget, depth);
                    if (!row.some)
                        return (struct fragment_id_option){};
                    max_w = row.value;
                } else if (cs->display == STYLE_DISPLAY_GRID) {
                    struct intrinsic_input input = {
                        .epoch = cinfo.epoch,
                        .env = space->env,
                        .percent_basis = m->item_basis,
                        .ignore_inline_bounds = !length_value_is_auto(cs->min_size.at[0])
                                                || !length_value_is_auto(cs->max_size.at[0]),
                        .max_content_only = true,
                    };
                    struct step_context child = step_context_cold_child(ctx, ch);
                    struct min_max_sizes_option sizes = cold_context_try_widths(
                        cold, STYLE_DISPLAY_GRID, input, LAYOUT_UNIT_MAX, &child, 0, budget);
                    if (!sizes.some)
                        return (struct fragment_id_option){};
                    max_w = simple_item_reads_widest(it, sizes.value.max_content);
                } else {
                    return (struct fragment_id_option){};
                }
                simple_item_set_base_clamped(it, max.at[0].some
                                                     && layout_unit_compare(max_w, max.at[0].value) >= 0);
                base = MAX_OF(layout_unit_compare, layout_unit_sub_sub(max_w, edges.at[0]), LAYOUT_UNIT_ZERO);
            } else {
                struct layout_unit_option row = {};
                bool row_try = a == 0 && !automatic_min && cs->flex_shrink > 0.0f
                               && cs->display == STYLE_DISPLAY_FLEX && m->c_inner.at[0].some;
                if (row_try)
                    row = support_row_item_content_width(it, m, space->env, ctx, cold, budget, depth);
                if (row_try && row.some
                    && (int64_t)layout_unit_raw(row.value) + simple_item_margin_sum(it, 0)
                           > (int64_t)layout_unit_raw(m->c_inner.at[0].value)) {
                    simple_item_set_base_clamped(
                        it, max.at[0].some && layout_unit_compare(row.value, max.at[0].value) >= 0);
                    base = MAX_OF(layout_unit_compare, layout_unit_sub_sub(row.value, edges.at[0]),
                                  LAYOUT_UNIT_ZERO);
                } else {
                    // A column item's content height is its flex base size; growing, or held at
                    // a minimum, it is laid out again at its target in pass 3.
                    bool px_min = cs->min_size.at[a].kind == LENGTH_VALUE_PX;
                    // In a column, a percentage size that did not resolve is automatic.
                    if (a == 0
                        && (cs->flex_grow > 0.0f || !length_value_is_auto_or_intrinsic(cs->size.at[0])
                            || !(px_min || length_value_is_auto(cs->min_size.at[0]))))
                        return (struct fragment_id_option){};
                    // A row item with bounds, or whose subtree reads percentages of its width,
                    // starts from its max-content width, read without a layout, held to its bounds.
                    struct layout_unit_option measured = {};
                    bool measure_try = a == 0
                                       && (max.at[0].some || px_min || cdeps.percentage.at[0] != 0
                                           || !length_value_is_auto(cs->size.at[0])
                                           || (cs->display == STYLE_DISPLAY_BLOCK
                                               && !item_natural_width_item(tree, ctx->arena, ch, cs)))
                                       && cdeps.calc.at[0] == 0;
                    if (measure_try) {
                        if (cs->display == STYLE_DISPLAY_GRID) {
                            struct intrinsic_input input = {
                                .epoch = cinfo.epoch,
                                .env = space->env,
                                .percent_basis = m->item_basis,
                                .max_content_only = true,
                            };
                            struct step_context child = step_context_cold_child(ctx, ch);
                            struct min_max_sizes_option sizes = cold_context_try_widths(
                                cold, STYLE_DISPLAY_GRID, input, LAYOUT_UNIT_MAX, &child, 0, budget);
                            if (!sizes.some)
                                return (struct fragment_id_option){};
                            measured = (struct layout_unit_option){
                                true, simple_item_reads_widest(it, sizes.value.max_content)};
                        } else {
                            measured =
                                support_row_item_content_width(it, m, space->env, ctx, cold, budget, depth);
                            if (!measured.some)
                                return (struct fragment_id_option){};
                        }
                    }
                    if (m->c_definite.at[a] && !measured.some && natural_info_may_read_basis(&cinfo, a))
                        simple_item_set_reads_definite_main(it, true);
                    if (stretch && a == 0 && !(single_line && m->c_definite.at[1])
                        && cs->display == STYLE_DISPLAY_BLOCK
                        && !natural_height_item(tree, ctx->arena, ch, cs))
                        return (struct fragment_id_option){};
                    if (measured.some) {
                        // The measure holds pixel bounds already: reaching the maximum counts as
                        // held. An item held at its minimum ends there in a line that shrinks.
                        struct layout_unit content = measured.value;
                        simple_item_set_base_clamped(
                            it, max.at[0].some && layout_unit_compare(content, max.at[0].value) >= 0);
                        struct layout_unit capped =
                            max.at[0].some ? MIN_OF(layout_unit_compare, content, max.at[0].value) : content;
                        base = MAX_OF(layout_unit_compare, layout_unit_sub_sub(capped, edges.at[0]),
                                      LAYOUT_UNIT_ZERO);
                    } else {
                        struct constraint_space probe = constraint_space_default();
                        probe.env = space->env;
                        probe.new_formatting_context = true;
                        probe.percent_basis = m->item_basis;
                        if (cross_known.some) {
                            probe.fixed.at[b] = (struct layout_unit_definite_pair_option){
                                true, {cross_known.value, (struct definite){true}}};
                            probe.available.at[b] =
                                (struct available){.kind = AVAILABLE_DEFINITE, .definite = cross_known.value};
                        } else if (offer.some && (b == 0 || m->c_definite.at[1])) {
                            // A non-stretched column item needs its fitted width before layout.
                            if (b == 0 && !stretch)
                                return (struct fragment_id_option){};
                            probe.ignore_own_size.at[b] = b == 0;
                            probe.available.at[b] =
                                (struct available){.kind = AVAILABLE_DEFINITE, .definite = offer.value};
                        }
                        struct fragment_id_option child_id = patch_resolve_flex_child_container(
                            it, n, &probe, prev, (struct fragment_id_option){}, ctx, calc, cold, budget,
                            depth);
                        if (!child_id.some)
                            return (struct fragment_id_option){};
                        layout_flex_support_prebuilt_guard_set(guard, n, child_id.value);
                        bool probe_ok = simple_item_read_layout(it, ctx->arena, child_id.value, cs);
                        if (!probe_ok || (a == 1 && it->prebuilt_proof == HEIGHT_PROOF_UNPROVED))
                            return (struct fragment_id_option){};
                        // The probe holds the item to its maximum, so its flex base size is unknown.
                        struct layout_unit_x2 sz = it->prebuilt_size;
                        if (a == 1 && max.at[1].some && layout_unit_compare(sz.at[1], max.at[1].value) >= 0)
                            simple_item_set_base_clamped(it, true);
                        if (a == 1 && automatic_min && !pref_ratio.some) {
                            min_content_main =
                                support_content_minimum(sz.at[1], size.at[1], max.at[1], edges.at[1]);
                            simple_item_set_needs_auto_min(it, false);
                        }
                        base = MAX_OF(layout_unit_compare, layout_unit_sub_sub(sz.at[a], edges.at[a]),
                                      LAYOUT_UNIT_ZERO);
                    }
                }
            }
        } else if (leaf_src != nullptr) {
            simple_item_set_obs_content_main(it, true);
            if (a == 0) {
                struct layout_unit_option known_b = {};
                if (cross_known.some)
                    known_b = (struct layout_unit_option){
                        true, MAX_OF(layout_unit_compare, layout_unit_sub_sub(cross_known.value, edges.at[1]),
                                     LAYOUT_UNIT_ZERO)};
                // A line that does not shrink reads no minimum; a shrinking one fills
                // it before resolving (`fill_deferred_minimums`).
                bool defer = !pref_ratio.some && !leaf_sizing_is_replaced(cs->leaf_sizing);
                struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option lw =
                    support_leaf_widths(it, tree, leaf_src, space->env, known_b, defer, cold->leaf_memos);
                if (!lw.some)
                    return (struct fragment_id_option){};
                struct layout_unit min_w = lw.value.first;
                struct layout_unit max_w = lw.value.second;
                struct layout_unit nat_h = lw.value.third;
                struct layout_unit_option bl = lw.value.fourth;
                // The general solver holds a longer `fit-content` to the row.
                int64_t outer = (int64_t)layout_unit_raw(layout_unit_add_add(max_w, edges.at[0]))
                                + simple_item_margin_sum(it, 0);
                if (support_is_fit_content(cs->size.at[0]) && m->c_inner.at[0].some
                    && outer > (int64_t)layout_unit_raw(m->c_inner.at[0].value))
                    return (struct fragment_id_option){};
                simple_item_set_measured_unconstrained(it, true);
                it->nat_min_w = min_w;
                it->nat_w = max_w;
                it->nat_h = nat_h;
                it->baselines.first = bl;
                it->nat_block_cap = opt_u_from_opt(known_b);
                if (automatic_min)
                    min_content_main = support_content_minimum(layout_unit_add_add(min_w, edges.at[0]),
                                                               size.at[0], max.at[0], edges.at[0]);
                base = it->nat_w;
            } else if (cross_known.some) {
                struct layout_unit known_w =
                    MAX_OF(layout_unit_compare, layout_unit_sub_sub(cross_known.value, edges.at[0]),
                           LAYOUT_UNIT_ZERO);
                struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option ml =
                    support_measure_item_leaf(tree, ch, leaf_src, space->env,
                                              (struct layout_unit_option_x2){{{true, known_w}, {}}},
                                              cold->leaf_memos);
                if (!ml.some)
                    return (struct fragment_id_option){};
                simple_item_set_measured_constrained(it, true);
                it->nat_w = known_w;
                it->nat_h = ml.value.third;
                it->baselines.first = ml.value.fourth;
                it->nat_block_cap = OPT_U_NONE;
                if (automatic_min)
                    min_content_main = support_content_minimum(layout_unit_add_add(it->nat_h, edges.at[1]),
                                                               size.at[1], max.at[1], edges.at[1]);
                base = it->nat_h;
            } else if (m->col_max_content || m->c_inner.at[0].some) {
                bool defer = !pref_ratio.some && !leaf_sizing_is_replaced(cs->leaf_sizing);
                struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option lw =
                    support_leaf_widths(it, tree, leaf_src, space->env, (struct layout_unit_option){}, defer,
                                        cold->leaf_memos);
                if (!lw.some)
                    return (struct fragment_id_option){};
                struct layout_unit min_w = lw.value.first;
                struct layout_unit max_w = lw.value.second;
                struct layout_unit nat_h = lw.value.third;
                struct layout_unit_option bl = lw.value.fourth;
                if (m->c_inner.at[0].some) {
                    struct layout_unit col_inner_w = m->c_inner.at[0].value;
                    struct layout_unit offer_border =
                        (cs->size.at[0].kind == LENGTH_VALUE_KEYWORD
                         && cs->size.at[0].keyword == SIZE_KEYWORD_MAX_CONTENT)
                            ? layout_unit_add_add(max_w, edges.at[0])
                            : geometry_unit((int64_t)layout_unit_raw(col_inner_w)
                                            - simple_item_margin_sum(it, 0));
                    // The fit-content width reads min-content only when max-content overflows.
                    if (simple_item_min_deferred(it)
                        && layout_unit_compare(offer_border, layout_unit_add_add(max_w, edges.at[0])) < 0) {
                        struct layout_unit_option fill =
                            support_fill_minimum(it, tree, space->env, cold->leaf_memos);
                        if (!fill.some)
                            return (struct fragment_id_option){};
                        min_w = fill.value;
                    }
                    struct layout_unit fit_border =
                        simple_item_clamp(it, 0,
                                          MAX_OF(layout_unit_compare,
                                                 MIN_OF(layout_unit_compare, offer_border,
                                                        layout_unit_add_add(max_w, edges.at[0])),
                                                 layout_unit_add_add(min_w, edges.at[0])));
                    struct layout_unit fit_w = MAX_OF(
                        layout_unit_compare, layout_unit_sub_sub(fit_border, edges.at[0]), LAYOUT_UNIT_ZERO);
                    it->cross_known = opt_u_some(fit_border);
                    simple_item_set_measured_unconstrained(it, true);
                    it->nat_min_w = min_w;
                    it->nat_w = max_w;
                    struct layout_unit height = nat_h;
                    struct layout_unit_option baseline = bl;
                    if (layout_unit_compare(fit_w, max_w) < 0) {
                        struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option ml =
                            support_measure_item_leaf(tree, ch, leaf_src, space->env,
                                                      (struct layout_unit_option_x2){{{true, fit_w}, {}}},
                                                      cold->leaf_memos);
                        if (!ml.some)
                            return (struct fragment_id_option){};
                        height = ml.value.third;
                        baseline = ml.value.fourth;
                    }
                    simple_item_set_measured_constrained(it, true);
                    it->nat_h = height;
                    it->baselines.first = baseline;
                    it->nat_block_cap = OPT_U_NONE;
                } else {
                    it->nat_min_w = min_w;
                    simple_item_set_measured_unconstrained(it, true);
                    it->nat_w = max_w;
                    it->nat_h = nat_h;
                    it->baselines.first = bl;
                    it->nat_block_cap = OPT_U_NONE;
                    // A maximum narrower than the text wraps it.
                    if (max.at[0].some
                        && layout_unit_compare(max.at[0].value, layout_unit_add_add(max_w, edges.at[0])) < 0)
                        return (struct fragment_id_option){};
                }
                if (automatic_min)
                    min_content_main = support_content_minimum(layout_unit_add_add(it->nat_h, edges.at[1]),
                                                               size.at[1], max.at[1], edges.at[1]);
                base = it->nat_h;
            } else {
                return (struct fragment_id_option){};
            }
        } else {
            base = LAYOUT_UNIT_ZERO;
        }

        struct layout_unit max_content_main =
            layout_unit_sub_sub(max.at[a].some ? max.at[a].value : LAYOUT_UNIT_MAX, edges.at[a]);
        struct layout_unit hyp = MAX_OF(
            layout_unit_compare, MIN_OF(layout_unit_compare, base, max_content_main), min_content_main);
        it->base = base;
        it->min_content_main = min_content_main;
        it->hypothetical = hyp;
        it->target = hyp;

        int64_t item_extras = simple_item_margin_sum(it, a) + (int64_t)layout_unit_raw(edges.at[a]);
        int64_t item_outer = item_extras + (int64_t)layout_unit_raw(hyp);
        if (a == 0 && !m->c_inner.at[0].some && support_is_fit_content(cs->size.at[0]))
            widest_fit = max64(widest_fit, item_extras + (int64_t)layout_unit_raw(base));
        if (!single_line) {
            // The line can break at its own content size: its first items take more.
            if (item_outer < 0 && !wrap_limit.some)
                return (struct fragment_id_option){};
            struct simple_line *cur = LAST(lines);
            if (cur->end > cur->start && wrap_limit.some
                && cur->hyp_sum + (int64_t)layout_unit_raw(m->c_gap.at[a]) + item_outer
                       > (int64_t)layout_unit_raw(wrap_limit.value))
                PUSH(&lines, (struct simple_line){.start = n, .end = n});
        }
        struct simple_line *cur = LAST(lines);
        int64_t gap = cur->start == cur->end ? 0 : (int64_t)layout_unit_raw(m->c_gap.at[a]);
        cur->end += 1;
        cur->extras += item_extras + gap;
        cur->hyp_sum += gap + item_outer;
        double g = distribution_factor(cs->flex_grow);
        if (g > 0.0) {
            if (max.at[a].some || !layout_unit_equal(hyp, base))
                cur->grow_clamped += 1;
            cur->grow_total += g;
        }
        it->through = cur->grow_total;
        if (cs->flex_shrink > 0.0f)
            cur->any_shrink = true;
        struct size_x2 sides = support_sides_along(a);
        size_t m_before = sides.at[0], m_after = sides.at[1];
        if (simple_item_placed_apart(it))
            cur->auto_main_margins +=
                (size_t)simple_item_auto_side(it, m_before) + (size_t)simple_item_auto_side(it, m_after);
        n += 1;
    }

    struct size_option settled = {};
    if (grower.some) {
        struct simple_line *line = LAST(lines);
        struct simple_item *grow_item = &items->at[grower.value];
        struct bool_option laid = grower_lay_out_grower(grower.value, grow_item, line, guard, m, space->env,
                                                        ctx, calc, cold, budget, depth);
        if (!laid.some)
            return (struct fragment_id_option){};
        if (laid.value)
            settled = (struct size_option){true, grower.value};
    }

    int64_t first_hyp = lines.at[0].hyp_sum;
    if (a == 0 && (m->fit_offer.some || (!single_line && !m->c_inner.at[0].some))) {
        struct layout_unit nat_border_w = layout_unit_add_add(
            layout_sum_saturate_to_unit(layout_sum_from_raw(first_hyp)), m->c_edges.at[0]);
        if ((m->fit_offer.some && layout_unit_compare(nat_border_w, m->fit_offer.value) > 0)
            || (m->c_max.at[0].some && layout_unit_compare(nat_border_w, m->c_max.at[0].value) > 0))
            return (struct fragment_id_option){};
    }
    struct layout_unit used_main =
        m->c_inner.at[a].some
            ? m->c_inner.at[a].value
            : layout_unit_sub_sub(
                  container_metrics_clamp(
                      m, a,
                      layout_unit_add_add(layout_sum_saturate_to_unit(layout_sum_from_raw(first_hyp)),
                                          m->c_edges.at[a])),
                  m->c_edges.at[a]);
    // A maximum or a negative margin leaves it less room than its content takes.
    if (widest_fit > (int64_t)layout_unit_raw(used_main))
        return (struct fragment_id_option){};

    // Pass 2: Resolve flexible lengths per line.
    for (size_t li = 0; li < lines.count; li++) {
        struct simple_line *line = &lines.at[li];
        int64_t capacity = (int64_t)layout_unit_raw(used_main) - line->extras;
        int64_t free = capacity - (line->hyp_sum - line->extras);
        if (line->unmeasured || (free > 0 && line->grow_total > 0.0) || (free < 0 && line->any_shrink)
            || m->has_image) {
            struct simple_item_list sub = SUBLIST(*items, line->start, line->end);
            if (!line_resolve_line(line, &sub, capacity, m, space->env, ctx, cold, budget, depth))
                return (struct fragment_id_option){};
        }
    }

    // Pass 3: Measure cross sizes per line (and build nested containers that weren't prebuilt).
    int64_t cross_sum = 0;
    for (size_t li = 0; li < lines.count; li++) {
        struct simple_line *line = &lines.at[li];
        proved = proved && !line->reads_height;
        struct layout_unit line_cross = LAYOUT_UNIT_ZERO;
        int64_t main_used = 0;
        for (size_t idx = line->start; idx < line->end; idx++) {
            struct simple_item *it = &items->at[idx];
            main_used += (int64_t)layout_unit_raw(it->target);
            struct layout_unit main_border = layout_unit_add_add(it->target, it->edges.at[a]);
            if (simple_item_is_container(it)) {
                bool reuse =
                    (guard->ids->at[idx].some && layout_unit_equal(it->prebuilt_size.at[a], main_border)
                     && support_stands_at_its_size(it, a, m, ctx, cold)
                     && !support_reads_main(it, a, ctx, cold))
                    || (settled.some && settled.value == idx);
                if (reuse) {
                    it->cross_used = it->prebuilt_size.at[b];
                } else {
                    // In a column sized at max-content, an item takes its max-content
                    // width; a stretched one is laid out again at the line's (pass 3b).
                    struct layout_unit_option interim = {};
                    if (b == 0 && !opt_u_is_some(it->cross_known)) {
                        if (!m->col_max_content)
                            return (struct fragment_id_option){};
                        if (guard->ids->at[idx].some) {
                            // Its height, now definite, can give it another width.
                            if (natural_stretches_a_ratio(tree, ctx->arena, it->node, true))
                                return (struct fragment_id_option){};
                            interim = (struct layout_unit_option){true, it->prebuilt_size.at[0]};
                        } else {
                            interim =
                                support_held_max_content_width(it, m, space->env, ctx, cold, budget, depth);
                            if (!interim.some)
                                return (struct fragment_id_option){};
                        }
                    }
                    struct constraint_space child_space =
                        support_child_layout_space(space->env, m, it, true, interim);
                    // The fast path declines a box of an indefinite width.
                    if (a == 0 && !m->c_definite.at[0] && !support_reads_main(it, 0, ctx, cold))
                        child_space.fixed.at[0] = (struct layout_unit_definite_pair_option){
                            true, {main_border, (struct definite){true}}};
                    bool held = cold_context_hold_general(cold, interim.some);
                    struct fragment_id_option child_id = patch_resolve_flex_child_container(
                        it, idx, &child_space, prev, guard->ids->at[idx], ctx, calc, cold, budget, depth);
                    cold->general_held = held;
                    if (!child_id.some)
                        return (struct fragment_id_option){};
                    layout_flex_support_prebuilt_guard_set(guard, idx, child_id.value);
                    if (!simple_item_read_layout(it, ctx->arena, child_id.value,
                                                 tree->style(tree->self, it->node)))
                        return (struct fragment_id_option){};
                    it->cross_used = it->prebuilt_size.at[b];
                }
            } else if (!simple_item_is_leaf(it)) {
                struct layout_unit_option known = opt_u_get(it->cross_known);
                struct layout_unit cross;
                if (known.some) {
                    cross = known.value;
                } else if (simple_item_has_ratio(it)) {
                    if (a == 1)
                        return (struct fragment_id_option){};
                    const struct style_box_style *cs = tree->style(tree->self, it->node);
                    struct ratio_aspect_ratio_option r = {};
                    enum unit_diagnostic err;
                    if (!ratio_aspect_ratio_preferred(cs->aspect_ratio, &r, &err) || !r.some)
                        return (struct fragment_id_option){};
                    cross = simple_item_clamp(it, 1,
                                              support_ratio_transfer(r.value, cs, it->edges, 1, main_border));
                } else {
                    cross = simple_item_clamp(it, b, it->edges.at[b]);
                }
                it->cross_used = cross;
            } else {
                if (!leaf_cross_measure_leaf_cross(a, m->col_max_content, it, tree, space->env,
                                                   cold->leaf_memos))
                    return (struct fragment_id_option){};
            }
            struct layout_unit outer_cross =
                geometry_unit((int64_t)layout_unit_raw(it->cross_used) + simple_item_margin_sum(it, b));
            line_cross = MAX_OF(layout_unit_compare, line_cross, outer_cross);
        }
        line->cross = line_cross;
        line->main_used = main_used;
        cross_sum += (int64_t)layout_unit_raw(line_cross);
        if (li > 0)
            cross_sum += (int64_t)layout_unit_raw(m->c_gap.at[b]);
    }

    if (shares_baselines)
        cross_sum += leaf_cross_share_baselines(items, &lines);
    struct layout_unit natural_cross = layout_sum_saturate_to_unit(layout_sum_from_raw(cross_sum));
    if (m->col_max_content) {
        // Items are at their max-content widths, which a narrower column would refit.
        struct layout_unit_option limit = {};
        if (m->fit_offer.some)
            limit = m->fit_offer;
        if (m->c_max.at[0].some
            && (!limit.some || layout_unit_compare(m->c_max.at[0].value, limit.value) < 0))
            limit = m->c_max.at[0];
        if (limit.some
            && layout_unit_compare(layout_unit_add_add(natural_cross, m->c_edges.at[0]), limit.value) > 0)
            return (struct fragment_id_option){};
    }

    struct layout_unit used_cross =
        m->c_inner.at[b].some
            ? m->c_inner.at[b].value
            : layout_unit_sub_sub(
                  container_metrics_clamp(m, b, layout_unit_add_add(natural_cross, m->c_edges.at[b])),
                  m->c_edges.at[b]);
    struct layout_unit_x2 inner = a == 0 ? (struct layout_unit_x2){{used_main, used_cross}}
                                         : (struct layout_unit_x2){{used_cross, used_main}};

    // Pack lines along the cross axis (matching `Flex::Layout::pack`).
    size_t num_lines = lines.count;
    if (single_line) {
        lines.at[0].cross = used_cross;
    } else {
        int64_t free_lines = (int64_t)layout_unit_raw(used_cross) - cross_sum;
        bool stretch_lines = (s->align_content == STYLE_ALIGN_CONTENT_STRETCH
                              || s->align_content == STYLE_ALIGN_CONTENT_NORMAL)
                             && free_lines > 0;
        struct packing line_packing = packing_lines(s->align_content, false);
        int64_t cross_cursor = 0;
        for (size_t li = 0; li < lines.count; li++) {
            struct simple_line *line = &lines.at[li];
            line->offset = cross_cursor;
            if (stretch_lines) {
                int64_t share_next = alignment_share_prefix(free_lines, li + 1, num_lines, false);
                int64_t share_here = alignment_share_prefix(free_lines, li, num_lines, false);
                line->cross = layout_unit_add_add(line->cross, geometry_unit(share_next - share_here));
            } else {
                line->offset += packing_before(line_packing, li, num_lines, free_lines);
            }
            cross_cursor += (int64_t)layout_unit_raw(line->cross) + (int64_t)layout_unit_raw(m->c_gap.at[b]);
        }
    }

    // Re-layout any stretched container whose cross size changed.
    if (stretches_container) {
        for (size_t li = 0; li < lines.count; li++) {
            struct simple_line *line = &lines.at[li];
            struct layout_unit final_line_cross = line->cross;
            for (size_t idx = line->start; idx < line->end; idx++) {
                struct simple_item *it = &items->at[idx];
                if (!simple_item_is_container(it) || !simple_item_stretch(it))
                    continue;
                struct layout_unit final_cross =
                    simple_item_clamp(it, b,
                                      geometry_unit((int64_t)layout_unit_raw(final_line_cross)
                                                    - simple_item_margin_sum(it, b)));
                if (layout_unit_equal(final_cross, it->prebuilt_size.at[b])
                    && (opt_u_is_some(it->cross_known) || support_stands_at_its_size(it, b, m, ctx, cold))
                    && !became_definite(it, ctx, cold, b))
                    continue;
                // A column item's height was measured at its own max-content width. At the line's
                // width its content can be shorter, which changes the line: `None` leaves it.
                // The sole growing item was never measured: its height is the column's.
                bool content_height = b == 0 && simple_item_obs_content_main(it)
                                      && !simple_item_basis_definite(it)
                                      && layout_unit_equal(it->prebuilt_size.at[1],
                                                           layout_unit_add_add(it->target, it->edges.at[1]));
                bool reads_height =
                    content_height
                    && (support_reads_main(it, a, ctx, cold)
                        || (m->c_definite.at[1] && !support_stands_at_its_size(it, 1, m, ctx, cold)));
                if (reads_height || (b == 0 && !single_line && support_breaks_at_new_width(it, ctx, cold)))
                    return (struct fragment_id_option){};
                struct constraint_space child_space = support_child_layout_space(
                    space->env, m, it, !content_height, (struct layout_unit_option){true, final_cross});
                struct fragment_id_option child_id = patch_resolve_flex_child_container(
                    it, idx, &child_space, prev, guard->ids->at[idx], ctx, calc, cold, budget, depth);
                if (!child_id.some)
                    return (struct fragment_id_option){};
                struct layout_unit content = it->prebuilt_size.at[1];
                layout_flex_support_prebuilt_guard_set(guard, idx, child_id.value);
                bool read_ok = simple_item_read_layout(it, ctx->arena, child_id.value,
                                                       tree->style(tree->self, it->node));
                if (!read_ok || (content_height && !layout_unit_equal(it->prebuilt_size.at[1], content)))
                    return (struct fragment_id_option){};
            }
        }
    }

    // Pass 4: Place children per line and assemble parent fragment.
    bool reversed = style_flex_direction_is_reverse(s->flex_direction);
    struct bool_x2 scroll_axes = support_scroll_axes(s);
    struct packing packing = packing_justify(s->justify_content, reversed);
    struct layout_unit_x2 origin = {{layout_unit_add_add(m->c_pad.at[3], m->c_border.left),
                                     layout_unit_add_add(m->c_pad.at[0], m->c_border.top)}};
    struct layout_size box_size = {layout_unit_add_add(inner.at[0], m->c_edges.at[0]),
                                   layout_unit_add_add(inner.at[1], m->c_edges.at[1])};
    bool scrolling = style_box_style_is_scroll_container(s);
    struct layout_rect_option scroll_port = {};
    if (scrolling)
        scroll_port = (struct layout_rect_option){true, style_box_style_scrollport(s, box_size)};
    struct child_count counts = {n, m->abs_count};
    struct u64_bool_pair run = cold_context_start_run(
        cold, ctx, (struct node_key_node_info_ref_pair){node, info}, space, child_count_total, &counts);
    uint64_t my_serial = run.first;
    bool keeps_run = run.second;
    struct placed_children placed = placed_children_with_hint(ctx->arena, n + m->abs_count);
    struct scroll_content bounds = scroll_content_default();
    struct baselines baselines = {};
    // One item is laid out again whatever changed in it, so there is no place to resume at.
    bool can_bookmark =
        n > 1 && cold_context_recording_obs(cold) && patch_can_bookmark_flex_column(s, m, inner.at[1]);
    struct size_x2 sides = support_sides_along(a);
    size_t m_before = sides.at[0], m_after = sides.at[1];
    if (reversed) {
        size_t swapped = m_before;
        m_before = m_after;
        m_after = swapped;
    }
    size_t c_before = support_sides_along(b).at[0];

    for (size_t li = 0; li < lines.count; li++) {
        struct simple_line *line = &lines.at[li];
        struct layout_unit final_line_cross = line->cross;
        size_t line_len = line->end - line->start;
        int64_t free_main = (int64_t)layout_unit_raw(used_main) - line->extras - line->main_used;
        bool distribute_auto = line->auto_main_margins > 0 && free_main > 0;
        int64_t main_cursor = 0;
        size_t auto_idx = 0;
        for (size_t idx = line->start; idx < line->end; idx++) {
            struct simple_item *it = &items->at[idx];
            struct layout_unit final_cross =
                simple_item_stretch(it)
                    ? simple_item_clamp(it, b,
                                        geometry_unit((int64_t)layout_unit_raw(final_line_cross)
                                                      - simple_item_margin_sum(it, b)))
                    : it->cross_used;
            struct layout_unit main_border = layout_unit_add_add(it->target, it->edges.at[a]);
            struct layout_unit w = a == 0 ? main_border : final_cross;
            struct layout_unit h = a == 0 ? final_cross : main_border;

            main_cursor += (int64_t)layout_unit_raw(it->margin.at[m_before]);
            int64_t main_off;
            if (distribute_auto) {
                auto_idx += (size_t)simple_item_auto_side(it, m_before);
                size_t before = auto_idx;
                auto_idx += (size_t)simple_item_auto_side(it, m_after);
                main_off = alignment_share_prefix(free_main, before, line->auto_main_margins, reversed);
            } else {
                main_off = packing_before(packing, idx - line->start, line_len, free_main);
            }
            int64_t main_pos = main_cursor + main_off;
            if (reversed)
                main_pos = (int64_t)layout_unit_raw(layout_unit_sub_sub(inner.at[a], main_border)) - main_pos;
            main_cursor += (int64_t)layout_unit_raw(main_border)
                           + (int64_t)layout_unit_raw(it->margin.at[m_after])
                           + (int64_t)layout_unit_raw(m->c_gap.at[a]);

            int64_t free_cross = (int64_t)layout_unit_raw(final_line_cross)
                                 - (int64_t)layout_unit_raw(final_cross) - simple_item_margin_sum(it, b);
            int64_t delta_cross = 0;
            if (simple_item_placed_apart(it)) {
                struct i64_option shift = simple_item_cross_shift(it, line->baseline, c_before, free_cross);
                if (!shift.some)
                    return (struct fragment_id_option){};
                delta_cross = shift.value;
            } else {
                switch (it->align) {
                case STYLE_ALIGN_ITEMS_CENTER:
                    delta_cross = free_cross / 2;
                    break;
                case STYLE_ALIGN_ITEMS_END:
                case STYLE_ALIGN_ITEMS_FLEX_END:
                    delta_cross = free_cross;
                    break;
                default:
                    delta_cross = 0;
                    break;
                }
            }
            int64_t cross_pos =
                line->offset + (int64_t)layout_unit_raw(it->margin.at[c_before]) + delta_cross;
            int64_t px = a == 0 ? main_pos : cross_pos;
            int64_t py = a == 0 ? cross_pos : main_pos;
            struct layout_point flow_offset = {layout_unit_add_add(origin.at[0], geometry_unit(px)),
                                               layout_unit_add_add(origin.at[1], geometry_unit(py))};
            struct layout_point offset = flow_offset;
            if (simple_item_has_rel_inset(it)) {
                const struct style_box_style *cs_rel = tree->style(tree->self, it->node);
                struct layout_point shift = {};
                enum unit_diagnostic err;
                struct layout_unit_option_x2 rel_basis = {
                    {{true, inner.at[0]},
                     m->c_definite.at[1] ? (struct layout_unit_option){true, inner.at[1]}
                                         : (struct layout_unit_option){}}};
                if (!positioned_relative_offset(cs_rel->inset, rel_basis, (struct writing){}, calc, &shift,
                                                &err))
                    return (struct fragment_id_option){};
                offset = (struct layout_point){layout_unit_add_add(flow_offset.x, shift.x),
                                               layout_unit_add_add(flow_offset.y, shift.y)};
            }

            struct fragment_id child_id;
            struct layout_rect child_overflow;
            struct baselines child_bl;
            enum height_proof child_proof;
            if (simple_item_is_container(it)) {
                struct fragment_id_option taken = layout_flex_support_prebuilt_guard_take(guard, idx);
                if (!taken.some)
                    UNREACHABLE("called `Option::unwrap()` on a `None` value");
                child_id = taken.value;
                child_overflow = it->prebuilt_overflow;
                child_bl = it->baselines;
                child_proof = it->prebuilt_proof;
            } else {
                struct layout_unit_option child_baseline = it->baselines.first;
                if (simple_item_is_leaf(it)
                    && layout_unit_compare(MAX_OF(layout_unit_compare,
                                                  layout_unit_sub_sub(h, it->edges.at[1]), LAYOUT_UNIT_ZERO),
                                           it->nat_h)
                           < 0) {
                    struct layout_unit_option_option cut = leaf_cross_cut_leaf_baseline(tree, it, h);
                    if (!cut.some)
                        return (struct fragment_id_option){};
                    child_baseline = cut.value;
                }
                struct node_info leaf_info = tree->node_info(tree->self, it->node);
                struct constraint_space child_space =
                    support_leaf_layout_space(ctx, space, m, single_line, it, leaf_info.style, final_cross);
                bool ratio_definite_h = a == 0 && simple_item_has_ratio(it) && !simple_item_is_leaf(it)
                                        && (m->c_definite.at[0] || simple_item_basis_definite(it));
                enum height_proof cproof =
                    (child_space.fixed.at[1].some && child_space.fixed.at[1].value.second.value)
                            || opt_u_is_some(it->size.at[1]) || ratio_definite_h
                        ? HEIGHT_PROOF_DEFINITE
                        : HEIGHT_PROOF_MEASURED;
                struct layout_rect cov = {.width = w, .height = h};
                struct baselines bls = {child_baseline, child_baseline};
                struct fragment_id_size_pair_option slot = {};
                if (prev.some)
                    slot = (struct fragment_id_size_pair_option){true, {prev.value, idx}};
                struct node_key_node_info_ref_pair child_info = {it->node, &leaf_info};
                struct fragment_id_option reused =
                    cold_context_reuse_slot(cold, ctx->arena, slot, child_info, &child_space);
                if (reused.some) {
                    child_id = reused.value;
                    simple_item_set_obs_reused_prev(it, true);
                    simple_item_set_given(it, &child_space);
                    it->obs_serial = 0;
                } else {
                    simple_item_set_obs_reused_prev(it, false);
                    if (cold_context_recording_obs(cold)) {
                        simple_item_set_given(it, &child_space);
                        it->obs_serial = cold_context_alloc_serial(cold);
                    } else {
                        it->obs_serial = 0;
                    }
                    struct layout_size leaf_size = {w, h};
                    struct layout_unit_option bfc_block_offset =
                        (!simple_item_is_leaf(it) && it->child_display == STYLE_DISPLAY_BLOCK)
                            ? (struct layout_unit_option){true, LAYOUT_UNIT_ZERO}
                            : (struct layout_unit_option){};
                    child_id =
                        fragment_arena_insert_childless(ctx->arena, child_info, &child_space, leaf_size,
                                                        it->padding, bls, bfc_block_offset, cproof);
                }
                child_overflow = cov;
                child_bl = bls;
                child_proof = cproof;
            }
            if (cold_context_recording_obs(cold))
                record_flex_child_obs(node, my_serial, keeps_run, a, b,
                                      (struct simple_line_ref_bool_pair){line, single_line},
                                      (int64_t)layout_unit_raw(used_main) - line->hyp_sum, m->c_inner,
                                      m->c_definite, it, child_id, ctx, cold);
            proved = proved && child_proof != HEIGHT_PROOF_UNPROVED;
            if (can_bookmark) {
                can_bookmark = patch_flex_item_bookmark_ok(
                    s, tree->style(tree->self, it->node), child_overflow, offset, h,
                    layout_unit_add_add(m->c_pad.at[3], m->c_border.left), inner.at[0], child_proof);
            }
            placed_children_push_retained(&placed, (struct placed_child){offset, child_id});
            if (scroll_port.some) {
                scroll_content_include_reachable(&bounds, child_overflow, offset, scroll_port.value,
                                                 scroll_axes);
                scroll_content_include_flow(&bounds, flow_offset, (struct layout_size){w, h},
                                            types_physical_sides(it->margin), types_physical_sides(m->c_pad),
                                            scroll_axes);
            } else {
                scroll_content_include(&bounds, child_overflow, offset);
            }
            if (li == 0 && idx == line_edge(line, reversed))
                baselines.first = (struct layout_unit_option){
                    true, layout_unit_add_add(flow_offset.y, child_bl.first.some ? child_bl.first.value : h)};
            if (li == num_lines - 1 && idx == line_edge(line, !reversed))
                baselines.last = (struct layout_unit_option){
                    true, layout_unit_add_add(flow_offset.y, child_bl.last.some ? child_bl.last.value : h)};
        }
    }

    if (shares_baselines) {
        if (lines.count) {
            struct layout_unit_option first_y = line_baseline_y(origin.at[1], &lines.at[0]);
            if (first_y.some)
                baselines.first = first_y;
            struct layout_unit_option last_y = line_baseline_y(origin.at[1], &lines.at[lines.count - 1]);
            if (last_y.some)
                baselines.last = last_y;
        }
    }

    struct layout_size size_box = box_size;
    if (m->abs_count > 0) {
        bool done = layout_flex_simple_inline_abs_place_simple_abs_children(
            node, my_serial, s, space->env, size_box, types_physical_sides(m->c_pad), kids, ctx, cold, budget,
            depth, &placed, &bounds);
        if (!done) {
            struct fragment_id_list solved = {};
            struct placed_child_list now = placed_children_iter(&placed);
            for (size_t i = 0; i < n && i < now.count; i++)
                PUSH(&solved, now.at[i].fragment);
            cold_context_keep_children(cold, tree, solved);
            return (struct fragment_id_option){};
        }
    }
    size_t total_children = n + m->abs_count;
    uint64_t units = (uint64_t)(uint32_t)total_children * 3 + 3;
    job_budget_charge(budget, units > UINT32_MAX ? UINT32_MAX : (uint32_t)units);

    struct scroll_geometry_shared_layout_rect_pair fin =
        scroll_content_finish_box(bounds, s, box_size, scroll_axes);
    enum height_proof proof;
    if (m->c_definite.at[1] && m->c_inner.at[1].some
        && layout_unit_equal(m->c_inner.at[1].value, inner.at[1]))
        proof = HEIGHT_PROOF_DEFINITE;
    else if (proved)
        proof = HEIGHT_PROOF_MEASURED;
    else
        proof = HEIGHT_PROOF_UNPROVED;
    struct fragment frag = fragment_default();
    frag.node = node;
    frag.key = key.some ? key.value : (struct space_id_epoch_pair){.first = space_id_default()};
    frag.size = box_size;
    frag.overflow = fin.second;
    frag.scroll = fin.first;
    frag.proof = proof;
    frag.padding = types_physical_sides(m->c_pad);
    frag.border = m->c_border;
    frag.baselines = baselines;
    frag.children = placed_children_finish(placed);
    struct fragment_id id = key.some ? fragment_arena_insert(ctx->arena, frag)
                                     : fragment_arena_insert_in_space(ctx->arena, space, info->deps,
                                                                      info->hints, info->epoch, frag);
    if (cold_context_recording_obs(cold)) {
        cold_context_set_last_serial(cold, my_serial);
        if (can_bookmark && proved && total_children == kids.count)
            cold_context_record_bookmark(cold, node, id, my_serial);
    }
    return (struct fragment_id_option){true, id};
}
