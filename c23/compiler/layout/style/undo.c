// layout/api/src/style/undo.rs
#include "../layout.h"

static bool style_box_style_same_outer(const struct style_box_style *self,
                                       const struct style_box_style *other, bool ignore_inset);
static bool style_box_style_same_but_for_size(const struct style_box_style *self,
                                              const struct style_box_style *other, bool ignore_inset);
static bool style_box_style_same_inside(const struct style_box_style *self,
                                        const struct style_box_style *other);
static void simple_tree_adjust_crossed_with(struct simple_tree *self, struct node_key_option next,
                                            struct subtree_deps old, struct subtree_deps new,
                                            struct subtree_hints old_h, struct subtree_hints new_h,
                                            void (*on_crossed)(void *context, struct node_key),
                                            void *context);
static bool simple_tree_has_given_height(struct simple_tree *self, struct node_key k);

// Pointer options (`Option<Box<T>>`) compare by what they point to.
static bool same_block(const struct block_style *a, const struct block_style *b) {
    if (!a || !b)
        return a == b;
    return block_style_equal(a, b);
}

static bool same_flex_outset(const struct flex_outset *a, const struct flex_outset *b) {
    if (!a || !b)
        return a == b;
    return flex_outset_equal(a, b);
}

// `resolve_length` without a basis: Ok(Some(length)) gives true and the length.
static bool undo_resolved(struct length_value value, const struct calc_table *calc, struct layout_unit *out) {
    struct layout_unit_option resolved = {};
    enum unit_diagnostic error;
    if (!resolve_length(value, (struct layout_unit_option){}, calc, &resolved, &error))
        return false;
    *out = resolved.value;
    return resolved.some;
}

// The padding of a box as its edges in the x and y axes, with the border and inset outside it.
static struct layout_unit_x2_option undo_edges(const struct style_box_style *s,
                                               const struct calc_table *calc) {
    for (size_t i = 0; i < 4; i++) {
        if (!length_value_is_nonneg_finite_px(s->padding.at[i]))
            return (struct layout_unit_x2_option){};
    }
    struct layout_unit_x4 p = {};
    enum unit_diagnostic error;
    if (!resolve_nonneg_edges(&s->padding, (struct layout_unit_option){}, calc, &p, &error))
        return (struct layout_unit_x2_option){};
    struct layout_sides outside = style_box_style_padding_edge_inset(s);
    struct layout_unit x = layout_unit_add_add(layout_unit_add_add(p.at[3], p.at[1]), outside.left);
    struct layout_unit y = layout_unit_add_add(layout_unit_add_add(p.at[0], p.at[2]), outside.top);
    x = layout_unit_add_add(x, outside.right);
    y = layout_unit_add_add(y, outside.bottom);
    return (struct layout_unit_x2_option){true, {{x, y}}};
}

static bool undo_placement_display(enum style_display d) {
    return d == STYLE_DISPLAY_BLOCK || d == STYLE_DISPLAY_FLEX || d == STYLE_DISPLAY_GRID
           || d == STYLE_DISPLAY_GRID_LANES;
}

static bool undo_reads_height(struct subtree_hints h) {
    return h.intrinsic_depends_on_block != 0;
}

// The zero/non-zero counts that normalization reads, one bit each.
static uint16_t undo_summary_mask(const struct subtree_deps *d, const struct subtree_hints *h) {
    bool bits[10] = {
        d->percentage.at[0] != 0, d->percentage.at[1] != 0,        d->calc.at[0] != 0,
        d->calc.at[1] != 0,       d->available_block != 0,         d->clearance != 0,
        d->nan_lengths != 0,      h->unproven_natural_height != 0, h->intrinsic_depends_on_block != 0,
        d->viewport != 0,
    };
    uint16_t mask = 0;
    for (size_t i = 0; i < 10; i++)
        mask |= (uint16_t)((unsigned)bits[i] << i);
    return mask;
}

