// layout/grid/src/lib.rs
#include "layout-grid.h"

static void grid_frame_record_layout(struct grid_frame *self, const struct step_context *ctx, size_t index,
                                     struct item_geometry geometry, struct fragment_id id,
                                     bool already_retained);

static bool grid_frame_refuse_unit(enum unit_diagnostic unit, struct layout_refusal *error) {
    *error = layout_refusal_from_unit_diagnostic(unit);
    return false;
}

// lib.rs:609-666
static void grid_frame_record_layout(struct grid_frame *self, const struct step_context *ctx, size_t index,
                                     struct item_geometry geometry, struct fragment_id id,
                                     bool already_retained) {
    if (self->lanes)
        grid_frame_stack_item(self, ctx, index, &geometry, id);
    const struct box_geometry *parent = &self->geometry.value;
    const struct fragment *f = fragment_arena_borrow(ctx->arena, id);
    struct layout_unit_x2 size = types_logical_size(parent->writing, f->size);
    struct baselines lines = f->baselines;
    struct placement_item item = grid_frame_item(self, index);
    for (size_t axis = 0; axis < 2; axis++) {
        struct layout_unit sz = size.at[axis];
        struct layout_unit_bool_pair_option base = item_geometry_baseline(&geometry, parent, axis, sz, lines);
        if (!base.some)
            continue;
        struct layout_unit b = base.value.first;
        bool use_end = base.value.second;
        struct size_range track = grid_frame_range(self, item, axis);
        const struct style_box_style *style = ctx->tree->style(ctx->tree->self, item.node);
        struct size_x2 axes = {{axis, axis ^ (size_t)geometry.space.orthogonal_flow}};
        bool last = geometry.align.at[axis] == STYLE_ALIGN_SELF_LAST_BASELINE;
        bool excluded = grid_frame_excludes_baseline(self, style, axes, track, lines, last,
                                                     ctx->tree->calc_table(ctx->tree->self));
        if (excluded || !grid_frame_allows_baseline_sharing(self, axis, style->display)) {
            geometry.align.at[axis] = use_end ? STYLE_ALIGN_SELF_END : STYLE_ALIGN_SELF_START;
            geometry.safe.at[axis] = true;
            continue;
        }
        struct size_size_pair edge = layout_grid_sharing_edge(track, use_end);
        size_t side = edge.first, line = edge.second;
        struct layout_unit distance = use_end ? layout_unit_sub_sub(sz, b) : b;
        struct layout_unit_option margin_option = geometry.margin.at[axis].at[side];
        struct layout_unit margin = margin_option.some ? margin_option.value : (struct layout_unit){};
        int64_t extent = (int64_t)layout_unit_raw(distance) + (int64_t)layout_unit_raw(margin);
        bool fresh;
        int64_t *cur = size_i64_map_entry(&self->baselines.shared.at[axis].at[side], line, &fresh);
        *cur = fresh ? extent : (*cur > extent ? *cur : extent);
    }
    if (!already_retained)
        fragment_arena_retain(ctx->arena, id);
    PUSH(&self->laid_out, {id, geometry});
}

// lib.rs:668-694
bool grid_frame_try_reuse_row_measured(const struct grid_frame *self, const struct step_context *ctx,
                                       const struct row_measured *saved,
                                       const struct item_geometry *layout_geo) {
    const struct row_measure_spec *spec = &saved->spec;
    const struct constraint_space *space = &layout_geo->space;
    if (!writing_equal(spec->space.writing, space->writing)
        || !layout_unit_option_equal(spec->space.percent_basis.at[0], space->percent_basis.at[0])
        || !available_equal(spec->space.available.at[0], space->available.at[0])
        || spec->fitted_inline != layout_geo->fit_inline
        || (!spec->fitted_inline
            && !layout_unit_definite_pair_option_equal(spec->space.fixed.at[0], space->fixed.at[0])))
        return false;
    if (layout_unit_definite_pair_option_equal(space->fixed.at[1], spec->space.fixed.at[1]))
        return true;
    struct layout_unit_definite_pair_option target = space->fixed.at[1];
    if (!target.some || spec->exact_only)
        return false;
    struct layout_unit target_h = target.value.first;
    struct writing writing = self->geometry.value.writing;
    const struct fragment *f = fragment_arena_borrow(ctx->arena, saved->id);
    return layout_unit_equal(types_logical_size(writing, f->size).at[1], target_h)
           && out_of_flows_deref(&f->out_of_flow).count == 0;
}

