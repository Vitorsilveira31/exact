// layout/api/src/leaf.rs
#include "layout.h"

// leaf.rs:884-886 (the closure `clamp_bounds`)
static struct layout_unit answer_clamp(size_t a, struct layout_unit_x2 min, struct layout_unit_x2 max,
                                       struct layout_unit v) {
    return MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, v, max.at[a]), min.at[a]);
}

// leaf.rs:918-928 (the closure `transfer` and the ratio edges it captures). A `?` on its
// diagnostic is the refusal `From<UnitDiagnostic>` makes (job.rs:227).
struct answer_transfer {
    const struct style_box_style *style;
    struct f64_option natural;
    struct layout_unit_x2_option natural_components;
    struct ratio_aspect_ratio_option authored;
    struct layout_unit_x2 ratio_edges;
};

static bool answer_transfer(const struct answer_transfer *t, size_t axis, struct layout_unit value,
                            struct layout_unit *out, struct layout_refusal *error) {
    struct layout_unit from = layout_unit_add_add(value, t->ratio_edges.at[axis]);
    bool vertical = types_writing_mode_is_vertical(t->style->writing.mode);
    bool to_width = (axis == 1) != vertical;
    struct layout_unit to = {};
    if (t->natural.some) {
        enum unit_diagnostic diagnostic;
        if (!metrics_transfer_natural(t->natural.value, t->natural_components, axis, from, &to,
                                      &diagnostic)) {
            *error =
                (struct layout_refusal){.kind = LAYOUT_REFUSAL_INVALID_LENGTH, .invalid_length = diagnostic};
            return false;
        }
    } else if (t->authored.some) {
        to = ratio_aspect_ratio_transfer(t->authored.value, from, to_width);
    } else {
        UNREACHABLE("a ratio was selected");
    }
    *out =
        MAX_OF(layout_unit_compare, layout_unit_sub_sub(to, t->ratio_edges.at[1 - axis]), LAYOUT_UNIT_ZERO);
    return true;
}

// leaf.rs:957-964 (the closure `natural_block`)
static bool answer_natural_block(const struct answer_transfer *t, bool fills_offer,
                                 struct layout_unit_option available_inline, struct layout_unit max_content,
                                 struct layout_unit_x2 inline_limits, struct layout_unit *out,
                                 struct layout_refusal *error) {
    struct layout_unit inline_size = max_content;
    if (fills_offer)
        inline_size = available_inline.some ? available_inline.value : LAYOUT_UNIT_ZERO;
    struct layout_unit value =
        MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, inline_size, inline_limits.at[1]),
               inline_limits.at[0]);
    return answer_transfer(t, 0, value, out, error);
}

// leaf.rs:1029-1030 (the closure `keyword`)
static struct layout_unit_option answer_keyword(struct length_value value, struct min_max_sizes sizes,
                                                struct layout_unit_option available) {
    struct size_keyword_option keyword = length_value_intrinsic_keyword(value);
    if (!keyword.some)
        return (struct layout_unit_option){};
    return size_keyword_evaluate(keyword.value, sizes, available);
}

// leaf.rs:231-243 (fills_block, which has no C function of its own)
static bool answer_fills_block(const struct layout_tree *tree, struct node_key node,
                               const struct style_box_style *style) {
    bool can_fill =
        style->leaf_sizing.kind == LEAF_SIZING_BLOCK
        || (style->leaf_sizing.kind == LEAF_SIZING_BLOCK_TEXT && style->float_ == FLOAT_SIDE_NONE);
    if (!can_fill)
        return false;
    struct node_key_option parent = tree->parent(tree->self, node);
    if (!parent.some)
        return true;
    enum style_display display = tree->style(tree->self, parent.value)->display;
    return display == STYLE_DISPLAY_BLOCK || display == STYLE_DISPLAY_FLOW_ROOT
           || display == STYLE_DISPLAY_INLINE_BLOCK;
}

