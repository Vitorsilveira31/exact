// layout/grid/src/simple_inline.rs
#include "layout-grid.h"

LIST(placed_grid_item_list, struct placed_grid_item);

// What the passes of one cold grid answer share.
struct simple_grid_pass {
    const struct step_context *ctx;
    const struct constraint_space *sp;
    struct node_key node;
    const struct node_info *info;
    const struct style_box_style *s;
    struct layout_tree *tree;
    const struct calc_table *calc;
    const struct box_geometry *geom;
    struct cold_context *cold;
    struct job_budget *budget;
    struct tracks_track_list cols;
    struct tracks_track_list rows;
    struct placed_grid_item_list items;
    size_t ncols, nrows;
    struct size_x2 baseline_items;
    struct layout_unit col_gap, row_gap, inner_x, inner_y;
    struct layout_size total_size;
    struct fragment_id_option prev;
    uint32_t taken;
    struct layout_grid_support_prebuilt_guard *guard;
};

// `SmallBuf::from_elem(Track::collapsed(), n)`.
static struct tracks_track_list simple_grid_collapsed(size_t n) {
    struct tracks_track_list tracks = {};
    for (size_t i = 0; i < n; i++)
        PUSH(&tracks, tracks_track_collapsed());
    return tracks;
}

static struct layout_unit simple_grid_or_zero(struct layout_unit_option value) {
    return value.some ? value.value : LAYOUT_UNIT_ZERO;
}

static struct fragment_id_size_pair_option simple_grid_slot(struct fragment_id_option prev, size_t idx) {
    if (!prev.some)
        return (struct fragment_id_size_pair_option){};
    return (struct fragment_id_size_pair_option){true, {prev.value, idx}};
}

static struct frame_answer_layout_refusal_result_option simple_grid_layout_answer(struct fragment_id id) {
    struct frame_answer answer = {.kind = FRAME_ANSWER_LAYOUT, .layout = id};
    struct frame_answer_layout_refusal_result result = {.ok = true, .value = answer};
    return (struct frame_answer_layout_refusal_result_option){.some = true, .value = result};
}

// A child list that the placement drops: its retained children are released.
static struct frame_answer_layout_refusal_result_option simple_grid_refuse(struct child_list *placed) {
    child_list_drop(placed);
    return (struct frame_answer_layout_refusal_result_option){};
}

// The order of two items by row, then by first column (CSS Grid 2 §10.6).
static int simple_grid_cell_order(const struct placed_grid_item *a, const struct placed_grid_item *b) {
    if (a->row != b->row)
        return a->row < b->row ? -1 : 1;
    if (a->col_start != b->col_start)
        return a->col_start < b->col_start ? -1 : 1;
    return 0;
}

// Items are sorted by `order`; the context is the layout tree.
static int simple_grid_by_order(void *context, const void *a, const void *b) {
    const struct layout_tree *tree = context;
    int32_t x = tree->style(tree->self, ((const struct placed_grid_item *)a)->node)->order;
    int32_t y = tree->style(tree->self, ((const struct placed_grid_item *)b)->node)->order;
    return x < y ? -1 : x > y;
}

static bool simple_grid_gives_height(void *context) {
    return cold_gives_height(context);
}

static size_t simple_grid_child_count(void *context) {
    return ((const struct simple_grid_pass *)context)->items.count;
}

static bool simple_grid_has_intrinsic_rows(const struct style_box_style *s,
                                           const struct question_kind *kind) {
    struct bool_x2 bounds = geometry_intrinsic_row_bounds(s, kind);
    return bounds.at[0] || bounds.at[1];
}

static bool simple_grid_any_held(struct tracks_track_list cols, struct layout_unit held) {
    for (size_t i = 0; i < cols.count; i++)
        if (cols.at[i].max.kind == TRACKS_BREADTH_FLEX && layout_unit_compare(cols.at[i].base, held) <= 0)
            return true;
    return false;
}

