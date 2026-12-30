// layout/grid/src/lanes/incremental.rs
#include "../layout-grid.h"

static void incremental_record_child_obs(const struct lanes_params *p, uint64_t my_serial, struct node_key ch,
                                         const struct solved_child *solved, const struct step_context *ctx,
                                         struct cold_context *cold);

// The raw value of an optional length, zero when absent (`unwrap_or_default().raw()`).
static int64_t optional_raw(struct layout_unit_option value) {
    return value.some ? layout_unit_raw(value.value) : 0;
}

// The first or last line of a row item, from the container's top.
static struct layout_unit_option incremental_row_line(const struct solved_child *solved, bool last) {
    struct layout_unit_option own = baselines_for_alignment(solved->child.baselines, last);
    struct layout_unit height = own.some ? own.value : solved->child.size.height;
    return (struct layout_unit_option){true, layout_unit_add_add(tracks_unit(solved->top), height)};
}

// incremental.rs:38-44
struct size_option_size_pair_option lanes_params_lanes(const struct lanes_params *self,
                                                       const struct style_box_style *cs) {
    struct i64_option_i64_pair placed =
        placement(cs->grid_item.placement.at[self->grid_axis], (int64_t)self->explicit);
    struct i64_option start = placed.first;
    int64_t span = placed.second;
    int64_t lanes = self->tracks.count;
    int64_t first = start.some ? start.value : 0;
    bool inside = first >= 0 && span <= lanes - first;
    if (!inside || (self->fit && start.some))
        return (struct size_option_size_pair_option){};
    struct size_option lane =
        start.some ? (struct size_option){true, (size_t)start.value} : (struct size_option){};
    return (struct size_option_size_pair_option){true, {lane, (size_t)span}};
}

// incremental.rs:47-51
struct i64_layout_unit_pair lanes_params_area(const struct lanes_params *self, size_t lane, size_t span) {
    const struct tracks_track *last = &self->tracks.at[lane + span - 1];
    int64_t start = self->tracks.at[lane].start;
    return (struct i64_layout_unit_pair){start,
                                         tracks_unit(last->start - start + layout_unit_raw(last->base))};
}

// incremental.rs:54-87
bool lanes_params_fits(const struct lanes_params *self, struct node_key node, struct lane_place at,
                       const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget) {
    if (!self->automatic_minimum)
        return true;
    size_t first = 0, stop = 0;
    if (at.explicit || self->equal_tracks) {
        first = at.lane;
        stop = at.lane + 1;
    } else {
        stop = self->tracks.count - at.span + 1;
    }
    struct layout_unit gap = self->shape.grid_gap;
    struct env_revision env = self->space->env;
    for (size_t lane = first; lane < stop; lane++) {
        size_t end = lane + at.span;
        if (!support_check_auto_min_col(ctx, node, lane, end, self->tracks, gap, env, cold, budget, 0))
            return false;
    }
    return true;
}

// incremental.rs:89-92
struct lane_place_option lanes_params_pick(const struct lanes_params *self, const struct lane_state *lanes,
                                           const struct style_box_style *cs) {
    struct size_option_size_pair_option placed = lanes_params_lanes(self, cs);
    if (!placed.some)
        return (struct lane_place_option){};
    return (struct lane_place_option){
        true, lane_state_pick(lanes, placed.value.first, placed.value.second, self->shape.tolerance)};
}

