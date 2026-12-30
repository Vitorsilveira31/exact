// layout/grid/src/simple_inline/patch.rs
#include "../layout-grid.h"

enum : size_t { MAX_DENSE_ROWS = 256 };

static struct size_option patch_parse_dense_span(struct style_grid_line_x2 line, size_t limit);
static bool patch_auto_cols_hold_content(const struct step_context *ctx, struct node_key_list kids,
                                         struct item_cell_list cells, struct tracks_track_list cols,
                                         struct env_revision env, struct cold_context *cold,
                                         struct job_budget *budget);

// The rows `[r0, r1)` and the columns `[c0, c1)` that an item takes.
struct cell_range {
    size_t r0, r1, c0, c1;
};

// The number of zero bits below the lowest one bit: 32 for zero, as Rust's `trailing_zeros`.
static size_t patch_trailing_zeros(uint32_t bits) {
    size_t n = 0;
    while (n < 32 && !((bits >> n) & 1))
        n++;
    return n;
}

static bool patch_has_index(struct size_list list, size_t index) {
    EACH (x, list)
        if (*x == index)
            return true;
    return false;
}

// The first place in the dense grid for an item of `cspan` columns and `rspan` rows, which it takes.
static bool patch_dense_place(uint32_t *occ, size_t first_open, uint32_t full_mask, size_t ncols,
                              size_t cspan, size_t rspan, struct cell_range *out) {
    if (cspan == 1 && rspan == 1) {
        for (size_t r = first_open; r < MAX_DENSE_ROWS; r++) {
            size_t c = patch_trailing_zeros(~occ[r]);
            if (c < ncols) {
                occ[r] |= 1u << c;
                *out = (struct cell_range){r, r + 1, c, c + 1};
                return true;
            }
        }
        return false;
    }
    uint32_t mask = (uint32_t)(((uint64_t)1 << cspan) - 1);
    size_t last_row = rspan < MAX_DENSE_ROWS ? MAX_DENSE_ROWS - rspan : 0;
    for (size_t r = first_open; r <= last_row; r++) {
        if (occ[r] == full_mask)
            continue;
        for (size_t c = 0; c <= ncols - cspan; c++) {
            uint32_t bits = mask << c;
            bool free = true;
            for (size_t rr = r; free && rr < r + rspan; rr++)
                free = (occ[rr] & bits) == 0;
            if (free) {
                for (size_t rr = r; rr < r + rspan; rr++)
                    occ[rr] |= bits;
                *out = (struct cell_range){r, r + rspan, c, c + cspan};
                return true;
            }
        }
    }
    return false;
}

// The max-content width of an item with its horizontal margins; none when either is unknown.
static struct layout_unit_option patch_outer_width(const struct step_context *ctx, struct node_key node,
                                                   struct env_revision env, struct cold_context *cold,
                                                   struct job_budget *budget) {
    struct min_max_sizes_option widths = support_item_widths(ctx, node, env, LAYOUT_UNIT_MAX, cold, budget);
    if (!widths.some)
        return (struct layout_unit_option){};
    const struct style_box_style *cs = ctx->tree->style(ctx->tree->self, node);
    struct layout_unit_option margin = support_signed_h_margin(cs, ctx->tree->calc_table(ctx->tree->self));
    if (!margin.some)
        return (struct layout_unit_option){};
    return (struct layout_unit_option){true, layout_unit_add_add(widths.value.max_content, margin.value)};
}

// The width that a clean column settled at, recovered from the fragment of its sample item.
static struct layout_unit_option patch_recover_clean_col_w(
    struct layout_tree *tree, const struct fragment_arena *arena, const struct calc_table *calc,
    const struct style_box_style *s, const struct child_list *list, struct node_key_list kids, size_t si) {
    struct placed_child_option placed = child_list_get(list, si);
    if (!placed.some)
        return (struct layout_unit_option){};
    struct space_id space = fragment_arena_borrow(arena, placed.value.fragment)->key.first;
    struct constraint_space sp = fragment_arena_space(arena, space);
    return patch_env_recover_extent(tree, s, calc, kids.at[si], &sp, 0, (struct layout_unit_option){});
}

// patch.rs:28-38
static struct size_option patch_parse_dense_span(struct style_grid_line_x2 line, size_t limit) {
    struct style_grid_line first = line.at[0], second = line.at[1];
    if (first.kind == STYLE_GRID_LINE_AUTO && second.kind == STYLE_GRID_LINE_AUTO)
        return (struct size_option){true, 1};
    bool span_first = first.kind == STYLE_GRID_LINE_SPAN && second.kind == STYLE_GRID_LINE_AUTO;
    bool span_second = first.kind == STYLE_GRID_LINE_AUTO && second.kind == STYLE_GRID_LINE_SPAN;
    if (!span_first && !span_second)
        return (struct size_option){};
    uint32_t k = span_first ? first.span : second.span;
    if (k < 1 || k > limit)
        return (struct size_option){};
    return (struct size_option){true, k};
}