// simple_inline.rs:481-494: the closure `ask`, which reads the columns of each item of `items` in
// `cols` for the width `enough`.
static bool simple_grid_ask(struct simple_grid_pass *p, struct tracks_track_list cols,
                            struct placed_grid_item_list items, struct layout_unit enough) {
    EACH (it, items) {
        struct tracks_track_list span = SUBLIST(cols, it->col_start, it->col_end);
        const struct style_box_style *cs = p->tree->style(p->tree->self, it->node);
        struct min_max_sizes_option_option read = support_accumulate_simple_col(
            p->ctx, it->node, cs, p->sp->env, enough, p->cold, p->budget, &span);
        if (!read.some) {
            cold_context_note_misfit(p->cold, p->node);
            return false;
        }
        it->widths = read.value.some
                         ? (struct min_max_sizes_layout_unit_pair_option){true, {read.value.value, enough}}
                         : (struct min_max_sizes_layout_unit_pair_option){};
    }
    return true;
}

// 4. Measure natural heights only where they can affect the row.
// 5. Finalize row heights and positions (matching `AxisSizing`).
static bool simple_grid_measure(struct simple_grid_pass *p) {
    for (size_t idx = 0; idx < p->items.count; idx++) {
        struct placed_grid_item *it = &p->items.at[idx];
        struct tracks_track *row_track = &p->rows.at[it->row];
        if (row_track->min.kind != TRACKS_BREADTH_AUTO && row_track->max.kind != TRACKS_BREADTH_AUTO)
            continue;
        struct node_info cinfo = p->tree->node_info(p->tree->self, it->node);
        const struct style_box_style *cs = cinfo.style;
        bool nat_suffices = row_track->min.kind != TRACKS_BREADTH_AUTO
                            || box_geometry_natural_height_suffices(p->geom, cs, p->calc);
        if (!nat_suffices && !length_value_is_auto(cs->size.at[1]))
            return false;
        size_t c0 = it->col_start, c1 = it->col_end;
        struct i64_layout_unit_pair span = support_col_span_area_x(p->cols, p->geom->start.at[0], c0, c1);
        struct layout_unit col_w = span.second;
        struct item_geometry_option mgeo_opt = support_simple_item_geometry(
            (struct box_geometry_ref_style_box_style_ref_pair){p->geom, p->s},
            (struct style_box_style_ref_bool_pair){cs, it->is_leaf}, it->align,
            (struct i64_layout_unit_pair_x2){.at = {{span.first, col_w}, {0, LAYOUT_UNIT_ZERO}}}, true,
            (struct layout_unit_definite_pair_option_option){}, p->calc);
        if (!mgeo_opt.some)
            return false;
        struct item_geometry mgeo = mgeo_opt.value;
        if (it->has_kids) {
            if (mgeo.fit_inline)
                return false;
            struct layout_unit_definite_pair_option probe_fixed_x = mgeo.space.fixed.at[0];
            struct fragment_id_u64_bool_triple_option laid = cold_context_layout_child(
                p->cold, p->ctx, (struct node_key_node_info_ref_pair){it->node, &cinfo}, mgeo.space,
                simple_grid_slot(p->prev, idx), (struct fragment_id_option){}, p->budget);
            if (!laid.some)
                return false;
            it->obs_serial = laid.value.second;
            it->obs_reused_prev = laid.value.third;
            struct child_summary_option child =
                fragment_arena_read_child(p->ctx->arena, laid.value.first, cs);
            if (!child.some)
                return false;
            layout_grid_support_prebuilt_guard_set(p->guard, idx, laid.value.first);
            it->nat_size = (struct layout_unit_x2){{child.value.size.width, child.value.size.height}};
            it->nat_proof = child.value.proof;
            it->nat =
                (struct item_nat){.kind = ITEM_NAT_CONTAINER,
                                  .container = {child.value.overflow, child.value.baselines, probe_fixed_x}};
        } else {
            bool fitted = mgeo.fit_inline;
            struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option solved =
                support_solve_childless_item(p->tree, it->node, cs, &mgeo, it->is_leaf, p->cold->leaf_memos);
            if (!solved.some)
                return false;
            it->nat_size = (struct layout_unit_x2){{solved.value.first, solved.value.second}};
            it->nat_proof = solved.value.fifth;
            it->nat = (struct item_nat){
                .kind = ITEM_NAT_CHILDLESS,
                .childless = {solved.value.third, solved.value.fourth, mgeo.space.fixed.at[0], fitted}};
        }
        struct layout_unit mb = layout_unit_add_add(simple_grid_or_zero(mgeo.margin.at[1].at[0]),
                                                    simple_grid_or_zero(mgeo.margin.at[1].at[1]));
        struct layout_unit contrib_h = layout_unit_add_add(it->nat_size.at[1], mb);
        if (row_track->min.kind == TRACKS_BREADTH_AUTO) {
            struct layout_unit min_h = contrib_h;
            if (!nat_suffices) {
                enum unit_diagnostic error;
                struct layout_unit_x2 edges;
                if (!resolve_box_edges(cs, (struct layout_unit_option){true, col_w}, p->calc, &edges, &error))
                    return false;
                struct layout_unit_option minimum;
                if (!resolve_minimum(cs->min_size.at[1], (struct layout_unit_option){}, p->calc, &minimum,
                                     &error))
                    return false;
                struct layout_unit min_b =
                    minimum.some ? style_box_style_specified_border_size(cs, minimum.value, 1, edges.at[1])
                                 : edges.at[1];
                min_h = layout_unit_add_add(min_b, mb);
            }
            row_track->base = MAX_OF(layout_unit_compare, row_track->base, min_h);
        }
        struct layout_unit limit_or_base = row_track->limit.some ? row_track->limit.value : row_track->base;
        if (row_track->max.kind == TRACKS_BREADTH_AUTO && layout_unit_compare(contrib_h, limit_or_base) > 0)
            row_track->limit = (struct layout_unit_option){true, contrib_h};
    }

    p->inner_y = sizing_finalize_simple_tracks(&p->rows, p->row_gap, p->geom, 1);
    if (p->rows.count) {
        const struct tracks_track *first = &p->rows.at[0];
        const struct tracks_track *last = &p->rows.at[p->rows.count - 1];
        if (box_geometry_shrinks_rows(p->geom, p->inner_y,
                                      last->start + layout_unit_raw(last->base) - first->start, false))
            return false;
    }
    p->total_size = (struct layout_size){
        .width = layout_unit_add_add(p->inner_x, p->geom->edges.at[0]),
        .height = layout_unit_add_add(p->inner_y, p->geom->edges.at[1]),
    };
    return true;
}

