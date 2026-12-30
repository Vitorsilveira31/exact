// layout/grid/src/simple_inline/patch.rs
#include "../layout-grid.h"

enum : size_t { MAX_DIRTY = 8 };

static struct bool_option patch_rows_fit_content(const struct patch_env *env, const struct child_list *list,
                                                 struct cold_context *cold, struct job_budget *budget);

// The changed children that `each_changed_child` reports, at most MAX_DIRTY of them.
struct dirty_scan {
    size_t at[MAX_DIRTY];
    size_t len;
};

static bool patch_note_dirty(void *context, size_t i) {
    struct dirty_scan *scan = context;
    if (scan->len >= MAX_DIRTY)
        return false;
    scan->at[scan->len++] = i;
    return true;
}

static bool patch_list_has(struct size_list list, size_t item) {
    EACH (x, list)
        if (*x == item)
            return true;
    return false;
}

// Whether a cell shares a row with one of the changed items.
static bool patch_meets_dirty(struct item_cell c, struct item_cell_list cells, struct size_list dirty) {
    EACH (d, dirty) {
        struct item_cell other = cells.at[*d];
        if (c.row_start < other.row_end && other.row_start < c.row_end)
            return true;
    }
    return false;
}

// Whether a row is a flex factor below one, or a size that reads the basis.
static bool patch_leaves_space(const struct grid_track_size *row, const struct calc_table *calc) {
    const struct grid_track_size *largest = row;
    if (row->kind == GRID_TRACK_SIZE_MIN_MAX)
        largest = &row->min_max->second;
    return (largest->kind == GRID_TRACK_SIZE_FR && largest->fr < 1.f) || tracks_track_reads_basis(row, calc);
}

static bool patch_any_row_leaves_space(const struct style_box_style *s, const struct calc_table *calc) {
    EACH (row, s->grid.rows)
        if (patch_leaves_space(row, calc))
            return true;
    EACH (row, s->grid_container.auto_tracks.at[1])
        if (patch_leaves_space(row, calc))
            return true;
    return false;
}

// The budget that a patch needs: the columns and changed items, times four, plus sixteen.
// Every step saturates, as the Rust does.
static uint32_t patch_min_budget(size_t ncols, size_t dirty_len) {
    uint32_t cols = (uint32_t)ncols, dirty = (uint32_t)dirty_len;
    uint32_t sum = cols > UINT32_MAX - dirty ? UINT32_MAX : cols + dirty;
    uint32_t product = sum > UINT32_MAX / 4 ? UINT32_MAX : sum * 4;
    return product > UINT32_MAX - 16 ? UINT32_MAX : product + 16;
}

struct row_tracks {
    const struct box_geometry *geom;
    const struct style_box_style *s;
    const struct calc_table *calc;
};

static struct tracks_track_option patch_row_track_for(void *context, size_t row) {
    const struct row_tracks *rows = context;
    return box_geometry_simple_row(rows->geom, rows->s, row, rows->calc);
}

