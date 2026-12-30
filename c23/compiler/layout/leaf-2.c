// layout/api/src/leaf.rs
#include "layout.h"

static bool leaf_read_em_block(struct u8_x2 em, const struct step_context *ctx,
                               struct layout_unit_option_x2 known, struct leaf_metrics *out,
                               struct layout_refusal *error);
static struct size_containment_option leaf_contained_object(const struct style_box_style *style);

// leaf.rs:397-407
// The answer for an image with an automatic size. The general solver has to find what the natural
// size of an image with two sizes decides.
struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option leaf_measure_open_image(
    const struct style_box_style *s, struct measure_leaf *src, struct layout_unit_option_x2 known) {
    bool has_auto = s->size.at[0].kind == LENGTH_VALUE_AUTO || s->size.at[1].kind == LENGTH_VALUE_AUTO;
    if (!leaf_sizing_is_replaced(s->leaf_sizing) || !has_auto)
        return (struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option){};
    struct layout_unit_x2_option image = leaf_measure_image(src, known);
    if (!image.some)
        return (struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option){};
    struct layout_unit w = image.value.at[0];
    struct layout_unit h = image.value.at[1];
    return (struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option){true, {w, w, h, {}}};
}

// leaf.rs:414-444
// A `natural_block_is_final()` leaf's unconstrained `(min_w, max_w, nat_h, baseline)`, with `min_w` only
// when it is known without a host question: a source that answers `unwrapped_text()` is asked for no
// minimum, and an invalid answer refuses. Any other source is measured in full.
bool leaf_measure_leaf_natural(
    struct layout_tree *tree, struct node_key node, struct measure_leaf *src, struct env_revision env,
    struct layout_pages_pages_leaf_memo *leaf_memos,
    struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_option *out,
    enum leaf_failure *error) {
    struct epoch epoch = tree->epoch(tree->self, node);
    const struct leaf_memo *m = layout_pages_pages_leaf_memo_get(leaf_memos, node_key_slot(node));
    if (m && m->epoch.value == epoch.value && m->env.value == env.value && m->max_w != NO_LEAF_UNIT
        && memo_baseline_safe(m->nat_baseline, m->nat_block_cap, (struct layout_unit_option){})) {
        struct layout_unit_option min = {};
        if (m->min_w != NO_LEAF_UNIT)
            min = (struct layout_unit_option){true, layout_unit_from_raw(m->min_w)};
        out->some = true;
        out->value = (struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple){
            min, layout_unit_from_raw(m->max_w), layout_unit_from_raw(m->nat_h),
            memo_baseline(m->nat_baseline)};
        return true;
    }
    struct layout_unit_x3_option text = {};
    TRY(memo_unwrapped(src, &text, error));
    if (text.some) {
        memo_record_unwrapped(tree, node, src, epoch, env, text.value, leaf_memos);
        struct layout_unit_x3 t = text.value;
        out->some = true;
        out->value = (struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple){
            {}, t.at[0], t.at[1], {true, t.at[2]}};
        return true;
    }
    struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option measured =
        leaf_measure_leaf_cached(tree, node, src, env, (struct layout_unit_option_x2){}, leaf_memos);
    *out = (struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_option){};
    if (measured.some) {
        out->some = true;
        out->value = (struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple){
            {true, measured.value.first}, measured.value.second, measured.value.third, measured.value.fourth};
    }
    return true;
}

// The clamp of a size between its limits, as `v.min(high).max(low)`.
static struct layout_unit leaf_clamp(struct layout_unit v, struct layout_unit low, struct layout_unit high) {
    return MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, v, high), low);
}

// `Option::unwrap_or(ZERO)` of a size.
static struct layout_unit leaf_or_zero(struct layout_unit_option size) {
    return size.some ? size.value : LAYOUT_UNIT_ZERO;
}

static bool leaf_both_auto(struct length_value_x2 values) {
    return values.at[0].kind == LENGTH_VALUE_AUTO && values.at[1].kind == LENGTH_VALUE_AUTO;
}

static bool leaf_auto_or_zero_px(struct length_value value) {
    return length_value_is_auto(value) || length_value_is_zero_px(value);
}

// The sizes of both axes of one of the box's length pairs, less the edges. A stretch keyword is
// resolved against the space; any other length against the percentage basis.
static bool leaf_resolve_axis(const struct style_box_style *style, const struct constraint_space *space,
                              struct length_value_x2 values, struct layout_unit_x2 edges,
                              const struct calc_table *calc, struct layout_unit_option_x2 *out,
                              enum unit_diagnostic *error) {
    for (size_t a = 0; a < 2; a++) {
        struct layout_unit_option size = {};
        if (length_value_is_stretch(values.at[a])) {
            TRY(constraint_space_border_size(space, style, a, values.at[a], edges.at[a], calc, &size, error));
        } else {
            struct layout_unit_option resolved = {};
            TRY(resolve_length(values.at[a], space->percent_basis.at[a], calc, &resolved, error));
            if (resolved.some)
                size = (struct layout_unit_option){
                    true, style_box_style_specified_border_size(style, resolved.value, a, edges.at[a])};
        }
        out->at[a] = size.some
                         ? (struct layout_unit_option){true, layout_unit_sub_sub(size.value, edges.at[a])}
                         : (struct layout_unit_option){};
    }
    return true;
}

