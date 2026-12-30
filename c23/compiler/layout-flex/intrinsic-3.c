// layout/flex/src/intrinsic.rs
#include "layout-flex.h"

// The `saturating_*` calls of `u32`.
static uint32_t flex_saturating_add(uint32_t a, uint32_t b) {
    uint64_t sum = (uint64_t)a + b;
    return sum > UINT32_MAX ? UINT32_MAX : (uint32_t)sum;
}

static uint32_t flex_saturating_sub(uint32_t a, uint32_t b) {
    return a > b ? a - b : 0;
}

static uint32_t flex_saturating_mul(uint32_t a, uint32_t b) {
    uint64_t product = (uint64_t)a * b;
    return product > UINT32_MAX ? UINT32_MAX : (uint32_t)product;
}

// `value.min(max).max(min)`
static struct layout_unit flex_clamp(struct layout_unit value, struct layout_unit min,
                                     struct layout_unit max) {
    return MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, value, max), min);
}

// `value.min(cmax.unwrap_or(MAX)).max(cmin)`
static struct layout_unit flex_clamp_child(struct layout_unit value, struct layout_unit cmin,
                                           struct layout_unit_option cmax) {
    return flex_clamp(value, cmin, cmax.some ? cmax.value : LAYOUT_UNIT_MAX);
}

// The raw value of an option, zero when it is `None`.
static int64_t flex_raw_or_zero(struct layout_unit_option value) {
    return layout_unit_raw(value.some ? value.value : GEOMETRY_ZERO);
}

// The `find` closure of `intrinsic_simple_flex_intrinsic`: the widths of a child that `try_widths` gives it.
struct flex_child_widths {
    const struct step_context *ctx;
    struct node_key child;
    enum style_display display;
    struct intrinsic_input input;
    struct layout_unit enough;
    struct job_budget *budget;
};

static struct min_max_sizes_option flex_child_widths_find(void *context, struct cold_context *cold) {
    const struct flex_child_widths *w = context;
    struct step_context child = step_context_cold_child(w->ctx, w->child);
    return cold_context_try_widths(cold, w->display, w->input, w->enough, &child, 0, w->budget);
}