// patch.rs:339-618
struct fragment_id_option patch_try_patch_prev_grid(const struct question_kind *kind,
                                                    const struct step_context *ctx, struct cold_context *cold,
                                                    struct job_budget *budget) {
    if (kind->kind != QUESTION_KIND_LAYOUT && kind->kind != QUESTION_KIND_MEASURE)
        return (struct fragment_id_option){};
    const struct constraint_space *sp = &kind->layout;
    if (!cold->prev.some)
        return (struct fragment_id_option){};
    struct fragment_id pf = cold->prev.value;
    struct layout_tree *tree = ctx->tree;
    struct node_key node = ctx->node;
    struct node_info info = tree->node_info(tree->self, node);
    const struct style_box_style *s = info.style;
    struct node_key_list kids = info.children;
    if (kids.count < 4 || kids.count > MAX_SIMPLE_ITEMS)
        return (struct fragment_id_option){};
    bool is_dense = s->grid_container.auto_flow.packing == GRID_PACKING_DENSE;
    const struct calc_table *calc = tree->calc_table(tree->self);
    struct box_geometry geom;
    enum unit_diagnostic error;
    if (!box_geometry_new(s, kind, calc, &geom, &error))
        return (struct fragment_id_option){};
    if (!geom.basis.at[0].some)
        return (struct fragment_id_option){};
    struct layout_unit basis_x = geom.basis.at[0].value;
    struct grid_track_size_list columns = support_grid_columns(s);
    size_t ncols = columns.count;
    struct tracks_track col_tracks[MAX_SIMPLE_COLS];
    for (size_t i = 0; i < MAX_SIMPLE_COLS; i++)
        col_tracks[i] = tracks_track_collapsed();
    struct tracks_track_list col_list = {col_tracks, MAX_SIMPLE_COLS, MAX_SIMPLE_COLS};
    struct bool_bool_pair_option init =
        support_init_simple_cols(columns, (struct layout_unit_option){true, basis_x}, calc, &col_list);
    if (!init.some)
        return (struct fragment_id_option){};
    bool any_auto_min_col = init.value.first;
    bool any_auto_col = init.value.second;
    if (is_dense && any_auto_col)
        return (struct fragment_id_option){};
    // A width that follows a height sizes the columns again once the rows are known. The rows then
    // share what is left of the height that they had before (CSS Grid 2 §12.1), and an edit of one
    // changes them all.
    bool columns_read_rows = (any_auto_min_col || any_auto_col) && info.hints.intrinsic_depends_on_block != 0;
    // In an automatic height, a row that is a percentage of it counts as `auto`, and flex factors
    // that add up to less than 1 take a part (CSS Grid 2 §7.2.1, §12.7.1). The `auto` rows then
    // stretch into the space that is left, and an edit of one changes them all.
    if (!geom.basis.at[1].some && (columns_read_rows || patch_any_row_leaves_space(s, calc)))
        return (struct fragment_id_option){};
    struct layout_unit_x2_option gaps = box_geometry_simple_gaps(&geom, s, calc);
    if (!gaps.some)
        return (struct fragment_id_option){};
    struct layout_unit col_gap = gaps.value.at[0];
    struct layout_unit row_gap = gaps.value.at[1];

    struct constraint_space norm = constraint_space_normalize_for(sp, info.deps, info.hints);
    const struct fragment *f = fragment_arena_get(ctx->arena, pf);
    bool prev_ok = node_key_equal(f->node, node) && epoch_compare(info.style_epoch, f->key.second) <= 0
                   && child_list_len(&f->children) == kids.count
                   && out_of_flows_deref(&f->out_of_flow).count == 0
                   && layout_sides_equal(f->padding, geom.padding) && layout_sides_equal(f->border, s->border)
                   && estimate_revision_option_equal(f->provisional, ctx->provisional) && !f->scroll
                   && f->proof != HEIGHT_PROOF_UNPROVED
                   && layout_rect_equal(f->overflow, cold_child_border_box(f->size));
    if (!prev_ok)
        return (struct fragment_id_option){};
    struct constraint_space pf_sp = fragment_arena_space(ctx->arena, f->key.first);
    struct layout_size old_size = f->size;
    struct baselines old_bl = f->baselines;
    enum height_proof old_proof = f->proof;

    bool relaxed_block_fixed = false;
    struct layout_unit_option required_fixed_h = {};
    if (!constraint_space_equal(&pf_sp, &norm)) {
        // A flex column parent stores its Pass-2 grid fragment with
        // `fixed[1] = Some((natural_h, Definite(true)))`, then probes Pass 1 with
        // `fixed[1] = None` (or Pass 2 with the updated natural height).
        bool auto_block =
            length_value_is_auto(s->size.at[1]) && length_value_is_auto(s->min_size.at[1])
            && length_value_is_auto(s->max_size.at[1]) && !length_value_reads_basis(s->gap.at[1], calc)
            && s->grid.rows.count == 0 && s->grid_container.auto_tracks.at[1].count == 0
            && (geom.align.at[1] == CONTENT_ALIGN_START || geom.align.at[1] == CONTENT_ALIGN_STRETCH);
        struct layout_unit_definite_pair_option fixed_h = pf_sp.fixed.at[1];
        bool fixed_matches = fixed_h.some && layout_unit_equal(fixed_h.value.first, old_size.height)
                             && fixed_h.value.second.value;
        if (!auto_block || !fixed_matches)
            return (struct fragment_id_option){};
        struct constraint_space pf_cmp = pf_sp;
        pf_cmp.fixed.at[1] = norm.fixed.at[1];
        pf_cmp.available.at[1] = norm.available.at[1];
        pf_cmp.percent_basis.at[1] = norm.percent_basis.at[1];
        if (!constraint_space_equal(&pf_cmp, &norm))
            return (struct fragment_id_option){};
        if (norm.fixed.at[1].some) {
            if (!norm.fixed.at[1].value.second.value)
                return (struct fragment_id_option){};
            required_fixed_h = (struct layout_unit_option){true, norm.fixed.at[1].value.first};
        }
        relaxed_block_fixed = true;
    }
    struct child_list list = child_list_clone(&fragment_arena_get(ctx->arena, pf)->children);

    struct dirty_scan scan = {};
    if (!cold_context_each_changed_child(cold, ctx, pf, kids, patch_note_dirty, &scan))
        return (struct fragment_id_option){};
    size_t dirty_len = scan.len;
    if (dirty_len == 0)
        return (struct fragment_id_option){};
    struct size_list dirty = {scan.at, (uint32_t)dirty_len, (uint32_t)dirty_len};
    bool rec_obs = cold_context_recording_obs(cold);
    struct u64_option prev_serial = {};
    if (rec_obs) {
        prev_serial = cold_context_prev_serial(cold, node);
        if (!prev_serial.some)
            return (struct fragment_id_option){};
    }

    if (budget->remaining < patch_min_budget(ncols, dirty_len))
        return (struct fragment_id_option){};

    struct item_cell_list cells_buf = {};
    for (size_t i = 0; i < kids.count; i++)
        PUSH(&cells_buf, {});
    struct size_size_option_x32_pair_option placed =
        patch_place_items_into(tree, s, kids, ncols, is_dense, dirty, &cells_buf);
    if (!placed.some)
        return (struct fragment_id_option){};
    size_t last_item = placed.value.first;
    struct size_option_x32 clean_col_sample = placed.value.second;
    size_t max_row = (size_t)cells_buf.at[last_item].row_end - 1;
    struct tracks_track_list cols = SUBLIST(col_list, 0, ncols);
    if (!patch_verify_columns(ctx, s, &geom, kids, &list, cells_buf, dirty, &cols, &clean_col_sample,
                              (struct layout_unit_layout_unit_pair){col_gap, old_size.width},
                              (struct bool_bool_pair){any_auto_col, any_auto_min_col}, sp->env, cold, budget))
        return (struct fragment_id_option){};

    // A changed item can leave the baseline it shared with others in its rows.
    for (size_t k = 0; k < kids.count; k++) {
        if (!patch_meets_dirty(cells_buf.at[k], cells_buf, dirty) || patch_list_has(dirty, k))
            continue;
        struct style_align_self_bool_pair align =
            geometry_item_alignment(s, tree->style(tree->self, kids.at[k]), 1);
        if (align.first == STYLE_ALIGN_SELF_BASELINE || align.first == STYLE_ALIGN_SELF_LAST_BASELINE)
            return (struct fragment_id_option){};
    }

    struct item_solvers solvers = item_solvers_new(cold, s, any_auto_min_col || any_auto_col);
    struct bool_bool_pair dirty_flags[MAX_DIRTY] = {};
    for (size_t k = 0; k < dirty_len; k++) {
        size_t di = dirty.at[k];
        struct node_info cinfo = tree->node_info(tree->self, kids.at[di]);
        struct bool_bool_pair_style_align_self_bool_pair_x2_pair_option eligible = item_solvers_eligible(
            &solvers, (struct layout_tree_mut_fragment_arena_ref_pair){tree, ctx->arena}, s, calc,
            kids.at[di], &cinfo);
        if (!eligible.some)
            return (struct fragment_id_option){};
        dirty_flags[k] = eligible.value.first;
    }

    struct bool_bool_pair_list dirty_flag_list = {dirty_flags, (uint32_t)dirty_len, (uint32_t)dirty_len};
    struct patch_env env = {
        .ctx = ctx,
        .sp = sp,
        .info = &info,
        .s = s,
        .geom = &geom,
        .cols = cols,
        .calc = calc,
        .pf = pf,
        .solvers = solvers,
        .prev_serial = prev_serial,
        .kids = kids,
        .cells = cells_buf,
        .dirty = dirty,
        .dirty_flags = dirty_flag_list,
        .max_row = max_row,
        .last_item = last_item,
        .row_gap = row_gap,
        .old_size = old_size,
        .old_bl = old_bl,
        .old_proof = old_proof,
        .relaxed_block_fixed = relaxed_block_fixed,
        .required_fixed_h = required_fixed_h,
    };

    if (relaxed_block_fixed) {
        // Prove `pf`'s fixed[1] equaled the grid's natural content height (not clamped).
        int64_t bottom_edge =
            (int64_t)layout_unit_raw(geom.edges.at[1]) - (int64_t)layout_unit_raw(geom.start.at[1]);
        bool natural_verified = false;
        for (size_t j = kids.count; j-- > 0;) {
            if (patch_list_has(dirty, j) || (size_t)cells_buf.at[j].row_end != max_row + 1)
                continue;
            struct placed_child_option jp = child_list_get(&list, j);
            if (!jp.some)
                return (struct fragment_id_option){};
            struct layout_unit_i64_option_pair_option recovered =
                patch_env_recover_cell_row(&env, jp.value, kids.at[j], cells_buf.at[j]);
            if (!recovered.some || !recovered.value.second.some)
                continue;
            struct layout_unit j_rh = recovered.value.first;
            int64_t j_ry = recovered.value.second.value;
            natural_verified = j_ry + (int64_t)layout_unit_raw(j_rh) + bottom_edge
                               == (int64_t)layout_unit_raw(old_size.height);
            break;
        }
        if (!natural_verified)
            return (struct fragment_id_option){};
        struct bool_option fits = patch_rows_fit_content(&env, &list, cold, budget);
        if (!fits.some || !fits.value)
            return (struct fragment_id_option){};
    }

    for (size_t k = 0; k < dirty_len; k++) {
        size_t di = dirty.at[k];
        struct item_cell cell = cells_buf.at[di];
        struct i64_layout_unit_pair area = patch_env_col_area_x(&env, cell);
        int64_t area_x = area.first;
        struct layout_unit col_w = area.second;
        struct placed_child_option old = child_list_get(&list, di);
        if (!old.some)
            return (struct fragment_id_option){};
        struct placed_child old_p = old.value;
        const struct fragment *old_f = fragment_arena_get(ctx->arena, old_p.fragment);
        struct constraint_space old_sp = fragment_arena_space(ctx->arena, old_f->key.first);
        if (old_sp.percent_basis.at[0].some && !layout_unit_equal(old_sp.percent_basis.at[0].value, col_w))
            return (struct fragment_id_option){};
        size_t next_i = di + 1;
        while (next_i < kids.count && patch_list_has(dirty, next_i))
            next_i++;
        if (next_i < kids.count) {
            struct i64_layout_unit_pair next_area = patch_env_col_area_x(&env, cells_buf.at[next_i]);
            int64_t n_ax = next_area.first;
            struct layout_unit n_cw = next_area.second;
            struct placed_child_option next_child = child_list_get(&list, next_i);
            if (!next_child.some)
                return (struct fragment_id_option){};
            struct placed_child np = next_child.value;
            const struct fragment *next_f = fragment_arena_get(ctx->arena, np.fragment);
            struct layout_size n_sz = next_f->size;
            struct constraint_space n_sp = fragment_arena_space(ctx->arena, next_f->key.first);
            struct layout_unit_option extent = patch_env_recover_extent(tree, s, calc, kids.at[next_i], &n_sp,
                                                                        0, (struct layout_unit_option){});
            if (!extent.some || !layout_unit_equal(extent.value, n_cw))
                return (struct fragment_id_option){};
            struct layout_unit_option recovered_h =
                patch_env_recover_row_h(&env, kids.at[next_i], &n_sp, n_cw);
            struct layout_unit n_rh = recovered_h.some ? recovered_h.value : n_sz.height;
            struct node_info ninfo = tree->node_info(tree->self, kids.at[next_i]);
            struct layout_point_option exp_off =
                patch_env_expected_offset(&env, ninfo.style, ninfo.children.count == 0 && ninfo.has_leaf,
                                          (struct i64_layout_unit_pair_x2){{{n_ax, n_cw}, {0, n_rh}}}, n_sz);
            if (!exp_off.some)
                return (struct fragment_id_option){};
            if (!layout_unit_equal(exp_off.value.x, np.offset.x))
                return (struct fragment_id_option){};
        }
        const struct style_box_style *cs = tree->style(tree->self, kids.at[di]);
        if (cs->position == STYLE_POSITION_STATIC) {
            struct layout_unit_option col_base = {true, col_w};
            struct layout_unit_option_x4 bases = {{col_base, col_base, col_base, col_base}};
            struct layout_unit_option_x4 margins;
            enum unit_diagnostic margin_error;
            if (!resolve_lengths_4(cs->margin, bases, calc, &margins, &margin_error))
                return (struct fragment_id_option){};
            struct layout_unit ml = margins.at[3].some ? margins.at[3].value : (struct layout_unit){};
            int64_t offset_x = (int64_t)layout_unit_raw(old_p.offset.x);
            if (layout_unit_compare(ml, LAYOUT_UNIT_ZERO) >= 0
                && (offset_x < area_x || offset_x > area_x + (int64_t)layout_unit_raw(col_w)))
                return (struct fragment_id_option){};
        }
    }

    size_t first = dirty.at[0];
    bool sparse_row = !is_dense && cells_buf.at[first].row_end == cells_buf.at[first].row_start + 1;
    for (size_t k = 0; sparse_row && k < dirty_len; k++)
        sparse_row = cells_buf.at[dirty.at[k]].row_start == cells_buf.at[first].row_start;
    if (sparse_row) {
        size_t target_row = cells_buf.at[first].row_start;
        struct tracks_track_option track = box_geometry_simple_row(&geom, s, target_row, calc);
        if (!track.some)
            return (struct fragment_id_option){};
        return patch_single_sparse_row(&env, target_row, track.value, list, cold, budget);
    }

    struct row_tracks rows = {&geom, s, calc};
    return patch_in_place_multi(&env, patch_row_track_for, &rows, list, cold, budget);
}

