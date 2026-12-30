// layout/grid/src/simple_inline/support.rs
#include "../layout-grid.h"

static bool support_exceeds_share(struct tracks_track_list cols, struct tracks_track_list spanned);

// support.rs:55-59
void layout_grid_support_prebuilt_guard_set(struct layout_grid_support_prebuilt_guard *self, size_t idx,
                                            struct fragment_id id) {
    struct fragment_id_option old = REPLACE(&self->ids->at[idx], (struct fragment_id_option){true, id});
    if (old.some)
        fragment_arena_release(self->arena, old.value);
}

// support.rs:61-63
struct fragment_id_option layout_grid_support_prebuilt_guard_take(
    struct layout_grid_support_prebuilt_guard *self, size_t idx) {
    return TAKE(&self->ids->at[idx]);
}

// support.rs:67-73
void layout_grid_support_prebuilt_guard_drop(struct layout_grid_support_prebuilt_guard *self) {
    EACH (slot, *self->ids) {
        struct fragment_id_option id = TAKE(slot);
        if (id.some)
            fragment_arena_release(self->arena, id.value);
    }
}

// The ids that the arena releases, one a step.
struct fragment_ids_release {
    struct fragment_arena held;
    struct fragment_id_list ids;
    uint32_t next;
};

static bool fragment_ids_release_step(void *context) {
    struct fragment_ids_release *self = context;
    if (self->next == self->ids.count)
        return false;
    fragment_arena_release(&self->held, self->ids.at[self->next++]);
    return true;
}

// support.rs:84-90
void support_retire_fragments(const struct fragment_arena *arena, struct fragment_id_list ids) {
    struct fragment_arena held = fragment_arena_clone(arena);
    // A list of at most eight is released at once. A longer one is queued, and the arena takes
    // one id a step through the steps that the list is boxed behind.
    if (ids.count <= 8) {
        EACH (id, ids)
            fragment_arena_release(&held, *id);
        return;
    }
    struct fragment_ids_release *release = BOX(((struct fragment_ids_release){held, ids, 0}));
    fragment_arena_retire_steps(arena, BOX(((struct fragment_steps){release, fragment_ids_release_step})));
}

// support.rs:93-102
void child_fragments_drop(struct child_fragments *self) {
    if (!self->arena.some)
        return;
    // A frame that ends before its release phase: the arena takes its
    // references, one a step.
    support_retire_fragments(&self->arena.value, TAKE(&self->retained));
    struct fragment_id_option root = TAKE(&self->root);
    if (root.some)
        fragment_arena_release(&self->arena.value, root.value);
}

// support.rs:105-132
bool support_prepare_grid_frame_for_pool(struct grid_frame *f) {
    if (f->refs.retained.count || f->refs.root.some || f->laid_out_held_from < f->laid_out.count)
        return false;
    EACH (slot, f->row_measured)
        if (slot->some)
            return false;
    // The new frame has empty lists, which is what the old frame's emptied lists become.
    struct grid_frame fresh = grid_frame_with_children(&f->kind, f->children_of);
    // Without its arena the old frame drops its maps here instead of retiring them. Its children
    // are dropped as well, which releases them if they are held.
    f->refs.arena = (struct fragment_arena_option){};
    child_list_drop(&f->children);
    *f = fresh;
    return true;
}

// support.rs:147-157
struct placer placer_new(const struct style_box_style *grid, size_t columns, size_t items) {
    return (struct placer){
        .explicit = {{(int64_t)grid->grid.columns.count, (int64_t)grid->grid.rows.count}},
        .columns = (int64_t)columns,
        .items = items,
        .dense = grid->grid_container.auto_flow.packing == GRID_PACKING_DENSE,
    };
}

// support.rs:159-161
bool placer_names_rows(const struct placer *self) {
    return self->names_rows.some && self->names_rows.value;
}

