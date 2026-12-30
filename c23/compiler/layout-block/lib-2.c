// layout/block/src/lib.rs
#include "layout-block.h"

// lib.rs:741-748
void measured_block_frame_baseline(struct measured_block_frame *self, struct layout_unit_option first,
                                   struct layout_unit_option last, struct layout_unit y) {
    if (!self->baselines.first.some)
        self->baselines.first = first.some
                                    ? (struct layout_unit_option){true, layout_unit_add_add(y, first.value)}
                                    : (struct layout_unit_option){};
    if (last.some)
        self->baselines.last = (struct layout_unit_option){true, layout_unit_add_add(y, last.value)};
}

// lib.rs:750-883
struct frame_step measured_block_frame_init(struct measured_block_frame *self, const struct step_context *ctx,
                                            struct bool_option (*scan)(void *context, struct layout_tree *,
                                                                       struct node_key),
                                            void *context) {
    // Block flow lays out anonymous column contents unbroken, at the column width; the columns crate
    // cuts the columns from it.
    if (self->space.fragmentainer.some) {
        struct fragmentainer offer = self->space.fragmentainer.value;
        if (!break_rules_equal(offer.break_rules, BREAK_RULES_COLUMN_CONTENT)
            || !layout_unit_equal(offer.available_block, LAYOUT_UNIT_MAX) || self->space.incoming_break.some)
            return (struct frame_step){.kind = FRAME_STEP_REFUSE,
                                       .refuse = {.kind = LAYOUT_REFUSAL_UNSUPPORTED_SPACE}};
    } else if (self->space.incoming_break.some) {
        return (struct frame_step){.kind = FRAME_STEP_REFUSE,
                                   .refuse = {.kind = LAYOUT_REFUSAL_UNSUPPORTED_SPACE}};
    }
    const struct style_box_style *s = ctx->tree->style(ctx->tree->self, ctx->node);
    if (s->display == STYLE_DISPLAY_NONE) {
        // CSS Display 3 §2.6: no box; reached only as a job's root.
        self->arena = (struct fragment_arena_option){true, fragment_arena_clone(ctx->arena)};
        self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_PUBLISH};
        return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
    }
    // Collapsible white space alone starts no anonymous block (CSS Text 3 §4.1.1).
    struct bool_option own_text = scan(context, ctx->tree, ctx->node);
    if (!own_text.some)
        return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
    self->own_text = own_text.value;
    self->arena = (struct fragment_arena_option){true, fragment_arena_clone(ctx->arena)};
    bool column_content = measured_block_frame_column_content(self);
    struct geometry_metrics metrics = {};
    enum unit_diagnostic error = {};
    if (column_content) {
        if (self->space.available.at[0].kind != AVAILABLE_DEFINITE)
            return (struct frame_step){.kind = FRAME_STEP_REFUSE,
                                       .refuse = {.kind = LAYOUT_REFUSAL_UNSUPPORTED_SPACE}};
        metrics = geometry_metrics_column_content(self->space.available.at[0].definite);
    } else if (!geometry_metrics_new(s, &self->space, ctx->tree->calc_table(ctx->tree->self), &metrics,
                                     &error)) {
        return frame_step_from_unit_diagnostic(error);
    }
    self->metrics = metrics;
    struct size_containment_option size = style_box_style_size_containment(s);
    if (measured_block_frame_intrinsic(self) && size.some) {
        self->intrinsics =
            min_max_sizes_fixed(size.value.inline_.some ? size.value.inline_.value : GEOMETRY_Z);
        self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_PUBLISH};
        return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
    }
    self->separate = !ctx->tree->parent(ctx->tree->self, ctx->node).some || self->space.new_formatting_context
                     || column_content || geometry_separate(s);
    size_t children_len = ctx->tree->children(ctx->tree->self, ctx->node).count;
    bool leaf = children_len == 0;
    if (!self->separate && (!leaf || self->own_text) && self->space.exclusions.some) {
        struct exclusion_space_id id = self->space.exclusions.value;
        struct layout_point origin = measured_block_frame_origin(self);
        uint8_t sides = self->space.adjoining_floats;
        struct block_extras *ex = measured_block_frame_extras(self);
        ex->adjoining_floats = sides;
        struct exclusion_space inherited = fragment_arena_exclusions(ctx->arena, id);
        ex->bands_from = inherited.bands_from;
        struct exclusion_rect_list rects = inherited.rects;
        EACH (rect, rects)
            block_extras_record_edges(ex, *rect, origin.y);
        ex->rects = rects;
    }
    self->leading = self->space.margin_strut;
    self->resolved_leading = geometry_sum(self->leading);
    self->cursor = layout_sum_add_unit(LAYOUT_SUM_ZERO, self->metrics.start.y);
    self->adjoins = !self->separate && layout_unit_equal(self->metrics.start.y, GEOMETRY_Z);
    if (self->adjoins)
        self->pending = self->leading;
    if (!column_content) {
        if (style_box_style_is_scroll_container(s)) {
            if (measured_block_frame_scroll_content(self).some) {
                self->height = geometry_metrics_used(&self->metrics, 1, GEOMETRY_Z);
                self->has_content = true;
                self->independent = true;
                self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_PUBLISH};
                return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
            }
            measured_block_frame_extras(self)->scroll_content =
                (struct scroll_content_option){true, scroll_content_default()};
        }
        struct content_alignment_alignment alignment = content_alignment_alignment_new(s);
        if (content_alignment_alignment_is_active(&alignment))
            measured_block_frame_extras(self)->alignment = alignment;
    }
    bool can_independent =
        self->kind == QUESTION_TAG_LAYOUT && !self->own_text && !column_content && children_len > 0
        && (resume_container(&self->metrics, s, &self->space, self->separate)
            || resume_scroll_container(ctx->tree, ctx->node, &self->metrics, s, &self->space));
    if (self->extras && self->extras->resume) {
        if (can_independent) {
            self->independent = true;
            self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_RESUME};
            return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
        }
        measured_block_frame_extras(self)->resume = nullptr;
    }
    self->independent = can_independent;
    self->children = child_list_with_hint(children_len);
    self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_CHILDREN};
    bool simple_leaf = leaf && !size.some;
    if (simple_leaf && !self->own_text) {
        if (!measured_block_frame_intrinsic(self) && !self->metrics.size.at[0].some) {
            struct min_max_sizes empty = min_max_sizes_fixed(self->metrics.edges.at[0]);
            if (!measured_block_frame_set_natural_width(self, ctx, empty, &error))
                return frame_step_from_unit_diagnostic(error);
        }
        measured_block_frame_complete_flow(self, ctx);
    } else if (simple_leaf && self->kind == QUESTION_TAG_MEASURE
               && self->space.available.at[0].kind == AVAILABLE_DEFINITE && !self->space.exclusions.some
               && length_value_is_auto(s->size.at[0]) && !self->space.fixed.at[0].some
               && !s->aspect_ratio.some) {
        struct constraint_space maximum = constraint_space_clone(&self->space);
        maximum.available.at[0] = (struct available){.kind = AVAILABLE_MAX_CONTENT};
        self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_MAX_MEASURE};
        return measured_block_frame_ask_box(self, ctx, ctx->node, maximum);
    } else if (!measured_block_frame_intrinsic(self)
               && !geometry_metrics_width_without_content(&self->metrics).some) {
        self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_NATURAL_WIDTH};
        return measured_block_frame_natural_width_question(ctx, ctx->node, &self->space, &self->metrics);
    }
    return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
}