// patch.rs:40-125
struct size_size_option_x32_pair_option patch_place_items_into(struct layout_tree *tree,
                                                               const struct style_box_style *s,
                                                               struct node_key_list kids, size_t ncols,
                                                               bool is_dense, struct size_list dirty,
                                                               struct item_cell_list *cells) {
    struct size_size_size_triple last_dense = {};
    struct size_option_x32 clean_col_sample = {};
    struct placer placer = placer_new(s, ncols, kids.count);
    size_t first_open = 0;
    uint32_t occ[MAX_DENSE_ROWS] = {};
    uint32_t full_mask = UINT32_MAX >> (32 - ncols);
    for (size_t i = 0; i < kids.count; i++) {
        const struct style_box_style *cs = tree->style(tree->self, kids.at[i]);
        // A clean wrapper affects baseline export even when only its siblings need layout.
        if (cs->display == STYLE_DISPLAY_NONE || cs->order != 0 || cs->grid_container.projected_subgrid
            || (cs->position != STYLE_POSITION_STATIC && cs->position != STYLE_POSITION_RELATIVE))
            return (struct size_size_option_x32_pair_option){};
        struct cell_range place;
        if (!is_dense) {
            struct size_size_size_triple_option next = placer_next(&placer, &cs->grid_item);
            if (!next.some)
                return (struct size_size_option_x32_pair_option){};
            // A row below others can hold earlier items.
            if (placer_names_rows(&placer))
                return (struct size_size_option_x32_pair_option){};
            size_t row = next.value.first;
            place = (struct cell_range){row, row + 1, next.value.second, next.value.third};
        } else {
            struct size_option cspan = patch_parse_dense_span(cs->grid_item.placement.at[0], ncols);
            struct size_option rspan = patch_parse_dense_span(cs->grid_item.placement.at[1], 8);
            if (!cspan.some || !rspan.some)
                return (struct size_size_option_x32_pair_option){};
            while (first_open < MAX_DENSE_ROWS && occ[first_open] == full_mask)
                first_open++;
            if (!patch_dense_place(occ, first_open, full_mask, ncols, cspan.value, rspan.value, &place))
                return (struct size_size_option_x32_pair_option){};
            struct size_size_size_triple reached = {place.r1, place.c0, i};
            if (size_size_size_triple_compare(reached, last_dense) >= 0)
                last_dense = reached;
        }
        if (place.c1 - place.c0 == 1 && !clean_col_sample.at[place.c0].some && !patch_has_index(dirty, i))
            clean_col_sample.at[place.c0] = (struct size_option){true, i};
        cells->at[i] = (struct item_cell){
            .row_start = (uint16_t)place.r0,
            .row_end = (uint16_t)place.r1,
            .col_start = (uint8_t)place.c0,
            .col_end = (uint8_t)place.c1,
        };
    }
    size_t last_item = is_dense ? last_dense.third : kids.count - 1;
    return (struct size_size_option_x32_pair_option){true, {last_item, clean_col_sample}};
}