// patch.rs:622-631
// Whether the rows keep their heights when changed content is exactly as tall as its row was.
// They do not if they shared free space, as the row now takes that height before it is shared.
struct bool_option patch_rows_keep_heights(const struct patch_env *env, const struct child_list *list,
                                           struct cold_context *cold, struct job_budget *budget) {
    bool fits = env->relaxed_block_fixed
                || (!env->geom->basis.at[1].some
                    && layout_unit_equal(env->geom->limits.at[1].at[0], LAYOUT_UNIT_ZERO));
    if (fits)
        return (struct bool_option){true, true};
    return patch_rows_fit_content(env, list, cold, budget);
}

// patch.rs:635-653
// Whether an automatic row is as tall as the content of an unchanged item. Such rows stretch by
// one amount, so then none did. The last few items are tried.
static struct bool_option patch_rows_fit_content(const struct patch_env *env, const struct child_list *list,
                                                 struct cold_context *cold, struct job_budget *budget) {
    if (env->geom->align.at[1] != CONTENT_ALIGN_STRETCH)
        return (struct bool_option){true, true};
    size_t tried = 0;
    for (size_t j = env->kids.count; j-- > 0 && tried < 4;) {
        size_t row = env->cells.at[j].row_start;
        if (patch_list_has(env->dirty, j) || (size_t)env->cells.at[j].row_end != row + 1)
            continue;
        struct tracks_track_option track = box_geometry_simple_row(env->geom, env->s, row, env->calc);
        if (!track.some || track.value.max.kind != TRACKS_BREADTH_AUTO)
            continue;
        tried++;
        struct bool_option fills = patch_fills_row(env, list, j, cold, budget);
        if (fills.some && fills.value)
            return (struct bool_option){true, true};
    }
    return (struct bool_option){true, false};
}

