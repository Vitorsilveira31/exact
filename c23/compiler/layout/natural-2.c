// layout/api/src/natural.rs
#include "layout.h"

static bool natural_breaks_at_own_height(struct layout_tree *tree, const struct node_info *info);
static bool natural_finds_breaking_column(struct layout_tree *tree, struct node_key node, uint8_t *left,
                                          bool capped);
static bool natural_stays_at_its_height(const struct style_box_style *s);

// The arena slots of the answers that the searches below keep.
enum {
    NATURAL_HOLDS_WRAPPING_COLUMN_SLOT = 6,
    NATURAL_CONTENT_HEIGHT_SLOT = 7,
    NATURAL_STRETCH_SLOT = 8,
    NATURAL_MAY_CHANGE_SLOT = 9,
};

// What a search over the boxes of `node` captures.
struct natural_node_search {
    struct layout_tree *tree;
    const struct fragment_arena *arena;
    struct node_key node;
};

// What the search of `natural_stretches_a_ratio` captures.
struct natural_stretch_search {
    struct layout_tree *tree;
    const struct fragment_arena *arena;
    struct node_key_list children;
    bool flex;
    bool column;
};

// natural.rs:515-523
bool natural_has_negative_margin(struct layout_tree *tree, struct node_key_list items) {
    EACH (item, items) {
        const struct style_box_style *s = tree->style(tree->self, *item);
        for (size_t i = 0; i < 4; i++) {
            const struct length_value *m = &s->margin.at[i];
            if (m->kind == LENGTH_VALUE_PX ? !(m->px >= 0.f) : m->kind != LENGTH_VALUE_AUTO)
                return true;
        }
    }
    return false;
}

// natural.rs:525-527
bool natural_in_flow(const struct style_box_style *s) {
    return !(s->position == STYLE_POSITION_ABSOLUTE || s->position == STYLE_POSITION_FIXED);
}

// natural.rs:530-534
bool natural_wraps_as_column(const struct style_box_style *s) {
    return s->flex_wrap != STYLE_FLEX_WRAP_NOWRAP
           && (s->display == STYLE_DISPLAY_FLEX || s->display == STYLE_DISPLAY_INLINE_FLEX)
           && style_flex_direction_is_column(s->flex_direction);
}

// natural.rs:540-545
bool natural_breaks_by_percentage(struct layout_tree *tree, const struct node_info *info,
                                  const struct calc_table *calc) {
    const struct style_box_style *s = info->style;
    return natural_wraps_as_column(s)
           && (length_value_reads_basis(s->max_size.at[1], calc)
               || (length_value_reads_basis(s->min_size.at[1], calc)
                   && natural_breaks_at_own_height(tree, info)));
}

// natural.rs:549-553
// Whether a wrapping column can break at its own content height once that is definite. A balanced
// column can, because a zero inner height puts each item on its own line.
static bool natural_breaks_at_own_height(struct layout_tree *tree, const struct node_info *info) {
    return style_flex_wrap_is_balanced(info->style->flex_wrap)
           || natural_has_negative_margin(tree, info->children)
           || natural_percentages_shorten_items(tree, info->children);
}

// natural.rs:558-576
// Whether `breaks_at_own_height` holds for a wrapping column in the flow of `node`, itself
// included, or one has a box around it that is `capped` at a maximum height. A box with more than
// 64 candidates counts as one that holds it.
static bool natural_finds_breaking_column(struct layout_tree *tree, struct node_key node, uint8_t *left,
                                          bool capped) {
    struct node_info info = tree->node_info(tree->self, node);
    // The hint includes every wrapping column.
    if (info.hints.intrinsic_depends_on_block == 0 || info.style->display == STYLE_DISPLAY_NONE)
        return false;
    if (*left == 0
        || (natural_wraps_as_column(info.style) && (capped || natural_breaks_at_own_height(tree, &info))))
        return true;
    *left -= 1;
    capped |= !length_value_is_auto(info.style->max_size.at[1]);
    EACH (child, info.children) {
        if (natural_in_flow(tree->style(tree->self, *child))
            && natural_finds_breaking_column(tree, *child, left, capped))
            return true;
    }
    return false;
}

// Whether a box can hold a wrapping column: it has a hint and is not `display: none`.
static bool natural_can_hold(struct layout_tree *tree, struct node_key node) {
    struct node_info info = tree->node_info(tree->self, node);
    // The hint includes every wrapping column.
    return info.hints.intrinsic_depends_on_block != 0 && info.style->display != STYLE_DISPLAY_NONE;
}

