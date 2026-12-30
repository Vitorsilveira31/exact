// layout/grid/src/lanes/incremental.rs
#include "../layout-grid.h"

enum : size_t { MAX_FAST_ITEMS = 16384 };
enum : size_t { MAX_APPEND_BATCH = 32 };

static struct size_size_bool_triple incremental_changed_range(const struct lanes_params *p,
                                                              struct fragment_id pf,
                                                              const struct child_list *list,
                                                              const struct step_context *ctx,
                                                              struct cold_context *cold);
static bool incremental_splice_overlays(const struct lanes_params *p, struct fragment_id pf, size_t limit,
                                        struct size_range skip, struct child_list *list,
                                        const struct step_context *ctx, struct cold_context *cold);
static struct fragment_id_option incremental_try_append_grid_lanes(
    const struct lanes_params *p, struct fragment_id pf, const struct lanes_record *rec,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
static void incremental_include_placed(struct lane_state *lanes, struct placed_child placed,
                                       const struct step_context *ctx, const struct style_box_style *item);
static struct fragment_id_option incremental_try_patch_grid_lanes(
    const struct lanes_params *p, struct fragment_id pf, const struct lanes_record *rec,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
static struct fragment_id_option incremental_solve_cold_grid_lanes(const struct lanes_params *p,
                                                                   const struct step_context *ctx,
                                                                   struct cold_context *cold,
                                                                   struct job_budget *budget);

static uint32_t saturate_u32(uint64_t v) {
    return v > UINT32_MAX ? UINT32_MAX : (uint32_t)v;
}

// tracks.iter().all(|t| t.base == tracks[0].base && t.min == tracks[0].min)
static bool lanes_tracks_equal(struct tracks_track_list tracks) {
    for (uint32_t i = 0; i < tracks.count; i++)
        if (!layout_unit_equal(tracks.at[i].base, tracks.at[0].base)
            || !tracks_breadth_equal(tracks.at[i].min, tracks.at[0].min))
            return false;
    return true;
}

// tracks.iter().any(|t| t.min == Breadth::Auto)
static bool lanes_has_auto_minimum(struct tracks_track_list tracks) {
    for (uint32_t i = 0; i < tracks.count; i++)
        if (tracks.at[i].min.kind == TRACKS_BREADTH_AUTO)
            return true;
    return false;
}

static bool lanes_has_intrinsic_row_bounds(const struct style_box_style *s,
                                           const struct question_kind *kind) {
    struct bool_x2 bounds = geometry_intrinsic_row_bounds(s, kind);
    return bounds.at[0] || bounds.at[1];
}

static struct frame_answer_layout_refusal_result_option layout_answer(struct fragment_id id) {
    return (struct frame_answer_layout_refusal_result_option){
        .some = true,
        .value = {.ok = true, .value = {.kind = FRAME_ANSWER_LAYOUT, .layout = id}},
    };
}

// incremental.rs:462-480
// The range that holds each changed child of `list`, empty and past its end if none did, and
// whether every child in the range counts as changed.
static struct size_size_bool_triple incremental_changed_range(const struct lanes_params *p,
                                                              struct fragment_id pf,
                                                              const struct child_list *list,
                                                              const struct step_context *ctx,
                                                              struct cold_context *cold) {
    struct size_size_pair_option bookmark = cold_context_bookmark_dirty(cold, p->node, pf);
    if (bookmark.some)
        return (struct size_size_bool_triple){bookmark.value.first, bookmark.value.second, true};
    struct epoch laid_out = fragment_arena_borrow(ctx->arena, pf)->key.second;
    struct size_size_bool_triple range = {SIZE_MAX, 0, false};
    struct placed_child_list placed = child_list_iter(list);
    for (size_t i = 0; i < p->info->children.count && i < placed.count; i++) {
        if (!cold_context_stands(cold, ctx, p->info->children.at[i], placed.at[i].fragment, laid_out)) {
            range.first = range.first < i ? range.first : i;
            range.second = i + 1;
        }
    }
    return range;
}

// incremental.rs:484-526
// Splice any short-circuited overlay fragments in `0..limit` whose indices are outside `skip`.
// Returns `false` if any overlay does not match expected geometry.
static bool incremental_splice_overlays(const struct lanes_params *p, struct fragment_id pf, size_t limit,
                                        struct size_range skip, struct child_list *list,
                                        const struct step_context *ctx, struct cold_context *cold) {
    struct size_set_option overlays = cold_context_bookmark_overlays(cold, p->node, pf);
    if (!overlays.some)
        return true;
    EACH (idx, overlays.value) {
        size_t at = *idx;
        if (at >= limit || (skip.start <= at && at < skip.end))
            continue;
        struct placed_child_option old = child_list_get(list, at);
        if (!old.some)
            return false;
        struct fragment_id_option patched = cold_context_patched_fragment(cold, p->info->children.at[at]);
        if (!patched.some)
            return false;
        struct fragment_id new_fid = patched.value;
        if (!fragment_id_equal(new_fid, old.value.fragment)) {
            struct layout_size old_size = fragment_arena_borrow(ctx->arena, old.value.fragment)->size;
            struct layout_size new_size = fragment_arena_borrow(ctx->arena, new_fid)->size;
            if (!layout_size_equal(old_size, new_size))
                return false;
            child_list_replace(list, ctx->arena, at,
                               (struct placed_child){.offset = old.value.offset, .fragment = new_fid});
        }
    }
    return true;
}

// incremental.rs:530-553
// Fast Path A: O(1) tail append (`N -> N + delta`, `delta <= 32`) using the persistent
// chunk-shared lists of the previous fragment and its record.
static struct fragment_id_option incremental_try_append_grid_lanes(
    const struct lanes_params *p, struct fragment_id pf, const struct lanes_record *rec,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget) {
    size_t prev_len = lane_item_list_len(&rec->items);
    if (prev_len == 0 || p->info->children.count - prev_len > MAX_APPEND_BATCH)
        return (struct fragment_id_option){};
    struct lanes_run_option resumed = lanes_run_resume(p, pf, rec, ctx, cold);
    if (!resumed.some)
        return (struct fragment_id_option){};
    struct lanes_run run = resumed.value;
    if (incremental_changed_range(p, pf, &run.list, ctx, cold).first < prev_len)
        return (struct fragment_id_option){};
    run.list = child_list_prefix(&run.list, ctx->arena, prev_len);
    if (!incremental_splice_overlays(p, pf, prev_len, (struct size_range){0, 0}, &run.list, ctx, cold))
        return (struct fragment_id_option){};
    if (!lanes_run_extend(&run, p, prev_len, ctx, cold, budget))
        return (struct fragment_id_option){};
    return (struct fragment_id_option){true, lanes_run_finish(run, p, ctx, cold)};
}

// incremental.rs:557-568
// Counts the lines of an item that keeps the layout it had. One in another writing mode, which
// the general solver laid out, has none for the container.
static void incremental_include_placed(struct lane_state *lanes, struct placed_child placed,
                                       const struct step_context *ctx, const struct style_box_style *item) {
    if (types_writing_mode_is_vertical(item->writing.mode))
        return;
    struct baselines lines = fragment_arena_borrow(ctx->arena, placed.fragment)->baselines;
    lane_state_include_lines(lanes, lines, layout_unit_raw(placed.offset.y));
}

// incremental.rs:574-715
// Fast Path B: Checkpointed smooth box resize (`N == prev_len`). Jumps in O(1) to checkpoint
// `first_dirty / 32`, re-lays out ONLY dirty items (and any item whose track span width changed
// on unequal tracks), re-packs clean items in pure integer arithmetic with zero child relayout,
// and early-stops on exact lane convergence.
static struct fragment_id_option incremental_try_patch_grid_lanes(
    const struct lanes_params *p, struct fragment_id pf, const struct lanes_record *rec,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget) {
    struct node_key_list kids = p->info->children;
    size_t n = kids.count;
    if (n == 0 || rec->checkpoints.count == 0)
        return (struct fragment_id_option){};
    struct lanes_run_option resumed = lanes_run_resume(p, pf, rec, ctx, cold);
    if (!resumed.some || !resumed.value.contained)
        return (struct fragment_id_option){};
    struct lanes_run run = resumed.value;
    struct size_size_bool_triple changed = incremental_changed_range(p, pf, &run.list, ctx, cold);
    size_t first_dirty = changed.first;
    size_t end_dirty = changed.second;
    bool all_dirty = changed.third;
    struct epoch laid_out = fragment_arena_borrow(ctx->arena, pf)->key.second;
    // Pure overlay-only turn (no item changed outer geometry): splice overlays in O(|overlays|).
    if (first_dirty >= n) {
        if (!incremental_splice_overlays(p, pf, n, (struct size_range){0, 0}, &run.list, ctx, cold))
            return (struct fragment_id_option){};
        job_budget_charge(budget, 2);
        return (struct fragment_id_option){true, lanes_run_finish(run, p, ctx, cold)};
    }

    end_dirty = end_dirty < n ? end_dirty : n;
    size_t dirty_count = end_dirty > first_dirty ? end_dirty - first_dirty : 0;
    uint32_t min_budget = saturate_u32((uint64_t)(uint32_t)dirty_count * 3 + 4);
    if (budget->remaining < min_budget) {
        cold_context_mark_transient_decline(cold);
        return (struct fragment_id_option){};
    }

    struct size_range dirty = {first_dirty, end_dirty};
    if (!incremental_splice_overlays(p, pf, n, dirty, &run.list, ctx, cold))
        return (struct fragment_id_option){};

    // O(1) jump to the checkpoint immediately preceding `first_dirty`.
    size_t cp_idx = first_dirty / LANE_CHECKPOINT_STRIDE;
    size_t last_cp = rec->checkpoints.count - 1;
    cp_idx = cp_idx < last_cp ? cp_idx : last_cp;
    const struct lane_checkpoint *cp = rec->checkpoints.at[cp_idx];
    run.state = lane_state_resume(cp);
    for (size_t j = cp->item_idx; j < first_dirty; j++) {
        struct lane_item_record_option old = lane_item_list_get(&rec->items, j);
        if (!old.some)
            return (struct fragment_id_option){};
        const struct style_box_style *cs = ctx->tree->style(ctx->tree->self, kids.at[j]);
        struct size_option_size_pair_option lanes = lanes_params_lanes(p, cs);
        if (!lanes.some)
            return (struct fragment_id_option){};
        struct lane_place at = {
            .lane = old.value.start_lane,
            .span = lanes.value.second,
            .explicit = lanes.value.first.some,
            .stack_pos = old.value.stack_start,
        };
        int64_t outer_stack = old.value.outer_stack;
        lane_state_place(&run.state, at, outer_stack, p->shape.stack_gap);
        struct placed_child_option placed = child_list_get(&run.list, j);
        if (!placed.some)
            return (struct fragment_id_option){};
        incremental_include_placed(&run.state, placed.value, ctx, cs);
    }

    uint32_t resolved_count = 0;
    struct layout_unit width = layout_unit_add_add(p->grid_inner, p->geom.edges.at[0]);

    for (size_t i = first_dirty; i < n; i++) {
        if (i % LANE_CHECKPOINT_STRIDE == 0) {
            size_t slot = i / LANE_CHECKPOINT_STRIDE;
            if (i >= end_dirty && lane_state_is_at(&run.state, rec->checkpoints.at[slot])) {
                run.state = lane_state_resume(rec->tail);
                break;
            }
            run.checkpoints.at[slot] = lane_state_checkpoint(&run.state, i);
        }

        struct node_key ch = kids.at[i];
        const struct style_box_style *cs = ctx->tree->style(ctx->tree->self, ch);
        struct lane_place_option picked = lanes_params_pick(p, &run.state, cs);
        if (!picked.some)
            return (struct fragment_id_option){};
        struct lane_place at = picked.value;
        struct lane_item_record_option old_rec_opt = lane_item_list_get(&rec->items, i);
        if (!old_rec_opt.some)
            return (struct fragment_id_option){};
        struct lane_item_record old_rec = old_rec_opt.value;
        struct placed_child_option old_placed_opt = child_list_get(&run.list, i);
        if (!old_placed_opt.some)
            return (struct fragment_id_option){};
        struct placed_child old_placed = old_placed_opt.value;
        bool in_dirty = i < end_dirty
                        && (all_dirty || !cold_context_stands(cold, ctx, ch, old_placed.fragment, laid_out));
        size_t old_lane = old_rec.start_lane;
        size_t old_span = old_rec.span;
        bool same_width = at.span == old_span
                          && (p->equal_tracks
                              || layout_unit_equal(lanes_params_area(p, at.lane, at.span).second,
                                                   lanes_params_area(p, old_lane, old_span).second));

        if (!in_dirty && same_width) {
            // Pure integer waterfall re-pack: zero child relayout, even across lane flips.
            int64_t dx = p->tracks.at[at.lane].start - p->tracks.at[old_lane].start;
            int64_t dy = at.stack_pos - old_rec.stack_start;
            if (dx != 0 || dy != 0) {
                struct layout_point new_off = {
                    .x = tracks_unit(layout_unit_raw(old_placed.offset.x) + dx),
                    .y = tracks_unit(layout_unit_raw(old_placed.offset.y) + dy),
                };
                // An item wider than its lane can stay inside the box in one lane only.
                struct layout_unit end = layout_unit_add_add(
                    new_off.x, fragment_arena_borrow(ctx->arena, old_placed.fragment)->size.width);
                if (layout_unit_compare(new_off.x, LAYOUT_UNIT_ZERO) < 0
                    || layout_unit_compare(end, width) > 0)
                    return (struct fragment_id_option){};
                child_list_replace(&run.list, ctx->arena, i,
                                   (struct placed_child){.offset = new_off, .fragment = old_placed.fragment});
            }
            int64_t outer_stack = old_rec.outer_stack;
            lane_state_place(&run.state, at, outer_stack, p->shape.stack_gap);
            struct placed_child_option cur = child_list_get(&run.list, i);
            if (!cur.some)
                return (struct fragment_id_option){};
            incremental_include_placed(&run.state, cur.value, ctx, cs);
            lane_item_list_set(&run.items, i, lane_place_record(at, outer_stack));
        } else {
            if (budget->remaining < 4) {
                cold_context_mark_transient_decline(cold);
                return (struct fragment_id_option){};
            }
            struct solved_child_option solved_opt = incremental_solve_lanes_child(
                p, ch, at, (struct fragment_id_option){true, old_placed.fragment}, ctx, cold, budget);
            if (!solved_opt.some)
                return (struct fragment_id_option){};
            struct solved_child solved = solved_opt.value;
            if (!solved.contained) {
                fragment_arena_release(ctx->arena, solved.id);
                return (struct fragment_id_option){};
            }
            struct node_key_lane_place_pair pair = {ch, at};
            struct placed_child placed = lanes_run_include(&run, p, pair, &solved, ctx, cold);
            lane_state_include_lines(&run.state, solved.child.baselines, solved.top);
            child_list_replace(&run.list, ctx->arena, i, placed);
            fragment_arena_release(ctx->arena, solved.id);
            lane_item_list_set(&run.items, i, lane_place_record(at, solved.outer_stack));
            resolved_count = saturate_u32((uint64_t)resolved_count + 1);
        }
    }

    uint32_t charge = saturate_u32((uint64_t)resolved_count * 3 + 2);
    job_budget_charge(budget, charge);
    return (struct fragment_id_option){true, lanes_run_finish(run, p, ctx, cold)};
}

// incremental.rs:719-743
// Fast Path C: Synchronous cold inline Grid Lanes pass (column or row lanes with definite
// tracks), populating `LanesRecord` + sparse checkpoints + `Bookmark` for future O(1) turns.
static struct fragment_id_option incremental_solve_cold_grid_lanes(const struct lanes_params *p,
                                                                   const struct step_context *ctx,
                                                                   struct cold_context *cold,
                                                                   struct job_budget *budget) {
    // Only column lanes keep a record.
    size_t recorded = p->grid_axis == 0 ? p->info->children.count : 0;
    struct lanes_run run = {
        .list = child_list_with_hint(p->info->children.count),
        .state = lane_state_empty(p->tracks.count),
        .items = lane_item_list_with_capacity(recorded),
        .contained = p->grid_axis == 0 && box_geometry_block_holds_content(&p->geom),
        .proved = true,
        .serial = cold_context_alloc_serial(cold),
    };
    if (!lanes_run_extend(&run, p, 0, ctx, cold, budget))
        return (struct fragment_id_option){};
    return (struct fragment_id_option){true, lanes_run_finish(run, p, ctx, cold)};
}

// incremental.rs:747-840
struct frame_answer_layout_refusal_result_option incremental_try_answer_cold_grid_lanes(
    const struct question_kind *kind, const struct constraint_space *sp, const struct step_context *ctx,
    struct cold_context *cold, struct job_budget *budget) {
    struct layout_tree *tree = ctx->tree;
    struct node_key node = ctx->node;
    struct node_info info = tree->node_info(tree->self, node);
    const struct style_box_style *s = info.style;
    if (!style_display_is_grid_lanes(s->display) || !writing_equal(s->writing, (struct writing){})
        || s->aspect_ratio.some || style_box_style_is_scroll_container(s) || s->block != nullptr
        || style_box_style_uses_intrinsic_keyword(s, 0) || lanes_has_intrinsic_row_bounds(s, kind)
        || info.has_text || info.has_leaf || tree->text_style(tree->self, node)->properties.some
        || info.children.count > MAX_FAST_ITEMS)
        return (struct frame_answer_layout_refusal_result_option){};
    const struct calc_table *calc = tree->calc_table(tree->self);
    struct box_geometry geom;
    enum unit_diagnostic geom_error;
    if (!box_geometry_new(s, kind, calc, &geom, &geom_error))
        return (struct frame_answer_layout_refusal_result_option){};
    size_t grid_axis = lanes_grid_axis_for(s);
    size_t stack_axis = 1 - grid_axis;
    struct repeat_plan repeat = {};
    if (s->grid_container.auto_repeat.at[grid_axis].some) {
        bool done = false;
        for (int i = 0; i < 8; i++) {
            bool stepped;
            struct layout_refusal refusal;
            if (!repeat_plan_step(&repeat, s, grid_axis, &geom, calc, &stepped, &refusal))
                return (struct frame_answer_layout_refusal_result_option){};
            if (stepped) {
                done = true;
                break;
            }
        }
        if (!done)
            return (struct frame_answer_layout_refusal_result_option){};
    }
    struct tracks_track_list_layout_unit_layout_unit_triple_option definite =
        incremental_definite_tracks(s, &geom, grid_axis, &repeat, calc);
    if (!definite.some)
        return (struct frame_answer_layout_refusal_result_option){};
    struct tracks_track_list tracks = definite.value.first;
    struct layout_unit grid_gap = definite.value.second;
    struct layout_unit grid_inner = definite.value.third;
    bool fit = s->grid_container.auto_repeat.at[grid_axis].some
               && s->grid_container.auto_repeat.at[grid_axis].value.fit;
    enum content_align stack_align = geom.align.at[stack_axis];
    bool aligned = geom.basis.at[stack_axis].some && stack_align != CONTENT_ALIGN_START
                   && stack_align != CONTENT_ALIGN_STRETCH && stack_align != CONTENT_ALIGN_BETWEEN;
    if (aligned || (fit && info.children.count < tracks.count))
        return (struct frame_answer_layout_refusal_result_option){};
    struct layout_unit_option basis = geom.basis.at[stack_axis];
    struct layout_unit_i64_pair stacked;
    enum unit_diagnostic stack_error;
    if (!lanes_stacking(s, tree->text_style(tree->self, node), stack_axis, basis, calc, &stacked,
                        &stack_error))
        return (struct frame_answer_layout_refusal_result_option){};
    size_t fixed = grid_axis == 0 ? s->grid.columns.count : s->grid.rows.count;
    struct lanes_params params = {
        .node = node,
        .info = &info,
        .space = sp,
        .geom = geom,
        .grid_axis = grid_axis,
        .explicit = repeat_plan_count(&repeat, fixed),
        .tracks = tracks,
        .equal_tracks = lanes_tracks_equal(tracks),
        .automatic_minimum = lanes_has_auto_minimum(tracks),
        .fit = fit,
        .shape = lanes_shape(&geom, s, grid_axis, (struct layout_unit_x2){{grid_gap, stacked.first}},
                             stacked.second),
        .grid_inner = grid_inner,
        .solvers = item_solvers_new(cold, s, true),
    };

    if (grid_axis == 0 && cold->prev.some) {
        struct fragment_id pf = cold->prev.value;
        const struct lanes_record *rec = fragment_arena_lanes_record(ctx->arena, node);
        if (rec && incremental_record_matches(rec, pf, &params, ctx->arena)) {
            struct size_size_size_size_tuple mark = cold_context_obs_mark(cold);
            size_t have = lane_item_list_len(&rec->items);
            struct fragment_id_option edited;
            if (info.children.count > have)
                edited = incremental_try_append_grid_lanes(&params, pf, rec, ctx, cold, budget);
            else if (info.children.count == have)
                edited = incremental_try_patch_grid_lanes(&params, pf, rec, ctx, cold, budget);
            else
                edited = (struct fragment_id_option){};
            if (edited.some)
                return layout_answer(edited.value);
            cold_context_truncate_obs(cold, mark);
        }
    }

    struct fragment_id_option id = incremental_solve_cold_grid_lanes(&params, ctx, cold, budget);
    if (!id.some)
        return (struct frame_answer_layout_refusal_result_option){};
    return layout_answer(id.value);
}