// leaf.rs:1175-1192 (the closure `offered`)
static struct layout_unit_x2 answer_offered(const struct constraint_space *space, bool replaced,
                                            bool fills_offer, struct layout_unit_option available_inline,
                                            struct min_max_sizes intrinsic,
                                            const struct leaf_metrics *metrics) {
    struct layout_unit_x2 out = {};
    for (size_t a = 0; a < 2; a++) {
        if (space->available.at[a].kind == AVAILABLE_MIN_CONTENT)
            out.at[a] = metrics->contributions.at[a].min_content;
        else if (space->available.at[a].kind == AVAILABLE_MAX_CONTENT)
            out.at[a] = metrics->contributions.at[a].max_content;
        else if (a == 0 && fills_offer)
            out.at[a] = available_inline.value;
        else if (a == 0
                 && (space->auto_inline == AUTO_INLINE_FIT_CONTENT || (space->orthogonal_flow && !replaced)))
            out.at[a] = MAX_OF(layout_unit_compare,
                               MIN_OF(layout_unit_compare, available_inline.value, intrinsic.max_content),
                               intrinsic.min_content);
        else
            out.at[a] = metrics->size.at[a];
    }
    return out;
}

// leaf.rs:1070-1074 (the closure `inline`)
static struct layout_unit answer_inline(struct layout_unit_option size, bool grows, struct layout_unit_x2 min,
                                        struct layout_unit_x2 max, struct layout_unit content) {
    if (size.some && grows)
        return MAX_OF(layout_unit_compare, size.value, answer_clamp(0, min, max, content));
    if (size.some)
        return size.value;
    return answer_clamp(0, min, max, content);
}

// leaf.rs:1096 (the closure `|| Some(transferred)`)
static struct layout_unit_option answer_transferred(void *context) {
    return (struct layout_unit_option){true, *(struct layout_unit *)context};
}

// leaf.rs:1122-1157 (the closure `size_for` with what it captures)
struct answer_size {
    struct answer_transfer transfer;
    struct layout_unit_option_x2 known;
    struct layout_unit_x2 min, max, edges, natural_size;
    bool has_ratio, has_natural_size, authored, replaced, positioned, intrinsic_query, round_trip_default;
};

static bool answer_size_for(const struct answer_size *s, struct layout_unit inline_size,
                            struct layout_unit block_size, struct layout_unit_x2 *out,
                            struct layout_refusal *error) {
    struct layout_unit_x2 size = {{s->known.at[0].some ? s->known.at[0].value : inline_size,
                                   s->known.at[1].some ? s->known.at[1].value : block_size}};
    if (s->has_ratio) {
        if (!s->known.at[0].some && s->known.at[1].some) {
            TRY(answer_transfer(&s->transfer, 1, size.at[1], &size.at[0], error));
        } else if (!s->known.at[1].some) {
            if (!s->has_natural_size && !s->known.at[0].some) {
                struct layout_unit floor = {};
                TRY(answer_transfer(&s->transfer, 1, LAYOUT_UNIT_ZERO, &floor, error));
                size.at[0] = MAX_OF(layout_unit_compare, size.at[0], floor);
            }
            size.at[0] = answer_clamp(0, s->min, s->max, size.at[0]);
            // An image that no limit narrows keeps its natural size. That is what it counts for
            // its container's content, and an item's width can come from either. A width that
            // a limit gave follows the rounded height, as in Chromium.
            bool keeps_natural_size = !s->authored && s->has_natural_size && !s->known.at[0].some
                                      && layout_unit_equal(size.at[0], s->natural_size.at[0]);
            if (keeps_natural_size)
                size.at[1] = s->natural_size.at[1];
            else
                TRY(answer_transfer(&s->transfer, 0, size.at[0], &size.at[1], error));
            struct layout_unit block = answer_clamp(1, s->min, s->max, size.at[1]);
            if (!s->known.at[0].some
                && (!layout_unit_equal(block, size.at[1]) || s->round_trip_default
                    || (s->replaced && (s->authored || (!s->intrinsic_query && !keeps_natural_size))
                        && (s->has_natural_size || s->positioned))))
                TRY(answer_transfer(&s->transfer, 1, block, &size.at[0], error));
        }
    }
    struct layout_unit_x2 result = {};
    for (size_t a = 0; a < 2; a++) {
        struct layout_unit v =
            s->known.at[a].some ? s->known.at[a].value : answer_clamp(a, s->min, s->max, size.at[a]);
        result.at[a] = layout_unit_add_add(v, s->edges.at[a]);
    }
    *out = result;
    return true;
}