// support.rs:165-196
struct size_size_size_triple_option placer_next(struct placer *self, const struct grid_item_style *item) {
    struct i64_option_i64_pair along_column = placement(item->placement.at[0], self->explicit.at[0]);
    struct i64_option_i64_pair along_row = placement(item->placement.at[1], self->explicit.at[1]);
    struct i64_option column = along_column.first, row_opt = along_row.first;
    int64_t span = along_column.second, rows = along_row.second;
    bool named = row_opt.some;
    if (rows != 1)
        return (struct size_size_size_triple_option){};
    if (!self->names_rows.some)
        self->names_rows = (struct bool_option){true, named};
    if (self->names_rows.value != named)
        return (struct size_size_size_triple_option){};
    int64_t row, start;
    if (row_opt.some && column.some) {
        row = row_opt.value;
        start = column.value;
    } else if (row_opt.some && self->items == 1) {
        row = row_opt.value;
        start = 0;
    } else if (row_opt.some) {
        return (struct size_size_size_triple_option){};
    } else {
        bool fits = self->column + span <= self->columns;
        if (column.some)
            start = column.value;
        else
            start = fits ? self->column : 0;
        // Dense packing could fill the cells that this one skips.
        if (self->dense && start != self->column)
            return (struct size_size_size_triple_option){};
        row = self->row + (start < self->column);
    }
    int64_t end = start + span;
    // A row far past the others would take a track for each one between.
    if (start < 0 || end > self->columns || row < 0 || row > self->explicit.at[1] + (int64_t)self->items)
        return (struct size_size_size_triple_option){};
    bool full = end == self->columns;
    self->row = row + full;
    self->column = full ? 0 : end;
    return (struct size_size_size_triple_option){true, {(size_t)row, (size_t)start, (size_t)end}};
}

// support.rs:201-208
struct grid_track_size_list support_grid_columns(const struct style_box_style *s) {
    static const struct grid_track_size AUTO[] = {{.kind = GRID_TRACK_SIZE_AUTO}};
    if (s->grid.columns.count)
        return s->grid.columns;
    if (s->grid_container.auto_tracks.at[0].count)
        return (struct grid_track_size_list){&s->grid_container.auto_tracks.at[0].at[0], 1, 0};
    return LIST_AT(struct grid_track_size_list, AUTO);
}

// support.rs:210-258
struct bool_bool_pair_option support_init_simple_cols(struct grid_track_size_list columns,
                                                      struct layout_unit_option basis_x,
                                                      const struct calc_table *calc,
                                                      struct tracks_track_list *out) {
    uint32_t ncols = columns.count;
    bool allow_flex = basis_x.some;
    bool any_auto_min = false, any_auto = false;
    for (uint32_t c = 0; c < columns.count; c++) {
        const struct grid_track_size *spec = &columns.at[c];
        struct tracks_track tr;
        if (spec->kind == GRID_TRACK_SIZE_AUTO) {
            any_auto = true;
            tr = tracks_track_simple((struct tracks_breadth){.kind = TRACKS_BREADTH_AUTO},
                                     (struct tracks_breadth){.kind = TRACKS_BREADTH_AUTO});
        } else if (spec->kind == GRID_TRACK_SIZE_MIN_MAX
                   && spec->min_max->first.kind == GRID_TRACK_SIZE_MIN_CONTENT
                   && spec->min_max->second.kind == GRID_TRACK_SIZE_AUTO) {
            any_auto = true;
            tr = tracks_track_simple((struct tracks_breadth){.kind = TRACKS_BREADTH_MIN_CONTENT},
                                     (struct tracks_breadth){.kind = TRACKS_BREADTH_AUTO});
        } else {
            struct tracks_track_bool_pair made;
            enum unit_diagnostic error;
            if (!tracks_track_new(c, (struct size_grid_track_size_ref_pair){ncols, spec},
                                  (struct grid_track_size_list){}, basis_x, calc, &made, &error))
                return (struct bool_bool_pair_option){};
            tr = made.first;
            bool cyclic = made.second;
            enum tracks_breadth_kind min_kind = tr.min.kind, max_kind = tr.max.kind;
            bool ok =
                !cyclic
                && ((min_kind == TRACKS_BREADTH_FIXED
                     && (max_kind == TRACKS_BREADTH_FIXED || (allow_flex && max_kind == TRACKS_BREADTH_FLEX)
                         || (!allow_flex && max_kind == TRACKS_BREADTH_AUTO)))
                    || (min_kind == TRACKS_BREADTH_AUTO
                        && (max_kind == TRACKS_BREADTH_AUTO
                            || (allow_flex && max_kind == TRACKS_BREADTH_FLEX)))
                    || (min_kind == TRACKS_BREADTH_MIN_CONTENT && max_kind == TRACKS_BREADTH_AUTO));
            if (!ok)
                return (struct bool_bool_pair_option){};
            any_auto_min |= min_kind == TRACKS_BREADTH_AUTO && max_kind == TRACKS_BREADTH_FLEX;
            any_auto |= max_kind == TRACKS_BREADTH_AUTO;
        }
        out->at[c] = tr;
    }
    return (struct bool_bool_pair_option){true, {any_auto_min, any_auto}};
}

