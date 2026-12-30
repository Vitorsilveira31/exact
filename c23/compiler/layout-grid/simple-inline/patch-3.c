// layout/grid/src/simple_inline/patch.rs
#include "../layout-grid.h"

// `*list.get(idx)?`: false when `idx` is past the end.
static bool child_at(const struct child_list *list, size_t idx, struct placed_child *out) {
    struct placed_child_option found = child_list_get(list, idx);
    if (found.some)
        *out = found.value;
    return found.some;
}

// `dirty.contains(&j)`.
static bool dirty_contains(struct size_list dirty, size_t j) {
    for (uint32_t i = 0; i < dirty.count; i++)
        if (dirty.at[i] == j)
            return true;
    return false;
}

// `None` from `patch_single_sparse_row` while its prebuilt slots are still held: the guard drops them.
static struct fragment_id_option sparse_row_abandon(struct prebuilts_guard *prebuilts) {
    prebuilts_guard_drop(MAX_SIMPLE_COLS, prebuilts);
    return (struct fragment_id_option){};
}

// `None` from `patch_in_place_multi` while its prebuilt slot is still held.
static struct fragment_id_option in_place_abandon(struct prebuilts_guard *prebuilt) {
    prebuilts_guard_drop(1, prebuilt);
    return (struct fragment_id_option){};
}