// lib.rs:696-699
struct layout_unit_x2 grid_frame_logical_size(const struct grid_frame *self) {
    struct layout_unit_x2 edges = self->geometry.value.edges;
    struct layout_unit_x2 out = {};
    for (size_t axis = 0; axis < 2; axis++)
        out.at[axis] = layout_unit_add_add(self->axes.at[axis].value.fit.inner, edges.at[axis]);
    return out;
}

// lib.rs:701-957
bool grid_frame_advance(struct grid_frame *self, struct step_context *ctx, struct job_budget *budget,
                        struct frame_step *out, struct layout_refusal *error) {
    enum unit_diagnostic unit;
    while (job_budget_charge(budget, 1)) {
        struct layout_grid_pending_option pending = TAKE(&self->pending);
        if (pending.some) {
            if (!ctx->child.some)
                UNREACHABLE("grid child answer expected");
            if (!ctx->child.value.ok) {
                *error = ctx->child.value.error;
                return false;
            }
            struct frame_answer answer = ctx->child.value.value;
            switch (pending.value.kind) {
            case LAYOUT_GRID_PENDING_CONTAINER_INLINE: {
                if (answer.kind != FRAME_ANSWER_INTRINSIC)
                    UNREACHABLE("container fit returns intrinsic inline sizes");
                if (!grid_frame_fit_container(self, ctx, answer.intrinsic, &unit))
                    return grid_frame_refuse_unit(unit, error);
                break;
            }
            case LAYOUT_GRID_PENDING_CONTRIBUTION: {
                struct frame_step_option step;
                if (!grid_frame_advance_contribution(self, ctx, pending.value.contribution.first,
                                                     pending.value.contribution.second, answer, &step, &unit))
                    return grid_frame_refuse_unit(unit, error);
                if (step.some) {
                    *out = step.value;
                    return true;
                }
                break;
            }
            case LAYOUT_GRID_PENDING_FIT_INLINE: {
                if (answer.kind != FRAME_ANSWER_INTRINSIC)
                    UNREACHABLE("fit-content question returns inline sizes");
                size_t index = pending.value.fit_inline.first;
                struct item_geometry geometry = pending.value.fit_inline.second;
                bool measure = pending.value.fit_inline.third;
                const struct style_box_style *style =
                    ctx->tree->style(ctx->tree->self, grid_frame_item(self, index).node);
                struct writing parent = self->geometry.value.writing;
                struct min_max_sizes_option sizes = {true, answer.intrinsic};
                if (!item_geometry_resolve_inline_fit(&geometry, style, parent, sizes,
                                                      ctx->tree->calc_table(ctx->tree->self), &unit))
                    return grid_frame_refuse_unit(unit, error);
                if (!grid_frame_ask_in_flow(self, ctx, index, geometry, measure, true, out, &unit))
                    return grid_frame_refuse_unit(unit, error);
                return true;
            }
            case LAYOUT_GRID_PENDING_LAYOUT: {
                if (answer.kind != FRAME_ANSWER_LAYOUT)
                    UNREACHABLE("grid child layout returned intrinsic sizes");
                grid_frame_record_layout(self, ctx, pending.value.layout.first, pending.value.layout.second,
                                         answer.layout, false);
                break;
            }
            case LAYOUT_GRID_PENDING_STRETCH: {
                if (answer.kind != FRAME_ANSWER_LAYOUT)
                    UNREACHABLE("a layout question returns a layout");
                fragment_arena_retain(ctx->arena, answer.layout);
                struct fragment_id before =
                    REPLACE(&self->laid_out.at[pending.value.stretch].id, answer.layout);
                fragment_arena_release(ctx->arena, before);
                break;
            }
            case LAYOUT_GRID_PENDING_POSITIONED: {
                struct positioned position = pending.value.positioned;
                const struct style_box_style *style = ctx->tree->style(ctx->tree->self, position.node);
                struct fragment_id_option accepted = positioned_fit_accept(&position.fit, answer, style);
                if (!accepted.some) {
                    *out = grid_frame_ask_positioned(self, ctx, position);
                    return true;
                }
                struct fragment_id id = accepted.value;
                const struct fragment *f = fragment_arena_borrow(ctx->arena, id);
                struct layout_size size = f->size;
                struct layout_rect overflow =
                    fragment_overflow_for_parent(f, ctx->tree->style(ctx->tree->self, f->node));
                bool has_oof = out_of_flows_deref(&f->out_of_flow).count != 0;
                struct placed_child placed = {positioned_offset(&position, size), id};
                grid_frame_place_fragment(self, ctx, placed, overflow, has_oof, false);
                break;
            }
            }
            continue;
        }

        switch (self->phase.kind) {
        case LAYOUT_GRID_PHASE_INITIALIZE: {
            self->refs.arena = (struct fragment_arena_option){true, fragment_arena_clone(ctx->arena)};
            if (!grid_frame_initialize(self, ctx, error))
                return false;
            struct intrinsic_input_option input = grid_frame_container_probe(self, ctx);
            if (input.some) {
                self->pending =
                    (struct layout_grid_pending_option){true, {.kind = LAYOUT_GRID_PENDING_CONTAINER_INLINE}};
                struct question_kind kind = {.kind = QUESTION_KIND_INTRINSIC, .intrinsic = input.value};
                *out = grid_frame_child_question(ctx, ctx->node, kind);
                return true;
            }
            break;
        }
        case LAYOUT_GRID_PHASE_PREPARE_REPEAT:
            if (!grid_frame_prepare_repeat(self, ctx, self->phase.prepare_repeat, error))
                return false;
            break;
        case LAYOUT_GRID_PHASE_PLACE: {
            bool done;
            if (!placement_grid_placement_step(&self->placement.value, ctx->tree, &done, error))
                return false;
            if (done && !grid_frame_start_axis(self, ctx, 0, (struct layout_unit_option){}, &unit))
                return grid_frame_refuse_unit(unit, error);
            break;
        }
        case LAYOUT_GRID_PHASE_SIZE:
        case LAYOUT_GRID_PHASE_PREPARE_ROWS: {
            size_t axis = self->phase.kind == LAYOUT_GRID_PHASE_SIZE ? self->phase.size : 1;
            size_t count = self->placement.value.items.count;
            struct axis_sizing *sizing = &self->axes.at[axis].value;
            struct i64_i64_map_option coverage = self->placement.value.coverage.at[axis];
            struct sizing_progress progress =
                axis_sizing_step(sizing, ctx, axis, count, &self->repeats.at[axis], coverage, budget);
            switch (progress.kind) {
            case SIZING_PROGRESS_CONTINUE:
                break;
            case SIZING_PROGRESS_INITIALIZED:
                if (self->phase.kind == LAYOUT_GRID_PHASE_PREPARE_ROWS) {
                    size_t index = self->phase.prepare_rows;
                    self->phase = (struct layout_grid_phase){.kind = LAYOUT_GRID_PHASE_SIZE, .size = 0};
                    struct frame_step step;
                    if (!grid_frame_measure_column(self, ctx, index, &step, &unit))
                        return grid_frame_refuse_unit(unit, error);
                    *out = step;
                    return true;
                }
                break;
            case SIZING_PROGRESS_REFUSED:
                *error = progress.refused;
                return false;
            case SIZING_PROGRESS_COLLECT: {
                struct frame_step_option question;
                if (!grid_frame_collect(self, ctx, axis, progress.collect, &question, &unit))
                    return grid_frame_refuse_unit(unit, error);
                if (question.some) {
                    *out = question.value;
                    return true;
                }
                break;
            }
            case SIZING_PROGRESS_DONE: {
                struct frame_answer_option answer;
                if (!grid_frame_finish_axis(self, ctx, axis, &answer, &unit))
                    return grid_frame_refuse_unit(unit, error);
                if (answer.some) {
                    *out = (struct frame_step){.kind = FRAME_STEP_FINISH, .finish = answer.value};
                    return true;
                }
                break;
            }
            }
            break;
        }
        case LAYOUT_GRID_PHASE_RECORD_INTRINSIC_ROWS: {
            size_t slot = self->phase.record_intrinsic_rows;
            if (slot < self->inline_contributions.count) {
                struct size_inline_contribution_pair *pair = &self->inline_contributions.at[slot];
                if (pair->second.input.kind == COLUMN_INPUT_ORTHOGONAL) {
                    struct layout_unit initial = pair->second.input.orthogonal.first;
                    struct placement_item item = grid_frame_item(self, pair->first);
                    struct size_range span = grid_frame_range(self, item, 1);
                    const struct axis_sizing *rows = &self->axes.at[1].value;
                    const struct axis_sizing *columns = &self->axes.at[0].value;
                    struct layout_unit row = axis_sizing_area(rows, span).second;
                    struct layout_unit_option fixed_row = axis_sizing_fixed_maximum(rows, span);
                    struct layout_unit_option fixed_column =
                        axis_sizing_fixed_maximum(columns, grid_frame_range(self, item, 0));
                    // Two fixed maxima need no intrinsic fit. A percentage column can become fixed once its
                    // grid has a width.
                    if (!(fixed_row.some && layout_unit_equal(fixed_row.value, row)) || !fixed_column.some)
                        self->inline_contributions.at[slot].second.input = (struct column_input){
                            .kind = COLUMN_INPUT_ORTHOGONAL, .orthogonal = {initial, {true, row}}};
                }
                self->phase = (struct layout_grid_phase){.kind = LAYOUT_GRID_PHASE_RECORD_INTRINSIC_ROWS,
                                                         .record_intrinsic_rows = slot + 1};
            } else {
                self->placement.value.measure_intrinsic_rows = false;
                if (!grid_frame_start_axis(self, ctx, 0, (struct layout_unit_option){}, &unit))
                    return grid_frame_refuse_unit(unit, error);
            }
            break;
        }
        case LAYOUT_GRID_PHASE_REVIEW_INLINE: {
            // CSS Grid §12.1 allows one column repeat per size question.
            if (self->index < self->inline_contributions.count) {
                struct size_inline_contribution_pair *pair = &self->inline_contributions.at[self->index];
                size_t index = pair->first;
                if (pair->second.input.kind != COLUMN_INPUT_CONTENT) {
                    struct frame_step step;
                    if (!grid_frame_measure_column(self, ctx, index, &step, &unit))
                        return grid_frame_refuse_unit(unit, error);
                    *out = step;
                    return true;
                }
                struct min_max_sizes content = pair->second.input.content;
                if (!grid_frame_review_ratio_column(self, ctx, grid_frame_item(self, index), content, &unit))
                    return grid_frame_refuse_unit(unit, error);
                self->index += 1;
            } else {
                self->index = 0;
                self->reviewed_columns = true;
                struct frame_answer_option answer = {};
                if (self->repeat_columns) {
                    if (!grid_frame_start_axis(self, ctx, 0, (struct layout_unit_option){}, &unit))
                        return grid_frame_refuse_unit(unit, error);
                } else if (self->kind.kind == QUESTION_KIND_INTRINSIC) {
                    if (!grid_frame_intrinsic_answer(self, ctx, &answer, &unit))
                        return grid_frame_refuse_unit(unit, error);
                } else if (!grid_frame_finish_axis(self, ctx, 1, &answer, &unit)) {
                    return grid_frame_refuse_unit(unit, error);
                }
                if (answer.some) {
                    *out = (struct frame_step){.kind = FRAME_STEP_FINISH, .finish = answer.value};
                    return true;
                }
            }
            break;
        }
        case LAYOUT_GRID_PHASE_LAYOUT: {
            if (self->index < self->placement.value.items.count) {
                size_t index = self->index;
                struct placement_item item = self->placement.value.items.at[index];
                struct item_geometry geometry;
                if (self->lanes) {
                    if (!grid_frame_lanes_geometry(self, ctx, index, &geometry, &unit))
                        return grid_frame_refuse_unit(unit, error);
                } else if (!grid_frame_layout_geometry(self, ctx, item, index, &geometry, &unit)) {
                    return grid_frame_refuse_unit(unit, error);
                }
                self->index += 1;
                if (index < self->row_measured.count) {
                    struct row_measured_option saved = TAKE(&self->row_measured.at[index]);
                    if (saved.some) {
                        if (grid_frame_try_reuse_row_measured(self, ctx, &saved.value, &geometry)) {
                            grid_frame_record_layout(self, ctx, index, geometry, saved.value.id, true);
                            continue;
                        }
                        fragment_arena_release(ctx->arena, saved.value.id);
                    }
                }
                if (!grid_frame_ask_in_flow(self, ctx, index, geometry, false, false, out, &unit))
                    return grid_frame_refuse_unit(unit, error);
                return true;
            }
            if (self->lanes) {
                struct frame_step_option question;
                if (!grid_frame_align_stack(self, ctx, &question, &unit))
                    return grid_frame_refuse_unit(unit, error);
                if (question.some) {
                    *out = question.value;
                    return true;
                }
            }
            struct writing writing = self->geometry.value.writing;
            self->overflow =
                cold_child_border_box(types_physical_size(writing, grid_frame_logical_size(self)));
            self->index = 0;
            self->phase = (struct layout_grid_phase){.kind = LAYOUT_GRID_PHASE_POSITION};
            break;
        }
        case LAYOUT_GRID_PHASE_POSITION: {
            if (self->index < self->laid_out.count) {
                if (!grid_frame_place_child(self, ctx, self->index, &unit))
                    return grid_frame_refuse_unit(unit, error);
                self->index += 1;
            } else {
                self->index = 0;
                bool has_oof = self->placement.value.out_of_flow.count != 0 || self->positioned.count != 0;
                self->phase = (struct layout_grid_phase){.kind = has_oof ? LAYOUT_GRID_PHASE_OUT_OF_FLOW
                                                                         : LAYOUT_GRID_PHASE_PUBLISH};
            }
            break;
        }
        case LAYOUT_GRID_PHASE_FORWARD: {
            size_t index = self->phase.forward.first;
            bool in_flow = self->phase.forward.second;
            struct placed_child child =
                child_list_get(&self->children, child_list_len(&self->children) - 1).value;
            const struct fragment *fragment = fragment_arena_borrow(ctx->arena, child.fragment);
            struct out_of_flow_list oof = out_of_flows_deref(&fragment->out_of_flow);
            struct out_of_flow entry =
                out_of_flow_forwarded(oof.at[index], child.offset, fragment, ctx->tree);
            size_t oof_len = oof.count;
            PUSH(&self->positioned, entry);
            if (index + 1 < oof_len)
                self->phase = (struct layout_grid_phase){.kind = LAYOUT_GRID_PHASE_FORWARD,
                                                         .forward = {index + 1, in_flow}};
            else if (in_flow)
                self->phase = (struct layout_grid_phase){.kind = LAYOUT_GRID_PHASE_POSITION};
            else
                self->phase = (struct layout_grid_phase){.kind = LAYOUT_GRID_PHASE_OUT_OF_FLOW};
            break;
        }
        case LAYOUT_GRID_PHASE_OUT_OF_FLOW: {
            struct frame_step_option step;
            if (!grid_frame_position_next(self, ctx, &step, &unit))
                return grid_frame_refuse_unit(unit, error);
            if (step.some) {
                *out = step.value;
                return true;
            }
            break;
        }
        case LAYOUT_GRID_PHASE_PUBLISH:
            grid_frame_publish(self, ctx);
            if (self->refs.retained.count == 0) {
                *out = grid_frame_finish_layout(self);
                return true;
            }
            break;
        case LAYOUT_GRID_PHASE_RELEASE: {
            struct fragment_id *id = POP(&self->refs.retained);
            if (!id) {
                *out = grid_frame_finish_layout(self);
                return true;
            }
            fragment_arena_release(ctx->arena, *id);
            break;
        }
        }
    }
    *out = (struct frame_step){.kind = FRAME_STEP_CONTINUE};
    return true;
}