// support.rs:262-309
// For `enough`, see `item_widths`.
struct min_max_sizes_option_option support_accumulate_simple_col(
    const struct step_context *ctx, struct node_key ch, const struct style_box_style *cs,
    struct env_revision env, struct layout_unit enough, struct cold_context *cold, struct job_budget *budget,
    struct tracks_track_list *cols) {
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    bool touches_auto = false;
    EACH (col, *cols)
        if (col->max.kind == TRACKS_BREADTH_AUTO)
            touches_auto = true;
    if (cols->count != 1) {
        if (touches_auto)
            return (struct min_max_sizes_option_option){};
        return (struct min_max_sizes_option_option){true, {}};
    }
    struct tracks_track *col = &cols->at[0];
    if (!touches_auto && !(col->min.kind == TRACKS_BREADTH_AUTO && col->max.kind == TRACKS_BREADTH_FLEX))
        return (struct min_max_sizes_option_option){true, {}};
    struct layout_unit_option margin_opt = support_signed_h_margin(cs, calc);
    if (!margin_opt.some)
        return (struct min_max_sizes_option_option){};
    struct layout_unit m = margin_opt.value;
    struct layout_unit_option_option own = support_own_minimum(cs, calc);
    if (!own.some)
        return (struct min_max_sizes_option_option){};
    struct layout_unit_option own_minimum = own.value;
    struct min_max_sizes_option read = {};
    if (touches_auto || !own_minimum.some) {
        struct layout_unit enough_here = enough;
        if (!layout_unit_equal(enough, LAYOUT_UNIT_MIN) && !layout_unit_equal(enough, LAYOUT_UNIT_MAX))
            enough_here = tracks_unit((int64_t)layout_unit_raw(enough) - (int64_t)layout_unit_raw(m));
        struct min_max_sizes_option item = support_item_widths(ctx, ch, env, enough_here, cold, budget);
        if (!item.some)
            return (struct min_max_sizes_option_option){};
        read = (struct min_max_sizes_option){true, item.value};
    }
    // Without a read, the sizes are zero.
    struct min_max_sizes sizes = read.value;
    struct layout_unit min_contrib;
    if (col->min.kind == TRACKS_BREADTH_FIXED)
        min_contrib = LAYOUT_UNIT_ZERO;
    else if (col->min.kind == TRACKS_BREADTH_MIN_CONTENT)
        min_contrib = layout_unit_add_add(sizes.min_content, m);
    else
        min_contrib = layout_unit_add_add(own_minimum.some ? own_minimum.value : sizes.min_content, m);
    if (layout_unit_compare(min_contrib, col->base) > 0)
        col->base = min_contrib;
    if (touches_auto) {
        struct layout_unit max_contrib = layout_unit_add_add(sizes.max_content, m);
        struct layout_unit lim =
            MAX_OF(layout_unit_compare, col->limit.some ? col->limit.value : col->base, col->base);
        if (layout_unit_compare(max_contrib, lim) > 0)
            col->limit = (struct layout_unit_option){true, max_contrib};
    }
    return (struct min_max_sizes_option_option){true, read};
}