// patch.rs:128-306
bool patch_verify_columns(const struct step_context *ctx, const struct style_box_style *s,
                          const struct box_geometry *geom, struct node_key_list kids,
                          const struct child_list *list, struct item_cell_list cells, struct size_list dirty,
                          struct tracks_track_list *cols, const struct size_option_x32 *clean_col_sample,
                          struct layout_unit_layout_unit_pair arg9, struct bool_bool_pair arg10,
                          struct env_revision env, struct cold_context *cold, struct job_budget *budget) {
    struct layout_tree *tree = ctx->tree;
    const struct fragment_arena *arena = ctx->arena;
    const struct calc_table *calc = tree->calc_table(tree->self);
    struct layout_unit col_gap = arg9.first, old_width = arg9.second;
    bool any_auto_col = arg10.first, any_auto_min_col = arg10.second;

    size_t ncols = cols->count;
    if (!any_auto_col) {
        struct layout_unit inner_x = sizing_finalize_simple_tracks(cols, col_gap, geom, 0);
        if (!layout_unit_equal(old_width, layout_unit_add_add(inner_x, geom->edges.at[0])))
            return false;
        if (any_auto_min_col) {
            for (size_t c = 0; c < ncols; c++) {
                if (clean_col_sample->at[c].some) {
                    struct layout_unit_option w = patch_recover_clean_col_w(tree, arena, calc, s, list, kids,
                                                                            clean_col_sample->at[c].value);
                    if (!w.some || !layout_unit_equal(w.value, cols->at[c].base))
                        return false;
                }
            }
            for (size_t k = 0; k < dirty.count; k++) {
                struct item_cell cell = cells.at[dirty.at[k]];
                if (!support_check_auto_min_col(ctx, kids.at[dirty.at[k]], cell.col_start, cell.col_end,
                                                *cols, col_gap, env, cold, budget, 0))
                    return false;
            }
        }
        return true;
    }

    struct layout_unit settled_w[MAX_SIMPLE_COLS] = {};
    struct tracks_breadth saved_min[MAX_SIMPLE_COLS] = {};
    uint32_t was_auto_mask = 0;
    int64_t settled_sum = (int64_t)layout_unit_raw(col_gap) * (int64_t)(ncols > 0 ? ncols - 1 : 0);
    for (size_t c = 0; c < ncols; c++) {
        if (!clean_col_sample->at[c].some)
            return false;
        struct layout_unit_option w =
            patch_recover_clean_col_w(tree, arena, calc, s, list, kids, clean_col_sample->at[c].value);
        if (!w.some)
            return false;
        settled_w[c] = w.value;
        settled_sum += layout_unit_raw(w.value);
        struct tracks_track *t = &cols->at[c];
        if ((t->min.kind == TRACKS_BREADTH_AUTO || t->min.kind == TRACKS_BREADTH_MIN_CONTENT)
            && t->max.kind == TRACKS_BREADTH_AUTO) {
            was_auto_mask |= 1u << c;
            saved_min[c] = t->min;
            t->min = (struct tracks_breadth){.kind = TRACKS_BREADTH_FIXED, .fixed = w.value};
            t->max = (struct tracks_breadth){.kind = TRACKS_BREADTH_FIXED, .fixed = w.value};
            t->base = w.value;
            t->limit = (struct layout_unit_option){true, w.value};
        }
    }
    struct layout_unit inner_x = sizing_finalize_simple_tracks(cols, col_gap, geom, 0);
    for (size_t c = 0; c < ncols; c++) {
        if (was_auto_mask & (1u << c)) {
            cols->at[c].min = saved_min[c];
            cols->at[c].max = (struct tracks_breadth){.kind = TRACKS_BREADTH_AUTO};
        }
    }
    if (!layout_unit_equal(old_width, layout_unit_add_add(inner_x, geom->edges.at[0])))
        return false;
    // Check whether settled widths match `finalize_simple_tracks` verbatim, or
    // within ±1/64 px when `ContentAlign::Stretch` absorbed a 1-unit `fr` remainder
    // into an `auto` column and all settled columns tile `inner_x` exactly.
    bool exact_match = true;
    for (size_t c = 0; exact_match && c < ncols; c++)
        exact_match = layout_unit_equal(cols->at[c].base, settled_w[c]);
    if (!exact_match) {
        bool tight_tile =
            settled_sum == layout_unit_raw(inner_x)
            && (geom->align.at[0] == CONTENT_ALIGN_START || geom->align.at[0] == CONTENT_ALIGN_STRETCH);
        for (size_t c = 0; tight_tile && c < ncols; c++) {
            int64_t diff = (int64_t)layout_unit_raw(cols->at[c].base) - layout_unit_raw(settled_w[c]);
            tight_tile = diff >= -1 && diff <= 1;
        }
        if (!tight_tile)
            return false;
        int64_t off = 0;
        for (size_t c = 0; c < ncols; c++) {
            if (c > 0)
                off += layout_unit_raw(col_gap);
            cols->at[c].start = off;
            cols->at[c].base = settled_w[c];
            off += layout_unit_raw(settled_w[c]);
        }
    }
    // An automatic column short of its content's width took what the others left: what a
    // flexible column's items need, or the minimum of another automatic column's.
    bool shares = __builtin_popcount(was_auto_mask) > 1;
    for (size_t k = 0; any_auto_min_col && !shares && k < dirty.count; k++) {
        struct item_cell cell = cells.at[dirty.at[k]];
        for (size_t c = cell.col_start; !shares && c < cell.col_end; c++)
            shares = cols->at[c].max.kind == TRACKS_BREADTH_FLEX;
    }
    if (shares && !patch_auto_cols_hold_content(ctx, kids, cells, *cols, env, cold, budget))
        return false;
    // Several automatic columns may have grown by a share of the free space. One then takes more
    // of it once new content is as wide as the column was with its share.
    bool any_big_flex = false;
    for (size_t c = 0; c < ncols; c++)
        any_big_flex |=
            cols->at[c].max.kind == TRACKS_BREADTH_FLEX && (__int128)cols->at[c].max.flex >= ONE_FR;
    bool shared = __builtin_popcount(was_auto_mask) > 1 && geom->align.at[0] == CONTENT_ALIGN_STRETCH
                  && settled_sum == layout_unit_raw(inner_x) && !any_big_flex;
    for (size_t k = 0; k < dirty.count; k++) {
        size_t di = dirty.at[k];
        struct item_cell cell = cells.at[di];
        size_t c0 = cell.col_start, c1 = cell.col_end;
        bool touches_auto = false;
        for (size_t c = c0; !touches_auto && c < c1; c++)
            touches_auto = (cols->at[c].min.kind == TRACKS_BREADTH_AUTO
                            || cols->at[c].min.kind == TRACKS_BREADTH_MIN_CONTENT)
                           && cols->at[c].max.kind == TRACKS_BREADTH_AUTO;
        if (touches_auto) {
            // Columns wider than the grid are as wide as the least width of an item in each. The
            // longest lines below do not show which item that is.
            if (c1 - c0 != 1 || settled_sum > layout_unit_raw(inner_x))
                return false;
            size_t c = c0;
            const struct style_box_style *cs = tree->style(tree->self, kids.at[di]);
            struct layout_unit_option m = support_signed_h_margin(cs, calc);
            if (!m.some)
                return false;
            struct min_max_sizes_option widths =
                support_item_widths(ctx, kids.at[di], env, LAYOUT_UNIT_MAX, cold, budget);
            if (!widths.some)
                return false;
            struct layout_unit outer = layout_unit_add_add(widths.value.max_content, m.value);
            struct layout_unit col_w = cols->at[c].base;
            if (layout_unit_compare(outer, col_w) > 0)
                return false;
            if (layout_unit_compare(outer, col_w) < 0 || shared) {
                bool filled = false;
                for (size_t j = 0; !filled && j < cells.count; j++) {
                    struct item_cell cj = cells.at[j];
                    if (patch_has_index(dirty, j) || cj.col_start != cell.col_start
                        || cj.col_end != cell.col_end)
                        continue;
                    struct layout_unit_option w = patch_outer_width(ctx, kids.at[j], env, cold, budget);
                    filled = w.some && layout_unit_compare(w.value, col_w) >= 0;
                }
                if (!filled)
                    return false;
            }
        } else if (any_auto_min_col) {
            if (!support_check_auto_min_col(ctx, kids.at[di], c0, c1, *cols, col_gap, env, cold, budget,
                                            (int64_t)!exact_match))
                return false;
        }
    }
    return true;
}