// lib.rs:961-963
bool grid_frame_prepare_for_pool(struct grid_frame *self) {
    return support_prepare_grid_frame_for_pool(self);
}

// lib.rs:965-968
bool grid_frame_recycle(struct grid_frame *self, struct node_key _node, const struct question_kind *kind) {
    (void)_node;
    self->kind = question_kind_clone(kind);
    return true;
}

// lib.rs:970-972
bool grid_frame_allows_cold_inline_dispatch(const struct grid_frame *self) {
    (void)self;
    return true;
}

// lib.rs:974-981
struct frame_answer_layout_refusal_result_option grid_frame_try_answer_inline(
    const struct grid_frame *self, const struct question_kind *kind, const struct step_context *ctx,
    struct job_budget *budget) {
    (void)self;
    return support_try_answer_empty_grid(kind, ctx, budget);
}

// lib.rs:983-991
struct frame_answer_layout_refusal_result_option grid_frame_try_answer_cold_inline(
    const struct grid_frame *self, const struct question_kind *kind, const struct step_context *ctx,
    struct cold_context *cold, struct job_budget *budget) {
    (void)self;
    return simple_inline_try_answer_cold_grid(kind, ctx, cold, budget);
}

// lib.rs:993-997
void grid_frame_finished_children(const struct grid_frame *self, struct completed_children kept) {
    if (self->lanes && self->lanes->recorded)
        completed_children_keep(kept);
}

// lib.rs:999-1009
struct frame_step grid_frame_step(struct grid_frame *self, struct step_context *ctx,
                                  struct job_budget *budget) {
    struct frame_step step;
    struct layout_refusal refusal;
    if (grid_frame_advance(self, ctx, budget, &step, &refusal))
        return step;
    return (struct frame_step){.kind = FRAME_STEP_REFUSE, .refuse = refusal};
}
