// layout/api/src/natural.rs
#include "layout.h"

static bool natural_row_track_independent(const struct grid_track_size *track, const struct calc_table *calc);
static bool natural_automatic_height(const struct style_box_style *s, const struct calc_table *calc,
                                     bool allow_fixed_min);
static bool natural_length_reads_block(struct length_value l, const struct calc_table *calc);
static bool natural_track_reads_block(const struct grid_track_size *track, const struct calc_table *calc);
static bool natural_descendant_auto_height(const struct style_box_style *s);

// Whether `value` resolves, without a basis, to a length that is not negative.
static bool natural_resolves_nonneg(struct length_value value, const struct calc_table *calc) {
    struct layout_unit_option out = {};
    enum unit_diagnostic error;
    return resolve_length(value, (struct layout_unit_option){}, calc, &out, &error) && out.some
           && out.value.value >= LAYOUT_UNIT_ZERO.value;
}

// Whether a minimum size resolves, without a basis, to a length that is not negative.
static bool natural_min_nonneg(struct length_value value, const struct calc_table *calc) {
    struct layout_unit_option out = {};
    enum unit_diagnostic error;
    return resolve_minimum(value, (struct layout_unit_option){}, calc, &out, &error) && out.some
           && out.value.value >= LAYOUT_UNIT_ZERO.value;
}

// Auto, or a finite non-negative pixel length.
static bool natural_given_length(struct length_value v) {
    return length_value_is_auto(v) || length_value_is_nonneg_finite_px(v);
}

static bool natural_tracks_independent(struct grid_track_size_list tracks, const struct calc_table *calc) {
    EACH (track, tracks) {
        if (!natural_row_track_independent(track, calc))
            return false;
    }
    return true;
}

static bool natural_tracks_read_block(struct grid_track_size_list tracks, const struct calc_table *calc) {
    EACH (track, tracks) {
        if (natural_track_reads_block(track, calc))
            return true;
    }
    return false;
}

// Whether a cached answer for `node` is known and true.
static bool natural_cached_true(struct parent parent, struct node_key node) {
    struct bool_option cached = parent_cached(parent, node);
    return cached.some && cached.value;
}

// The child rules of `natural_box` for a child with a measured leaf `src`.
static bool natural_measured_child_ok(const struct style_box_style *cs, const struct measure_leaf *src,
                                      bool col_flex, bool wide, const struct calc_table *calc) {
    return !natural_own_reads_block_basis(cs, col_flex, calc) && !style_box_style_uses_ratio(cs)
           && (length_value_is_auto(cs->size.at[1]) || natural_resolves_nonneg(cs->size.at[1], calc))
           && (length_value_is_auto(cs->min_size.at[1])
               || (wide ? length_value_is_nonneg_finite_px(cs->min_size.at[1])
                        : length_value_is_zero_px(cs->min_size.at[1])))
           && (length_value_is_auto(cs->max_size.at[1])
               || (wide && length_value_is_nonneg_finite_px(cs->max_size.at[1])))
           && (src->natural_block_is_final(src->self)
               || (leaf_sizing_is_replaced(cs->leaf_sizing) && style_box_style_has_given_sizes(cs)));
}

// natural.rs:8-10
bool natural_row_basis_independent(struct subtree_deps deps) {
    return deps.percentage.at[1] == 0 && deps.calc.at[1] == 0;
}

// natural.rs:12-22
static bool natural_row_track_independent(const struct grid_track_size *track,
                                          const struct calc_table *calc) {
    switch (track->kind) {
    case GRID_TRACK_SIZE_AUTO:
    case GRID_TRACK_SIZE_MIN_CONTENT:
    case GRID_TRACK_SIZE_MAX_CONTENT:
        return true;
    case GRID_TRACK_SIZE_LENGTH:
        return !length_value_reads_basis(track->length, calc);
    case GRID_TRACK_SIZE_FIT_CONTENT:
        return !length_value_reads_basis(track->fit_content, calc);
    case GRID_TRACK_SIZE_MIN_LENGTH:
        return !length_value_reads_basis(track->min_length.at[0], calc)
               && !length_value_reads_basis(track->min_length.at[1], calc);
    case GRID_TRACK_SIZE_MIN_MAX:
        return natural_row_track_independent(&track->min_max->first, calc)
               && natural_row_track_independent(&track->min_max->second, calc);
    case GRID_TRACK_SIZE_FR:
        return false;
    }
    UNREACHABLE("grid track size kind");
}