// incremental.rs:97-131
struct tracks_track_list_layout_unit_layout_unit_triple_option incremental_definite_tracks(
    const struct style_box_style *s, const struct box_geometry *geom, size_t grid_axis,
    const struct repeat_plan *repeat, const struct calc_table *calc) {
    if (!geom->basis.at[grid_axis].some)
        return (struct tracks_track_list_layout_unit_layout_unit_triple_option){};
    struct layout_unit basis = geom->basis.at[grid_axis].value;
    const struct grid_track_size_list *fixed = grid_axis == 0 ? &s->grid.columns : &s->grid.rows;
    const struct grid_auto_repeat *auto_repeat = s->grid_container.auto_repeat.at[grid_axis].some
                                                     ? &s->grid_container.auto_repeat.at[grid_axis].value
                                                     : nullptr;
    size_t explicit_count = repeat_plan_count(repeat, fixed->count);
    size_t count = explicit_count > 1 ? explicit_count : 1;
    if (count > MAX_FAST_LANES)
        return (struct tracks_track_list_layout_unit_layout_unit_triple_option){};
    struct layout_unit_option resolved = {};
    enum unit_diagnostic gap_error;
    if (!resolve_length(s->gap.at[grid_axis], (struct layout_unit_option){true, basis}, calc, &resolved,
                        &gap_error))
        return (struct tracks_track_list_layout_unit_layout_unit_triple_option){};
    struct layout_unit gap = resolved.some ? resolved.value : LAYOUT_UNIT_ZERO;
    gap = MAX_OF(layout_unit_compare, gap, LAYOUT_UNIT_ZERO);
    struct tracks_track_list tracks = {};
    struct tracks_track collapsed = tracks_track_collapsed();
    for (size_t i = 0; i < count; i++)
        PUSH(&tracks, collapsed);
    const struct grid_track_size_list *implicit = &s->grid_container.auto_tracks.at[grid_axis];
    for (size_t idx = 0; idx < tracks.count; idx++) {
        const struct grid_track_size *spec = repeat_plan_track(repeat, (int64_t)idx, *fixed, auto_repeat);
        struct tracks_track_bool_pair made = {};
        enum unit_diagnostic error;
        if (!tracks_track_new((int64_t)idx, (struct size_grid_track_size_ref_pair){explicit_count, spec},
                              *implicit, (struct layout_unit_option){true, basis}, calc, &made, &error))
            return (struct tracks_track_list_layout_unit_layout_unit_triple_option){};
        const struct tracks_track *track = &made.first;
        bool fixed_min = track->min.kind == TRACKS_BREADTH_FIXED;
        bool fixed_max = track->max.kind == TRACKS_BREADTH_FIXED || track->max.kind == TRACKS_BREADTH_FLEX;
        bool auto_flex = track->min.kind == TRACKS_BREADTH_AUTO && track->max.kind == TRACKS_BREADTH_FLEX;
        if (!((fixed_min && fixed_max) || (auto_flex && grid_axis == 0)))
            return (struct tracks_track_list_layout_unit_layout_unit_triple_option){};
        tracks.at[idx] = made.first;
    }
    struct layout_unit inner = sizing_finalize_simple_tracks(&tracks, gap, geom, grid_axis);
    return (struct tracks_track_list_layout_unit_layout_unit_triple_option){true, {tracks, gap, inner}};
}

// incremental.rs:134-150
bool incremental_record_matches(const struct lanes_record *rec, struct fragment_id pf,
                                const struct lanes_params *p, const struct fragment_arena *arena) {
    if (!fragment_id_equal(rec->fragment, pf))
        return false;
    if (!lanes_shape_equal(&rec->shape, &p->shape))
        return false;
    if (!i64_layout_unit_bool_triple_list_equal(rec->tracks, lanes_track_records(p->tracks)))
        return false;
    struct layout_unit width = layout_unit_add_add(p->grid_inner, p->geom.edges.at[0]);
    if (layout_unit_compare(fragment_arena_get(arena, pf)->size.width, width) > 0)
        return false;
    struct constraint_space norm = constraint_space_normalize_for(p->space, p->info->deps, p->info->hints);
    struct constraint_space stored = fragment_arena_space(arena, rec->space);
    return constraint_space_equal(&stored, &norm);
}