// `may_read_basis` of this tree, as the layout tree view of it.
static bool simple_tree_may_read_basis(struct simple_tree *self, struct node_key k, size_t axis) {
    struct layout_tree tree = simple_tree_as_layout_tree(self);
    return natural_may_read_basis(&tree, k, axis);
}

// undo.rs:64-71
bool style_box_style_same_but_for_pixels(const struct style_box_style *self,
                                         const struct style_box_style *other) {
    for (size_t i = 0; i < 2; i++) {
        struct length_value a = self->size.at[i];
        struct length_value b = other->size.at[i];
        bool same = length_value_equal(a, b)
                    || (length_value_is_nonneg_finite_px(a) && length_value_is_nonneg_finite_px(b));
        if (!same)
            return false;
    }
    return style_box_style_same_but_for_size(self, other, false)
           && length_value_x4_equal(&self->padding, &other->padding)
           && style_box_style_same_inside(self, other);
}

// undo.rs:73-75
static bool style_box_style_same_outer(const struct style_box_style *self,
                                       const struct style_box_style *other, bool ignore_inset) {
    return length_value_x2_equal(&self->size, &other->size)
           && style_box_style_same_but_for_size(self, other, ignore_inset);
}

// undo.rs:77-108
static bool style_box_style_same_but_for_size(const struct style_box_style *self,
                                              const struct style_box_style *other, bool ignore_inset) {
    return self->display == other->display && writing_equal(self->writing, other->writing)
           && self->text_orientation == other->text_orientation && self->box_sizing == other->box_sizing
           && leaf_sizing_equal(self->leaf_sizing, other->leaf_sizing) && self->position == other->position
           && self->contains_fixed == other->contains_fixed
           && self->hypothetical_inline == other->hypothetical_inline
           && box_part_option_equal(self->part, other->part)
           && length_value_x2_equal(&self->min_size, &other->min_size)
           && length_value_x2_equal(&self->max_size, &other->max_size)
           && length_value_x4_equal(&self->margin, &other->margin)
           && bool_x4_equal(&self->trimmed_margins, &other->trimmed_margins)
           && (ignore_inset || length_value_x4_equal(&self->inset, &other->inset))
           && self->float_ == other->float_ && self->clear == other->clear
           && overflow_x2_equal(&self->overflow, &other->overflow)
           && layout_sides_equal(self->scrollbar_gutter, other->scrollbar_gutter)
           && style_box_style_same_flex_factors(self, other)
           && length_value_equal(self->flex_basis, other->flex_basis)
           && same_flex_outset(self->flex_outset, other->flex_outset)
           && flex_item_keywords_equal(self->flex_item_keywords, other->flex_item_keywords)
           && self->align_self == other->align_self && self->order == other->order
           && ratio_aspect_ratio_option_equal(self->aspect_ratio, other->aspect_ratio)
           && grid_item_style_equal(&self->grid_item, &other->grid_item)
           && same_block(self->block, other->block)
           && layout_sides_equal(self->absolute_clearance, other->absolute_clearance)
           && self->inset_credit == other->inset_credit
           && subtree_deps_equal(self->resolved_deps, other->resolved_deps);
}

// undo.rs:112-121
bool style_box_style_eq_ignoring(const struct style_box_style *self, const struct style_box_style *other,
                                 bool ignore_inset, bool ignore_padding) {
    return style_box_style_same_outer(self, other, ignore_inset)
           && (ignore_padding || length_value_x4_equal(&self->padding, &other->padding))
           && style_box_style_same_inside(self, other);
}

// undo.rs:123-133
static bool style_box_style_same_inside(const struct style_box_style *self,
                                        const struct style_box_style *other) {
    return layout_sides_equal(self->border, other->border) && self->flex_direction == other->flex_direction
           && self->flex_wrap == other->flex_wrap && self->justify_content == other->justify_content
           && self->align_items == other->align_items && self->align_content == other->align_content
           && length_value_x2_equal(&self->gap, &other->gap) && grid_style_equal(&self->grid, &other->grid)
           && grid_container_style_equal(&self->grid_container, &other->grid_container);
}