// intrinsic.rs:549-894
struct min_max_sizes_option intrinsic_simple_flex_intrinsic(
    struct node_key node, struct env_revision env, struct layout_unit_option percent_basis_x,
    bool ignore_inline_bounds, struct layout_unit enough, const struct step_context *ctx,
    struct cold_context *cold, struct job_budget *budget, uint32_t *cost, uint8_t depth) {
    bool memoizable = !percent_basis_x.some && !ignore_inline_bounds;
    if (memoizable) {
        struct bool_min_max_sizes_pair_option memo = width_memos_get(cold->intrinsic_memos, node);
        if (memo.some) {
            bool max_only = memo.value.first;
            struct min_max_sizes sizes = memo.value.second;
            // Without the exact minimum, it holds one that is not less.
            if (!max_only || layout_unit_compare(sizes.min_content, enough) <= 0) {
                if (cost) {
                    if (flex_saturating_sub(budget->remaining, *cost) < 2) {
                        cold_context_mark_transient_decline(cold);
                        return (struct min_max_sizes_option){};
                    }
                    *cost = flex_saturating_add(*cost, 1);
                }
                return (struct min_max_sizes_option){true, sizes};
            }
        }
    }
    struct layout_tree *tree = ctx->tree;
    struct node_info info = tree->node_info(tree->self, node);
    const struct style_box_style *s = info.style;
    bool is_row = !style_flex_direction_is_column(s->flex_direction);
    if (s->display != STYLE_DISPLAY_FLEX || !writing_equal(s->writing, (struct writing){})
        || (s->flex_wrap != STYLE_FLEX_WRAP_NOWRAP && !is_row && !intrinsic_wraps_to_one_column(s))
        || style_box_style_uses_ratio(s) || s->block != nullptr
        || (style_box_style_uses_intrinsic_keyword(s, 0) && !style_box_style_fits_content(s))
        || style_box_style_has_intrinsic_bounds(s, 0) || s->flex_item_keywords.value != 0
        || !layout_unit_equal(style_box_style_gutter_extent(s, 0), GEOMETRY_ZERO) || info.has_text
        || info.has_leaf || info.deps.nan_lengths != 0) {
        return (struct min_max_sizes_option){};
    }
    struct node_key_list kids = info.children;
    bool probe_only = !cost;
    if (cost) {
        uint32_t needed = flex_saturating_add(flex_saturating_mul(kids.count, 3), 4);
        if (flex_saturating_sub(budget->remaining, *cost) < needed) {
            cold_context_mark_transient_decline(cold);
            return (struct min_max_sizes_option){};
        }
    }
    bool allow_leaf = probe_only || cold_context_has_builtin_leaf(cold);
    const struct calc_table *calc = tree->calc_table(tree->self);
    struct layout_unit_x3_option bounds = intrinsic_inline_box(s, percent_basis_x, calc);
    if (!bounds.some) {
        return (struct min_max_sizes_option){};
    }
    struct layout_unit edges = bounds.value.at[0];
    struct layout_unit min_x = bounds.value.at[1];
    struct layout_unit max_x = bounds.value.at[2];
    if (ignore_inline_bounds) {
        min_x = edges;
        max_x = LAYOUT_UNIT_MAX;
    }
    struct layout_unit gap = GEOMETRY_ZERO;
    if (is_row && !length_value_is_zero_px(s->gap.at[0])) {
        enum unit_diagnostic error;
        if (!layout_flex_geometry_used_gap(s->gap.at[0], (struct layout_unit_option){}, calc, &gap, &error)) {
            return (struct min_max_sizes_option){};
        }
    }
    bool sum_min = is_row && s->flex_wrap == STYLE_FLEX_WRAP_NOWRAP;
    struct layout_unit_option room = {};
    if (layout_unit_compare(LAYOUT_UNIT_MIN, enough) < 0
        && layout_unit_compare(enough, LAYOUT_UNIT_MAX) < 0) {
        room = (struct layout_unit_option){true, enough};
    }
    // Items that fit count at more than their minimums, so where their sum does not fit, the
    // minimums are measured.
    struct layout_unit_option sum_room = {};
    if (room.some && sum_min && layout_unit_compare(max_x, room.value) > 0) {
        sum_room = room;
    }
    // Such a height can break a wrapping column's lines and so set that column's width. The
    // caller answers for a height that the boxes around this one give it.
    bool bounds_height = !length_value_is_auto(s->size.at[1]) || !length_value_is_auto(s->max_size.at[1])
                         || !length_value_is_auto(s->flex_basis);
    int64_t sums[2] = {0, 0};
    uint32_t count = 0;

    EACH (kid, kids) {
        struct node_key ch = *kid;
        struct node_info cinfo = tree->node_info(tree->self, ch);
        const struct style_box_style *cs = cinfo.style;
        if (cs->display == STYLE_DISPLAY_NONE || !natural_in_flow(cs)) {
            continue;
        }
        if (!(cs->display == STYLE_DISPLAY_FLEX || cs->display == STYLE_DISPLAY_BLOCK
              || cs->display == STYLE_DISPLAY_INLINE || cs->display == STYLE_DISPLAY_GRID)
            || !writing_equal(cs->writing, (struct writing){})
            || style_box_style_uses_ratio(cs)
            // Beside another basis than its own width, the ratio's minimum counts.
            || (is_row && cs->aspect_ratio.some && !length_value_is_auto(cs->flex_basis))
            || cs->block != nullptr
            || (style_box_style_uses_intrinsic_keyword(cs, 0) && !style_box_style_fits_content(cs))
            || style_box_style_has_intrinsic_bounds(cs, 0) || cs->flex_item_keywords.value != 0
            || (leaf_sizing_is_replaced(cs->leaf_sizing) && !intrinsic_image_width_is_simple(cs, s))
            || !layout_unit_equal(style_box_style_gutter_extent(cs, 0), GEOMETRY_ZERO) || cinfo.has_text
            || cinfo.deps.nan_lengths != 0
            || (bounds_height && natural_holds_wrapping_column(tree, ctx->arena, ch))
            || (!is_row && s->flex_wrap != STYLE_FLEX_WRAP_NOWRAP
                && (style_box_style_alignment_in(cs, s) == STYLE_ALIGN_ITEMS_BASELINE
                    || style_box_style_alignment_in(cs, s) == STYLE_ALIGN_ITEMS_LAST_BASELINE))) {
            return (struct min_max_sizes_option){};
        }
        struct layout_unit_x4 cpad;
        enum unit_diagnostic error;
        if (!resolve_nonneg_edges(&cs->padding, (struct layout_unit_option){}, calc, &cpad, &error)) {
            return (struct min_max_sizes_option){};
        }
        struct layout_unit cedges = layout_unit_add_add(
            layout_unit_add_add(layout_unit_add_add(cpad.at[3], cpad.at[1]), cs->border.left),
            cs->border.right);
        int64_t cm_x = 0;
        if (!resolve_all_zero_edges(&cs->margin)) {
            struct layout_unit_option zero = {true, GEOMETRY_ZERO};
            struct layout_unit_option_x4 margin = {};
            if (!resolve_lengths_4(cs->margin, (struct layout_unit_option_x4){{zero, zero, zero, zero}}, calc,
                                   &margin, &error)) {
                return (struct min_max_sizes_option){};
            }
            cm_x = flex_raw_or_zero(margin.at[3]) + flex_raw_or_zero(margin.at[1]);
        }
        struct layout_unit cmin = cedges;
        if (!length_value_is_zero_px(cs->min_size.at[0])) {
            struct layout_unit_option_option min_axis = geometry_resolve_border_axis(
                cs->min_size.at[0], (struct layout_unit_option){true, GEOMETRY_ZERO}, cs->box_sizing, cedges,
                calc);
            if (!min_axis.some) {
                return (struct min_max_sizes_option){};
            }
            cmin = min_axis.value.some ? min_axis.value.value : cedges;
        }
        struct layout_unit_option_option max_axis = geometry_resolve_border_axis(
            cs->max_size.at[0], (struct layout_unit_option){}, cs->box_sizing, cedges, calc);
        if (!max_axis.some) {
            return (struct min_max_sizes_option){};
        }
        struct layout_unit_option cmax = max_axis.value;
        struct layout_unit_option csize = {};
        if (!style_box_style_fits_content(cs)) {
            struct layout_unit_option_option size_axis = geometry_resolve_border_axis(
                cs->size.at[0], (struct layout_unit_option){}, cs->box_sizing, cedges, calc);
            if (!size_axis.some) {
                return (struct min_max_sizes_option){};
            }
            csize = size_axis.value;
        }
        struct layout_unit_option cbasis = {};
        if (is_row) {
            struct layout_unit_option_option basis_axis = geometry_resolve_border_axis(
                cs->flex_basis, (struct layout_unit_option){}, cs->box_sizing, cedges, calc);
            if (!basis_axis.some) {
                return (struct min_max_sizes_option){};
            }
            cbasis = basis_axis.value;
        }
        bool auto_min = is_row && style_box_style_automatic_content_minimum(cs, 0);
        bool can_skip = csize.some && !cinfo.has_leaf && cinfo.hints.intrinsic_depends_on_block == 0
                        && (!is_row || !auto_min);

        // Without a flex basis below it, such an item takes its max-content width for both.
        bool widest =
            cs->size.at[0].kind == LENGTH_VALUE_KEYWORD && cs->size.at[0].keyword == SIZE_KEYWORD_MAX_CONTENT;
        struct layout_unit child_enough;
        if (is_row && cbasis.some) {
            child_enough = LAYOUT_UNIT_MIN;
        } else if (widest) {
            child_enough = LAYOUT_UNIT_MAX;
        } else if (room.some) {
            child_enough =
                MIN_OF(layout_unit_compare,
                       geometry_unit((int64_t)layout_unit_raw(layout_unit_sub_sub(room.value, edges)) - cm_x),
                       room.value);
        } else {
            child_enough = enough;
        }

        struct min_max_sizes child_sizes;
        if (can_skip) {
            child_sizes = (struct min_max_sizes){};
        } else if (cinfo.children.count == 0) {
            if (cinfo.has_leaf) {
                if (cs->display == STYLE_DISPLAY_GRID || !allow_leaf
                    || tree->text_style(tree->self, ch)->properties.some) {
                    return (struct min_max_sizes_option){};
                }
                struct measure_leaf_mut_option leaf = tree->leaf_source(tree->self, ch);
                if (!leaf.some || !leaf.value) {
                    return (struct min_max_sizes_option){};
                }
                struct measure_leaf *src = leaf.value;
                if (!leaf_sizing_is_replaced(cs->leaf_sizing) && !simple_is_simple_leaf(cs, src)) {
                    return (struct min_max_sizes_option){};
                }
                // An automatic minimum is at most the item's own size.
                bool sized = !(is_row && auto_min) || !cbasis.some;
                struct layout_unit_option known_x = {};
                if (csize.some && sized) {
                    known_x = (struct layout_unit_option){true, flex_clamp_child(csize.value, cmin, cmax)};
                }
                if (known_x.some) {
                    child_sizes = min_max_sizes_fixed(known_x.value);
                } else if (leaf_sizing_is_replaced(cs->leaf_sizing)) {
                    // Under a flex basis, the minimum also reads the image's own width.
                    if (csize.some) {
                        return (struct min_max_sizes_option){};
                    }
                    struct layout_unit image_edges = layout_unit_add_add(
                        layout_unit_add_add(layout_unit_add_add(cpad.at[0], cpad.at[2]), cs->border.top),
                        cs->border.bottom);
                    struct layout_unit_option_option height_axis = geometry_resolve_border_axis(
                        cs->size.at[1], (struct layout_unit_option){}, cs->box_sizing, image_edges, calc);
                    if (!height_axis.some) {
                        return (struct min_max_sizes_option){};
                    }
                    struct layout_unit_option_x2 known = {};
                    if (height_axis.value.some) {
                        known.at[1] = (struct layout_unit_option){
                            true, layout_unit_sub_sub(height_axis.value.value, image_edges)};
                    }
                    struct layout_unit_x2_option image = leaf_measure_image(src, known);
                    if (!image.some) {
                        return (struct min_max_sizes_option){};
                    }
                    child_sizes = min_max_sizes_fixed(
                        flex_clamp_child(layout_unit_add_add(image.value.at[0], cedges), cmin, cmax));
                } else {
                    struct layout_unit leaf_enough = child_enough;
                    if (room.some) {
                        if (cmax.some && layout_unit_compare(cmax.value, child_enough) <= 0) {
                            leaf_enough = LAYOUT_UNIT_MAX;
                        } else {
                            leaf_enough = layout_unit_sub_sub(child_enough, cedges);
                        }
                    }
                    struct layout_unit_layout_unit_pair_option measured =
                        memo_measure_leaf_over(tree, ch, src, env, leaf_enough, cold->leaf_memos);
                    if (!measured.some) {
                        return (struct min_max_sizes_option){};
                    }
                    child_sizes = (struct min_max_sizes){
                        .min_content =
                            flex_clamp_child(layout_unit_add_add(measured.value.first, cedges), cmin, cmax),
                        .max_content =
                            flex_clamp_child(layout_unit_add_add(measured.value.second, cedges), cmin, cmax),
                    };
                }
            } else {
                if (cs->display == STYLE_DISPLAY_GRID && !intrinsic_empty_grid_ok(cs)) {
                    return (struct min_max_sizes_option){};
                }
                child_sizes = min_max_sizes_fixed(flex_clamp_child(cedges, cmin, cmax));
            }
        } else if (cs->display == STYLE_DISPLAY_FLEX && depth > 0) {
            struct layout_unit_option recorded = {};
            if (layout_unit_equal(child_enough, LAYOUT_UNIT_MAX)) {
                recorded = cold_context_recorded_width(cold, tree, ch, env, (struct layout_unit_option){});
            }
            if (recorded.some) {
                child_sizes = min_max_sizes_fixed(recorded.value);
            } else {
                struct min_max_sizes_option nested =
                    intrinsic_simple_flex_intrinsic(ch, env, (struct layout_unit_option){}, false,
                                                    child_enough, ctx, cold, budget, cost, depth - 1);
                if (!nested.some) {
                    return (struct min_max_sizes_option){};
                }
                child_sizes = nested.value;
            }
        } else if ((cs->display == STYLE_DISPLAY_GRID || cs->display == STYLE_DISPLAY_BLOCK)
                   && !cinfo.has_leaf && depth > 0) {
            bool widest_here = layout_unit_equal(child_enough, LAYOUT_UNIT_MAX);
            struct intrinsic_input input = {
                .epoch = cinfo.epoch,
                .env = env,
                .ignore_preferred_inline_size = auto_min && csize.some,
                .ignore_inline_bounds = auto_min && !cbasis.some
                                        && (!length_value_is_auto(cs->min_size.at[0])
                                            || !length_value_is_auto(cs->max_size.at[0])),
                .max_content_only = widest_here,
            };
            struct flex_child_widths find_context = {ctx, ch, cs->display, input, child_enough, budget};
            if (!input.ignore_preferred_inline_size && !input.ignore_inline_bounds
                && cold_context_edits(cold)) {
                struct min_max_sizes_option kept = cold_context_kept_widths(
                    cold, ch, child_enough, widest_here, flex_child_widths_find, &find_context);
                if (!kept.some) {
                    return (struct min_max_sizes_option){};
                }
                child_sizes = kept.value;
            } else {
                struct min_max_sizes_option found = flex_child_widths_find(&find_context, cold);
                if (!found.some) {
                    return (struct min_max_sizes_option){};
                }
                child_sizes = widest_here ? min_max_sizes_fixed(found.value.max_content) : found.value;
            }
        } else {
            return (struct min_max_sizes_option){};
        }

        struct layout_unit auto_floor = cmin;
        if (auto_min) {
            struct layout_unit ceiling =
                MIN_OF(layout_unit_compare, csize.some ? csize.value : LAYOUT_UNIT_MAX,
                       cmax.some ? cmax.value : LAYOUT_UNIT_MAX);
            auto_floor = flex_clamp(child_sizes.min_content, cedges, ceiling);
        }
        int64_t item_gap = count == 0 ? 0 : layout_unit_raw(gap);
        struct layout_unit narrow = widest ? child_sizes.max_content : child_sizes.min_content;
        struct layout_unit contributions[2] = {narrow, child_sizes.max_content};
        for (size_t i = 0; i < 2; i++) {
            struct layout_unit value = csize.some ? csize.value : contributions[i];
            bool sum = is_row && (i == 1 || sum_min);
            if (cbasis.some && sum) {
                if (cs->flex_grow == 0.f) {
                    value = MIN_OF(layout_unit_compare, value, cbasis.value);
                }
                if (cs->flex_shrink == 0.f) {
                    value = MAX_OF(layout_unit_compare, value, cbasis.value);
                }
            }
            struct layout_unit border = flex_clamp_child(value, cmin, cmax);
            if (is_row) {
                border = MAX_OF(layout_unit_compare, border, auto_floor);
            }
            // A percentage lets an image shrink to its minimum (CSS Sizing 3 §5.2.2).
            if (i == 0 && leaf_sizing_is_replaced(cs->leaf_sizing)
                && (length_value_reads_basis(cs->size.at[0], calc)
                    || length_value_reads_basis(cs->max_size.at[0], calc))) {
                // One that cannot shrink stays at its flex base size. A percentage basis that
                // refers to no width is `content`, and the item's own width is not the base size.
                struct layout_unit_option own =
                    length_value_is_auto(cs->flex_basis) ? csize : (struct layout_unit_option){};
                struct layout_unit_option base = cbasis.some ? cbasis : own;
                if (!(sum && cs->flex_shrink == 0.f)) {
                    base = (struct layout_unit_option){};
                }
                border = base.some ? MAX_OF(layout_unit_compare, flex_clamp_child(base.value, cmin, cmax),
                                            auto_floor)
                                   : cmin;
            }
            int64_t outer = (int64_t)layout_unit_raw(border) + cm_x;
            if (sum) {
                sums[i] = sums[i] + outer + item_gap;
            } else {
                sums[i] = sums[i] > outer ? sums[i] : outer;
            }
        }
        count++;
        if (sum_room.some && sums[0] > (int64_t)layout_unit_raw(sum_room.value)) {
            break;
        }
    }

    if (cost) {
        *cost = flex_saturating_add(*cost, flex_saturating_add(flex_saturating_mul(count, 2), 2));
    }
    struct layout_unit min = layout_unit_add_add(
        MAX_OF(layout_unit_compare, layout_sum_saturate_to_unit(layout_sum_from_raw(sums[0])), GEOMETRY_ZERO),
        edges);
    struct layout_unit max = layout_unit_add_add(
        MAX_OF(layout_unit_compare, layout_sum_saturate_to_unit(layout_sum_from_raw(sums[1])), GEOMETRY_ZERO),
        edges);
    // A negative margin takes the sum of a wrapping row below its widest item, whose minimum
    // then decides both widths.
    bool raised = layout_unit_compare(min, max) > 0 && layout_unit_compare(min, enough) <= 0;
    struct min_max_sizes out = {
        .min_content = flex_clamp(min, min_x, max_x),
        .max_content = flex_clamp(MAX_OF(layout_unit_compare, max, min), min_x, max_x),
    };
    if (raised || (sum_room.some && layout_unit_compare(out.min_content, sum_room.value) > 0)) {
        return intrinsic_simple_flex_intrinsic(node, env, percent_basis_x, ignore_inline_bounds,
                                               LAYOUT_UNIT_MIN, ctx, cold, budget, cost, depth);
    }
    if (memoizable) {
        bool max_only = layout_unit_compare(out.min_content, enough) <= 0;
        width_memos_insert(cold->intrinsic_memos, node, max_only, out);
    }
    return (struct min_max_sizes_option){true, out};
}