// natural.rs:25-32
static bool natural_automatic_height(const struct style_box_style *s, const struct calc_table *calc,
                                     bool allow_fixed_min) {
    return !s->aspect_ratio.some && length_value_is_auto(s->size.at[1])
           && (resolve_min_block_is_zero_or_unresolved(s, calc)
               || (allow_fixed_min && natural_min_nonneg(s->min_size.at[1], calc)))
           && length_value_is_auto(s->max_size.at[1]);
}

// natural.rs:35-37
static bool natural_length_reads_block(struct length_value l, const struct calc_table *calc) {
    return !length_value_is_auto(l) && !length_value_is_nonneg_finite_px(l)
           && (length_value_reads_basis(l, calc) || length_value_is_stretch(l));
}

// natural.rs:39-50
static bool natural_track_reads_block(const struct grid_track_size *track, const struct calc_table *calc) {
    switch (track->kind) {
    case GRID_TRACK_SIZE_LENGTH:
        return natural_length_reads_block(track->length, calc);
    case GRID_TRACK_SIZE_FIT_CONTENT:
        return natural_length_reads_block(track->fit_content, calc);
    case GRID_TRACK_SIZE_MIN_LENGTH:
        return natural_length_reads_block(track->min_length.at[0], calc)
               || natural_length_reads_block(track->min_length.at[1], calc);
    case GRID_TRACK_SIZE_MIN_MAX:
        return natural_track_reads_block(&track->min_max->first, calc)
               || natural_track_reads_block(&track->min_max->second, calc);
    default:
        return false;
    }
}

// natural.rs:55-57
bool natural_may_read_basis(struct layout_tree *tree, struct node_key node, size_t axis) {
    struct node_info info = tree->node_info(tree->self, node);
    return natural_info_may_read_basis(&info, axis);
}

// natural.rs:60-62
bool natural_info_may_read_basis(const struct node_info *info, size_t axis) {
    return subtree_deps_reads_basis(info->deps, axis, false)
           || (axis == 1 && natural_may_hold_column_basis(info));
}

// natural.rs:66-68
bool natural_may_hold_column_basis(const struct node_info *info) {
    return subtree_deps_reads_basis(info->deps, 0, false) && info->hints.unproven_natural_height != 0;
}

// natural.rs:72-76
bool natural_fills_column(const struct style_box_style *s, const struct calc_table *calc) {
    struct layout_unit_option out = {};
    enum unit_diagnostic error;
    return s->flex_grow >= 1.f && length_value_is_percentage(s->flex_basis)
           && resolve_length(s->flex_basis, (struct layout_unit_option){true, LAYOUT_UNIT_MAX}, calc, &out,
                             &error)
           && out.some && out.value.value == LAYOUT_UNIT_ZERO.value;
}

// natural.rs:80-96
bool natural_is_full_height(const struct style_box_style *s) {
    bool no_edges = length_value_is_zero_px(s->padding.at[0]) && length_value_is_zero_px(s->padding.at[2])
                    && s->border.top.value == LAYOUT_UNIT_ZERO.value
                    && s->border.bottom.value == LAYOUT_UNIT_ZERO.value;
    return s->size.at[1].kind == LENGTH_VALUE_PERCENT && s->size.at[1].percent == 1.f
           && (s->display == STYLE_DISPLAY_BLOCK || s->display == STYLE_DISPLAY_FLEX)
           && s->flex_wrap == STYLE_FLEX_WRAP_NOWRAP && !s->aspect_ratio.some
           && length_value_is_auto(s->flex_basis) && length_value_is_auto(s->max_size.at[1])
           && natural_given_length(s->min_size.at[1]) && natural_given_length(s->gap.at[1])
           && natural_given_length(s->inset.at[0]) && natural_given_length(s->inset.at[2])
           && length_value_is_zero_px(s->margin.at[0]) && length_value_is_zero_px(s->margin.at[2])
           && (s->box_sizing == STYLE_BOX_SIZING_BORDER_BOX || no_edges);
}