// incremental.rs:166-260
struct solved_child_option incremental_solve_lanes_child(const struct lanes_params *p, struct node_key ch,
                                                         struct lane_place at,
                                                         struct fragment_id_option child_prev,
                                                         const struct step_context *ctx,
                                                         struct cold_context *cold,
                                                         struct job_budget *budget) {
    struct layout_tree *tree = ctx->tree;
    const struct calc_table *calc = tree->calc_table(tree->self);
    const struct style_box_style *s = p->info->style;
    struct node_info cinfo = tree->node_info(tree->self, ch);
    const struct style_box_style *cs = cinfo.style;
    if (!simple_inline_plain_item(&cinfo) || cs->order != 0 || style_box_style_uses_intrinsic_keyword(cs, 0)
        || style_box_style_has_intrinsic_bounds(cs, 1))
        return (struct solved_child_option){};
    struct bool_bool_pair_option supports = item_solvers_supports(&p->solvers, tree, ch, &cinfo);
    if (!supports.some)
        return (struct solved_child_option){};
    bool has_kids = supports.value.first;
    bool is_leaf = supports.value.second;
    if (!lanes_params_fits(p, ch, at, ctx, cold, budget))
        return (struct solved_child_option){};
    struct item_geometry item_geom;
    enum unit_diagnostic geometry_error;
    if (!lanes_item_geometry((struct box_geometry_ref_style_box_style_ref_pair){&p->geom, s},
                             (struct style_box_style_ref_bool_pair){cs, cinfo.has_leaf}, p->grid_axis,
                             lanes_params_area(p, at.lane, at.span), at.stack_pos, calc, &item_geom,
                             &geometry_error))
        return (struct solved_child_option){};
    // The next item bounds the space an item can align in or stretch to, and a row's
    // items share its baseline.
    size_t stack = 1 - p->grid_axis;
    enum style_align_self own_align = geometry_item_alignment(s, cs, stack).first;
    if (item_geom.align.at[p->grid_axis] == STYLE_ALIGN_SELF_BASELINE
        || item_geom.align.at[p->grid_axis] == STYLE_ALIGN_SELF_LAST_BASELINE
        || own_align == STYLE_ALIGN_SELF_END || own_align == STYLE_ALIGN_SELF_FLEX_END
        || own_align == STYLE_ALIGN_SELF_CENTER || own_align == STYLE_ALIGN_SELF_STRETCH
        || !item_geom.margin.at[stack].at[0].some || !item_geom.margin.at[stack].at[1].some)
        return (struct solved_child_option){};
    bool fitted = item_geom.fit_inline;
    struct fragment_id cid;
    uint64_t child_run;
    struct child_summary child;
    if (has_kids) {
        if (fitted)
            return (struct solved_child_option){};
        struct fragment_id_u64_bool_triple_option laid = cold_context_layout_child(
            cold, ctx, (struct node_key_node_info_ref_pair){ch, &cinfo}, item_geom.space,
            (struct fragment_id_size_pair_option){}, child_prev, budget);
        if (!laid.some)
            return (struct solved_child_option){};
        cid = laid.value.first;
        child_run = laid.value.second;
        struct child_summary_option read = fragment_arena_read_child(ctx->arena, cid, cs);
        if (!read.some)
            return (struct solved_child_option){};
        child = read.value;
    } else {
        struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option solved =
            support_solve_childless_item(tree, ch, cs, &item_geom, is_leaf, cold->leaf_memos);
        if (!solved.some)
            return (struct solved_child_option){};
        struct fragment_id_u64_child_summary_triple published =
            support_publish_childless(ctx->arena, cold, (struct node_key_node_info_ref_pair){ch, &cinfo},
                                      &item_geom.space, solved.value);
        cid = published.first;
        child_run = published.second;
        child = published.third;
    }
    size_t axis = p->grid_axis;
    struct layout_unit extent[2] = {child.size.width, child.size.height};
    int64_t before = optional_raw(item_geom.margin.at[stack].at[0]);
    int64_t after = optional_raw(item_geom.margin.at[stack].at[1]);
    int64_t flow[2] = {item_geom.origin.at[0], item_geom.origin.at[1]};
    flow[axis] = item_geometry_offset(&item_geom, axis, extent[axis]);
    flow[stack] += before;
    struct layout_point relative = {};
    if (cs->position == STYLE_POSITION_RELATIVE) {
        struct layout_unit_option_x2 area;
        for (size_t i = 0; i < 2; i++)
            area.at[i] = (struct layout_unit_option){true, item_geom.size.at[i]};
        area.at[stack] = box_geometry_definite(&p->geom, stack);
        struct layout_point moved = {};
        enum unit_diagnostic offset_error;
        if (!positioned_relative_offset(cs->inset, area, (struct writing){}, calc, &moved, &offset_error)) {
            fragment_arena_release(ctx->arena, cid);
            return (struct solved_child_option){};
        }
        relative = moved;
    }
    struct layout_point offset = {
        layout_unit_add_add(tracks_unit(flow[0]), relative.x),
        layout_unit_add_add(tracks_unit(flow[1]), relative.y),
    };
    struct layout_unit width = layout_unit_add_add(p->grid_inner, p->geom.edges.at[0]);
    struct layout_unit_option_x2 margin = item_geom.margin.at[1];
    bool contained = axis == 0 && box_geometry_block_holds_content(&p->geom)
                     && lanes_stays_inside(child.size, child.overflow, offset, relative, margin, width);
    return (struct solved_child_option){
        true,
        {
            .id = cid,
            .child = child,
            .outer_stack = before + (int64_t)layout_unit_raw(extent[stack]) + after,
            .offset = offset,
            .top = flow[1],
            .child_run = child_run,
            .fitted = fitted,
            .contained = contained,
        }};
}