// undo.rs:136-141
struct subtree_hints undo_unproven_hint(uint32_t unproven_natural_height) {
    return (struct subtree_hints){.unproven_natural_height = unproven_natural_height};
}

// undo.rs:143-145
bool undo_is_flex_column(const struct style_box_style *s) {
    return (s->display == STYLE_DISPLAY_FLEX || s->display == STYLE_DISPLAY_INLINE_FLEX)
           && style_flex_direction_is_column(s->flex_direction);
}

// undo.rs:149-156
struct bool_x2 undo_excuses(const struct style_box_style *s) {
    bool fills = undo_is_flex_column(s) && s->flex_wrap == STYLE_FLEX_WRAP_NOWRAP
                 && (length_value_is_auto(s->flex_basis) || length_value_is_percentage(s->flex_basis))
                 && (length_value_is_auto(s->size.at[1]) || natural_is_full_height(s))
                 && length_value_is_auto(s->max_size.at[1]);
    return (struct bool_x2){{fills, fills && natural_keeps_item_full(s)}};
}

// undo.rs:160-256
bool undo_self_only_style_change(const struct style_box_style *old_s, const struct style_box_style *new_s,
                                 const struct style_box_style *parent_s, struct layout_size_option prev_size,
                                 const struct calc_table *calc) {
    if (old_s->leaf_sizing.kind == LEAF_SIZING_BUTTON
        || old_s->aspect_ratio.some
        // A fieldset reads the legend's alignment when placing it.
        || (old_s->part.some && old_s->part.value == BOX_PART_RENDERED_LEGEND
            && old_s->grid_container.legacy_text_align != new_s->grid_container.legacy_text_align)
        // A block with content alignment keeps its children's margins inside and stands
        // beside floats (CSS Box Alignment 3 §5.1).
        || (old_s->display == STYLE_DISPLAY_BLOCK
            && (old_s->align_content == STYLE_ALIGN_CONTENT_NORMAL)
                   != (new_s->align_content == STYLE_ALIGN_CONTENT_NORMAL))
        || (old_s->display != STYLE_DISPLAY_BLOCK && !style_display_is_flex_or_grid(old_s->display))
        || !style_box_style_same_outer(old_s, new_s, false)
        // A flex container's parent goes by whether its row gap reads its height. The number of
        // lengths that do does not show it: grid rows count too, and have no effect here.
        || length_value_reads_basis(old_s->gap.at[1], calc)
               != length_value_reads_basis(new_s->gap.at[1], calc)) {
        return false;
    }
    if (length_value_x4_equal(&old_s->padding, &new_s->padding)
        && layout_sides_equal(old_s->border, new_s->border))
        return true;
    // Padding or border changed: only self-contained if `border-box`, non-collapsing
    // with parent, basis-independent px padding, and edges are strictly inside the
    // previous border box so `parent` could not have clamped `k`'s size to its edges.
    bool non_collapsing =
        old_s->display != STYLE_DISPLAY_BLOCK || style_display_is_flex_or_grid(parent_s->display)
        || old_s->overflow.at[0] != OVERFLOW_VISIBLE || old_s->overflow.at[1] != OVERFLOW_VISIBLE
        || old_s->position != STYLE_POSITION_STATIC || old_s->float_ != FLOAT_SIDE_NONE;
    if (!prev_size.some || old_s->box_sizing != STYLE_BOX_SIZING_BORDER_BOX || !non_collapsing)
        return false;
    struct layout_size sz = prev_size.value;
    struct layout_unit_x2_option old_edges = undo_edges(old_s, calc);
    struct layout_unit_x2_option new_edges = undo_edges(new_s, calc);
    if (!old_edges.some || !new_edges.some)
        return false;
    struct layout_unit_x2 old_e = old_edges.value;
    struct layout_unit_x2 new_e = new_edges.value;
    struct layout_unit dims[2] = {sz.width, sz.height};
    for (size_t a = 0; a < 2; a++) {
        if (layout_unit_compare(new_e.at[a], dims[a]) > 0 || layout_unit_compare(old_e.at[a], dims[a]) >= 0)
            return false;
        // Edges count in the flex base size of an item, which growing or shrinking hides,
        // unless its basis or size holds them. They always count in how far it shrinks.
        if (parent_s->display == STYLE_DISPLAY_FLEX && a == (undo_is_flex_column(parent_s) ? 1u : 0u)
            && !layout_unit_equal(old_e.at[a], new_e.at[a])) {
            if (old_s->flex_shrink != 0.f)
                return false;
            struct length_value basis =
                length_value_is_auto(old_s->flex_basis) ? old_s->size.at[a] : old_s->flex_basis;
            struct layout_unit held = {};
            struct layout_unit larger = MAX_OF(layout_unit_compare, old_e.at[a], new_e.at[a]);
            if (!undo_resolved(basis, calc, &held) || layout_unit_compare(held, larger) < 0)
                return false;
        }
        // A grid reads the edges of an item without a content minimum as its smallest size,
        // unless its size holds them.
        if (style_display_is_grid_like(parent_s->display) && !layout_unit_equal(old_e.at[a], new_e.at[a])
            && old_s->overflow.at[a] != OVERFLOW_VISIBLE && old_s->overflow.at[a] != OVERFLOW_CLIP) {
            struct layout_unit size = {};
            if (!undo_resolved(old_s->size.at[a], calc, &size))
                return false;
        }
        struct length_value lens[2] = {old_s->size.at[a], old_s->min_size.at[a]};
        for (size_t j = 0; j < 2; j++) {
            struct layout_unit bound = {};
            if (undo_resolved(lens[j], calc, &bound)
                && (layout_unit_compare(old_e.at[a], bound) > 0
                    || layout_unit_compare(new_e.at[a], bound) > 0))
                return false;
        }
    }
    return true;
}