// patch.rs:656-675
struct bool_option patch_fills_row(const struct patch_env *env, const struct child_list *list, size_t j,
                                   struct cold_context *cold, struct job_budget *budget) {
    const struct fragment_arena *arena = env->ctx->arena;
    struct node_key ch = env->kids.at[j];
    struct placed_child_option placed = child_list_get(list, j);
    if (!placed.some)
        return (struct bool_option){};
    struct fragment_id fragment = placed.value.fragment;
    const struct fragment *f = fragment_arena_get(arena, fragment);
    struct constraint_space sp = fragment_arena_space(arena, f->key.first);
    struct layout_unit_option row =
        patch_env_recover_row_h(env, ch, &sp, patch_env_col_area_x(env, env->cells.at[j]).second);
    if (!row.some)
        return (struct bool_option){};
    struct node_info info = env->ctx->tree->node_info(env->ctx->tree->self, ch);
    struct bool_bool_pair_option flags = patch_env_item_eligible(env, ch, &info);
    if (!flags.some)
        return (struct bool_option){};
    struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_option measured =
        patch_env_measure_natural_height(env, j, &info, flags.value, fragment, cold, budget);
    if (!measured.some)
        return (struct bool_option){};
    struct layout_unit content = measured.value.first;
    struct fragment_id_layout_unit_definite_pair_option_u64_triple_option prebuilt = measured.value.second;
    if (prebuilt.some)
        fragment_arena_release(arena, prebuilt.value.first);
    return (struct bool_option){true, layout_unit_compare(content, row.value) >= 0};
}

// patch.rs:683-689
void prebuilts_guard_drop(size_t n, struct prebuilts_guard *self) {
    struct fragment_id_layout_unit_definite_pair_option_u64_triple_option *slots = self->slots;
    for (size_t i = 0; i < n; i++) {
        struct fragment_id_layout_unit_definite_pair_option_u64_triple_option slot = TAKE(&slots[i]);
        if (slot.some)
            fragment_arena_release(self->arena, slot.value.first);
    }
}