// lib.rs:884-912
struct frame_step measured_block_frame_natural_width_question(const struct step_context *ctx,
                                                              struct node_key node,
                                                              const struct constraint_space *space,
                                                              const struct geometry_metrics *metrics) {
    bool has_kw = style_box_style_uses_intrinsic_keyword(ctx->tree->style(ctx->tree->self, node), 0);
    bool deferred_edges =
        metrics->grows.at[0] && space->orthogonal_flow && !constraint_space_padding_basis(space).some;
    struct intrinsic_input input =
        constraint_space_intrinsic_input(space, ctx->tree->epoch(ctx->tree->self, node));
    // A ratio must see the same fitted height when measuring its content minimum as when laying out the box.
    input.definite_block =
        metrics->grows.at[0] && space->stretch_fit.at[1].some
            ? metrics->size.at[1]
            : (space->fixed.at[1].some ? (struct layout_unit_option){true, space->fixed.at[1].value.first}
                                       : (struct layout_unit_option){});
    input.ignore_preferred_inline_size = space->ignore_own_size.at[0] || has_kw;
    input.ignore_inline_bounds =
        space->ignore_own_bounds.at[0] || has_kw || deferred_edges || space->stretch_fit.at[0].some;
    return (struct frame_step){.kind = FRAME_STEP_ASK,
                               .ask = {.solver = SOLVER_BLOCK,
                                       .node = node,
                                       .kind = {.kind = QUESTION_KIND_INTRINSIC, .intrinsic = input}}};
}

