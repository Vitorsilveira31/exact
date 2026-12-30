// layout/api/src/leaf.rs
#include "layout.h"

// The measurement that an answer asks its source for, with what stays the same across asks.
struct leaf_answer_measure {
    struct measure_leaf *source;
    const struct step_context *ctx;
    struct env_revision env;
    struct epoch epoch;
    bool allow_definite_reuse;
    struct layout_pages_pages_leaf_memo *memos;
};

static bool leaf_answer_measure(const struct leaf_answer_measure *measure,
                                struct layout_unit_option_x2 constraints, struct leaf_metrics *out,
                                struct layout_refusal *error) {
    return leaf_read_memoized(measure->source, measure->ctx, measure->env, measure->epoch, constraints,
                              measure->allow_definite_reuse, measure->memos, out, error);
}

// `v.min(high).max(low)`: the low limit wins when the limits cross.
static struct layout_unit leaf_clamp(struct layout_unit v, struct layout_unit low, struct layout_unit high) {
    return MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, v, high), low);
}

// One axis of the border box: the known size, or the offer clamped to the limits, plus the edges.
static struct layout_unit leaf_axis_size(struct layout_unit_option known, struct layout_unit offer,
                                         struct layout_unit low, struct layout_unit high,
                                         struct layout_unit edge) {
    struct layout_unit inner = known.some ? known.value : leaf_clamp(offer, low, high);
    return layout_unit_add_add(inner, edge);
}

// The size that each axis of a measurement is offered for (`offered` in the answer).
static struct layout_unit_x2 leaf_offered(const struct constraint_space *space, struct layout_unit_x2 edges,
                                          const struct leaf_metrics *metrics) {
    struct layout_unit_x2 out;
    for (int a = 0; a < 2; a++) {
        switch (space->available.at[a].kind) {
        case AVAILABLE_MIN_CONTENT:
            out.at[a] = metrics->contributions.at[a].min_content;
            break;
        case AVAILABLE_MAX_CONTENT:
            out.at[a] = metrics->contributions.at[a].max_content;
            break;
        case AVAILABLE_DEFINITE:
            // An orthogonal parent leaves the fit to the box.
            if (a == 0 && space->orthogonal_flow) {
                struct min_max_sizes widths = metrics->contributions.at[0];
                struct layout_unit room = layout_unit_sub_sub(space->available.at[0].definite, edges.at[0]);
                out.at[0] = MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, room, widths.max_content),
                                   widths.min_content);
            } else {
                out.at[a] = metrics->size.at[a];
            }
            break;
        }
    }
    return out;
}

static bool leaf_same_sizes(struct layout_unit_x2 a, struct layout_unit_x2 b) {
    return layout_unit_compare(a.at[0], b.at[0]) == 0 && layout_unit_compare(a.at[1], b.at[1]) == 0;
}