// 6. Pass 4: Finalize (re-layout only stretched/dependent containers) and place children.
static struct frame_answer_layout_refusal_result_option simple_grid_place(struct simple_grid_pass *p) {
    bool rec_obs = cold_context_recording_obs(p->cold);
    struct u64_bool_pair started =
        cold_context_start_run(p->cold, p->ctx, (struct node_key_node_info_ref_pair){p->node, p->info}, p->sp,
                               simple_grid_child_count, p);
    uint64_t my_serial = started.first;
    bool keeps_run = started.second;
    struct child_list placed = child_list_with_hint(p->items.count);
    struct layout_rect overflow = cold_child_border_box(p->total_size);
    struct scroll_content_option scroll_content = {};
    if (style_box_style_is_scroll_container(p->s))
        scroll_content = (struct scroll_content_option){true, scroll_content_default()};
    struct baselines baselines = {};
    bool proved = true;

    for (size_t idx = 0; idx < p->items.count; idx++) {
        struct placed_grid_item *it = &p->items.at[idx];
        struct node_info cinfo = p->tree->node_info(p->tree->self, it->node);
        const struct style_box_style *cs = cinfo.style;
        size_t c0 = it->col_start, c1 = it->col_end, row_i = it->row;
        struct i64_layout_unit_pair span = support_col_span_area_x(p->cols, p->geom->start.at[0], c0, c1);
        struct layout_unit col_w = span.second;
        int64_t row_y = p->rows.at[row_i].start + layout_unit_raw(p->geom->start.at[1]);
        struct layout_unit row_h = p->rows.at[row_i].base;
        struct i64_layout_unit_pair_x2 area = {.at = {{span.first, col_w}, {row_y, row_h}}};
        struct layout_unit_definite_pair_option_option measured_x = {};
        if (it->nat.kind == ITEM_NAT_CONTAINER)
            measured_x =
                (struct layout_unit_definite_pair_option_option){true, it->nat.container.probe_fixed_x};
        else if (it->nat.kind == ITEM_NAT_CHILDLESS)
            measured_x = (struct layout_unit_definite_pair_option_option){true, it->nat.childless.fixed_x};
        struct item_geometry_option fgeo_opt =
            support_simple_item_geometry((struct box_geometry_ref_style_box_style_ref_pair){p->geom, p->s},
                                         (struct style_box_style_ref_bool_pair){cs, it->is_leaf}, it->align,
                                         area, false, measured_x, p->calc);
        if (!fgeo_opt.some)
            return simple_grid_refuse(&placed);
        struct item_geometry fgeo = fgeo_opt.value;
        // A width the measuring pass fitted is fixed here.
        bool fitted = fgeo.fit_inline || (it->nat.kind == ITEM_NAT_CHILDLESS && it->nat.childless.fitted);

        struct fragment_id cid = {};
        uint64_t child_run = 0;
        bool in_slot = false;
        struct child_summary child = {};
        if (it->has_kids) {
            if (fgeo.fit_inline)
                return simple_grid_refuse(&placed);
            if (it->nat.kind == ITEM_NAT_CONTAINER
                && support_can_reuse_prebuilt(
                    (struct layout_tree_mut_fragment_arena_ref_pair){p->tree, p->ctx->arena}, it->node,
                    &cinfo, it->nat.container.probe_fixed_x, &fgeo.space, it->nat_size.at[1])) {
                child = child_summary_default();
                child.size = (struct layout_size){it->nat_size.at[0], it->nat_size.at[1]};
                child.overflow = it->nat.container.overflow;
                child.baselines = it->nat.container.baselines;
                child.proof = it->nat_proof;
                struct fragment_id_option kept = layout_grid_support_prebuilt_guard_take(p->guard, idx);
                if (!kept.some)
                    UNREACHABLE("a reused prebuilt child has an id");
                cid = kept.value;
                child_run = it->obs_serial;
                in_slot = it->obs_reused_prev;
            } else {
                struct node_key_node_info_ref_pair node = {it->node, &cinfo};
                struct fragment_id_option first_id = p->guard->ids->at[idx];
                struct fragment_id_u64_bool_triple_option laid;
                if (first_id.some) {
                    cold_context_note_measured(p->cold, first_id.value, it->obs_serial);
                    struct fragment_id_bool_pair first = {first_id.value, p->cold->answers_taken != p->taken};
                    laid = cold_context_layout_child_again(p->cold, p->ctx, node, fgeo.space,
                                                           simple_grid_slot(p->prev, idx), first, p->budget);
                } else {
                    laid = cold_context_layout_child(p->cold, p->ctx, node, fgeo.space,
                                                     simple_grid_slot(p->prev, idx),
                                                     (struct fragment_id_option){}, p->budget);
                }
                if (!laid.some)
                    return simple_grid_refuse(&placed);
                cid = laid.value.first;
                child_run = laid.value.second;
                in_slot = laid.value.third;
                struct child_summary_option read = fragment_arena_read_child(p->ctx->arena, cid, cs);
                if (!read.some)
                    return simple_grid_refuse(&placed);
                child = read.value;
            }
        } else {
            struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple solved = {};
            if (it->nat.kind == ITEM_NAT_CHILDLESS && !fgeo.space.fixed.at[1].some
                && length_value_is_auto(cs->size.at[1]) && (it->is_leaf || !cs->aspect_ratio.some)
                && natural_row_basis_independent(cinfo.deps)) {
                fgeo.space.fixed.at[0] = it->nat.childless.fixed_x;
                solved = (struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple){
                    it->nat_size.at[0], it->nat_size.at[1], it->nat.childless.padding,
                    it->nat.childless.baseline, it->nat_proof};
            } else {
                struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option
                    solved_opt = support_solve_childless_item(p->tree, it->node, cs, &fgeo, it->is_leaf,
                                                              p->cold->leaf_memos);
                if (!solved_opt.some)
                    return simple_grid_refuse(&placed);
                solved = solved_opt.value;
            }
            struct node_key_node_info_ref_pair node = {it->node, &cinfo};
            struct fragment_id_u64_bool_child_summary_tuple inserted = support_insert_or_reuse_childless(
                p->ctx->arena, p->cold, simple_grid_slot(p->prev, idx), node, &fgeo.space, solved);
            cid = inserted.first;
            child_run = inserted.second;
            in_slot = inserted.third;
            child = inserted.fourth;
        }

        struct layout_point_i64_x2_pair_option placement =
            support_positioned_item_offset(&fgeo, cs, child.size, p->calc);
        if (!placement.some) {
            fragment_arena_release(p->ctx->arena, cid);
            return simple_grid_refuse(&placed);
        }
        struct layout_point offset = placement.value.first;
        struct i64_x2 flow = placement.value.second;
        simple_inline_record_baselines(&baselines, idx, p->baseline_items, flow.at[1], child.size.height,
                                       child.baselines);
        proved = proved && child.proof != HEIGHT_PROOF_UNPROVED;

        if (scroll_content.some) {
            scroll_content_include_reachable(&scroll_content.value, child.overflow, offset,
                                             style_box_style_scrollport(p->s, p->total_size),
                                             (struct bool_x2){});
        } else {
            overflow = geometry_union(overflow, child.overflow, offset);
        }
        if (rec_obs) {
            bool row_auto = p->rows.at[row_i].min.kind == TRACKS_BREADTH_AUTO
                            || p->rows.at[row_i].max.kind == TRACKS_BREADTH_AUTO;
            support_record_grid_child_obs(p->ctx, p->cold, (struct node_key_u64_pair){p->node, my_serial},
                                          it->node, p->cols, (struct size_size_bool_triple){c0, c1, row_auto},
                                          (struct fragment_id_u64_pair){cid, child_run},
                                          (struct bool_bool_pair){fitted, keeps_run && in_slot},
                                          support_widths_read(it->widths, cs, col_w, p->calc));
        }
        child_list_push_retained(&placed, p->ctx->arena, (struct placed_child){offset, cid});
    }