// lib.rs:913-927
bool measured_block_frame_set_natural_width(struct measured_block_frame *self, const struct step_context *ctx,
                                            struct min_max_sizes sizes, enum unit_diagnostic *error) {
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, ctx->node);
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    struct constraint_space space = self->space;
    struct layout_unit_bool_pair width = {};
    if (!geometry_metrics_resolve_natural_width(&self->metrics, style, &space, calc, sizes, &width, error))
        return false;
    space.fixed.at[0] =
        (struct layout_unit_definite_pair_option){true, {width.first, {.value = width.second}}};
    struct geometry_metrics metrics = {};
    if (!geometry_metrics_new(style, &space, calc, &metrics, error))
        return false;
    self->metrics = metrics;
    return true;
}

// lib.rs:929-958
void measured_block_frame_complete_flow(struct measured_block_frame *self, const struct step_context *ctx) {
    struct layout_sum end = self->cursor;
    if ((self->separate || geometry_metrics_measures_end_margin(&self->metrics) || self->cleared_end_margin)
        && !self->adjoins)
        end = layout_sum_add_unit(end, geometry_sum(self->pending));
    if (self->separate && self->extras)
        end =
            MAX_OF(layout_sum_compare, end, layout_sum_add_unit(LAYOUT_SUM_ZERO, self->extras->float_bottom));
    self->height = geometry_metrics_used(
        &self->metrics, 1, layout_sum_saturate_to_unit(layout_sum_sub_unit(end, self->metrics.start.y)));
    struct layout_unit overhang =
        MAX_OF(layout_unit_compare,
               layout_sum_saturate_to_unit(layout_sum_sub_unit(end, self->metrics.start.y)), GEOMETRY_Z);
    struct layout_unit free = layout_sum_saturate_to_unit(layout_sum_sub_unit(
        layout_sum_sub_unit(layout_sum_add_unit(LAYOUT_SUM_ZERO, self->height), self->metrics.edges.at[1]),
        overhang));
    if (self->extras && content_alignment_alignment_begin(&self->extras->alignment, free))
        self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_ALIGN_CONTENT};
    else
        measured_block_frame_after_flow(self, ctx);
}

// lib.rs:959-989
void measured_block_frame_after_flow(struct measured_block_frame *self, const struct step_context *ctx) {
    struct writing writing = ctx->tree->style(ctx->tree->self, ctx->node)->writing;
    if (types_writing_mode_is_vertical(writing.mode)) {
        struct layout_size parent_physical = measured_block_frame_border_box_size(self, writing);
        struct out_of_flow_list pending = {};
        if (self->extras)
            pending = TAKE(&self->extras->pending_oof);
        logical_finalize_vertical_flow(writing, parent_physical, &self->children, &pending, ctx->arena,
                                       ctx->tree);
        if (pending.count)
            measured_block_frame_extras(self)->pending_oof = pending;
    }
    if (self->extras && self->extras->pending_oof.count)
        self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_POSITION};
    else
        self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_PUBLISH};
}