// natural.rs:100-102
bool natural_keeps_item_full(const struct style_box_style *s) {
    return s->flex_grow == 0.f
           && (length_value_is_auto(s->min_size.at[1]) || length_value_is_zero_px(s->min_size.at[1]));
}

// natural.rs:106-146
bool natural_own_reads_block_basis(const struct style_box_style *s, bool parent_col_flex,
                                   const struct calc_table *calc) {
    if (s->resolved_deps.percentage.at[1] != 0 || s->resolved_deps.calc.at[1] != 0)
        return true;
    bool horizontal = s->writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB;
    struct length_value i0 = s->inset.at[horizontal ? 0 : 1];
    struct length_value i1 = s->inset.at[horizontal ? 2 : 3];
    if (natural_length_reads_block(s->size.at[1], calc) || natural_length_reads_block(s->min_size.at[1], calc)
        || natural_length_reads_block(s->max_size.at[1], calc)
        || natural_length_reads_block(s->gap.at[1], calc) || natural_length_reads_block(i0, calc)
        || natural_length_reads_block(i1, calc)
        || (parent_col_flex && natural_length_reads_block(s->flex_basis, calc))) {
        return true;
    }
    if (s->grid_container.flow_tolerance.kind == GRID_FLOW_TOLERANCE_LENGTH) {
        bool row_lanes = s->grid.columns.count == 0 && !s->grid_container.auto_repeat.at[0].some
                         && (s->grid.rows.count != 0 || s->grid_container.auto_repeat.at[1].some);
        if (!row_lanes && natural_length_reads_block(s->grid_container.flow_tolerance.length, calc))
            return true;
    }
    return (s->grid.rows.count != 0 || s->grid_container.auto_tracks.at[1].count != 0
            || s->grid_container.auto_repeat.at[1].some)
           && (natural_tracks_read_block(s->grid.rows, calc)
               || natural_tracks_read_block(s->grid_container.auto_tracks.at[1], calc)
               || (s->grid_container.auto_repeat.at[1].some
                   && natural_tracks_read_block(s->grid_container.auto_repeat.at[1].value.tracks, calc)));
}

// natural.rs:156-161
struct bool_option parent_cached(struct parent self, struct node_key node) {
    if (self.kind == PARENT_FLEX && self.flex.second.some)
        return fragment_arena_natural_flag(self.flex.first, node, self.flex.second.value, 0);
    return (struct bool_option){};
}

// natural.rs:163-167
void parent_record(struct parent self, struct node_key node, bool value) {
    if (self.kind == PARENT_FLEX && self.flex.second.some)
        fragment_arena_set_natural_flag(self.flex.first, node, self.flex.second.value, 0, value);
}

// natural.rs:171-179
bool natural_height_item(struct layout_tree *tree, const struct fragment_arena *arena, struct node_key node,
                         const struct style_box_style *s) {
    struct parent parent = {.kind = PARENT_FLEX, .flex = {arena, tree->natural_gen(tree->self)}};
    return natural_reusable(tree, parent, node, s, false, false, 64);
}

// natural.rs:185-203
bool natural_height_column_item(struct layout_tree *tree, const struct fragment_arena *arena,
                                struct node_key node, const struct style_box_style *s, bool wide,
                                uint16_t walk_budget) {
    bool inflexible = wide && s->flex_grow == 0.f && s->flex_shrink == 0.f;
    struct parent parent = {.kind = PARENT_FLEX, .flex = {arena, tree->natural_gen(tree->self)}};
    return natural_reusable(tree, parent, node, s, inflexible, wide, walk_budget);
}

// natural.rs:205-212
bool natural_grid_item(struct layout_tree *tree, const struct fragment_arena *arena, struct node_key node,
                       const struct style_box_style *s) {
    struct parent parent = {.kind = PARENT_GRID, .grid = arena};
    return natural_reusable(tree, parent, node, s, false, false, 64);
}