// The search of `natural_holds_wrapping_column` for the boxes below `search->node`.
static bool natural_holds_wrapping_column_find(void *context) {
    const struct natural_node_search *search = context;
    struct layout_tree *tree = search->tree;
    struct u64_option gen = tree->natural_gen(tree->self);
    struct node_key_list boxes = {};
    PUSH(&boxes, search->node);
    for (uint32_t next = 0; next < boxes.count; next++) {
        struct node_key node = boxes.at[next];
        struct node_info info = tree->node_info(tree->self, node);
        if (natural_wraps_as_column(info.style))
            return true;
        EACH (child, info.children) {
            struct bool_option known = {};
            if (gen.some)
                known = fragment_arena_natural_flag(search->arena, *child, gen.value,
                                                    NATURAL_HOLDS_WRAPPING_COLUMN_SLOT);
            if (natural_in_flow(tree->style(tree->self, *child)) && natural_can_hold(tree, *child)
                && !(known.some && !known.value))
                PUSH(&boxes, *child);
        }
    }
    if (gen.some) {
        for (uint32_t i = 1; i < boxes.count; i++)
            fragment_arena_set_natural_flag(search->arena, boxes.at[i], gen.value,
                                            NATURAL_HOLDS_WRAPPING_COLUMN_SLOT, false);
    }
    return false;
}

// natural.rs:580-611
// Whether a wrapping column is in the flow of `node`, itself included. A search that finds none
// keeps that for every box it looked into, so that all searches together look into each once.
bool natural_holds_wrapping_column(struct layout_tree *tree, const struct fragment_arena *arena,
                                   struct node_key node) {
    struct natural_node_search search = {tree, arena, node};
    return natural_can_hold(tree, node)
           && fragment_arena_known(arena, tree, node, NATURAL_HOLDS_WRAPPING_COLUMN_SLOT,
                                   natural_holds_wrapping_column_find, &search);
}

// The search of `natural_breaks_at_content_height` for the boxes below `search->node`.
static bool natural_breaks_at_content_height_find(void *context) {
    const struct natural_node_search *search = context;
    uint8_t left = 64;
    // One that gave up has found none if the box holds no wrapping column at all.
    return natural_finds_breaking_column(search->tree, search->node, &left, false)
           && (left != 0 || natural_holds_wrapping_column(search->tree, search->arena, search->node));
}

// natural.rs:615-627
// Whether [`breaks_at_own_height`] holds for a wrapping column in the flow of `node`.
bool natural_breaks_at_content_height(struct layout_tree *tree, const struct fragment_arena *arena,
                                      struct node_key node) {
    struct natural_node_search search = {tree, arena, node};
    return tree->hints(tree->self, node).intrinsic_depends_on_block != 0
           && fragment_arena_known(arena, tree, node, NATURAL_CONTENT_HEIGHT_SLOT,
                                   natural_breaks_at_content_height_find, &search);
}

// Whether the content width of a box with `flex` in its layout keeps as its own width.
static bool natural_keeps_width(struct layout_tree *tree, const struct style_box_style *cs, bool flex) {
    return !length_value_is_auto(cs->size.at[0])
           && !length_value_reads_basis(cs->size.at[0], tree->calc_table(tree->self))
           && !style_box_style_uses_intrinsic_keyword(cs, 0) && !style_box_style_uses_stretch(cs, 0)
           && !(flex
                && (!length_value_is_auto(cs->flex_basis)
                    || (cs->flex_shrink != 0.f && style_box_style_automatic_content_minimum(cs, 0))));
}

// Whether `child` widens its ancestor: a box whose ratio or height reads the height of the search.
static bool natural_widens(const struct natural_stretch_search *search, struct node_key child) {
    struct layout_tree *tree = search->tree;
    const struct style_box_style *cs = tree->style(tree->self, child);
    bool ratio = cs->aspect_ratio.some || leaf_sizing_is_replaced(cs->leaf_sizing);
    bool reads = natural_own_reads_block_basis(cs, search->column, tree->calc_table(tree->self));
    return natural_in_flow(cs) && cs->display != STYLE_DISPLAY_NONE
           && (length_value_is_auto(cs->size.at[1]) || reads)
           && ((ratio && !natural_keeps_width(tree, cs, search->flex) && (!search->column || reads))
               || natural_stretches_a_ratio(tree, search->arena, child, false));
}

// The search of `natural_stretches_a_ratio` over the children of its box.
static bool natural_stretch_find(void *context) {
    const struct natural_stretch_search *search = context;
    EACH (child, search->children) {
        if (natural_widens(search, *child))
            return true;
    }
    return false;
}