// support.rs:315-341
struct min_max_sizes_option_bool_pair_option support_widths_read(
    struct min_max_sizes_layout_unit_pair_option read, const struct style_box_style *style,
    struct layout_unit column, const struct calc_table *calc) {
    if (!read.some)
        return (struct min_max_sizes_option_bool_pair_option){};
    struct min_max_sizes sizes = read.value.first;
    struct layout_unit enough = read.value.second;
    struct layout_unit_option resolved = {};
    enum unit_diagnostic error;
    if (!resolve_length(style->size.at[0], (struct layout_unit_option){}, calc, &resolved, &error))
        return (struct min_max_sizes_option_bool_pair_option){};
    if (resolved.some)
        return (struct min_max_sizes_option_bool_pair_option){true, {{}, false}};
    struct layout_unit_option margin_opt = support_signed_h_margin(style, calc);
    if (!margin_opt.some)
        return (struct min_max_sizes_option_bool_pair_option){};
    struct layout_unit margin = margin_opt.value;
    // A minimum over what was enough is exact, and the column may be as wide as it is.
    if (layout_unit_equal(enough, LAYOUT_UNIT_MIN)
        || (!layout_unit_equal(enough, LAYOUT_UNIT_MAX)
            && layout_unit_compare(layout_unit_add_add(sizes.min_content, margin), enough) > 0))
        return (struct min_max_sizes_option_bool_pair_option){true, {{true, sizes}, false}};
    // With room for the wider, no minimum counted, and it may not be exact.
    struct min_max_sizes widest = {LAYOUT_UNIT_ZERO, sizes.max_content};
    struct layout_unit room = layout_unit_sub_sub(column, margin);
    // A percentage, which the content widths leave out, takes some of the room.
    bool whole = true;
    for (size_t i = 0; i < 4 && whole; i++)
        whole = !length_value_reads_basis(style->padding.at[i], calc);
    for (size_t i = 0; i < 4 && whole; i++)
        whole = !length_value_reads_basis(style->margin.at[i], calc);
    if (whole && layout_unit_compare(sizes.max_content, room) <= 0)
        return (struct min_max_sizes_option_bool_pair_option){true, {{true, widest}, true}};
    return (struct min_max_sizes_option_bool_pair_option){};
}

// support.rs:344-351
struct layout_unit_option support_signed_h_margin(const struct style_box_style *cs,
                                                  const struct calc_table *calc) {
    if (resolve_all_zero_edges(&cs->margin))
        return (struct layout_unit_option){true, LAYOUT_UNIT_ZERO};
    struct layout_unit_x4 mv;
    enum unit_diagnostic error;
    if (!resolve_signed_edges(&cs->margin, (struct layout_unit_option){}, calc, &mv, &error))
        return (struct layout_unit_option){};
    return (struct layout_unit_option){true, layout_unit_add_add(mv.at[3], mv.at[1])};
}

// support.rs:356-375
struct bool_layout_unit_pair support_fits_unwrapped(struct tracks_track_list cols, struct layout_unit gap,
                                                    struct layout_unit basis) {
    int64_t left = (int64_t)layout_unit_raw(basis) + (int64_t)layout_unit_raw(gap);
    struct layout_unit held = LAYOUT_UNIT_ZERO;
    EACH (col, cols) {
        bool flex = col->max.kind == TRACKS_BREADTH_FLEX;
        struct layout_unit width = flex ? col->base : tracks_track_limit(col);
        if (flex)
            held = MAX_OF(layout_unit_compare, held, width);
        left -= (int64_t)layout_unit_raw(width) + (int64_t)layout_unit_raw(gap);
    }
    return (struct bool_layout_unit_pair){left >= 0, held};
}