// natural.rs:214-239
bool natural_style_natural_ok(const struct style_box_style *s, const struct calc_table *calc,
                              struct subtree_deps deps) {
    return (s->display == STYLE_DISPLAY_BLOCK || s->display == STYLE_DISPLAY_FLEX)
           && !style_box_style_uses_intrinsic_keyword(s, 0) && !style_box_style_uses_intrinsic_keyword(s, 1)
           && (s->display != STYLE_DISPLAY_FLEX || s->flex_wrap == STYLE_FLEX_WRAP_NOWRAP
               || !style_flex_direction_is_column(s->flex_direction))
           // Sticky displacement is projected from the accepted flow geometry.
           // Absolute descendants contained inside the subtree see the same containing
           // block when the measured height holds; escaping ones are refused via out_of_flow.
           && s->position != STYLE_POSITION_FIXED && s->float_ == FLOAT_SIDE_NONE
           && s->writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB
           && (s->leaf_sizing.kind == LEAF_SIZING_INTRINSIC || s->leaf_sizing.kind == LEAF_SIZING_BLOCK_TEXT)
           && !style_box_style_uses_ratio(s)
           && (length_value_is_auto(s->size.at[1]) || length_value_is_nonneg_finite_px(s->size.at[1]))
           && (length_value_is_auto(s->min_size.at[1]) || length_value_is_nonneg_finite_px(s->min_size.at[1]))
           && (length_value_is_auto(s->max_size.at[1]) || length_value_is_nonneg_finite_px(s->max_size.at[1]))
           && (length_value_is_auto(s->flex_basis) || length_value_is_nonneg_finite_px(s->flex_basis))
           && flex_item_keywords_equal(s->flex_item_keywords, (struct flex_item_keywords){})
           && !style_box_style_has_gutter(s) && s->block == nullptr && deps.percentage.at[1] == 0
           && deps.calc.at[1] == 0 && !length_value_reads_basis(s->gap.at[1], calc);
}

// natural.rs:241-246
static bool natural_descendant_auto_height(const struct style_box_style *s) {
    return !s->aspect_ratio.some && length_value_is_auto(s->size.at[1])
           && (length_value_is_auto(s->min_size.at[1]) || length_value_is_nonneg_finite_px(s->min_size.at[1]))
           && (length_value_is_auto(s->max_size.at[1])
               || length_value_is_nonneg_finite_px(s->max_size.at[1]));
}

// natural.rs:249-314
bool natural_reusable(struct layout_tree *tree, struct parent parent, struct node_key node,
                      const struct style_box_style *s, bool allow_own_bounds, bool wide,
                      uint16_t walk_budget) {
    const struct calc_table *calc = tree->calc_table(tree->self);
    bool allow_min = parent.kind == PARENT_GRID && s->display != STYLE_DISPLAY_GRID;
    bool root_ok;
    if (allow_own_bounds) {
        root_ok =
            !s->aspect_ratio.some && length_value_is_auto(s->size.at[1])
            && !style_box_style_has_intrinsic_bounds(s, 1) && tree->deps(tree->self, node).nan_lengths == 0
            && !length_value_reads_basis(s->gap.at[1], calc)
            && (s->display == STYLE_DISPLAY_FLEX
                || (s->display == STYLE_DISPLAY_BLOCK && s->align_content == STYLE_ALIGN_CONTENT_NORMAL));
    } else {
        root_ok = natural_automatic_height(s, calc, allow_min);
    }
    if (!root_ok)
        return false;
    if (!allow_own_bounds
        && (s->position == STYLE_POSITION_STATIC || s->position == STYLE_POSITION_RELATIVE
            || s->position == STYLE_POSITION_STICKY)
        && tree->hints(tree->self, node).unproven_natural_height == 0) {
        return true;
    }
    if (!allow_own_bounds && !wide) {
        struct bool_option cached = parent_cached(parent, node);
        if (cached.some)
            return cached.value;
    }
    bool result = false;
    if (s->writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB) {
        if (tree->has_measured_leaf(tree->self, node)) {
            if (!allow_own_bounds) {
                struct measure_leaf_mut_option leaf = tree->leaf_source(tree->self, node);
                result = leaf.some && leaf.value && leaf.value->natural_block_is_final(leaf.value->self);
            }
        } else {
            uint16_t budget = walk_budget;
            result = natural_box(tree, parent, node, s, 12, &budget, allow_min, wide, true, false);
        }
    }
    if (!allow_own_bounds && !wide)
        parent_record(parent, node, result);
    return result;
}

