// layout/block/src/position.rs
#include "layout-block.h"

// position.rs:7-67
struct frame_step measured_block_frame_position_step(struct measured_block_frame *self,
                                                     const struct step_context *ctx) {
    struct block_extras *extras = measured_block_frame_extras(self);
    if (!positioned_box_waiting(extras->position)) {
        struct out_of_flow *next = POP_FRONT(&extras->pending_oof);
        if (!next) {
            extras->position = nullptr;
            self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_PUBLISH};
            return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
        }
        struct out_of_flow e = *next;
        const struct style_box_style *style = ctx->tree->style(ctx->tree->self, ctx->node);
        const struct style_box_style *child = ctx->tree->style(ctx->tree->self, e.node);
        bool contains = e.containing_block.some || self->space.layout_root
                        || !ctx->tree->parent(ctx->tree->self, ctx->node).some
                        || style_box_style_contains_positioned(style, child->position);
        // Column contents are a cut of the flow: the columns solver,
        // which knows the container's size, positions what they hold.
        if (!contains || measured_block_frame_column_content(self)) {
            PUSH(&extras->exported, e);
            return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
        }
        struct positioning_container_layout_sides_pair containing =
            positioned_box_containing_block(e, style, style_box_style_padding_edge_inset(style),
                                            measured_block_frame_border_box_size(self, style->writing));
        struct positioning_container cb = containing.first;
        struct layout_sides cl = containing.second;
        // The viewport scrolls, except under a fixed box.
        bool viewport = !ctx->tree->parent(ctx->tree->self, ctx->node).some && !e.containing_block.some
                        && child->position != STYLE_POSITION_FIXED;
        if (viewport && !cb.scrolls.some)
            cb.scrolls = (struct bool_x2_option){true, writing_reversed_physical_axes(style->writing)};
        struct positioned_box position;
        enum unit_diagnostic error;
        if (!positioned_box_new_with_clearance(e, layout_block_geometry_solver(child), cb, cl,
                                               self->space.env, ctx->tree, &position, &error))
            return frame_step_from_unit_diagnostic(error);
        positioned_box_install(position, &extras->position);
    }
    struct positioned_step step = positioned_box_step(extras->position, ctx);
    if (step.kind == POSITIONED_STEP_ASK)
        return (struct frame_step){.kind = FRAME_STEP_ASK, .ask = step.ask};
    measured_block_frame_place(self, ctx, step.place.first, step.place.second);
    return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
}