// support.rs:380-399
struct layout_unit_option support_room_for_only_column(struct tracks_track_list cols, struct layout_unit gap,
                                                       struct layout_unit width) {
    int64_t room = (int64_t)layout_unit_raw(width) + (int64_t)layout_unit_raw(gap);
    size_t automatic = 0;
    EACH (col, cols) {
        room -= (int64_t)layout_unit_raw(gap);
        if (col->max.kind == TRACKS_BREADTH_AUTO)
            automatic++;
        else if (col->max.kind == TRACKS_BREADTH_FIXED
                 && layout_unit_equal(tracks_track_limit(col), col->base))
            room -= (int64_t)layout_unit_raw(col->base);
        else
            return (struct layout_unit_option){};
    }
    if (automatic != 1)
        return (struct layout_unit_option){};
    return (struct layout_unit_option){true, tracks_unit(room > 0 ? room : 0)};
}

// support.rs:405-416
// Whether a flexible column in `spanned` is wider than its exact share, by the part of a unit
// carried from those before it, or counts as wider. A minimum of that width holds the column (CSS
// Grid 2 §12.7.1).
static bool support_exceeds_share(struct tracks_track_list cols, struct tracks_track_list spanned) {
    int64_t widths = 0;
    __int128 weights = 0;
    EACH (col, cols)
        if (tracks_track_weight(col) > 0 && !col->fr_frozen) {
            widths += (int64_t)layout_unit_raw(col->base);
            weights = tracks_add_fr_weight(weights, tracks_track_weight(col));
        }
    EACH (col, spanned)
        if (tracks_track_weight(col) > 0 && !col->fr_frozen
            && tracks_exceeds_fr_share((int64_t)layout_unit_raw(col->base), tracks_track_weight(col), widths,
                                       weights))
            return true;
    return false;
}

// support.rs:419-458
bool support_check_auto_min_col(const struct step_context *ctx, struct node_key ch, size_t c0, size_t c1,
                                struct tracks_track_list cols, struct layout_unit col_gap,
                                struct env_revision env, struct cold_context *cold, struct job_budget *budget,
                                int64_t slack) {
    int64_t k_auto = 0, min_auto_w = INT64_MAX, non_auto_sum = 0;
    for (size_t i = c0; i < c1; i++) {
        const struct tracks_track *col = &cols.at[i];
        int64_t w = (int64_t)layout_unit_raw(col->base);
        if (col->min.kind == TRACKS_BREADTH_AUTO && col->max.kind == TRACKS_BREADTH_FLEX) {
            k_auto++;
            min_auto_w = w < min_auto_w ? w : min_auto_w;
        } else if (col->min.kind == TRACKS_BREADTH_FIXED) {
            // Items size the automatic tracks before the free space grows this one.
            non_auto_sum += (int64_t)layout_unit_raw(col->min.fixed);
        } else {
            non_auto_sum += w;
        }
    }
    if (k_auto > 0) {
        int64_t span_gaps = (int64_t)layout_unit_raw(col_gap) * (int64_t)(c1 - c0 - 1);
        int64_t allowed = min_auto_w * k_auto + non_auto_sum + span_gaps - slack;
        struct i64_option minimum = support_minimum_contribution(ctx, ch, env, allowed, cold, budget);
        if (!minimum.some)
            return false;
        if (minimum.value > allowed - k_auto && support_exceeds_share(cols, SUBLIST(cols, c0, c1))) {
            allowed -= k_auto;
            minimum = support_minimum_contribution(ctx, ch, env, allowed, cold, budget);
            if (!minimum.some)
                return false;
        }
        if (minimum.value > allowed)
            return false;
    }
    return true;
}