// incremental.rs:263-283
static void incremental_record_child_obs(const struct lanes_params *p, uint64_t my_serial, struct node_key ch,
                                         const struct solved_child *solved, const struct step_context *ctx,
                                         struct cold_context *cold) {
    if (!cold_context_recording_obs(cold))
        return;
    enum solver solver = style_display_child_solver(ctx->tree->style(ctx->tree->self, ch)->display);
    struct cold_obs obs =
        cold_obs_layout((struct node_key_solver_u64_triple){p->node, SOLVER_GRID, my_serial},
                        (struct node_key_solver_u64_triple){ch, solver, solved->child_run}, solved->id);
    // An edit inside the item can change the width fitted to it, or make its minimum too
    // wide for its lanes, at the size it had.
    obs.ineligible = p->automatic_minimum || solved->fitted;
    cold_context_record_obs(cold, obs);
}

// incremental.rs:299-324
struct lanes_run_option lanes_run_resume(const struct lanes_params *p, struct fragment_id pf,
                                         const struct lanes_record *rec, const struct step_context *ctx,
                                         struct cold_context *cold) {
    uint64_t serial = 0;
    if (cold_context_recording_obs(cold)) {
        struct u64_option prev_serial = cold_context_prev_serial(cold, p->node);
        if (!prev_serial.some)
            return (struct lanes_run_option){};
        serial = prev_serial.value;
    }
    const struct fragment *f = fragment_arena_get(ctx->arena, pf);
    struct child_list list = child_list_clone(&f->children);
    struct layout_rect overflow = f->overflow;
    enum height_proof proof = f->proof;
    if (child_list_len(&list) != lane_item_list_len(&rec->items))
        return (struct lanes_run_option){};
    struct lanes_run run = {
        .list = list,
        .state = lane_state_resume(rec->tail),
        .items = lane_item_list_clone(&rec->items),
        .checkpoints = lane_checkpoint_shared_list_clone(rec->checkpoints),
        .contained = rec->overflow_contained && box_geometry_block_holds_content(&p->geom),
        .overflow = overflow,
        .proved = proof != HEIGHT_PROOF_UNPROVED,
        .serial = serial,
    };
    return (struct lanes_run_option){true, run};
}

// incremental.rs:327-342
struct placed_child lanes_run_include(struct lanes_run *self, const struct lanes_params *p,
                                      struct node_key_lane_place_pair arg2, const struct solved_child *solved,
                                      const struct step_context *ctx, struct cold_context *cold) {
    struct node_key ch = arg2.first;
    struct lane_place at = arg2.second;
    lane_state_place(&self->state, at, solved->outer_stack, p->shape.stack_gap);
    self->proved = self->proved && solved->child.proof != HEIGHT_PROOF_UNPROVED;
    incremental_record_child_obs(p, self->serial, ch, solved, ctx, cold);
    return (struct placed_child){solved->offset, solved->id};
}