// leaf.rs:656-838
bool leaf_answer(struct measure_leaf *source, const struct constraint_space *space, struct leaf_query query,
                 const struct step_context *ctx, struct epoch epoch,
                 struct layout_pages_pages_leaf_memo *memos, struct job_budget *budget,
                 struct frame_answer *out, struct layout_refusal *error) {
    bool intrinsic_query = query.kind != LEAF_QUERY_BOX;
    struct node_info info = ctx->tree->node_info(ctx->tree->self, ctx->node);
    if (info.children.count || info.has_text) {
        *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_LEAF, .leaf = LEAF_FAILURE_HAS_CHILDREN};
        return false;
    }
    const struct style_box_style *style = info.style;
    if (style->leaf_sizing.kind == LEAF_SIZING_BLOCK_TEXT || style->leaf_sizing.kind == LEAF_SIZING_BUTTON) {
        const struct style_text_style *text = ctx->tree->text_style(ctx->tree->self, ctx->node);
        if (text->properties.some)
            TRY(leaf_check_unsupported_measurement(text, style->writing, error));
    }
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    struct layout_unit_x4 padding;
    enum unit_diagnostic diagnostic;
    if (!resolve_nonneg_edges(&style->padding, constraint_space_padding_basis(space), calc, &padding,
                              &diagnostic)) {
        *error = layout_refusal_from_unit_diagnostic(diagnostic);
        return false;
    }
    struct layout_unit_x2 edges =
        resolve_edge_extents(style->writing, padding, style_box_style_padding_edge_inset(style));
    struct layout_unit_option content = {};
    if (style_box_style_has_content_block_limits(style) && !intrinsic_query
        && !space->ignore_own_bounds.at[1]) {
        struct layout_unit block;
        if (!leaf_content_block(source, space, ctx, epoch, memos, budget, &block, error))
            return false;
        content = (struct layout_unit_option){true, layout_unit_sub_sub(block, edges.at[1])};
    }
    struct leaf_constraints limits;
    if (!leaf_constraints_new(style, space, edges, calc, intrinsic_query, content, &limits, &diagnostic)) {
        *error = layout_refusal_from_unit_diagnostic(diagnostic);
        return false;
    }
    struct layout_unit_x2 min = limits.min, max = limits.max;
    struct layout_unit_option_x2 known = limits.known;
    // Both sizes can be known and still not tell how far text reaches past them.
    bool allow_definite_reuse = !style->aspect_ratio.some && !leaf_sizing_is_replaced(style->leaf_sizing)
                                && !(source && source->text_can_overflow(source->self));
    struct ratio_aspect_ratio_option authored;
    if (!ratio_aspect_ratio_preferred(style->aspect_ratio, &authored, &diagnostic)) {
        *error = layout_refusal_from_unit_diagnostic(diagnostic);
        return false;
    }
    if (leaf_sizing_ratio_from_host(style->leaf_sizing))
        authored = (struct ratio_aspect_ratio_option){};
    bool replaced = leaf_sizing_is_replaced(style->leaf_sizing);
    bool intrinsic_bounds = !space->ignore_own_bounds.at[0] && style_box_style_has_intrinsic_bounds(style, 0);
    struct layout_unit_option_x2 probe;
    if (replaced
        && ((!space->ignore_own_bounds.at[1] && style_box_style_has_intrinsic_bounds(style, 1))
            || (!space->ignore_own_size.at[1] && length_value_is_intrinsic_keyword(style->size.at[1])))
        && (!known.at[0].some || intrinsic_bounds)) {
        // A host given a block target can transfer it through its own ratio
        // before we have fitted the limits or applied an authored ratio.
        probe = (struct layout_unit_option_x2){};
    } else if (!replaced && intrinsic_bounds) {
        // Constrained text reports the offered width as both contributions.
        probe = (struct layout_unit_option_x2){.at = {{}, known.at[1]}};
    } else {
        probe = known;
    }
    // A question that reads no min-content contribution takes the natural size
    // alone, so a text leaf asks its host for no minimum. A box offered a definite or
    // max-content inline size reads only the measured size.
    bool reads_minimum;
    if (query.kind == LEAF_QUERY_INTRINSIC) {
        reads_minimum = !query.intrinsic.max_content_only;
    } else {
        reads_minimum = space->available.at[0].kind == AVAILABLE_MIN_CONTENT
                        || space->available.at[1].kind == AVAILABLE_MIN_CONTENT
                        || (space->orthogonal_flow && !known.at[0].some);
    }
    struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_option natural = {};
    bool probe_empty = !probe.at[0].some && !probe.at[1].some;
    if (!reads_minimum && probe_empty && !replaced && !style->aspect_ratio.some
        && !style_box_style_is_scroll_container(style)
        && !length_value_is_intrinsic_keyword(style->size.at[0]) && !intrinsic_bounds
        && style->leaf_sizing.kind != LEAF_SIZING_BLOCK) {
        if (source && source->natural_block_is_final(source->self)) {
            // A frame resumed without the job's memos measures into a scratch table.
            struct layout_pages_pages_leaf_memo scratch = layout_pages_pages_leaf_memo_default();
            struct layout_pages_pages_leaf_memo *table = memos ? memos : &scratch;
            enum leaf_failure failure;
            if (!leaf_measure_leaf_natural(ctx->tree, ctx->node, source, space->env, table, &natural,
                                           &failure)) {
                *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_LEAF, .leaf = failure};
                return false;
            }
        }
    }
    if (natural.some && intrinsic_query) {
        struct layout_unit_option none = {};
        *out = (struct frame_answer){
            .kind = FRAME_ANSWER_INTRINSIC,
            .intrinsic = {.min_content =
                              leaf_axis_size(none, LAYOUT_UNIT_ZERO, min.at[0], max.at[0], edges.at[0]),
                          .max_content =
                              leaf_axis_size(none, natural.value.second, min.at[0], max.at[0], edges.at[0])}};
        return true;
    }
    struct leaf_answer_measure measure = {source, ctx, space->env, epoch, allow_definite_reuse, memos};
    struct leaf_metrics answer;
    if (natural.some) {
        answer =
            leaf_metrics_fixed((struct layout_unit_x2){.at = {natural.value.second, natural.value.third}});
        answer.baseline = natural.value.fourth;
    } else if (!leaf_answer_measure(&measure, probe, &answer, error)) {
        return false;
    }
    bool simple = !replaced && !style->aspect_ratio.some && !answer.ratio.some
                  && !style_box_style_is_scroll_container(style)
                  && !length_value_is_intrinsic_keyword(style->size.at[0]) && !intrinsic_bounds;
    if (!simple)
        return leaf_answer_complex(source, space, intrinsic_query, ctx, style, padding, edges, min, max,
                                   known, authored, answer, budget, out, error);
    if (intrinsic_query) {
        struct min_max_sizes intrinsic = answer.contributions.at[0];
        // Every path answers a max-content-only question with the same lower bound.
        struct layout_unit min_content = reads_minimum ? intrinsic.min_content : LAYOUT_UNIT_ZERO;
        *out = (struct frame_answer){
            .kind = FRAME_ANSWER_INTRINSIC,
            .intrinsic = {
                .min_content = leaf_axis_size(known.at[0], min_content, min.at[0], max.at[0], edges.at[0]),
                .max_content =
                    leaf_axis_size(known.at[0], intrinsic.max_content, min.at[0], max.at[0], edges.at[0])}};
        return true;
    }
    struct layout_unit_x2 requested = leaf_offered(space, edges, &answer);
    struct layout_unit_x2 size;
    for (int a = 0; a < 2; a++)
        size.at[a] = leaf_axis_size(known.at[a], requested.at[a], min.at[a], max.at[a], edges.at[a]);
    struct leaf_metrics measured = answer;
    if (!known.at[0].some && !known.at[1].some) {
        struct layout_unit_x2 used, measured_at = {.at = {answer.size.at[0], requested.at[1]}};
        for (int a = 0; a < 2; a++)
            used.at[a] = layout_unit_sub_sub(size.at[a], edges.at[a]);
        int axis = -1;
        for (int a = 0; a < 2 && axis < 0; a++)
            if (layout_unit_compare(used.at[a], measured_at.at[a]) != 0)
                axis = a;
        if (axis >= 0) {
            struct layout_unit_option_x2 constrained = {};
            constrained.at[axis] = (struct layout_unit_option){true, used.at[axis]};
            if (!leaf_answer_measure(&measure, constrained, &measured, error))
                return false;
            struct layout_unit_x2 revised = leaf_offered(space, edges, &measured);
            revised.at[axis] = used.at[axis];
            for (int a = 0; a < 2; a++)
                size.at[a] = leaf_axis_size(known.at[a], revised.at[a], min.at[a], max.at[a], edges.at[a]);
        }
    }
    struct layout_unit_x2 fitted;
    struct layout_unit_option_x2 final_known;
    for (int a = 0; a < 2; a++) {
        fitted.at[a] = layout_unit_sub_sub(size.at[a], edges.at[a]);
        final_known.at[a] = (struct layout_unit_option){true, fitted.at[a]};
    }
    if (!leaf_same_sizes(fitted, measured.size)) {
        if (!leaf_answer_measure(&measure, final_known, &measured, error))
            return false;
    }
    *out = leaf_fragment(ctx, space, style, padding, size, &measured, known.at[1]);
    return true;
}

// leaf.rs:844-864
bool leaf_content_block(struct measure_leaf *source, const struct constraint_space *space,
                        const struct step_context *ctx, struct epoch epoch,
                        struct layout_pages_pages_leaf_memo *memos, struct job_budget *budget,
                        struct layout_unit *out, struct layout_refusal *error) {
    struct constraint_space copy = constraint_space_clone(space);
    copy.fixed.at[1] = (struct layout_unit_definite_pair_option){};
    copy.ignore_own_size.at[1] = true;
    copy.ignore_own_bounds.at[1] = true;
    struct leaf_query query = {.kind = LEAF_QUERY_BOX};
    struct frame_answer natural;
    if (!leaf_answer(source, &copy, query, ctx, epoch, memos, budget, &natural, error))
        return false;
    if (natural.kind != FRAME_ANSWER_LAYOUT)
        UNREACHABLE("a box question returns a layout");
    bool vertical =
        types_writing_mode_is_vertical(ctx->tree->style(ctx->tree->self, ctx->node)->writing.mode);
    struct layout_size size = fragment_arena_borrow(ctx->arena, natural.layout)->size;
    fragment_arena_release(ctx->arena, natural.layout);
    *out = vertical ? size.width : size.height;
    return true;
}