// position.rs:69-194
struct frame_step measured_block_frame_publish(struct measured_block_frame *self,
                                               const struct step_context *ctx, struct job_budget *budget) {
    if (measured_block_frame_intrinsic(self)) {
        struct min_max_sizes sizes;
        enum unit_diagnostic error;
        if (!geometry_metrics_inline_contribution_for(
                &self->metrics, ctx->tree->style(ctx->tree->self, ctx->node), &self->space,
                ctx->tree->calc_table(ctx->tree->self), self->intrinsics, &sizes, &error))
            return frame_step_from_unit_diagnostic(error);
        return (struct frame_step){.kind = FRAME_STEP_FINISH,
                                   .finish = {.kind = FRAME_ANSWER_INTRINSIC, .intrinsic = sizes}};
    }
    struct block_extras *ex = self->extras;
    // Insertion retains the shared list a chunk at a time. Account for
    // those references even when this turn skipped all child questions.
    if (ex && ex->shared_chunks) {
        uint32_t paid = budget->remaining < ex->shared_chunks ? budget->remaining : ex->shared_chunks;
        job_budget_charge(budget, paid);
        ex->shared_chunks -= paid;
        if (budget->remaining == 0)
            return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
    }
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, ctx->node);
    struct layout_size size = measured_block_frame_border_box_size(self, style->writing);
    struct lines_id_option lines = {};
    if (self->lines) {
        struct lines_id_option published = self->lines->publish(self->lines->self, ctx->arena, budget);
        if (!published.some)
            return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
        self->lines = nullptr;
        lines = published;
    }
    bool collapsing = !self->separate && !self->has_content && geometry_metrics_empty(&self->metrics);
    struct margin_strut end = {};
    if (collapsing)
        end = geometry_join(self->leading, self->pending);
    else if (measured_block_frame_margin_probe(self))
        end = self->leading;
    else if (!self->separate && !self->cleared_end_margin && geometry_metrics_can_collapse_end(&self->metrics)
             && geometry_metrics_ends_at(&self->metrics, self->height, self->cursor))
        end = self->pending;
    struct exclusion_space_id_option out = {};
    if (!self->separate)
        out = measured_block_frame_exclusion_id(self, ctx);
    struct layout_rect overflow;
    struct scroll_geometry *scroll;
    struct scroll_content_option content = measured_block_frame_scroll_content(self);
    if (types_writing_mode_is_vertical(style->writing.mode)) {
        struct layout_rect_scroll_geometry_shared_pair pair = logical_rebuild_vertical_overflow_and_scroll(
            content, style, size, &self->children, ctx->arena, ctx->tree);
        overflow = pair.first;
        scroll = pair.second;
    } else {
        scroll = nullptr;
        if (content.some) {
            struct bool_x2 reverse = measured_block_frame_applies(
                                         self, (struct block_rule){.kind = BLOCK_RULE_RIGHT_TO_LEFT_OVERFLOW})
                                         ? writing_reversed_physical_axes(style->writing)
                                         : (struct bool_x2){};
            scroll = scroll_content_finish(content.value, style, size, reverse);
        }
        if (!scroll)
            measured_block_frame_include_overflow(self, cold_child_border_box(size), (struct layout_point){});
        overflow = scroll ? scroll_geometry_border_overflow(*scroll, size) : self->overflow;
    }
    struct out_of_flow_list exported = ex ? TAKE(&ex->exported) : (struct out_of_flow_list){};
    struct fragment fragment = fragment_default();
    fragment.node = ctx->node;
    fragment.key = ctx->key.value;
    fragment.size = size;
    fragment.lines = lines;
    fragment.children = REPLACE(&self->children, child_list_default());
    fragment.padding = self->metrics.padding;
    fragment.border = style->display != STYLE_DISPLAY_NONE ? style->border : (struct layout_sides){};
    fragment.baselines = self->baselines;
    fragment.overflow = overflow;
    fragment.scroll = scroll;
    struct layout_unit bfc = self->resolved_leading;
    if (self->space.bfc_offset.some && self->kind == QUESTION_TAG_LAYOUT)
        bfc = self->space.bfc_offset.value.y;
    fragment.bfc_block_offset = (struct layout_unit_option){true, bfc};
    fragment.self_collapsing = collapsing;
    fragment.end_margin_strut = end;
    fragment.exclusions_out = out;
    fragment.out_of_flow = out_of_flows_from_out_of_flow_list(exported);
    if (self->metrics.size.at[1].some && layout_unit_equal(self->metrics.size.at[1].value, self->height)
        && self->metrics.definite.at[1])
        fragment.proof = HEIGHT_PROOF_DEFINITE;
    else if (self->measured)
        fragment.proof = HEIGHT_PROOF_MEASURED;
    else
        fragment.proof = HEIGHT_PROOF_UNPROVED;
    fragment.provisional = ctx->provisional;
    struct fragment_id id = fragment_arena_insert(ctx->arena, fragment);
    if (lines.some)
        fragment_arena_release_lines(ctx->arena, lines.value);
    if (ex && ex->refs.count) {
        ex->root = (struct fragment_id_option){true, id};
        self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_RELEASE};
        return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
    }
    return (struct frame_step){.kind = FRAME_STEP_FINISH,
                               .finish = {.kind = FRAME_ANSWER_LAYOUT, .layout = id}};
}