// leaf.rs:454-542
bool leaf_constraints_new(const struct style_box_style *style, const struct constraint_space *space,
                          struct layout_unit_x2 edges, const struct calc_table *calc, bool intrinsic_query,
                          struct layout_unit_option content_block, struct leaf_constraints *out,
                          enum unit_diagnostic *error) {
    struct layout_unit_option_x2 specified = {};
    if (!leaf_both_auto(style->size))
        TRY(leaf_resolve_axis(style, space, style->size, edges, calc, &specified, error));

    struct layout_unit_x2 min = {{LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO}};
    if (!(leaf_auto_or_zero_px(style->min_size.at[0]) && leaf_auto_or_zero_px(style->min_size.at[1]))) {
        struct layout_unit_option_x2 resolved = {};
        TRY(leaf_resolve_axis(style, space, style->min_size, edges, calc, &resolved, error));
        for (size_t a = 0; a < 2; a++) {
            if (!resolved.at[a].some) {
                struct layout_unit_option border = {};
                TRY(constraint_space_border_minimum(space, style, a, edges.at[a], calc, &border, error));
                if (border.some)
                    resolved.at[a] =
                        (struct layout_unit_option){true, layout_unit_sub_sub(border.value, edges.at[a])};
            }
        }
        for (size_t a = 0; a < 2; a++)
            min.at[a] = resolved.at[a].some ? resolved.at[a].value : (struct layout_unit){};
    }

    if (intrinsic_query && leaf_sizing_is_replaced(style->leaf_sizing) && !space->percent_basis.at[0].some) {
        struct layout_unit_option v = {};
        TRY(resolve_length(style->min_size.at[0], (struct layout_unit_option){true, LAYOUT_UNIT_ZERO}, calc,
                           &v, error));
        if (v.some)
            min.at[0] = layout_unit_sub_sub(
                style_box_sizing_border_size(style->box_sizing, v.value, edges.at[0]), edges.at[0]);
    }

    struct layout_unit_x2 max = {{LAYOUT_UNIT_MAX, LAYOUT_UNIT_MAX}};
    if (!leaf_both_auto(style->max_size)) {
        struct layout_unit_option_x2 resolved = {};
        TRY(leaf_resolve_axis(style, space, style->max_size, edges, calc, &resolved, error));
        for (size_t a = 0; a < 2; a++)
            max.at[a] = resolved.at[a].some ? resolved.at[a].value : LAYOUT_UNIT_MAX;
    }

    if (content_block.some) {
        if (length_value_is_intrinsic_keyword(style->min_size.at[1]))
            min.at[1] = content_block.value;
        if (length_value_is_intrinsic_keyword(style->max_size.at[1]))
            max.at[1] = content_block.value;
    }
    for (size_t a = 0; a < 2; a++) {
        if (space->ignore_own_bounds.at[a]) {
            min.at[a] = LAYOUT_UNIT_ZERO;
            max.at[a] = LAYOUT_UNIT_MAX;
        }
    }

    // A fixed size wins over the authored one; the authored one is ignored when the space says so.
    struct layout_unit_option_x2 known = {};
    for (size_t a = 0; a < 2; a++) {
        if (space->fixed.at[a].some) {
            struct layout_unit inner = layout_unit_sub_sub(space->fixed.at[a].value.first, edges.at[a]);
            known.at[a] = (struct layout_unit_option){
                true, leaf_clamp(MAX_OF(layout_unit_compare, inner, LAYOUT_UNIT_ZERO), min.at[a], max.at[a])};
        } else if (specified.at[a].some && !space->ignore_own_size.at[a]) {
            known.at[a] =
                (struct layout_unit_option){true, leaf_clamp(specified.at[a].value, min.at[a], max.at[a])};
        }
    }
    // An out-of-flow box is offered its shrink-to-fit width (CSS Positioned Layout 3
    // §5.1), so its text wraps there.
    if (!known.at[0].some
        && (style->position == STYLE_POSITION_ABSOLUTE || style->position == STYLE_POSITION_FIXED)
        && !intrinsic_query && !leaf_sizing_is_replaced(style->leaf_sizing)
        && !length_value_is_intrinsic_keyword(style->size.at[0])
        && (!known.at[1].some || !style->aspect_ratio.some)) {
        if (space->available.at[0].kind == AVAILABLE_DEFINITE) {
            struct layout_unit inner = layout_unit_sub_sub(space->available.at[0].definite, edges.at[0]);
            known.at[0] = (struct layout_unit_option){
                true, leaf_clamp(MAX_OF(layout_unit_compare, inner, LAYOUT_UNIT_ZERO), min.at[0], max.at[0])};
        }
    }
    *out = (struct leaf_constraints){min, max, known};
    return true;
}