    if (scroll_content.some) {
        const struct tracks_track *first_c = &p->cols.at[0];
        const struct tracks_track *last_c = &p->cols.at[p->ncols - 1];
        int64_t c_span[2] = {first_c->start, last_c->start + layout_unit_raw(last_c->base)};
        const struct tracks_track *first_r = &p->rows.at[0];
        const struct tracks_track *last_r = &p->rows.at[p->nrows - 1];
        int64_t r_span[2] = {first_r->start, last_r->start + layout_unit_raw(last_r->base)};
        struct layout_unit logical[2] = {tracks_unit(c_span[1] - c_span[0]),
                                         tracks_unit(r_span[1] - r_span[0])};
        struct layout_point origin = {
            .x = tracks_unit(layout_unit_raw(p->geom->start.at[0]) + c_span[0]),
            .y = tracks_unit(layout_unit_raw(p->geom->start.at[1]) + r_span[0]),
        };
        scroll_content_include_flow(&scroll_content.value, origin,
                                    (struct layout_size){.width = logical[0], .height = logical[1]},
                                    (struct layout_sides){}, p->geom->padding, (struct bool_x2){});
    }

    job_budget_charge(p->budget, (uint32_t)p->items.count * 3 + 3);

    struct scroll_geometry *scroll =
        scroll_content.some
            ? scroll_content_finish(scroll_content.value, p->s, p->total_size, (struct bool_x2){})
            : nullptr;
    struct layout_rect final_overflow =
        scroll ? scroll_geometry_border_overflow(*scroll, p->total_size) : overflow;
    enum height_proof proof = box_geometry_height_proof(p->geom, p->inner_y, proved, false);
    struct fragment frag = fragment_default();
    frag.node = p->node;
    frag.size = p->total_size;
    frag.children = placed;
    frag.baselines = baselines;
    frag.padding = p->geom->padding;
    frag.border = p->s->border;
    frag.overflow = final_overflow;
    frag.scroll = scroll;
    frag.proof = proof;
    frag.provisional = p->ctx->provisional;
    struct fragment_id id = fragment_arena_insert_box(p->ctx->arena, p->ctx->key, p->sp, p->info, frag);
    if (rec_obs)
        cold_context_set_last_serial(p->cold, my_serial);
    return simple_grid_layout_answer(id);
}