// patch.rs:309-334
// `None` unless each automatic column is as wide as the content of its items.
static bool patch_auto_cols_hold_content(const struct step_context *ctx, struct node_key_list kids,
                                         struct item_cell_list cells, struct tracks_track_list cols,
                                         struct env_revision env, struct cold_context *cold,
                                         struct job_budget *budget) {
    size_t n = kids.count < cells.count ? kids.count : cells.count;
    for (size_t i = 0; i < n; i++) {
        struct node_key ch = kids.at[i];
        struct item_cell cell = cells.at[i];
        struct tracks_track *span = cols.at + cell.col_start;
        size_t len = (size_t)cell.col_end - cell.col_start;
        bool has_auto = false, has_flex = false;
        for (size_t c = 0; c < len; c++) {
            has_auto |= span[c].max.kind == TRACKS_BREADTH_AUTO;
            has_flex |= span[c].max.kind == TRACKS_BREADTH_FLEX;
        }
        // The content of an item that spans a flexible column only adds to that one.
        if (!has_auto || has_flex)
            continue;
        if (len != 1)
            return false;
        const struct style_box_style *cs = ctx->tree->style(ctx->tree->self, ch);
        struct layout_unit_option margins =
            support_signed_h_margin(cs, ctx->tree->calc_table(ctx->tree->self));
        if (!margins.some)
            return false;
        struct min_max_sizes_option widths = support_item_widths(ctx, ch, env, LAYOUT_UNIT_MAX, cold, budget);
        if (!widths.some)
            return false;
        if (layout_unit_compare(layout_unit_add_add(widths.value.max_content, margins.value), span[0].base)
            > 0)
            return false;
    }
    return true;
}