// leaf.rs:869-1215
bool leaf_answer_complex(struct measure_leaf *source, const struct constraint_space *space,
                         bool intrinsic_query, const struct step_context *ctx,
                         const struct style_box_style *style, struct layout_unit_x4 padding,
                         struct layout_unit_x2 edges, struct layout_unit_x2 min, struct layout_unit_x2 max,
                         struct layout_unit_option_x2 known, struct ratio_aspect_ratio_option authored,
                         struct leaf_metrics answer, struct job_budget *_budget, struct frame_answer *out,
                         struct layout_refusal *error) {
    (void)_budget;
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    bool replaced = leaf_sizing_is_replaced(style->leaf_sizing);
    struct layout_unit_option available_inline = {};
    struct layout_unit_option offer = constraint_space_inline_offer(space);
    if (offer.some)
        available_inline = (struct layout_unit_option){
            true,
            MAX_OF(layout_unit_compare, layout_unit_sub_sub(offer.value, edges.at[0]), LAYOUT_UNIT_ZERO)};
    bool positioned = style->position == STYLE_POSITION_ABSOLUTE || style->position == STYLE_POSITION_FIXED;
    struct f64_option natural = authored.some ? (struct f64_option){} : answer.ratio;
    struct layout_unit_x2_option natural_components = {};
    if (natural.some && replaced)
        natural_components = metrics_ratio_components(natural.value, answer.size);
    bool has_ratio = natural.some || authored.some;
    bool cyclic_inline = intrinsic_query && replaced && !space->percent_basis.at[0].some;
    bool cyclic_preferred =
        cyclic_inline && !space->ignore_own_size.at[0] && length_value_reads_basis(style->size.at[0], calc);
    bool cyclic_maximum = cyclic_inline && !space->ignore_own_bounds.at[0]
                          && length_value_reads_basis(style->max_size.at[0], calc);
    // A default width gives an image a height, and that its width.
    bool round_trip_default = cyclic_preferred && !answer.has_natural_size
                              && length_value_is_percentage_in(style->size.at[0], calc);
    // An image without a natural size fills its offer. One that has not loaded does not beside a
    // percentage width: as an item it can then shrink to nothing.
    bool fills_offer = has_ratio && !answer.has_natural_size
                       && (!layout_unit_equal(answer.size.at[0], LAYOUT_UNIT_ZERO)
                           || !length_value_reads_basis(style->size.at[0], calc));
    if (replaced && !answer.has_natural_size && has_ratio) {
        answer.contributions.at[0].min_content = LAYOUT_UNIT_ZERO;
        if (!length_value_reads_basis(style->size.at[0], calc))
            answer.contributions.at[0].max_content = LAYOUT_UNIT_ZERO;
    }
    struct layout_unit_x2 ratio_edges = {{LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO}};
    if (authored.some && style_box_style_ratio_box_sizing(style) == STYLE_BOX_SIZING_BORDER_BOX)
        ratio_edges = edges;
    struct answer_transfer transfer = {style, natural, natural_components, authored, ratio_edges};

    if (intrinsic_query && !replaced && !has_ratio && style_box_style_uses_intrinsic_keyword(style, 0)) {
        struct size_keyword_option preferred = {};
        struct layout_unit_option specified = {};
        if (!space->ignore_own_size.at[0]) {
            preferred = length_value_intrinsic_keyword(style->size.at[0]);
            specified = known.at[0];
        }
        struct min_max_sizes sizes = min_max_sizes_contribution(
            answer.contributions.at[0], style, (struct layout_unit_x2){{min.at[0], max.at[0]}},
            space->ignore_own_bounds.at[0], preferred, specified);
        *out = (struct frame_answer){.kind = FRAME_ANSWER_INTRINSIC,
                                     .intrinsic = {layout_unit_add_add(sizes.min_content, edges.at[0]),
                                                   layout_unit_add_add(sizes.max_content, edges.at[0])}};
        return true;
    }
    if (replaced || style_box_style_uses_intrinsic_keyword(style, 0)) {
        // Fit the definite inline size before it supplies block limits.
        // Otherwise a constrained block size can determine the inline size.
        bool ratio_only = replaced && has_ratio && !answer.has_natural_size;
        struct layout_unit_x2 inline_limits = min_max_sizes_inline_limits(
            answer.contributions.at[0], style, (struct layout_unit_x2){{min.at[0], max.at[0]}},
            available_inline, space->ignore_own_bounds.at[0]);
        bool pending_bounds =
            replaced && !space->ignore_own_bounds.at[1] && style_box_style_has_intrinsic_bounds(style, 1);
        size_t order[2] = {1, 0};
        size_t order_count = 2;
        if (!replaced) {
            order[0] = 0;
            order_count = 1;
        } else if (known.at[0].some) {
            order[0] = 0;
            order[1] = 1;
        }
        for (size_t i = 0; i < order_count; i++) {
            size_t axis = order[i];
            if (!style_box_style_uses_intrinsic_keyword(style, axis))
                continue;
            struct layout_unit_option available = {};
            if (space->available.at[axis].kind == AVAILABLE_DEFINITE)
                available = (struct layout_unit_option){
                    true, MAX_OF(layout_unit_compare,
                                 layout_unit_sub_sub(space->available.at[axis].definite, edges.at[axis]),
                                 LAYOUT_UNIT_ZERO)};
            else if (space->available.at[axis].kind == AVAILABLE_MIN_CONTENT && !replaced)
                available = (struct layout_unit_option){true, LAYOUT_UNIT_ZERO};

            struct layout_unit_option block = known.at[1 - axis];
            struct min_max_sizes sizes;
            if (has_ratio && !replaced) {
                struct layout_unit upper = max.at[1];
                if (!layout_unit_equal(max.at[1], LAYOUT_UNIT_MAX))
                    TRY(answer_transfer(&transfer, 1, max.at[1], &upper, error));
                struct layout_unit_option size_value = {};
                if (block.some) {
                    size_value.some = true;
                    TRY(answer_transfer(&transfer, 1, block.value, &size_value.value, error));
                }
                struct layout_unit lower = {};
                TRY(answer_transfer(&transfer, 1, min.at[1], &lower, error));
                struct inline_transfer inline_fit = {
                    size_value, {{lower, upper}}, style_box_style_ratio_can_grow_to_content(style, 0)};
                sizes = inline_transfer_apply(&inline_fit, answer.contributions.at[0]);
            } else if (axis == 0 && block.some && has_ratio && answer.has_natural_size && known.at[0].some
                       && pending_bounds) {
                // The block target still depends on the inline fit. Start
                // with the natural size, then transfer the fitted inline size.
                struct block_fit fit = {{true, block.value}, {{min.at[1], max.at[1]}}};
                struct layout_unit natural_block = {};
                TRY(answer_natural_block(&transfer, fills_offer, available_inline,
                                         answer.contributions.at[0].max_content, inline_limits,
                                         &natural_block, error));
                struct layout_unit resolved = block_fit_resolve(fit, style, natural_block);
                struct layout_unit fitted = {};
                TRY(answer_transfer(&transfer, 1, resolved, &fitted, error));
                sizes = min_max_sizes_fixed(fitted);
            } else if (has_ratio && block.some) {
                struct layout_unit other = {};
                TRY(answer_transfer(&transfer, 1 - axis, block.value, &other, error));
                sizes = min_max_sizes_fixed(other);
            } else if (axis == 0 && !block.some && ratio_only) {
                // A ratio alone contributes zero during intrinsic measurement.
                // Leave the inline size automatic until layout has an offer.
                continue;
            } else if (axis == 0 && !block.some && replaced && has_ratio) {
                struct layout_unit lower = {};
                TRY(answer_transfer(&transfer, 1, min.at[1], &lower, error));
                struct layout_unit upper = {};
                if (layout_unit_equal(max.at[1], LAYOUT_UNIT_MAX)) {
                    upper = LAYOUT_UNIT_MAX;
                } else if (pending_bounds && length_value_is_intrinsic_keyword(style->min_size.at[1])) {
                    struct layout_unit natural_block = {};
                    TRY(answer_natural_block(&transfer, fills_offer, available_inline,
                                             answer.contributions.at[0].max_content, inline_limits,
                                             &natural_block, error));
                    TRY(answer_transfer(&transfer, 1, MAX_OF(layout_unit_compare, max.at[1], natural_block),
                                        &upper, error));
                } else {
                    TRY(answer_transfer(&transfer, 1, max.at[1], &upper, error));
                }
                sizes = min_max_sizes_constrained(
                    answer.contributions.at[0], (struct layout_unit_x2){{lower, upper}},
                    (struct size_keyword_option){}, (struct layout_unit_option){});
            } else if (axis == 1 && !block.some && has_ratio) {
                struct layout_unit natural_block = {};
                TRY(answer_natural_block(&transfer, fills_offer, available_inline,
                                         answer.contributions.at[0].max_content, inline_limits,
                                         &natural_block, error));
                sizes = min_max_sizes_fixed(natural_block);
            } else {
                sizes = answer.contributions.at[axis];
            }

            if (!space->ignore_own_bounds.at[axis]) {
                struct layout_unit_option v = answer_keyword(style->min_size.at[axis], sizes, available);
                if (v.some)
                    min.at[axis] = MAX_OF(layout_unit_compare, min.at[axis], v.value);
                v = answer_keyword(style->max_size.at[axis], sizes, available);
                if (v.some)
                    max.at[axis] = MIN_OF(layout_unit_compare, max.at[axis], v.value);
            }
            // Fit-content text contributes both endpoints until it has an offer.
            // A ratio-only block size follows the used inline size to avoid rounding twice.
            bool fit_query = !replaced && intrinsic_query && style->size.at[axis].kind == LENGTH_VALUE_KEYWORD
                             && style->size.at[axis].keyword == SIZE_KEYWORD_FIT_CONTENT;
            if (!space->ignore_own_size.at[axis] && !fit_query && !(axis == 1 && ratio_only)
                && !known.at[axis].some)
                known.at[axis] = answer_keyword(style->size.at[axis], sizes, available);
            if (known.at[axis].some)
                known.at[axis].value = answer_clamp(axis, min, max, known.at[axis].value);
        }
    }
    if (has_ratio && !replaced) {
        // The block solver's steps for a preferred ratio (CSS Sizing 4 §§5.1–5.2).
        struct layout_unit_option_x2 size = known;
        bool grows[2] = {};
        if (!size.at[0].some && !size.at[1].some && !space->ignore_own_size.at[0]) {
            struct layout_unit low = {};
            TRY(answer_transfer(&transfer, 1, min.at[1], &low, error));
            min.at[0] = answer_clamp(0, min, max, low);
            if (!layout_unit_equal(max.at[1], LAYOUT_UNIT_MAX)) {
                struct layout_unit high = {};
                TRY(answer_transfer(&transfer, 1, max.at[1], &high, error));
                max.at[0] =
                    MIN_OF(layout_unit_compare, max.at[0], MAX_OF(layout_unit_compare, high, min.at[0]));
            }
        }
        if (!size.at[0].some && size.at[1].some && !space->ignore_own_size.at[0]) {
            struct layout_unit from_block = {};
            TRY(answer_transfer(&transfer, 1, size.at[1].value, &from_block, error));
            size.at[0] = (struct layout_unit_option){true, answer_clamp(0, min, max, from_block)};
            grows[0] = style_box_style_automatic_content_minimum(style, 0);
        }
        struct min_max_sizes content = {};
        if (!size.at[0].some || grows[0]) {
            struct leaf_metrics read_metrics = {};
            TRY(leaf_read(source, ctx, (struct layout_unit_option_x2){}, &read_metrics, error));
            content = read_metrics.contributions.at[0];
        } else {
            content = answer.contributions.at[0];
        }
        struct layout_unit least = answer_inline(size.at[0], grows[0], min, max, content.min_content);
        if (intrinsic_query) {
            struct layout_unit max_content =
                size.at[0].some ? least : answer_inline(size.at[0], grows[0], min, max, content.max_content);
            *out = (struct frame_answer){.kind = FRAME_ANSWER_INTRINSIC,
                                         .intrinsic = {layout_unit_add_add(least, edges.at[0]),
                                                       layout_unit_add_add(max_content, edges.at[0])}};
            return true;
        }
        bool fits = space->auto_inline == AUTO_INLINE_FIT_CONTENT || space->orthogonal_flow;
        struct layout_unit width = least;
        if (!size.at[0].some && available_inline.some && !fits
            && answer_fills_block(ctx->tree, ctx->node, style)) {
            width = answer_clamp(0, min, max, available_inline.value);
        } else if (!size.at[0].some && available_inline.some) {
            struct layout_unit offer = MAX_OF(
                layout_unit_compare, MIN_OF(layout_unit_compare, content.max_content, available_inline.value),
                content.min_content);
            width = answer_inline(size.at[0], grows[0], min, max, offer);
        } else if (!size.at[0].some && !available_inline.some
                   && space->available.at[0].kind == AVAILABLE_MAX_CONTENT) {
            width = answer_inline(size.at[0], grows[0], min, max, content.max_content);
        }
        struct leaf_metrics measured = {};
        TRY(leaf_read(source, ctx, (struct layout_unit_option_x2){{{true, width}}}, &measured, error));
        struct layout_unit transferred = {};
        TRY(answer_transfer(&transfer, 0, width, &transferred, error));
        struct layout_unit_option limited = constraint_space_fit_ratio_block(
            space, style, size.at[1], (struct layout_unit_x2){{min.at[1], max.at[1]}}, answer_transferred,
            &transferred);
        struct layout_unit height = {};
        if (limited.some) {
            height = limited.value;
        } else if (size.at[1].some) {
            height = size.at[1].value;
        } else {
            height = answer_clamp(1, min, max, transferred);
            if (constraint_space_ratio_block_grows_to_content(space, style))
                height = MAX_OF(layout_unit_compare, height, answer_clamp(1, min, max, measured.size.at[1]));
        }
        if (!layout_unit_equal(measured.size.at[0], width)
            || !layout_unit_equal(measured.size.at[1], height)) {
            struct layout_unit_option_x2 measured_at = {{{true, width}, {true, height}}};
            TRY(leaf_read(source, ctx, measured_at, &measured, error));
        }
        *out = leaf_fragment(ctx, space, style, padding,
                             (struct layout_unit_x2){{layout_unit_add_add(width, edges.at[0]),
                                                      layout_unit_add_add(height, edges.at[1])}},
                             &measured, known.at[1]);
        return true;
    }
    struct answer_size size_for = {.transfer = transfer,
                                   .known = known,
                                   .min = min,
                                   .max = max,
                                   .edges = edges,
                                   .natural_size = answer.size,
                                   .has_ratio = has_ratio,
                                   .has_natural_size = answer.has_natural_size,
                                   .authored = authored.some,
                                   .replaced = replaced,
                                   .positioned = positioned,
                                   .intrinsic_query = intrinsic_query,
                                   .round_trip_default = round_trip_default};
    struct min_max_sizes intrinsic = answer.contributions.at[0];
    if (intrinsic_query) {
        struct layout_unit min_content = {};
        if (cyclic_preferred || cyclic_maximum) {
            min_content = layout_unit_add_add(min.at[0], edges.at[0]);
        } else {
            struct layout_unit_x2 sized = {};
            TRY(answer_size_for(&size_for, intrinsic.min_content, answer.size.at[1], &sized, error));
            min_content = sized.at[0];
        }
        struct layout_unit_x2 sized_max = {};
        TRY(answer_size_for(&size_for, intrinsic.max_content, answer.size.at[1], &sized_max, error));
        *out = (struct frame_answer){.kind = FRAME_ANSWER_INTRINSIC,
                                     .intrinsic = {min_content, sized_max.at[0]}};
        return true;
    }
    struct layout_unit_x2 requested =
        answer_offered(space, replaced, fills_offer, available_inline, intrinsic, &answer);
    struct layout_unit_x2 size = {};
    TRY(answer_size_for(&size_for, requested.at[0], requested.at[1], &size, error));
    struct leaf_metrics measured = answer;
    bool known_none = !known.at[0].some && !known.at[1].some;
    if (!has_ratio
        && (known_none || (known.at[0].some && !layout_unit_equal(known.at[0].value, answer.size.at[0])))) {
        struct layout_unit_x2 used = {
            {layout_unit_sub_sub(size.at[0], edges.at[0]), layout_unit_sub_sub(size.at[1], edges.at[1])}};
        struct layout_unit_x2 measured_at = {{answer.size.at[0], requested.at[1]}};
        bool found = false;
        size_t axis = 0;
        for (size_t a = 0; a < 2 && !found; a++) {
            if (!layout_unit_equal(used.at[a], measured_at.at[a])) {
                found = true;
                axis = a;
            }
        }
        if (found) {
            struct layout_unit_option_x2 constrained = known;
            constrained.at[axis] = (struct layout_unit_option){true, used.at[axis]};
            TRY(leaf_read(source, ctx, constrained, &measured, error));
            struct layout_unit_x2 revised =
                answer_offered(space, replaced, fills_offer, available_inline, intrinsic, &measured);
            revised.at[axis] = used.at[axis];
            TRY(answer_size_for(&size_for, revised.at[0], revised.at[1], &size, error));
        }
    }
    struct layout_unit_option_x2 final_known = {{{true, layout_unit_sub_sub(size.at[0], edges.at[0])},
                                                 {true, layout_unit_sub_sub(size.at[1], edges.at[1])}}};
    if (!layout_unit_equal(final_known.at[0].value, measured.size.at[0])
        || !layout_unit_equal(final_known.at[1].value, measured.size.at[1]))
        TRY(leaf_read(source, ctx, final_known, &measured, error));
    *out = leaf_fragment(ctx, space, style, padding, size, &measured, known.at[1]);
    return true;
}