// undo.rs:268-278
bool ancestor_undo_advance(struct ancestor_undo *self, struct simple_tree *tree, size_t *left) {
    if (self->bitmap.some) {
        if (!simple_tree_advance_bitmap(tree, self->bitmap.value.first, &self->bitmap.value.second, left))
            return false;
        self->bitmap = (struct node_key_bitmap_edit_pair_option){};
    }
    return simple_tree_advance_refusal(tree, &self->refusal, left)
           && simple_tree_advance_deps(tree, &self->deps, left)
           && simple_tree_advance_keywords(tree, &self->keywords, left);
}

// undo.rs:280-285
bool ancestor_undo_pending(const struct ancestor_undo *self) {
    return self->bitmap.some || self->refusal.next.some || self->deps.next.some || self->keywords.next.some;
}

// undo.rs:288-309
void ancestor_undo_record_child(struct ancestor_undo *self, struct tree_node *node, struct node_key parent,
                                bool attaching) {
    uint32_t refusal = node->style->display == STYLE_DISPLAY_NONE ? 0 : node->unsupported_boxes;
    struct keyword_uses kw = tree_node_keyword_uses(node);
    struct node_key_option next = {true, parent};
    struct subtree_deps d = node->deps;
    struct subtree_hints h = node->hints;
    struct subtree_deps ed = {};
    struct subtree_hints eh = {};
    struct keyword_uses ek = {};
    if (attaching) {
        self->deps = dependency_walk_new(next, ed, d, eh, h);
        self->refusal = refusal_walk_new(next, 0, refusal);
        self->keywords = keyword_walk_new(next, ek, kw);
    } else {
        self->deps = dependency_walk_new(next, d, ed, h, eh);
        self->refusal = refusal_walk_new(next, refusal, 0);
        self->keywords = keyword_walk_new(next, kw, ek);
    }
}