// simple_inline.rs:317-861
struct frame_answer_layout_refusal_result_option simple_inline_try_answer_cold_grid(
    const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold,
    struct job_budget *budget) {
    if (ctx->provisional.some || !cold_context_has_builtin(cold, SOLVER_GRID)
        || cold_context_is_declined(cold, ctx->node, simple_grid_gives_height, (void *)kind))
        return (struct frame_answer_layout_refusal_result_option){};
    const struct constraint_space *sp = nullptr;
    if (kind->kind == QUESTION_KIND_LAYOUT || kind->kind == QUESTION_KIND_MEASURE) {
        sp = kind->kind == QUESTION_KIND_LAYOUT ? &kind->layout : &kind->measure;
        if (!support_is_simple_space(sp))
            return (struct frame_answer_layout_refusal_result_option){};
    }
    struct layout_tree *tree = ctx->tree;
    struct node_key node = ctx->node;
    struct node_info info = tree->node_info(tree->self, node);
    const struct style_box_style *s = info.style;
    if (sp && style_display_is_grid_lanes(s->display))
        return incremental_try_answer_cold_grid_lanes(kind, sp, ctx, cold, budget);
    if (s->display != STYLE_DISPLAY_GRID || !writing_equal(s->writing, (struct writing){})
        || style_box_style_uses_ratio(s) || !resolve_non_scrolling_overflow(s) || s->block != nullptr
        || style_box_style_uses_intrinsic_keyword(s, 0) || simple_grid_has_intrinsic_rows(s, kind)
        || info.has_text || info.has_leaf || tree->text_style(tree->self, node)->properties.some
        || s->grid_container.projected_subgrid || s->grid_container.auto_repeat.at[0].some
        || s->grid_container.auto_repeat.at[1].some || s->grid_container.auto_flow.axis != GRID_FLOW_AXIS_ROW
        || s->grid.columns.count > MAX_SIMPLE_COLS
        // The general solver's records of the items let later edits stop at more of them.
        || (s->grid.columns.count == 0 && cold_context_edits(cold))) {
        cold_context_note_misfit(cold, node);
        return (struct frame_answer_layout_refusal_result_option){};
    }
    struct node_key_list kids = info.children;
    if (kids.count == 0 || kids.count > MAX_SIMPLE_ITEMS)
        return (struct frame_answer_layout_refusal_result_option){};
    if (sp && cold->prev.some && kids.count >= 4) {
        struct size_size_size_size_tuple obs_mark = cold_context_obs_mark(cold);
        struct fragment_id_option patched = patch_try_patch_prev_grid(kind, ctx, cold, budget);
        if (patched.some)
            return simple_grid_layout_answer(patched.value);
        cold_context_truncate_obs(cold, obs_mark);
    }
    uint32_t needed = kids.count * 3 + 4;
    if (budget->remaining < needed) {
        cold_context_mark_transient_decline(cold);
        return (struct frame_answer_layout_refusal_result_option){};
    }

    const struct calc_table *calc = tree->calc_table(tree->self);
    struct box_geometry geom = {};
    enum unit_diagnostic error;
    if (!box_geometry_new(s, kind, calc, &geom, &error))
        return (struct frame_answer_layout_refusal_result_option){};
    if (!sp) {
        if (kind->kind != QUESTION_KIND_INTRINSIC)
            UNREACHABLE("an intrinsic question has no constraint space");
        struct layout_unit enough = cold_context_take_enough(cold, &kind->intrinsic);
        return simple_inline_try_answer_cold_grid_intrinsic(&kind->intrinsic, ctx, s, kids, &geom, calc,
                                                            enough, cold, budget);
    }
    if (!geom.basis.at[0].some)
        return (struct frame_answer_layout_refusal_result_option){};
    struct layout_unit basis_x = geom.basis.at[0].value;
    struct grid_track_size_list columns = support_grid_columns(s);
    size_t ncols = columns.count;

    struct simple_grid_pass pass = {
        .ctx = ctx,
        .sp = sp,
        .node = node,
        .info = &info,
        .s = s,
        .tree = tree,
        .calc = calc,
        .geom = &geom,
        .cold = cold,
        .budget = budget,
    };

    // 1. Initialize and verify explicit column tracks.
    struct tracks_track_list cols = simple_grid_collapsed(ncols);
    struct bool_bool_pair_option col_init =
        support_init_simple_cols(columns, (struct layout_unit_option){true, basis_x}, calc, &cols);
    if (!col_init.some) {
        cold_context_note_misfit(cold, node);
        return (struct frame_answer_layout_refusal_result_option){};
    }
    bool any_auto_min_col = col_init.value.first;
    bool any_auto_col = col_init.value.second;
    struct layout_unit_x2_option gaps = box_geometry_simple_gaps(&geom, s, calc);
    if (!gaps.some)
        return (struct frame_answer_layout_refusal_result_option){};
    struct layout_unit col_gap = gaps.value.at[0];
    struct layout_unit row_gap = gaps.value.at[1];
    struct item_solvers solvers = item_solvers_new(cold, s, any_auto_min_col || any_auto_col);

    // 2. Scan and place items in sparse row order (validating eligibility in one pass).
    struct placed_grid_item_list items = {};
    bool has_containers = false, ordered = false;
    struct placer placer = placer_new(s, ncols, kids.count);
    size_t max_row = 0;
    EACH (ch, kids) {
        struct node_info cinfo = tree->node_info(tree->self, *ch);
        const struct style_box_style *cs = cinfo.style;
        if (cs->display == STYLE_DISPLAY_NONE)
            continue;
        struct bool_bool_pair_style_align_self_bool_pair_x2_pair_option eligible = item_solvers_eligible(
            &solvers, (struct layout_tree_mut_fragment_arena_ref_pair){tree, ctx->arena}, s, calc, *ch,
            &cinfo);
        struct size_size_size_triple_option next = {};
        if (eligible.some)
            next = placer_next(&placer, &cs->grid_item);
        if (!eligible.some || !next.some) {
            cold_context_note_misfit(cold, node);
            return (struct frame_answer_layout_refusal_result_option){};
        }
        bool has_kids = eligible.value.first.first;
        bool is_leaf = eligible.value.first.second;
        struct style_align_self_bool_pair_x2 align = eligible.value.second;
        size_t row = next.value.first, col_start = next.value.second, col_end = next.value.third;
        if (row > max_row)
            max_row = row;
        has_containers = has_containers || has_kids;
        ordered = ordered || cs->order != 0;
        // An item with a percentage height in it is laid out again at the height of its automatic
        // row, and one record does not hold both layouts. The general solver's records do, which
        // a resize does without.
        if (has_kids && s->grid.rows.count == 0 && cold_context_recording_obs(cold)
            && !cold_context_resizes(cold) && !natural_row_basis_independent(cinfo.deps))
            return (struct frame_answer_layout_refusal_result_option){};
        struct placed_grid_item item = placed_grid_item_default();
        item.node = *ch;
        item.row = row;
        item.col_start = col_start;
        item.col_end = col_end;
        item.align = align;
        item.has_kids = has_kids;
        item.is_leaf = is_leaf;
        PUSH(&items, item);
    }
    size_t item_len = items.count;
    if (item_len == 0)
        return (struct frame_answer_layout_refusal_result_option){};
    if (ordered) {
        // Items are placed and laid out in `order` (CSS Grid 2 §6.3).
        SORT_WITH(&items, simple_grid_by_order, tree);
        placer = placer_new(s, ncols, kids.count);
        max_row = 0;
        EACH (it, items) {
            const struct style_box_style *item_style = tree->style(tree->self, it->node);
            struct size_size_size_triple_option place = placer_next(&placer, &item_style->grid_item);
            if (!place.some)
                return (struct frame_answer_layout_refusal_result_option){};
            if (place.value.first > max_row)
                max_row = place.value.first;
            it->row = place.value.first;
            it->col_start = place.value.second;
            it->col_end = place.value.third;
        }
    }
    // The first and the last in row order (CSS Grid 2 §10.6).
    struct size_x2 baseline_items;
    if (placer_names_rows(&placer)) {
        size_t first = 0, last = 0;
        for (size_t at = 1; at < item_len; at++) {
            if (simple_grid_cell_order(&items.at[at], &items.at[first]) < 0)
                first = at;
            if (simple_grid_cell_order(&items.at[at], &items.at[last]) >= 0)
                last = at;
        }
        baseline_items = (struct size_x2){{first, last}};
    } else {
        baseline_items = (struct size_x2){{0, item_len - 1}};
    }

    pass.ncols = ncols;
    pass.col_gap = col_gap;
    pass.row_gap = row_gap;
    bool fits = true;
    struct layout_unit held = LAYOUT_UNIT_ZERO;
    if (any_auto_col) {
        struct layout_unit_option room = support_room_for_only_column(cols, col_gap, basis_x);
        if (room.some) {
            if (!simple_grid_ask(&pass, cols, items, room.value))
                return (struct frame_answer_layout_refusal_result_option){};
        } else {
            // The rows after one that does not fit are asked only once.
            for (size_t start = 0; start < items.count;) {
                size_t end = start + 1;
                while (end < items.count && items.at[end - 1].row == items.at[end].row)
                    end++;
                struct placed_grid_item_list row = SUBLIST(items, start, end);
                if (!simple_grid_ask(&pass, cols, row, LAYOUT_UNIT_MAX))
                    return (struct frame_answer_layout_refusal_result_option){};
                struct bool_layout_unit_pair unwrapped = support_fits_unwrapped(cols, col_gap, basis_x);
                fits = unwrapped.first;
                held = unwrapped.second;
                if (!fits)
                    break;
                start = end;
            }
        }
    }
    struct layout_unit inner_x = sizing_finalize_simple_tracks(&cols, col_gap, &geom, 0);
    if (!fits || (layout_unit_compare(held, LAYOUT_UNIT_ZERO) > 0 && simple_grid_any_held(cols, held))) {
        if (!support_init_simple_cols(columns, (struct layout_unit_option){true, basis_x}, calc, &cols).some)
            return (struct frame_answer_layout_refusal_result_option){};
        if (!simple_grid_ask(&pass, cols, items, LAYOUT_UNIT_MIN))
            return (struct frame_answer_layout_refusal_result_option){};
        inner_x = sizing_finalize_simple_tracks(&cols, col_gap, &geom, 0);
    }

    if (any_auto_min_col) {
        EACH (it, items) {
            size_t c0 = it->col_start, c1 = it->col_end;
            if (!(any_auto_col && c1 - c0 == 1)
                && !support_check_auto_min_col(ctx, it->node, c0, c1, cols, col_gap, sp->env, cold, budget,
                                               0))
                return (struct frame_answer_layout_refusal_result_option){};
        }
    }

    // 3. Initialize and verify row tracks.
    size_t nrows = s->grid.rows.count > max_row + 1 ? s->grid.rows.count : max_row + 1;
    struct tracks_track_list rows = simple_grid_collapsed(nrows);
    if (s->grid.rows.count == 0 && s->grid_container.auto_tracks.at[1].count == 0) {
        struct tracks_track auto_track =
            tracks_track_simple((struct tracks_breadth){.kind = TRACKS_BREADTH_AUTO},
                                (struct tracks_breadth){.kind = TRACKS_BREADTH_AUTO});
        for (size_t r = 0; r < nrows; r++)
            rows.at[r] = auto_track;
    } else if (s->grid.rows.count == 0 && s->grid_container.auto_tracks.at[1].count == 1) {
        struct tracks_track_option repeated = box_geometry_simple_row(&geom, s, 0, calc);
        if (!repeated.some)
            return (struct frame_answer_layout_refusal_result_option){};
        for (size_t r = 0; r < nrows; r++)
            rows.at[r] = repeated.value;
    } else {
        for (size_t r = 0; r < nrows; r++) {
            struct tracks_track_option row = box_geometry_simple_row(&geom, s, r, calc);
            if (!row.some) {
                cold_context_note_misfit(cold, node);
                return (struct frame_answer_layout_refusal_result_option){};
            }
            rows.at[r] = row.value;
        }
    }

    // 4. Measure natural heights only where they can affect the row. The prebuilt children are
    // released when the answer is done, whichever way it leaves.
    pass.cols = cols;
    pass.rows = rows;
    pass.items = items;
    pass.nrows = nrows;
    pass.baseline_items = baseline_items;
    pass.inner_x = inner_x;
    pass.prev = cold->prev;
    pass.taken = cold->answers_taken;
    struct fragment_id_option_list ids = {};
    size_t prebuilt_slots = has_containers ? items.count : 0;
    for (size_t i = 0; i < prebuilt_slots; i++)
        PUSH(&ids, (struct fragment_id_option){});
    struct layout_grid_support_prebuilt_guard guard = {ctx->arena, &ids};
    pass.guard = &guard;
    struct frame_answer_layout_refusal_result_option answer = {};
    if (simple_grid_measure(&pass))
        answer = simple_grid_place(&pass);
    layout_grid_support_prebuilt_guard_drop(&guard);
    return answer;
}