// patch.rs:692-904
struct fragment_id_option patch_single_sparse_row(const struct patch_env *env, size_t target_row,
                                                  struct tracks_track tr, struct child_list list,
                                                  struct cold_context *cold, struct job_budget *budget) {
    const struct fragment_arena *arena = env->ctx->arena;
    struct layout_tree *tree = env->ctx->tree;
    struct node_key_list kids = env->kids;
    struct item_cell_list cells = env->cells;
    struct size_list dirty = env->dirty;
    bool row_auto = tr.min.kind == TRACKS_BREADTH_AUTO || tr.max.kind == TRACKS_BREADTH_AUTO;
    size_t row_lo = dirty.at[0];
    while (row_lo > 0 && (size_t)cells.at[row_lo - 1].row_start == target_row)
        row_lo--;
    size_t row_hi = dirty.at[dirty.count - 1] + 1;
    while (row_hi < kids.count && (size_t)cells.at[row_hi].row_start == target_row)
        row_hi++;
    size_t row_len = row_hi - row_lo;
    if (row_len == 0 || row_len > MAX_SIMPLE_COLS)
        return (struct fragment_id_option){};
    struct layout_unit_option old_row_h_opt = {};
    struct i64_option row_y_opt = {};
    for (size_t j = row_lo; j < row_hi; j++) {
        if (dirty_contains(dirty, j))
            continue;
        struct placed_child jp;
        if (!child_at(&list, j, &jp))
            return (struct fragment_id_option){};
        struct layout_unit_i64_option_pair_option recovered =
            patch_env_recover_cell_row(env, jp, kids.at[j], cells.at[j]);
        if (!recovered.some)
            continue;
        struct layout_unit j_rh = recovered.value.first;
        struct i64_option ry = recovered.value.second;
        if (old_row_h_opt.some && !layout_unit_equal(old_row_h_opt.value, j_rh))
            return (struct fragment_id_option){};
        old_row_h_opt = (struct layout_unit_option){true, j_rh};
        if (!ry.some)
            return (struct fragment_id_option){};
        if (row_y_opt.some && row_y_opt.value != ry.value)
            return (struct fragment_id_option){};
        row_y_opt = (struct i64_option){true, ry.value};
    }
    bool packed = patch_env_rows_are_packed(env);
    if (!row_y_opt.some && packed) {
        if (target_row == 0) {
            row_y_opt = (struct i64_option){true, (int64_t)layout_unit_raw(env->geom->start.at[1])};
        } else if (row_lo > 0 && (size_t)cells.at[row_lo - 1].row_start + 1 == target_row) {
            size_t pi = row_lo - 1;
            struct placed_child pp;
            if (!child_at(&list, pi, &pp))
                return (struct fragment_id_option){};
            struct layout_unit_i64_option_pair_option prev =
                patch_env_recover_cell_row(env, pp, kids.at[pi], cells.at[pi]);
            if (!prev.some || !prev.value.second.some)
                return (struct fragment_id_option){};
            row_y_opt =
                (struct i64_option){true, prev.value.second.value + (int64_t)layout_unit_raw(prev.value.first)
                                              + (int64_t)layout_unit_raw(env->row_gap)};
        }
    }
    if (!row_y_opt.some)
        return (struct fragment_id_option){};
    int64_t row_y = row_y_opt.value;
    if (!old_row_h_opt.some) {
        if (packed && row_hi < kids.count && (size_t)cells.at[row_hi].row_start == target_row + 1) {
            size_t ni = row_hi;
            struct placed_child np;
            if (!child_at(&list, ni, &np))
                return (struct fragment_id_option){};
            struct layout_unit_i64_option_pair_option next =
                patch_env_recover_cell_row(env, np, kids.at[ni], cells.at[ni]);
            if (next.some && next.value.second.some) {
                int64_t h = next.value.second.value - row_y - (int64_t)layout_unit_raw(env->row_gap);
                if (h >= 0)
                    old_row_h_opt = (struct layout_unit_option){true, tracks_unit(h)};
            }
        } else if (target_row == env->max_row && target_row + 1 >= env->s->grid.rows.count
                   && (env->relaxed_block_fixed
                       || (!env->geom->basis.at[1].some
                           && layout_unit_equal(env->geom->limits.at[1].at[0], LAYOUT_UNIT_ZERO)
                           && layout_unit_equal(env->geom->limits.at[1].at[1], LAYOUT_UNIT_MAX)))) {
            int64_t bottom_edge = (int64_t)layout_unit_raw(env->geom->edges.at[1])
                                  - (int64_t)layout_unit_raw(env->geom->start.at[1]);
            int64_t h = (int64_t)layout_unit_raw(env->old_size.height) - bottom_edge - row_y;
            if (h >= 0)
                old_row_h_opt = (struct layout_unit_option){true, tracks_unit(h)};
        }
    }
    if (!old_row_h_opt.some)
        return (struct fragment_id_option){};
    struct layout_unit old_row_h = old_row_h_opt.value;

    struct fragment_id_layout_unit_definite_pair_option_u64_triple_option slots[MAX_SIMPLE_COLS] = {};
    struct prebuilts_guard prebuilts = {arena, slots};

    struct layout_unit max_dirty_contrib = LAYOUT_UNIT_ZERO;
    for (size_t k = 0; k < dirty.count; k++) {
        size_t di = dirty.at[k];
        if (!row_auto)
            continue;
        struct node_info cinfo = tree->node_info(tree->self, kids.at[di]);
        struct placed_child dp;
        if (!child_at(&list, di, &dp))
            return sparse_row_abandon(&prebuilts);
        struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_option
            measured = patch_env_measure_natural_height(env, di, &cinfo, env->dirty_flags.at[k], dp.fragment,
                                                        cold, budget);
        if (!measured.some)
            return sparse_row_abandon(&prebuilts);
        slots[di - row_lo] = measured.value.second;
        max_dirty_contrib = MAX_OF(layout_unit_compare, max_dirty_contrib, measured.value.first);
    }

    struct layout_unit new_row_h = old_row_h;
    if (row_auto && layout_unit_compare(max_dirty_contrib, old_row_h) >= 0) {
        new_row_h = MAX_OF(layout_unit_compare, tr.base, max_dirty_contrib);
    } else if (row_auto) {
        struct layout_unit row_max = MAX_OF(layout_unit_compare, tr.base, max_dirty_contrib);
        for (size_t j = row_lo; j < row_hi; j++) {
            if (dirty_contains(dirty, j))
                continue;
            struct node_info cinfo = tree->node_info(tree->self, kids.at[j]);
            struct bool_bool_pair_option flags = patch_env_item_eligible(env, kids.at[j], &cinfo);
            if (!flags.some)
                return sparse_row_abandon(&prebuilts);
            struct placed_child jp;
            if (!child_at(&list, j, &jp))
                return sparse_row_abandon(&prebuilts);
            struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_option
                measured =
                    patch_env_measure_natural_height(env, j, &cinfo, flags.value, jp.fragment, cold, budget);
            if (!measured.some)
                return sparse_row_abandon(&prebuilts);
            slots[j - row_lo] = measured.value.second;
            row_max = MAX_OF(layout_unit_compare, row_max, measured.value.first);
        }
        new_row_h = row_max;
    }

    int64_t dy_raw = (int64_t)layout_unit_raw(new_row_h) - (int64_t)layout_unit_raw(old_row_h);
    struct layout_unit dy = layout_unit_from_raw((int32_t)dy_raw);
    bool moved = !layout_unit_equal(dy, LAYOUT_UNIT_ZERO);
    if (row_auto && !moved) {
        struct bool_option keep = patch_rows_keep_heights(env, &list, cold, budget);
        if (!keep.some || !keep.value)
            return sparse_row_abandon(&prebuilts);
    }
    if (moved && !env->relaxed_block_fixed
        && (env->geom->basis.at[1].some || !layout_unit_equal(env->geom->limits.at[1].at[0], LAYOUT_UNIT_ZERO)
            || !layout_unit_equal(env->geom->limits.at[1].at[1], LAYOUT_UNIT_MAX)
            || (env->geom->align.at[1] != CONTENT_ALIGN_START
                && env->geom->align.at[1] != CONTENT_ALIGN_STRETCH)))
        return sparse_row_abandon(&prebuilts);
    int64_t new_h_raw = (int64_t)layout_unit_raw(env->old_size.height) + dy_raw;
    if (new_h_raw < 0 || new_h_raw >= (int64_t)layout_unit_raw(LAYOUT_UNIT_MAX))
        return sparse_row_abandon(&prebuilts);
    struct layout_size new_size = {env->old_size.width, layout_unit_from_raw((int32_t)new_h_raw)};
    if (env->required_fixed_h.some && !layout_unit_equal(env->required_fixed_h.value, new_size.height))
        return sparse_row_abandon(&prebuilts);

    uint32_t touched = 0;
    struct baselines baselines = env->old_bl;
    size_t count = moved ? row_len : dirty.count;
    for (size_t step = 0; step < count; step++) {
        size_t j = moved ? row_lo + step : dirty.at[step];
        struct node_info cinfo = tree->node_info(tree->self, kids.at[j]);
        struct bool_bool_pair_option flags = patch_env_item_eligible(env, kids.at[j], &cinfo);
        if (!flags.some)
            return sparse_row_abandon(&prebuilts);
        struct placed_child old_p;
        if (!child_at(&list, j, &old_p))
            return sparse_row_abandon(&prebuilts);
        struct patched_item_option item = patch_env_finalize_item(
            env, j, &cinfo, flags.value, (struct i64_layout_unit_pair){row_y, new_row_h}, old_p.fragment,
            &slots[j - row_lo], &baselines, cold, budget);
        if (!item.some)
            return sparse_row_abandon(&prebuilts);
        if (!cold_child_rect_fits_in_box(item.value.child.overflow, item.value.offset, new_size)) {
            fragment_arena_release(arena, item.value.id);
            return sparse_row_abandon(&prebuilts);
        }
        patch_env_commit_child(env, &list, j, row_auto, item.value, cold);
        touched++;
    }
    prebuilts_guard_drop(MAX_SIMPLE_COLS, &prebuilts);

    if (moved) {
        child_list_shift_y_from(&list, arena, row_hi, dy);
        if (target_row < env->max_row && baselines.last.some)
            baselines.last.value = layout_unit_add_add(baselines.last.value, dy);
    }
    if (layout_unit_compare(dy, LAYOUT_UNIT_ZERO) < 0
        && !fragment_arena_holds_overflow(arena, tree, &list, new_size.height))
        return (struct fragment_id_option){};
    return (struct fragment_id_option){
        true, patch_env_finish_fragment(env, new_size, list, baselines, moved, touched, cold, budget)};
}