// undo.rs:313-338
bool simple_tree_is_placement_only(struct simple_tree *self, struct node_key k, struct node_key p,
                                   const struct style_box_style *style) {
    const struct style_box_style *old_s = simple_tree_style(self, k);
    const struct style_box_style *ps = simple_tree_style(self, p);
    return !simple_tree_has_measured_leaf(self, k) && old_s->leaf_sizing.kind != LEAF_SIZING_BUTTON
           && undo_placement_display(old_s->display) && old_s->position == style->position
           && undo_placement_display(ps->display)
           && (old_s->position == STYLE_POSITION_RELATIVE
               || (old_s->position == STYLE_POSITION_ABSOLUTE && ps->position != STYLE_POSITION_STATIC
                   && !old_s->aspect_ratio.some && length_value_is_nonneg_finite_px(old_s->size.at[0])
                   && length_value_is_nonneg_finite_px(old_s->size.at[1])))
           && style_box_style_eq_ignoring(old_s, style, true, false);
}

// undo.rs:340-349
uint32_t simple_tree_text_style_unproven(struct simple_tree *self, struct node_key k) {
    struct tree_node *n = simple_tree_node(self, k);
    bool leaf_unproven = false;
    if (n->has_leaf) {
        struct measure_leaf *leaf = simple_tree_measured_leaf(self, k);
        leaf_unproven = !(leaf && leaf->natural_block_is_final(leaf->self));
    }
    return (uint32_t)n->text_style->properties.some + (uint32_t)leaf_unproven;
}

// undo.rs:355-395
// Update ancestor `SubtreeDeps` and `SubtreeHints` and invoke `on_crossed` for any ancestor whose
// zero/non-zero summary bitmask changed (the only condition that alters normalization), and for
// the parent of the topmost one.
static void simple_tree_adjust_crossed_with(struct simple_tree *self, struct node_key_option next,
                                            struct subtree_deps old, struct subtree_deps new,
                                            struct subtree_hints old_h, struct subtree_hints new_h,
                                            void (*on_crossed)(void *context, struct node_key),
                                            void *context) {
    bool child_changed = false;
    // Whether the box itself, its child and its grandchild changed in this, from the last bit.
    uint8_t widths = (uint8_t)(undo_reads_height(old_h) != undo_reads_height(new_h));
    while (next.some) {
        struct node_key k = next.value;
        struct tree_node *n = simple_tree_node_mut(self, k);
        uint16_t before_mask = undo_summary_mask(&n->deps, &n->hints);
        bool before_reads = undo_reads_height(n->hints);
        subtree_deps_replace(&n->deps, old, new);
        subtree_hints_replace(&n->hints, old_h, new_h);
        bool changed = undo_summary_mask(&n->deps, &n->hints) != before_mask;
        widths = (uint8_t)((widths << 1) | (undo_reads_height(n->hints) != before_reads));
        next = n->parent;
        // The parent of a changed box read its summary to choose the box's constraints. A
        // grid also asks whether a child of its item can give the item a width by its height.
        if (changed || child_changed || (widths & 0b110) != 0)
            on_crossed(context, k);
        child_changed = changed;
    }
}

// undo.rs:397-403
void simple_tree_touch_mode(struct simple_tree *self, struct node_key k, bool local) {
    if (local)
        simple_tree_own_touch_local(self, k);
    else
        simple_tree_touch(self, k);
}

// undo.rs:406-423
void simple_tree_adjust_maybe_crossed(struct simple_tree *self, struct node_key_option next,
                                      struct subtree_deps old, struct subtree_deps new,
                                      struct subtree_hints old_h, struct subtree_hints new_h,
                                      void (*crossed)(void *context, struct node_key), void *context) {
    if (subtree_deps_equal(old, new) && subtree_hints_counts_equal(old_h, new_h))
        return;
    if (crossed)
        simple_tree_adjust_crossed_with(self, next, old, new, old_h, new_h, crossed, context);
    else
        simple_tree_adjust(self, next, old, new, old_h, new_h);
}