// incremental.rs:345-399
bool lanes_run_extend(struct lanes_run *self, const struct lanes_params *p, size_t first,
                      const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget) {
    struct node_key_list kids = SUBLIST(p->info->children, first, p->info->children.count);
    uint32_t kid_count = (uint32_t)kids.count;
    uint32_t needed = kid_count > UINT32_MAX / 3 ? UINT32_MAX : kid_count * 3;
    needed = needed > UINT32_MAX - 4 ? UINT32_MAX : needed + 4;
    if (budget->remaining < needed) {
        cold_context_mark_transient_decline(cold);
        return false;
    }
    size_t rows[2] = {SIZE_MAX, 0};
    for (size_t k = 0; k < kids.count; k++) {
        size_t i = first + k;
        struct node_key ch = kids.at[k];
        if (p->grid_axis == 0 && i % LANE_CHECKPOINT_STRIDE == 0)
            PUSH(&self->checkpoints, lane_state_checkpoint(&self->state, i));
        struct lane_place_option picked =
            lanes_params_pick(p, &self->state, ctx->tree->style(ctx->tree->self, ch));
        if (!picked.some)
            return false;
        struct lane_place at = picked.value;
        struct fragment_id_option prev = {};
        if (cold->prev.some) {
            struct fragment_id_epoch_pair_option found =
                fragment_arena_prev_child_at(ctx->arena, cold->prev.value, i, ch);
            if (found.some)
                prev = (struct fragment_id_option){true, found.value.first};
        }
        struct solved_child_option solved_option =
            incremental_solve_lanes_child(p, ch, at, prev, ctx, cold, budget);
        if (!solved_option.some)
            return false;
        struct solved_child solved = solved_option.value;
        struct placed_child placed =
            lanes_run_include(self, p, (struct node_key_lane_place_pair){ch, at}, &solved, ctx, cold);
        if (p->grid_axis == 0) {
            lane_state_include_lines(&self->state, solved.child.baselines, solved.top);
            lane_item_list_push(&self->items, lane_place_record(at, solved.outer_stack));
        } else {
            // Row lanes export the first item of their first row and of their last.
            if (at.lane < rows[0]) {
                rows[0] = at.lane;
                self->state.baselines.first = incremental_row_line(&solved, false);
            }
            if (at.lane + at.span > rows[1]) {
                rows[1] = at.lane + at.span;
                self->state.baselines.last = incremental_row_line(&solved, true);
            }
        }
        self->contained &= solved.contained;
        self->overflow = geometry_union(self->overflow, solved.child.overflow, solved.offset);
        child_list_push_retained(&self->list, ctx->arena, placed);
    }
    job_budget_charge(budget, needed);
    return true;
}

// incremental.rs:401-457
struct fragment_id lanes_run_finish(struct lanes_run self, const struct lanes_params *p,
                                    const struct step_context *ctx, struct cold_context *cold) {
    size_t stack_axis = 1 - p->grid_axis;
    struct layout_unit smin = p->geom.limits.at[stack_axis].at[0];
    struct layout_unit smax = p->geom.limits.at[stack_axis].at[1];
    struct layout_unit inner[2] = {p->grid_inner, p->grid_inner};
    if (p->geom.basis.at[stack_axis].some) {
        inner[stack_axis] = p->geom.basis.at[stack_axis].value;
    } else {
        struct layout_unit content = lane_state_content(&self.state, p->shape.stack_gap);
        content = MAX_OF(layout_unit_compare, content, smin);
        inner[stack_axis] = MIN_OF(layout_unit_compare, content, smax);
    }
    struct layout_size size = {
        .width = layout_unit_add_add(inner[0], p->geom.edges.at[0]),
        .height = layout_unit_add_add(inner[1], p->geom.edges.at[1]),
    };
    struct layout_rect overflow =
        self.contained ? cold_child_border_box(size)
                       : geometry_union(cold_child_border_box(size), self.overflow, (struct layout_point){});
    enum height_proof proof = box_geometry_height_proof(&p->geom, inner[1], self.proved, true);
    struct fragment frag = fragment_default();
    frag.node = p->node;
    frag.size = size;
    frag.children = self.list;
    frag.baselines = self.state.baselines;
    frag.padding = p->geom.padding;
    frag.border = p->info->style->border;
    frag.overflow = overflow;
    frag.proof = proof;
    frag.provisional = ctx->provisional;
    struct fragment_id id = fragment_arena_insert_box(ctx->arena, ctx->key, p->space, p->info, frag);
    if (p->grid_axis == 0) {
        struct lanes_record rec = {
            .fragment = id,
            .space = fragment_arena_get(ctx->arena, id)->key.first,
            .shape = lanes_shape_clone(&p->shape),
            .tracks = lanes_track_records(p->tracks),
            .checkpoints = self.checkpoints,
            .overflow_contained = self.contained,
            .tail = lane_state_checkpoint(&self.state, lane_item_list_len(&self.items)),
            .items = self.items,
        };
        fragment_arena_set_lanes_record(ctx->arena, p->node, BOX(rec));
    }
    if (cold_context_recording_obs(cold)) {
        cold_context_set_last_serial(cold, self.serial);
        if (p->grid_axis == 0)
            cold_context_record_bookmark(cold, p->node, id, self.serial);
    }
    return id;
}