// patch.rs:906-1029
struct fragment_id_option patch_in_place_multi(
    const struct patch_env *env, struct tracks_track_option (*row_track_for)(void *context, size_t),
    void *context, struct child_list list, struct cold_context *cold, struct job_budget *budget) {
    if (env->required_fixed_h.some && !layout_unit_equal(env->required_fixed_h.value, env->old_size.height))
        return (struct fragment_id_option){};
    const struct fragment_arena *arena = env->ctx->arena;
    struct layout_tree *tree = env->ctx->tree;
    struct node_key_list kids = env->kids;
    struct item_cell_list cells = env->cells;
    struct size_list dirty = env->dirty;
    uint32_t touched = 0;
    struct baselines baselines = env->old_bl;
    for (size_t k = 0; k < dirty.count; k++) {
        size_t di = dirty.at[k];
        struct item_cell cell = cells.at[di];
        struct node_key ch = kids.at[di];
        struct node_info cinfo = tree->node_info(tree->self, ch);
        struct layout_unit cw = patch_env_col_area_x(env, cell).second;
        struct placed_child old_p;
        if (!child_at(&list, di, &old_p))
            return (struct fragment_id_option){};
        const struct fragment *old_frag = fragment_arena_borrow(arena, old_p.fragment);
        struct space_id_epoch_pair old_key = old_frag->key;
        struct layout_size old_sz = old_frag->size;
        struct baselines old_bl_c = old_frag->baselines;
        // The old space gives the row's height less the margins, which an edit may have changed.
        struct constraint_space old_sp = fragment_arena_space(arena, old_key.first);
        bool same_style = epoch_compare(cinfo.style_epoch, old_key.second) <= 0;
        struct layout_unit_option old_row_h_opt = old_sp.percent_basis.at[1];
        if (!old_row_h_opt.some) {
            old_row_h_opt = patch_env_recover_row_h(env, ch, &old_sp, cw);
            if (!same_style)
                old_row_h_opt = (struct layout_unit_option){};
        }
        struct i64_option area_y_opt = {};
        for (size_t j = 0; j < cells.count; j++) {
            struct item_cell cj = cells.at[j];
            if (j == di || dirty_contains(dirty, j) || cj.row_start != cell.row_start)
                continue;
            struct placed_child jp;
            if (!child_at(&list, j, &jp))
                return (struct fragment_id_option){};
            struct layout_unit_i64_option_pair_option recovered =
                patch_env_recover_cell_row(env, jp, kids.at[j], cj);
            if (!recovered.some)
                continue;
            if (!old_row_h_opt.some && cj.row_end == cell.row_end)
                old_row_h_opt = (struct layout_unit_option){true, recovered.value.first};
            if (!area_y_opt.some)
                area_y_opt = recovered.value.second;
            if (area_y_opt.some && old_row_h_opt.some)
                break;
        }
        if (!area_y_opt.some && cell.row_start == 0 && patch_env_rows_are_packed(env))
            area_y_opt = (struct i64_option){true, (int64_t)layout_unit_raw(env->geom->start.at[1])};
        if (!old_row_h_opt.some)
            return (struct fragment_id_option){};
        struct layout_unit old_row_h = old_row_h_opt.value;
        if (!area_y_opt.some)
            return (struct fragment_id_option){};
        int64_t area_y = area_y_opt.value;

        bool any_row_auto = false;
        size_t r0 = cell.row_start, r1 = cell.row_end;
        for (size_t r = r0; r < r1; r++) {
            struct tracks_track_option track = row_track_for(context, r);
            if (!track.some)
                return (struct fragment_id_option){};
            if (track.value.min.kind == TRACKS_BREADTH_AUTO || track.value.max.kind == TRACKS_BREADTH_AUTO)
                any_row_auto = true;
        }
        struct fragment_id_layout_unit_definite_pair_option_u64_triple_option slot = {};
        struct prebuilts_guard pb = {arena, &slot};
        if (any_row_auto) {
            struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_option
                measured = patch_env_measure_natural_height(env, di, &cinfo, env->dirty_flags.at[k],
                                                            old_p.fragment, cold, budget);
            if (!measured.some)
                return in_place_abandon(&pb);
            slot = measured.value.second;
            struct layout_unit contrib_h = measured.value.first;
            bool too_tall = layout_unit_compare(contrib_h, old_row_h) > 0;
            if (!too_tall && layout_unit_equal(contrib_h, old_row_h)) {
                struct bool_option keep = patch_rows_keep_heights(env, &list, cold, budget);
                if (!keep.some)
                    return in_place_abandon(&pb);
                too_tall = !keep.value;
            }
            if (too_tall)
                return in_place_abandon(&pb);
            if (layout_unit_compare(contrib_h, old_row_h) < 0) {
                for (size_t r = r0; r < r1; r++) {
                    struct tracks_track_option track = row_track_for(context, r);
                    if (!track.some)
                        return in_place_abandon(&pb);
                    if (track.value.min.kind != TRACKS_BREADTH_AUTO
                        && track.value.max.kind != TRACKS_BREADTH_AUTO)
                        continue;
                    bool filled = false;
                    for (size_t j = 0; j < cells.count && !filled; j++) {
                        struct item_cell cj = cells.at[j];
                        if (dirty_contains(dirty, j) || (size_t)cj.row_start != r
                            || (size_t)cj.row_end != r + 1)
                            continue;
                        struct bool_option fills = patch_fills_row(env, &list, j, cold, budget);
                        filled = fills.some && fills.value;
                    }
                    if (!filled)
                        return in_place_abandon(&pb);
                }
            }
        }

        struct patched_item_option finalized = patch_env_finalize_item(
            env, di, &cinfo, env->dirty_flags.at[k], (struct i64_layout_unit_pair){area_y, old_row_h},
            old_p.fragment, &slot, &baselines, cold, budget);
        if (!finalized.some)
            return in_place_abandon(&pb);
        struct patched_item item = finalized.value;
        bool edge = r0 == 0 || r1 > env->max_row;
        bool resized = !layout_unit_equal(item.child.size.height, old_sz.height)
                       || !baselines_equal(item.child.baselines, old_bl_c)
                       || !layout_unit_equal(item.offset.y, old_p.offset.y);
        if (!cold_child_rect_fits_in_box(item.child.overflow, item.offset, env->old_size)
            || (edge && resized)) {
            fragment_arena_release(arena, item.id);
            return in_place_abandon(&pb);
        }
        patch_env_commit_child(env, &list, di, any_row_auto, item, cold);
        touched++;
        prebuilts_guard_drop(1, &pb);
    }

    return (struct fragment_id_option){
        true, patch_env_finish_fragment(env, env->old_size, list, baselines, false, touched, cold, budget)};
}