// undo.rs:425-457
struct height_readers simple_tree_height_readers(struct simple_tree *self, struct node_key k) {
    const struct style_box_style *s = simple_tree_style(self, k);
    if (s->display == STYLE_DISPLAY_NONE || s->position == STYLE_POSITION_ABSOLUTE
        || s->position == STYLE_POSITION_FIXED)
        return (struct height_readers){};
    const struct style_box_style *column = nullptr;
    struct node_key_option parent = simple_tree_parent(self, k);
    if (parent.some) {
        const struct style_box_style *p = simple_tree_style(self, parent.value);
        if (undo_is_flex_column(p))
            column = p;
    }
    bool own = natural_own_reads_block_basis(s, column != nullptr, &self->calc);
    enum excuse excuse = EXCUSE_NONE;
    if (own && column != nullptr && column->flex_wrap == STYLE_FLEX_WRAP_NOWRAP) {
        if (natural_is_full_height(s))
            excuse = EXCUSE_FULL;
        else if (natural_fills_column(s, &self->calc)
                 && !natural_own_reads_block_basis(s, false, &self->calc))
            excuse = EXCUSE_FILLS;
    }
    bool inside = !simple_tree_has_given_height(self, k) && simple_tree_may_read_basis(self, k, 1);
    return (struct height_readers){
        .own = own,
        .excuse = excuse,
        .inside = inside,
        .counted = inside && !length_value_is_nonneg_finite_px(s->size.at[1]),
        .grows = column != nullptr && s->flex_grow > 0.f,
        .offset = s->position == STYLE_POSITION_RELATIVE
                  && (length_value_reads_basis(s->inset.at[0], &self->calc)
                      || length_value_reads_basis(s->inset.at[2], &self->calc)),
    };
}

// Whether `k` is an item whose flex basis gives its height, so that its natural height
// was taken not to depend on a length in it (`natural_box`).
// undo.rs:461-468
bool simple_tree_has_basis_height(struct simple_tree *self, struct node_key k) {
    const struct style_box_style *s = simple_tree_style(self, k);
    if (!length_value_is_nonneg_finite_px(s->flex_basis) || style_box_style_automatic_content_minimum(s, 1))
        return false;
    struct node_key_option parent = simple_tree_parent(self, k);
    return parent.some && undo_is_flex_column(simple_tree_style(self, parent.value));
}

// undo.rs:472-477
bool simple_tree_direction_decides_readers(struct simple_tree *self, struct node_key k) {
    struct node_key_list children = simple_tree_children(self, k);
    EACH (c, children) {
        struct length_value basis = simple_tree_style(self, *c)->flex_basis;
        if (!length_value_is_auto(basis)
            && (length_value_reads_basis(basis, &self->calc) || simple_tree_may_read_basis(self, *c, 1)))
            return true;
    }
    return false;
}

// Whether `k`'s percentage heights inside resolve without the boxes above it.
// undo.rs:480-487
static bool simple_tree_has_given_height(struct simple_tree *self, struct node_key k) {
    const struct style_box_style *s = simple_tree_style(self, k);
    if (!length_value_is_nonneg_finite_px(s->size.at[1]))
        return false;
    if (length_value_is_auto(s->flex_basis))
        return true;
    struct node_key_option parent = simple_tree_parent(self, k);
    return !(parent.some && undo_is_flex_column(simple_tree_style(self, parent.value)));
}

// undo.rs:494-515
void simple_tree_notify_block_reader(struct simple_tree *self, struct node_key k,
                                     struct height_readers before,
                                     void (*crossed)(void *context, struct node_key), void *context) {
    if (!crossed)
        return;
    struct height_readers now = simple_tree_height_readers(self, k);
    bool began = (now.own && (!before.own || (before.excuse != EXCUSE_NONE && now.excuse != before.excuse)))
                 || (now.inside && !before.counted) || (now.offset && !before.offset)
                 || (now.grows && !before.grows && simple_tree_may_be_beside_excused(self, k));
    if (!began)
        return;
    struct node_key_option next = simple_tree_parent(self, k);
    while (next.some) {
        struct node_key a = next.value;
        crossed(context, a);
        next = simple_tree_parent(self, a);
        if (simple_tree_has_given_height(self, a))
            next = (struct node_key_option){};
    }
}