// lib.rs:992-1014
// Visit at most one contents edge per frame step. Its anonymous text precedes its element children in the
// parent's flow (CSS Display 3 §2.5).
struct flow_child measured_block_frame_peek(struct measured_block_frame *self, const struct step_context *ctx,
                                            struct bool_option (*scan)(void *context, struct layout_tree *,
                                                                       struct node_key),
                                            void *context) {
    struct node_key_size_pair_list walk = measured_block_frame_walk(self);
    struct node_key_size_pair *last = LAST(walk);
    struct node_key parent = last ? last->first : ctx->node;
    size_t i = last ? last->second : self->index;
    struct node_key_list kids = ctx->tree->children(ctx->tree->self, parent);
    if (i >= kids.count) {
        if (!walk.count)
            return (struct flow_child){.kind = FLOW_CHILD_END};
        POP(&measured_block_frame_extras(self)->walk);
        return (struct flow_child){.kind = FLOW_CHILD_ADVANCED};
    }
    struct node_key n = kids.at[i];
    if (ctx->tree->style(ctx->tree->self, n)->display != STYLE_DISPLAY_CONTENTS)
        return (struct flow_child){.kind = FLOW_CHILD_BOX, .box = n};
    struct bool_option renders = scan(context, ctx->tree, n);
    if (!renders.some)
        return (struct flow_child){.kind = FLOW_CHILD_ADVANCED};
    measured_block_frame_bump(self);
    PUSH(&measured_block_frame_extras(self)->walk, ((struct node_key_size_pair){n, 0}));
    if (!renders.value)
        return (struct flow_child){.kind = FLOW_CHILD_ADVANCED};
    return (struct flow_child){.kind = FLOW_CHILD_TEXT, .text = n};
}

// lib.rs:1019-1021
// Whether a positioned box's hypothetical static box is inline-level (CSS 2.2 §10.3.7): it opens an inline run
// where none is open, its place decided with the run's lines. A line that holds only such boxes is a phantom
// line (CSS 2 §9.4.2).
bool measured_block_frame_inline_place(const struct measured_block_frame *self,
                                       const struct style_box_style *s) {
    return geometry_positioned(s) && s->hypothetical_inline
           && measured_block_frame_applies(self,
                                           (struct block_rule){.kind = BLOCK_RULE_INLINE_STATIC_POSITION});
}

// lib.rs:1050-1063
// Whether a positioned child met outside an inline run opens one: an inline-level one does, and a block-level
// one that inline content follows, which is then in that content's run. The look-ahead is selected at
// registration: without it a frame with an inline phase opens a run whose phase refuses the box by name, and a
// frame without one refuses the content that follows where it meets it. Nothing while the look-ahead has
// siblings to read.
struct bool_option measured_block_frame_opens_line(struct measured_block_frame *self,
                                                   const struct step_context *ctx, struct node_key n) {
    const struct style_box_style *s = ctx->tree->style(ctx->tree->self, n);
    if (measured_block_frame_intrinsic(self) || !geometry_positioned(s))
        return (struct bool_option){true, false};
    if (measured_block_frame_inline_place(self, s))
        return (struct bool_option){true, true};
    if (self->follows) {
        if (measured_block_frame_applies(self, (struct block_rule){.kind = BLOCK_RULE_PLACE_OPENS_ITS_RUN}))
            return self->follows(self, ctx);
        return (struct bool_option){true, false};
    }
    return (struct bool_option){true, self->inline_ != nullptr};
}

// lib.rs:1064-1069
void measured_block_frame_bump(struct measured_block_frame *self) {
    struct node_key_size_pair *last = self->extras ? LAST(self->extras->walk) : nullptr;
    if (last)
        last->second += 1;
    else
        self->index += 1;
}