// natural.rs:634-689
// Whether the height of `node`, once definite, can widen a box with a ratio in it, or give a grid
// more rows and so fewer columns. Rows, grids and columns pass their height on, a column only to
// its rows and grids and to an item whose own height reads it. A block passes on none. With
// `laid_out`, in the layout of `node`, where a grid's width can be given. `arena` keeps the
// answers.
bool natural_stretches_a_ratio(struct layout_tree *tree, const struct fragment_arena *arena,
                               struct node_key node, bool laid_out) {
    struct node_info info = tree->node_info(tree->self, node);
    const struct style_box_style *s = info.style;
    bool flex = s->display == STYLE_DISPLAY_FLEX || s->display == STYLE_DISPLAY_INLINE_FLEX;
    // The hint includes every ratio.
    if (info.hints.intrinsic_depends_on_block == 0 || (!flex && !style_display_is_grid_like(s->display)))
        return false;
    // The rows of a grid give a ratio its width at either height. Only a row or a grid can ask for
    // the content width of `node` at its height.
    if (laid_out && s->display == STYLE_DISPLAY_GRID && !length_value_is_auto(s->size.at[0])
        && !style_box_style_uses_intrinsic_keyword(s, 0) && !style_box_style_has_intrinsic_bounds(s, 0)) {
        struct node_key_option parent = tree->parent(tree->self, node);
        if (parent.some) {
            const struct style_box_style *p = tree->style(tree->self, parent.value);
            if (p->display == STYLE_DISPLAY_FLEX && style_flex_direction_is_column(p->flex_direction))
                return false;
        }
    }
    // As many rows as fill a height stand above each other in fewer columns.
    if (!flex && s->grid_container.auto_repeat.at[1].some)
        return true;
    bool column = flex && style_flex_direction_is_column(s->flex_direction);
    struct natural_stretch_search search = {tree, arena, info.children, flex, column};
    return fragment_arena_known(arena, tree, node, NATURAL_STRETCH_SLOT, natural_stretch_find, &search);
}

// natural.rs:695-712
// Whether a box of these styles is of a kind whose layout is known to stay at a height that is
// given once it is laid out, but for what `stretches_a_ratio` and `breaks_at_content_height` look
// for and for lengths that read that height. Every other kind counts as one that can change.
static bool natural_stays_at_its_height(const struct style_box_style *s) {
    bool kind;
    switch (s->display) {
    case STYLE_DISPLAY_NONE:
    case STYLE_DISPLAY_BLOCK:
    case STYLE_DISPLAY_INLINE_BLOCK:
    case STYLE_DISPLAY_FLEX:
    case STYLE_DISPLAY_INLINE_FLEX:
        kind = true;
        break;
    case STYLE_DISPLAY_GRID:
    case STYLE_DISPLAY_INLINE_GRID:
    case STYLE_DISPLAY_GRID_LANES:
    case STYLE_DISPLAY_INLINE_GRID_LANES:
        kind = !s->grid_container.auto_repeat.at[1].some;
        break;
    default:
        kind = false;
        break;
    }
    return kind && s->writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB && s->block == nullptr
           && s->float_ == FLOAT_SIDE_NONE && s->position != STYLE_POSITION_FIXED
           && !style_box_style_uses_intrinsic_keyword(s, 1) && !style_box_style_uses_stretch(s, 1)
           && flex_item_keywords_equal(s->flex_item_keywords, (struct flex_item_keywords){})
           && s->leaf_sizing.kind != LEAF_SIZING_BLOCK;
}

// The search of `natural_may_change_at_content_height` for the boxes below `search->node`.
static bool natural_may_change_find(void *context) {
    const struct natural_node_search *search = context;
    struct layout_tree *tree = search->tree;
    if (!natural_stays_at_its_height(tree->style(tree->self, search->node)))
        return true;
    if (tree->text_style(tree->self, search->node)->properties.some)
        return true;
    struct node_key_list children = tree->children(tree->self, search->node);
    EACH (child, children) {
        if (natural_may_change_at_content_height(tree, search->arena, *child))
            return true;
    }
    return false;
}

// natural.rs:718-730
// Whether the general solver may lay out `node`, or a box in it, in another way once its content
// height is definite, for a reason that [`stands_at_content_height`] does not look for: `node` is
// or holds a box that can change ([`stays_at_its_height`]), or a text with properties of its own.
// `style_natural_ok` allows none of these.
bool natural_may_change_at_content_height(struct layout_tree *tree, const struct fragment_arena *arena,
                                          struct node_key node) {
    struct natural_node_search search = {tree, arena, node};
    return tree->hints(tree->self, node).unproven_natural_height != 0
           && fragment_arena_known(arena, tree, node, NATURAL_MAY_CHANGE_SLOT, natural_may_change_find,
                                   &search);
}