// leaf.rs:546-571
bool leaf_read_memoized(struct measure_leaf *source, const struct step_context *ctx, struct env_revision env,
                        struct epoch epoch, struct layout_unit_option_x2 known, bool allow_definite_reuse,
                        struct layout_pages_pages_leaf_memo *memos, struct leaf_metrics *out,
                        struct layout_refusal *error) {
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, ctx->node);
    // A memo holds what the host said, which is not the size of a contained object.
    bool can_memo = style->leaf_sizing.kind != LEAF_SIZING_BLOCK && source
                    && source->natural_block_is_final(source->self) && !leaf_contained_object(style).some;
    if (!memos || !can_memo)
        return leaf_read(source, ctx, known, out, error);
    const struct leaf_memo *m = layout_pages_pages_leaf_memo_get(memos, node_key_slot(ctx->node));
    if (m && m->epoch.value == epoch.value && m->env.value == env.value) {
        struct leaf_metrics_option hit = memo_lookup_memo(m, source, known, allow_definite_reuse);
        if (hit.some) {
            *out = hit.value;
            return true;
        }
    }
    return leaf_read_memoized_miss(source, ctx, env, epoch, known, memos, out, error);
}

// leaf.rs:575-587
static bool leaf_read_em_block(struct u8_x2 em, const struct step_context *ctx,
                               struct layout_unit_option_x2 known, struct leaf_metrics *out,
                               struct layout_refusal *error) {
    double font = ctx->tree->text_style(ctx->tree->self, ctx->node)->font.size;
    struct layout_unit_x2 size = {};
    for (size_t a = 0; a < 2; a++) {
        enum unit_diagnostic diagnostic;
        if (!layout_unit_saturating_from_f64((double)em.at[a] * font, ROUNDING_TRUNC, &size.at[a],
                                             &diagnostic)) {
            *error =
                (struct layout_refusal){.kind = LAYOUT_REFUSAL_INVALID_LENGTH, .invalid_length = diagnostic};
            return false;
        }
    }
    struct leaf_metrics answer = leaf_metrics_fixed(size);
    for (size_t a = 0; a < 2; a++) {
        if (known.at[a].some)
            answer.size.at[a] = known.at[a].value;
    }
    *out = answer;
    return true;
}

// leaf.rs:591-596
// The size overrides of a replaced object under size containment.
static struct size_containment_option leaf_contained_object(const struct style_box_style *style) {
    if (!leaf_sizing_is_replaced(style->leaf_sizing))
        return (struct size_containment_option){};
    return style_box_style_size_containment(style);
}

// leaf.rs:599-633
bool leaf_read(struct measure_leaf *source, const struct step_context *ctx,
               struct layout_unit_option_x2 known, struct leaf_metrics *out, struct layout_refusal *error) {
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, ctx->node);
    if (style->leaf_sizing.kind == LEAF_SIZING_BLOCK)
        return leaf_read_em_block(style->leaf_sizing.block.em, ctx, known, out, error);
    // CSS Containment 2 §3.1 removes the object's natural ratio as well as
    // its dimensions. The host is still asked, at the size this leaves, for
    // the object's baseline.
    struct size_containment_option contained = leaf_contained_object(style);
    struct leaf_metrics object = {};
    if (contained.some) {
        struct layout_unit_x2 inner = {
            {leaf_or_zero(contained.value.inline_), leaf_or_zero(contained.value.block)}};
        struct leaf_metrics fixed = leaf_metrics_fixed(inner);
        enum leaf_failure failure;
        if (!leaf_metrics_measure(&fixed, known, &object, &failure)) {
            *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_LEAF, .leaf = failure};
            return false;
        }
        for (size_t a = 0; a < 2; a++)
            known.at[a] = (struct layout_unit_option){true, object.size.at[a]};
    }
    struct leaf_metrics answer = {};
    if (!source) {
        *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_LEAF, .leaf = LEAF_FAILURE_UNAVAILABLE};
        return false;
    }
    enum leaf_failure failure;
    if (!source->measure(source->self, known, &answer, &failure)) {
        *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_LEAF, .leaf = failure};
        return false;
    }
    if (answer.compresses)
        leaf_metrics_compress(&answer, ctx->tree, ctx->node);
    if (!leaf_metrics_valid(&answer, known)) {
        *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_LEAF, .leaf = LEAF_FAILURE_INVALID_REPLY};
        return false;
    }
    if (contained.some) {
        object.baseline = answer.baseline;
        *out = object;
    } else {
        *out = answer;
    }
    return true;
}

// leaf.rs:637-646
bool leaf_check_unsupported_measurement(const struct style_text_style *text, struct writing writing,
                                        struct layout_refusal *error) {
    if (text->properties.some) {
        struct slice_option name =
            shared_text_properties_unsupported_measurement(&text->properties.value, text, writing);
        if (name.some) {
            *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_UNLINKED_SOLVER,
                                             .unlinked_solver = name.value};
            return false;
        }
    }
    return true;
}
