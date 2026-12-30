// layout/flex/src/simple_inline/images.rs
#include "../layout-flex.h"

static bool images_open_sizes_are_simple(const struct style_box_style *s, struct measure_leaf *src,
                                         struct layout_unit_option_x2 size,
                                         struct layout_unit_option_x2 basis);

static bool images_given(struct length_value v) {
    return length_value_is_nonneg_finite_px(v) || length_value_is_percentage(v);
}

static bool images_limit(struct length_value v) {
    return length_value_is_auto(v) || images_given(v);
}

// images.rs:9-41
bool images_image_child_is_simple(struct layout_tree *tree, const struct style_box_style *parent, size_t a,
                                  struct node_key node, const struct node_info *info, uint8_t allowed) {
    const struct style_box_style *s = info->style;
    enum style_align_items align = style_box_style_alignment_in(s, parent);
    if (!leaf_sizing_is_replaced(s->leaf_sizing))
        return false;
    if (!((allowed & ALLOW_LEAF) != 0))
        return false;
    if (!(info->has_leaf && !info->has_text && info->children.count == 0 && node_info_is_plain_item(info)
          && info->deps.nan_lengths == 0))
        return false;
    if (!((s->display == STYLE_DISPLAY_BLOCK || s->display == STYLE_DISPLAY_INLINE)
          && !style_box_style_uses_ratio(parent)))
        return false;
    if ((align == STYLE_ALIGN_ITEMS_BASELINE && a == 1) || align == STYLE_ALIGN_ITEMS_LAST_BASELINE)
        return false;
    if (style_box_style_uses_ratio(s))
        return false;
    if (!(images_limit(s->size.at[0]) && images_limit(s->size.at[1]) && images_limit(s->min_size.at[0])
          && images_limit(s->min_size.at[1]) && images_limit(s->max_size.at[0])
          && images_limit(s->max_size.at[1])))
        return false;
    if (!(images_given(s->size.at[0])
          || (length_value_is_auto(s->min_size.at[1]) && length_value_is_auto(s->max_size.at[1]))))
        return false;
    if (!style_box_style_has_no_gutter(s))
        return false;
    if (tree->text_style(tree->self, node)->properties.some)
        return false;
    struct measure_leaf_mut_option source = tree->leaf_source(tree->self, node);
    return source.some && !source.value->text_can_overflow(source.value->self);
}

// images.rs:45-57
// Whether the sizes that are not given follow from a ratio of the source. For a percentage that
// does not resolve, the natural size and ratio stand in.
static bool images_open_sizes_are_simple(const struct style_box_style *s, struct measure_leaf *src,
                                         struct layout_unit_option_x2 size,
                                         struct layout_unit_option_x2 basis) {
    for (size_t a = 0; a < 2; a++) {
        if (!size.at[a].some && !length_value_is_auto(s->size.at[a]))
            return false;
    }
    if (length_value_is_percentage(s->min_size.at[0]) && !basis.at[0].some)
        return false;
    if (length_value_is_percentage(s->max_size.at[0]) && !basis.at[0].some)
        return false;
    struct leaf_metrics metrics = {};
    enum leaf_failure error = {};
    if (!src->measure(src->self, (struct layout_unit_option_x2){}, &metrics, &error))
        return false;
    return metrics.ratio.some;
}

// images.rs:64-128
struct bool_option images_settle_images(const struct container_metrics *m, struct simple_item_list *items,
                                        struct layout_tree *tree, struct env_revision env,
                                        struct layout_pages_pages_leaf_memo *leaf_memos) {
    bool one_width = m->c_inner.at[0].some && m->c_definite.at[0]
                     && tree->style(tree->self, m->node)->flex_wrap == STYLE_FLEX_WRAP_NOWRAP;
    bool proved = true;
    for (size_t i = 0; i < items->count; i++) {
        struct simple_item *it = &items->at[i];
        if (!simple_item_is_leaf(it))
            continue;
        const struct style_box_style *s = tree->style(tree->self, it->node);
        if (!leaf_sizing_is_replaced(s->leaf_sizing))
            continue;
        // The least width of an image that is as wide as its style gives counts only where the
        // line shrinks it, which the general solver does.
        bool as_given = opt_u_is_some(it->size.at[0]) && length_value_is_auto(s->flex_basis);
        proved &= m->a != 0 || !simple_item_stretch(it)
                  || (simple_item_basis_definite(it)
                      && (as_given || !style_box_style_automatic_content_minimum(s, 0)));
        struct layout_unit_option_x2 size = {{opt_u_get(it->size.at[0]), opt_u_get(it->size.at[1])}};
        if (size.at[0].some && size.at[1].some)
            continue;
        struct measure_leaf_mut_option src = tree->leaf_source(tree->self, it->node);
        if (!src.some)
            return (struct bool_option){};
        if (!images_open_sizes_are_simple(s, src.value, size, m->item_basis))
            return (struct bool_option){};
        if (m->a == 0 && !layout_unit_equal(it->target, it->nat_w))
            simple_item_set_measured_unconstrained(it, false);
        if (m->a == 0 || size.at[0].some)
            continue;
        // An image keeps its height where the line's width stretches it later, and its width
        // would follow a flexed height.
        if ((simple_item_stretch(it) && !one_width) || !layout_unit_equal(it->target, it->base))
            return (struct bool_option){};
        if (simple_item_stretch(it))
            continue;
        // A column as wide as its content does not read the width that a flex basis gives.
        if (!m->c_inner.at[0].some && !length_value_is_auto(s->flex_basis))
            return (struct bool_option){};
        struct layout_unit natural = layout_unit_add_add(it->nat_w, it->edges.at[0]);
        if (!simple_item_basis_definite(it)) {
            struct layout_unit_option cross = opt_u_get(it->cross_known);
            struct layout_unit width = cross.some ? cross.value : simple_item_clamp(it, 0, natural);
            if (layout_unit_equal(width, natural))
                continue;
            if (layout_unit_compare(width, natural) > 0 || !opt_u_is_some(it->cross_known))
                return (struct bool_option){};
        }
        // The height gives the width, also where a limit to the width gave the height.
        struct layout_unit_option_x2 known = {{{}, {true, it->target}}};
        struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option measured =
            support_measure_item_leaf(tree, it->node, src.value, env, known, leaf_memos);
        if (!measured.some)
            return (struct bool_option){};
        struct layout_unit measured_width = measured.value.first;
        it->cross_known =
            opt_u_some(simple_item_clamp(it, 0, layout_unit_add_add(measured_width, it->edges.at[0])));
    }
    return (struct bool_option){true, proved};
}