// natural.rs:737-745
// Whether the content of `node`, laid out at its content height, is the same once that height
// is definite. A box that keeps an item's layout at a height it then gives the item goes by
// this, or by a rule such as [`natural_height_item`], which can keep more: this one also counts
// a wrapping column in a box of fixed height. An edit inside the item asks this again.
bool natural_stands_at_content_height(struct layout_tree *tree, const struct fragment_arena *arena,
                                      struct node_key node) {
    return tree->hints(tree->self, node).intrinsic_depends_on_block == 0
           || (!natural_stretches_a_ratio(tree, arena, node, true)
               && !natural_breaks_at_content_height(tree, arena, node));
}

// natural.rs:748-758
// Whether the content width of `node` is the same whatever height it is given.
bool natural_keeps_content_width(struct layout_tree *tree, const struct fragment_arena *arena,
                                 struct node_key node) {
    return tree->hints(tree->self, node).intrinsic_depends_on_block == 0
           || (!natural_may_read_basis(tree, node, 1) && !natural_stretches_a_ratio(tree, arena, node, false)
               && !natural_holds_wrapping_column(tree, arena, node)
               && !natural_may_change_at_content_height(tree, arena, node));
}

// `found`: a box that can get less than its content width or grow, and one whose height follows.
static bool natural_squeezes(struct layout_tree *tree, struct node_key_list kids, bool found[2]) {
    const struct calc_table *calc = tree->calc_table(tree->self);
    EACH (ch, kids) {
        struct node_info info = tree->node_info(tree->self, *ch);
        const struct style_box_style *s = info.style;
        bool plain = s->display == STYLE_DISPLAY_BLOCK || s->display == STYLE_DISPLAY_FLEX
                     || s->display == STYLE_DISPLAY_NONE;
        found[0] |= !length_value_is_auto(s->flex_basis) || natural_info_may_read_basis(&info, 0);
        found[0] |= s->flex_grow > 0.f && !length_value_is_auto(s->size.at[0]);
        found[1] |= info.has_leaf || info.has_text || !plain || s->flex_wrap != STYLE_FLEX_WRAP_NOWRAP;
        const struct length_value edges[] = {s->padding.at[0], s->padding.at[2], s->margin.at[0],
                                             s->margin.at[2]};
        for (size_t i = 0; i < 4; i++)
            found[1] |= length_value_reads_basis(edges[i], calc);
        if (found[0] && found[1])
            return true;
        if (natural_squeezes(tree, info.children, found))
            return true;
    }
    return false;
}

// Whether `node` is or holds an image or a box with a ratio.
static bool natural_holds_a_ratio(struct layout_tree *tree, struct node_key node) {
    struct node_info info = tree->node_info(tree->self, node);
    const struct style_box_style *s = info.style;
    if (s->display == STYLE_DISPLAY_NONE)
        return false;
    if (s->aspect_ratio.some || leaf_sizing_is_replaced(s->leaf_sizing))
        return true;
    EACH (ch, info.children) {
        if (natural_holds_a_ratio(tree, *ch))
            return true;
    }
    return false;
}

// Whether one item can be shorter in its layout than while its content width is found.
static bool natural_shortens_item(struct layout_tree *tree, struct node_key item,
                                  const struct calc_table *calc) {
    struct node_info info = tree->node_info(tree->self, item);
    const struct style_box_style *s = info.style;
    for (size_t i = 0; i < 4; i++) {
        const struct length_value *m = &s->margin.at[i];
        if (m->kind == LENGTH_VALUE_PERCENT ? m->percent < 0.f : length_value_reads_basis(*m, calc))
            return true;
    }
    if (length_value_reads_basis(s->min_size.at[0], calc))
        return true;
    // The hint includes every ratio, and every image but one with a width in pixels.
    if ((info.hints.intrinsic_depends_on_block != 0 || natural_info_may_read_basis(&info, 0))
        && natural_holds_a_ratio(tree, item))
        return true;
    // A text that shrinks to its box is lower at a smaller width.
    bool found[2] = {};
    return (length_value_reads_basis(s->size.at[0], calc)
            || length_value_reads_basis(s->max_size.at[0], calc))
           && (info.has_leaf || natural_squeezes(tree, info.children, found));
}

// natural.rs:767-811
// Whether an item can be shorter in its layout than while its content width is found, which
// counts percentages as nothing. A minimum of its own can widen it. As in Chromium, an item
// whose own width or maximum width is a percentage also counts where a box inside that gets less
// than its content width, by a percentage or a flex basis, or grows from a width of its own, can
// make another taller, or itself by a percentage padding. So does every item that is lower by a
// ratio where it gets less than its content width. A margin of a negative percentage takes from
// the height too.
bool natural_percentages_shorten_items(struct layout_tree *tree, struct node_key_list items) {
    const struct calc_table *calc = tree->calc_table(tree->self);
    if (items.count <= 1)
        return false;
    EACH (item, items) {
        if (natural_shortens_item(tree, *item, calc))
            return true;
    }
    return false;
}
