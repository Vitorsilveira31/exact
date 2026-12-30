// layout/api/src/leaf/simple.rs
#include "../layout.h"

// simple.rs:6-12
bool simple_is_simple_leaf(const struct style_box_style *style, struct measure_leaf *source) {
    switch (style->leaf_sizing.kind) {
    case LEAF_SIZING_BLOCK:
        return false;
    case LEAF_SIZING_REPLACED:
        return style_box_style_has_given_sizes(style) && !source->text_can_overflow(source->self);
    default:
        return source->natural_block_is_final(source->self);
    }
}

// simple.rs:17-21
bool simple_is_absolute_image_of_given_size(const struct style_box_style *style,
                                            struct measure_leaf *source) {
    return leaf_sizing_is_replaced(style->leaf_sizing) && style->size.at[0].kind != LENGTH_VALUE_AUTO
           && style->size.at[1].kind != LENGTH_VALUE_AUTO && !source->text_can_overflow(source->self);
}

// simple.rs:26-68
struct layout_unit_x2_layout_unit_option_height_proof_triple_option simple_measure_simple_leaf(
    struct layout_tree *tree, struct node_key node, struct measure_leaf *src,
    const struct constraint_space *space, struct layout_unit_x2 edges,
    struct layout_pages_pages_leaf_memo *memos) {
    const struct layout_unit_x2_layout_unit_option_height_proof_triple_option none = {};
    const struct style_box_style *style = tree->style(tree->self, node);
    if (style_box_style_has_intrinsic_bounds(style, 1) && !space->ignore_own_bounds.at[1])
        return none;
    const struct calc_table *calc = tree->calc_table(tree->self);
    struct leaf_constraints constraints = {};
    enum unit_diagnostic error;
    if (!leaf_constraints_new(style, space, edges, calc, false, (struct layout_unit_option){}, &constraints,
                              &error))
        return none;
    struct layout_unit_x2 min = constraints.min, max = constraints.max;
    struct layout_unit_option_x2 known = constraints.known;

    struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option answer =
        leaf_measure_leaf_cached(tree, node, src, space->env, known, memos);
    if (!answer.some)
        answer = leaf_measure_open_image(style, src, known);
    if (!answer.some)
        return none;
    struct layout_unit natural_width = answer.value.second;
    struct layout_unit natural_height = answer.value.third;
    struct layout_unit_option baseline = answer.value.fourth;

    struct layout_unit width = MIN_OF(layout_unit_compare, natural_width, max.at[0]);
    width = MAX_OF(layout_unit_compare, width, min.at[0]);
    if (layout_unit_compare(width, natural_width) != 0) {
        answer = leaf_measure_leaf_cached(tree, node, src, space->env,
                                          (struct layout_unit_option_x2){.at = {{true, width}, known.at[1]}},
                                          memos);
        if (!answer.some)
            return none;
        natural_height = answer.value.third;
        baseline = answer.value.fourth;
    }

    struct layout_unit height = natural_height;
    if (known.at[1].some) {
        height = known.at[1].value;
    } else {
        height = MIN_OF(layout_unit_compare, natural_height, max.at[1]);
        height = MAX_OF(layout_unit_compare, height, min.at[1]);
    }
    if (!known.at[1].some && style_box_style_uses_ratio(style)) {
        struct ratio_aspect_ratio_option ratio = {};
        if (!ratio_aspect_ratio_preferred(style->aspect_ratio, &ratio, &error))
            return none;
        if (ratio.some) {
            struct layout_unit border = style_box_style_transfer_border_size(
                style, ratio.value, edges, 1, layout_unit_add_add(width, edges.at[0]));
            bool content = constraint_space_ratio_block_grows_to_content(space, style);
            struct layout_unit least = content ? natural_height : LAYOUT_UNIT_ZERO;
            height = MAX_OF(layout_unit_compare, layout_unit_sub_sub(border, edges.at[1]), least);
        }
    }
    if (!known.at[1].some && layout_unit_compare(height, natural_height) != 0) {
        answer = leaf_measure_leaf_cached(
            tree, node, src, space->env,
            (struct layout_unit_option_x2){.at = {{true, width}, {true, height}}}, memos);
        if (!answer.some)
            return none;
        baseline = answer.value.fourth;
    }

    const struct layout_unit_definite_pair_option fixed_block = space->fixed.at[1];
    bool definite = known.at[1].some && (!fixed_block.some || fixed_block.value.second.value);
    struct layout_unit_x2 size = {
        .at = {layout_unit_add_add(width, edges.at[0]), layout_unit_add_add(height, edges.at[1])}};
    return (struct layout_unit_x2_layout_unit_option_height_proof_triple_option){
        true, {size, baseline, definite ? HEIGHT_PROOF_DEFINITE : HEIGHT_PROOF_MEASURED}};
}