// leaf.rs:1217-1241
// The box with the lines that reach past it. A line wider than the box starts at the
// box's start edge (CSS Text 3 §6.1).
struct layout_rect leaf_text_overflow(const struct style_box_style *style, struct layout_size size,
                                      struct layout_unit_x3 arg2, const struct leaf_metrics *measured) {
    struct layout_unit top = arg2.at[0];
    struct layout_unit right = arg2.at[1];
    struct layout_unit left = arg2.at[2];
    struct layout_sides inset = style_box_style_padding_edge_inset(style);
    struct layout_unit width = leaf_metrics_reach(measured);
    struct layout_size text = {width, measured->contributions.at[1].max_content};
    struct layout_unit x =
        style->writing.direction == TYPES_DIRECTION_LTR
            ? layout_unit_add_add(left, inset.left)
            : layout_unit_sub_sub(layout_unit_sub_sub(layout_unit_sub_sub(size.width, right), inset.right),
                                  width);
    struct layout_unit y = layout_unit_add_add(top, inset.top);
    struct scroll_content bounds = scroll_content_default();
    scroll_content_include(&bounds, cold_child_border_box(text), (struct layout_point){x, y});
    return scroll_content_border_overflow(bounds, size);
}

// leaf.rs:1244-1315
struct frame_answer leaf_fragment(const struct step_context *ctx, const struct constraint_space *space,
                                  const struct style_box_style *style, struct layout_unit_x4 arg3,
                                  struct layout_unit_x2 size, const struct leaf_metrics *measured,
                                  struct layout_unit_option known_block) {
    struct layout_unit top = arg3.at[0];
    struct layout_unit right = arg3.at[1];
    struct layout_unit bottom = arg3.at[2];
    struct layout_unit left = arg3.at[3];
    struct layout_sides inset = style_box_style_padding_edge_inset(style);
    struct layout_unit block_start = layout_unit_add_add(top, inset.top);
    if (style->writing.mode == TYPES_WRITING_MODE_VERTICAL_RL
        || style->writing.mode == TYPES_WRITING_MODE_SIDEWAYS_RL)
        block_start = layout_unit_add_add(right, inset.right);
    else if (style->writing.mode == TYPES_WRITING_MODE_VERTICAL_LR
             || style->writing.mode == TYPES_WRITING_MODE_SIDEWAYS_LR)
        block_start = layout_unit_add_add(left, inset.left);
    struct layout_unit_option baseline = {};
    if (measured->baseline.some)
        baseline =
            (struct layout_unit_option){true, layout_unit_add_add(measured->baseline.value, block_start)};
    struct layout_size box = {size.at[0], size.at[1]};
    if (types_writing_mode_is_vertical(style->writing.mode))
        box = (struct layout_size){size.at[1], size.at[0]};
    struct scroll_geometry *scroll = nullptr;
    if (style_box_style_is_scroll_container(style))
        scroll = scroll_content_finish(scroll_content_default(), style, box,
                                       writing_reversed_physical_axes(space->writing));
    bool shows_text = false;
    if (leaf_metrics_overflows(measured) && style->writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB) {
        struct measure_leaf_mut_option source = ctx->tree->leaf_source(ctx->tree->self, ctx->node);
        shows_text = source.some && source.value && leaf_shows_overflow(source.value, ctx->tree, ctx->node);
    }
    struct fragment fragment = fragment_default();
    fragment.node = ctx->node;
    fragment.key = ctx->key.value;
    fragment.size = box;
    fragment.overflow =
        shows_text ? leaf_text_overflow(style, box, (struct layout_unit_x3){{top, right, left}}, measured)
                   : (struct layout_rect){.width = box.width, .height = box.height};
    fragment.padding = (struct layout_sides){top, right, bottom, left};
    fragment.border = style->border;
    fragment.scroll = scroll;
    fragment.baselines = (struct baselines){baseline, baseline};
    if (!space->new_formatting_context) {
        struct layout_unit offset =
            layout_unit_add_add(space->margin_strut.positive, space->margin_strut.negative);
        if (space->bfc_offset.some)
            offset = space->bfc_offset.value.y;
        fragment.bfc_block_offset = (struct layout_unit_option){true, offset};
    }
    fragment.exclusions_out =
        space->new_formatting_context ? (struct exclusion_space_id_option){} : space->exclusions;
    bool definite = known_block.some && (!space->fixed.at[1].some || space->fixed.at[1].value.second.value);
    fragment.proof = definite ? HEIGHT_PROOF_DEFINITE : HEIGHT_PROOF_MEASURED;
    return (struct frame_answer){.kind = FRAME_ANSWER_LAYOUT,
                                 .layout = fragment_arena_insert(ctx->arena, fragment)};
}

// leaf.rs:1318-1329
struct frame_step leaf_frame_step(struct leaf_frame *self, struct step_context *ctx,
                                  struct job_budget *budget) {
    struct frame_answer answered = {};
    struct layout_refusal refusal = {};
    if (leaf_answer(self->source, &self->space, self->query, ctx, (struct epoch){0}, nullptr, budget,
                    &answered, &refusal))
        return (struct frame_step){.kind = FRAME_STEP_FINISH, .finish = answered};
    return (struct frame_step){.kind = FRAME_STEP_REFUSE, .refuse = refusal};
}