// natural.rs:317-510
bool natural_box(struct layout_tree *tree, struct parent parent, struct node_key node,
                 const struct style_box_style *s, uint8_t depth, uint16_t *budget, bool allow_min, bool wide,
                 bool is_root, bool parent_col_flex) {
    const struct calc_table *calc = tree->calc_table(tree->self);
    if (!(s->position == STYLE_POSITION_STATIC || s->position == STYLE_POSITION_RELATIVE)
        || s->float_ != FLOAT_SIDE_NONE || s->writing.mode != TYPES_WRITING_MODE_HORIZONTAL_TB
        || (!is_root
            && !(wide ? natural_descendant_auto_height(s) : natural_automatic_height(s, calc, allow_min)))
        || style_box_style_has_gutter(s) || s->block != nullptr || tree->text(tree->self, node).length != 0
        || tree->text_style(tree->self, node)->properties.some) {
        return false;
    }
    if (s->display == STYLE_DISPLAY_GRID) {
        // A row gives the grid a width that depends on the height of a column that breaks, or of
        // a box with a ratio.
        const struct fragment_arena *arena = parent.kind == PARENT_FLEX ? parent.flex.first : parent.grid;
        return !natural_holds_wrapping_column(tree, arena, node)
               && !natural_stretches_a_ratio(tree, arena, node, is_root)
               && !s->grid_container.auto_repeat.at[1].some && !length_value_reads_basis(s->gap.at[1], calc)
               && natural_row_basis_independent(tree->deps(tree->self, node))
               && natural_tracks_independent(s->grid.rows, calc)
               && natural_tracks_independent(s->grid_container.auto_tracks.at[1], calc);
    }
    bool is_flex =
        s->display == STYLE_DISPLAY_FLEX
        && (s->flex_wrap == STYLE_FLEX_WRAP_NOWRAP || !style_flex_direction_is_column(s->flex_direction));
    if (depth == 0 || (s->display != STYLE_DISPLAY_BLOCK && !is_flex))
        return false;
    // A flex item must be independent of the block basis throughout its own
    // flow; fixed-height or contained positioned subtrees isolate their own.
    // A grid row can also reuse a fixed-height subtree that isolates it.
    bool grid = parent.kind == PARENT_GRID;
    struct node_key_list children = tree->children(tree->self, node);
    if (length_value_reads_basis(s->gap.at[1], calc))
        return false;
    if (!is_root
        && (wide ? natural_own_reads_block_basis(s, parent_col_flex, calc)
                 : !natural_row_basis_independent(style_box_style_dependencies(s, calc)))) {
        return false;
    }
    if (children.count == 0 && !is_root && !natural_row_basis_independent(tree->deps(tree->self, node)))
        return false;
    if (children.count > *budget)
        return false;
    *budget -= (uint16_t)children.count;
    bool col_flex = is_flex && style_flex_direction_is_column(s->flex_direction);
    EACH (c, children) {
        const struct style_box_style *cs = tree->style(tree->self, *c);
        if (cs->display == STYLE_DISPLAY_NONE)
            continue;
        if (cs->float_ != FLOAT_SIDE_NONE || cs->writing.mode != TYPES_WRITING_MODE_HORIZONTAL_TB)
            return false;
        if (cs->position == STYLE_POSITION_ABSOLUTE) {
            if (s->position != STYLE_POSITION_RELATIVE
                || (grid
                    && (!natural_row_basis_independent(tree->deps(tree->self, *c))
                        || !(tree->has_measured_leaf(tree->self, *c)
                             || (tree->children(tree->self, *c).count == 0
                                 && tree->text(tree->self, *c).length == 0))))) {
                return false;
            }
            continue;
        }
        if (cs->position != STYLE_POSITION_STATIC && cs->position != STYLE_POSITION_RELATIVE)
            return false;
        // The offset of a relative box is a percentage of this box's height.
        if (cs->position == STYLE_POSITION_RELATIVE
            && (length_value_reads_basis(cs->inset.at[0], calc)
                || length_value_reads_basis(cs->inset.at[2], calc))) {
            return false;
        }
        bool col_px_basis = col_flex && length_value_is_nonneg_finite_px(cs->flex_basis);
        if (col_flex && !length_value_is_auto(cs->flex_basis) && !col_px_basis)
            return false;
        bool fixed_block_isolated =
            !style_box_style_uses_ratio(cs)
            && (natural_resolves_nonneg(cs->size.at[1], calc)
                // A wrapping column in it can still take its width from a percentage height.
                || (col_px_basis && !style_box_style_automatic_content_minimum(cs, 1)
                    && !length_value_reads_basis(cs->size.at[1], calc)))
            && !length_value_reads_basis(cs->min_size.at[1], calc)
            && !length_value_reads_basis(cs->max_size.at[1], calc)
            && !style_box_style_uses_intrinsic_keyword(cs, 1) && !style_box_style_uses_stretch(cs, 1)
            && flex_item_keywords_equal(cs->flex_item_keywords, (struct flex_item_keywords){})
            && !style_box_style_has_gutter(cs) && cs->block == nullptr
            && (cs->display == STYLE_DISPLAY_BLOCK || cs->display == STYLE_DISPLAY_FLEX
                || cs->display == STYLE_DISPLAY_GRID);
        bool child_ok;
        if (tree->has_measured_leaf(tree->self, *c)) {
            struct measure_leaf_mut_option leaf = tree->leaf_source(tree->self, *c);
            child_ok =
                leaf.some && leaf.value && natural_measured_child_ok(cs, leaf.value, col_flex, wide, calc);
        } else if (tree->children(tree->self, *c).count == 0 && tree->text(tree->self, *c).length == 0) {
            struct subtree_deps cdeps = tree->deps(tree->self, *c);
            child_ok = (natural_row_basis_independent(cdeps)
                        || (wide && !natural_own_reads_block_basis(cs, col_flex, calc)))
                       && (!grid || cdeps.available_block == 0) && !style_box_style_has_gutter(cs)
                       && cs->block == nullptr
                       && (cs->display == STYLE_DISPLAY_BLOCK || cs->display == STYLE_DISPLAY_FLEX
                           || cs->display == STYLE_DISPLAY_GRID)
                       && (!style_box_style_uses_ratio(cs)
                           || (col_flex && !length_value_is_auto(cs->size.at[0])
                               && length_value_is_auto(cs->size.at[1])
                               && resolve_min_block_is_zero_or_unresolved(cs, calc)));
        } else if (fixed_block_isolated) {
            child_ok = true;
        } else if (length_value_is_auto(cs->size.at[1])
                   && tree->hints(tree->self, *c).unproven_natural_height == 0) {
            child_ok = true;
        } else if (!(wide ? natural_descendant_auto_height(cs) : natural_automatic_height(cs, calc, false))) {
            child_ok = false;
        } else if (tree->hints(tree->self, *c).unproven_natural_height == 0
                   // Cached for `c` as an item, whose own bounds its parent resolves. A grid's answer
                   // can rest on a width that the box around both does not give it.
                   || (cs->display != STYLE_DISPLAY_GRID && natural_cached_true(parent, *c)
                       && !natural_own_reads_block_basis(cs, col_flex, calc))) {
            child_ok = true;
        } else {
            bool ok = natural_box(tree, parent, *c, cs, depth - 1, budget, false, wide, false, col_flex);
            // A failed nested walk may only have run out of its parent's budget.
            if (ok && !wide)
                parent_record(parent, *c, true);
            child_ok = ok;
        }
        if (!child_ok)
            return false;
    }
    return true;
}
