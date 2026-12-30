// layout/block/src/lib.rs
#include "layout-block.h"

struct frame_step measured_block_frame_step_with_text(
    struct measured_block_frame *self, struct step_context *ctx, struct job_budget *budget,
    struct bool_option (*scan)(void *context, struct layout_tree *, struct node_key), void *context);

// lib.rs:1070-1174
struct frame_step measured_block_frame_next(struct measured_block_frame *self, const struct step_context *ctx,
                                            struct bool_option (*scan)(void *context, struct layout_tree *,
                                                                       struct node_key),
                                            void *context) {
    if (measured_block_frame_margin_probe(self) && !self->adjoins) {
        self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_PUBLISH};
        return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
    }
    struct flow_child peeked = {.kind = FLOW_CHILD_TEXT, .text = ctx->node};
    if (!self->own_text)
        peeked = measured_block_frame_peek(self, ctx, scan, context);
    struct node_key_option text = {};
    if (peeked.kind == FLOW_CHILD_TEXT)
        text = (struct node_key_option){true, peeked.text};
    bool opens;
    if (peeked.kind == FLOW_CHILD_BOX && !geometry_is_inline(ctx->tree->style(ctx->tree->self, peeked.box))) {
        struct bool_option answer = measured_block_frame_opens_line(self, ctx, peeked.box);
        if (!answer.some)
            return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
        opens = answer.value;
    } else if (peeked.kind == FLOW_CHILD_BOX) {
        opens = true;
    } else {
        opens = text.some;
    }
    if (opens) {
        self->independent = false;
        if (!self->inline_)
            return (struct frame_step){
                .kind = FRAME_STEP_REFUSE,
                .refuse = {.kind = LAYOUT_REFUSAL_UNLINKED_SOLVER, .unlinked_solver = TEXT("inline")}};
        self->inline_(self, ctx, text);
        return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
    }
    struct node_key n = {};
    switch (peeked.kind) {
    case FLOW_CHILD_BOX:
        n = peeked.box;
        break;
    case FLOW_CHILD_END:
        measured_block_frame_complete_flow(self, ctx);
        return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
    case FLOW_CHILD_ADVANCED:
        return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
    case FLOW_CHILD_TEXT:
        UNREACHABLE("a text child opens a line");
    }
    const struct style_box_style *s = ctx->tree->style(ctx->tree->self, n);
    if (measured_block_frame_walk(self).count)
        self->independent = false;
    measured_block_frame_bump(self);
    if (s->display == STYLE_DISPLAY_NONE) {
        self->independent = false;
        return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
    }
    if (!self->justify && !measured_block_frame_intrinsic(self)
        && flow_requests_alignment(s, ctx->tree->style(ctx->tree->self, ctx->node)))
        return (struct frame_step){
            .kind = FRAME_STEP_REFUSE,
            .refuse = {.kind = LAYOUT_REFUSAL_UNLINKED_SOLVER, .unlinked_solver = TEXT("block alignment")}};
    self->preceding_block |= !geometry_positioned(s) && s->float_ == FLOAT_SIDE_NONE;
    if (geometry_positioned(s)) {
        self->independent = false;
        if (!measured_block_frame_intrinsic(self)) {
            const struct style_box_style *parent = ctx->tree->style(ctx->tree->self, ctx->node);
            struct writing writing = parent->writing;
            struct layout_unit_option inner = geometry_metrics_inner(&self->metrics, 0);
            struct static_position_rect_option aligned = {};
            if (self->justify && inner.some)
                aligned = self->justify->positioned(s, parent, inner.value);
            struct layout_unit x = self->metrics.start.x;
            if (inner.some && writing.direction == TYPES_DIRECTION_RTL && !aligned.some)
                x = layout_unit_add_add(self->metrics.start.x, inner.value);
            struct layout_unit below = self->adjoins ? LAYOUT_UNIT_ZERO : geometry_sum(self->pending);
            struct layout_point at =
                geometry_point(x, layout_unit_add_add(measured_block_frame_cursor(self), below));
            PUSH(&measured_block_frame_extras(self)->pending_oof,
                 {.node = n, .static_position = at, .static_writing = writing, .static_rect = aligned});
        }
    } else if (measured_block_frame_intrinsic(self)) {
        self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_INTRINSIC, .intrinsic = n};
        return measured_block_frame_ask_intrinsic(self, ctx, n);
    } else {
        if (self->independent) {
            bool scroll = measured_block_frame_scroll_content(self).some;
            bool quirks = self->quirks_percentage_heights;
            self->independent = resume_reusable_row(s, scroll)
                                && (!scroll || resume_independent_height(ctx->tree, n, s, quirks));
        }
        self->after_block |= s->float_ == FLOAT_SIDE_NONE;
        struct layout_block_flow_child made = layout_block_flow_child_default();
        enum unit_diagnostic error = {};
        if (!layout_block_flow_child_new(self, ctx, n, &made, &error))
            return frame_step_from_unit_diagnostic(error);
        if (self->child)
            *self->child = made;
        else
            self->child = BOX(made);
        self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_FLOW};
    }
    return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
}

// lib.rs:1179-1280
struct frame_step measured_block_frame_advance(
    struct measured_block_frame *self, struct step_context *ctx, struct job_budget *budget,
    struct bool_option (*scan)(void *context, struct layout_tree *, struct node_key), void *context) {
    if (self->extras) {
        struct bubble *b = FIRST(self->extras->bubbles);
        if (b) {
            const struct fragment *child = fragment_arena_borrow(ctx->arena, b->fragment);
            struct out_of_flow_list boxes = out_of_flows_deref(&child->out_of_flow);
            struct out_of_flow forwarded =
                out_of_flow_forwarded(boxes.at[b->index], b->offset, child, ctx->tree);
            PUSH(&self->extras->pending_oof, forwarded);
            b->index++;
            if (b->index == boxes.count)
                REMOVE(&self->extras->bubbles, 0, 1);
            return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
        }
    }
    switch (self->phase.kind) {
    case LAYOUT_BLOCK_PHASE_INIT:
        return measured_block_frame_init(self, ctx, scan, context);
    case LAYOUT_BLOCK_PHASE_RESUME:
        return measured_block_frame_step_resume(self, ctx, false);
    case LAYOUT_BLOCK_PHASE_RESUME_ANSWER:
        return measured_block_frame_step_resume(self, ctx, true);
    case LAYOUT_BLOCK_PHASE_NATURAL_WIDTH: {
        if (!ctx->child.some || !ctx->child.value.ok)
            UNREACHABLE("a natural width waits for its answer");
        struct frame_answer answer = ctx->child.value.value;
        if (answer.kind != FRAME_ANSWER_INTRINSIC)
            UNREACHABLE("a natural width is answered by an intrinsic size");
        enum unit_diagnostic error = {};
        if (!measured_block_frame_set_natural_width(self, ctx, answer.intrinsic, &error))
            return frame_step_from_unit_diagnostic(error);
        self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_CHILDREN};
        break;
    }
    case LAYOUT_BLOCK_PHASE_MAX_MEASURE: {
        if (!ctx->child.some || !ctx->child.value.ok)
            UNREACHABLE("a max measure waits for its answer");
        struct frame_answer answer = ctx->child.value.value;
        if (answer.kind != FRAME_ANSWER_LAYOUT)
            UNREACHABLE("a max measure is answered by a layout");
        struct fragment *natural = fragment_arena_get(ctx->arena, answer.layout);
        struct writing writing = ctx->tree->style(ctx->tree->self, ctx->node)->writing;
        struct layout_unit used = geometry_metrics_used(&self->metrics, 0, LAYOUT_UNIT_ZERO);
        if (layout_unit_compare(types_logical_size(writing, natural->size).at[0], used) <= 0) {
            if (!ctx->key.some)
                UNREACHABLE("a layout has a key");
            struct fragment fresh = fragment_clone(natural);
            fresh.key = ctx->key.value;
            return (struct frame_step){
                .kind = FRAME_STEP_FINISH,
                .finish = {.kind = FRAME_ANSWER_LAYOUT, .layout = fragment_arena_insert(ctx->arena, fresh)}};
        }
        self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_CHILDREN};
        break;
    }
    case LAYOUT_BLOCK_PHASE_CHILDREN:
        return measured_block_frame_next(self, ctx, scan, context);
    case LAYOUT_BLOCK_PHASE_FLOW: {
        struct layout_block_flow_child *child = TAKE(&self->child);
        struct frame_step step = layout_block_flow_child_step(child, self, ctx);
        // Keep the allocated `Child` box for reuse by subsequent children.
        self->child = child;
        return step;
    }
    case LAYOUT_BLOCK_PHASE_INLINE: {
        struct inline_phase *paragraph = TAKE(&self->paragraph);
        struct inline_step step = paragraph->step(paragraph->self, self, ctx, budget, scan, context);
        if (step.kind == INLINE_STEP_DONE) {
            self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_CHILDREN};
            break;
        }
        self->paragraph = paragraph;
        return step.work;
    }
    case LAYOUT_BLOCK_PHASE_INTRINSIC: {
        struct node_key n = self->phase.intrinsic;
        if (!ctx->child.some || !ctx->child.value.ok)
            UNREACHABLE("an intrinsic child is answered");
        struct frame_answer answer = ctx->child.value.value;
        struct min_max_sizes v = {};
        if (answer.kind == FRAME_ANSWER_INTRINSIC) {
            v = answer.intrinsic;
        } else {
            struct writing parent_writing = ctx->tree->style(ctx->tree->self, ctx->node)->writing;
            struct layout_unit inline_sz =
                types_logical_size(parent_writing, fragment_arena_borrow(ctx->arena, answer.layout)->size)
                    .at[0];
            v = (struct min_max_sizes){.min_content = inline_sz, .max_content = inline_sz};
        }
        enum unit_diagnostic error = {};
        if (!measured_block_frame_record_intrinsic_child(self, ctx, n, v, &error))
            return frame_step_from_unit_diagnostic(error);
        self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_CHILDREN};
        break;
    }
    case LAYOUT_BLOCK_PHASE_ALIGN_CONTENT: {
        struct content_alignment_alignment alignment = TAKE(&measured_block_frame_extras(self)->alignment);
        if (content_alignment_alignment_step(&alignment, self, ctx))
            measured_block_frame_after_flow(self, ctx);
        measured_block_frame_extras(self)->alignment = alignment;
        break;
    }
    case LAYOUT_BLOCK_PHASE_POSITION:
        return measured_block_frame_position_step(self, ctx);
    case LAYOUT_BLOCK_PHASE_PUBLISH:
        return measured_block_frame_publish(self, ctx, budget);
    case LAYOUT_BLOCK_PHASE_RELEASE: {
        struct block_extras *ex = measured_block_frame_extras(self);
        struct fragment_id *id = POP(&ex->refs);
        if (id) {
            fragment_arena_release(ctx->arena, *id);
            break;
        }
        return (struct frame_step){.kind = FRAME_STEP_FINISH,
                                   .finish = {.kind = FRAME_ANSWER_LAYOUT, .layout = TAKE(&ex->root).value}};
    }
    }
    return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
}

// lib.rs:1326-1336
bool measured_block_frame_prepare_for_pool(struct measured_block_frame *self) {
    if (self->held.at)
        return false;
    self->arena = (struct fragment_arena_option){};
    self->extras = nullptr;
    self->lines = nullptr;
    self->paragraph = nullptr;
    child_list_drop(&self->children);
    self->children = child_list_default();
    return true;
}

// lib.rs:1337-1352
bool measured_block_frame_recycle(struct measured_block_frame *self, struct node_key _node,
                                  const struct question_kind *kind) {
    (void)_node;
    struct measured_block_frame fresh = measured_block_frame_new(kind);
    fresh.justify = self->justify;
    fresh.quirks_percentage_heights = self->quirks_percentage_heights;
    fresh.shape_bands = self->shape_bands;
    fresh.inline_ = self->inline_;
    fresh.follows = self->follows;
    fresh.font_services = TAKE(&self->font_services);
    fresh.child = TAKE(&self->child);
    // The assignment drops the old frame and its children, as the Rust does.
    measured_block_frame_drop(self);
    child_list_drop(&self->children);
    *self = fresh;
    return true;
}

// lib.rs:1353-1364
struct frame_answer_layout_refusal_result_option measured_block_frame_try_answer_inline(
    const struct measured_block_frame *self, const struct question_kind *kind, const struct step_context *ctx,
    struct job_budget *budget) {
    (void)self;
    return geometry_try_answer_empty_block(kind, ctx, budget);
}

// lib.rs:1365-1372
bool measured_block_frame_allows_cold_inline_dispatch(const struct measured_block_frame *self) {
    // Simple block layout only forwards the immediate parent's basis.
    return !self->quirks_percentage_heights;
}

// lib.rs:1373-1381
void measured_block_frame_finished_children(const struct measured_block_frame *self,
                                            struct completed_children run) {
    if (!self->independent)
        return;
    struct scroll_content_option content = measured_block_frame_scroll_content(self);
    if (content.some)
        completed_children_keep_scroll(run, content.value, self->baselines);
    else
        completed_children_keep(run);
}

// lib.rs:1382-1384
bool measured_block_frame_resume(struct measured_block_frame *self, const struct saved_children *saved) {
    return measured_block_frame_try_resume(self, saved);
}

// lib.rs:1385-1397
struct frame_answer_layout_refusal_result_option measured_block_frame_try_answer_cold_inline(
    const struct measured_block_frame *self, const struct question_kind *kind, const struct step_context *ctx,
    struct cold_context *cold, struct job_budget *budget) {
    (void)self;
    return simple_inline_try_answer_cold_block(kind, ctx, cold, budget);
}

// The scan of `step`, which reads no text.
static struct bool_option scan_none(void *context, struct layout_tree *tree, struct node_key node) {
    (void)context;
    (void)tree;
    (void)node;
    return (struct bool_option){true, false};
}

// lib.rs:1398-1400
struct frame_step measured_block_frame_step(struct measured_block_frame *self, struct step_context *ctx,
                                            struct job_budget *budget) {
    return measured_block_frame_step_with_text(self, ctx, budget, scan_none, nullptr);
}

// lib.rs:1404-1439
struct frame_step measured_block_frame_step_with_text(
    struct measured_block_frame *self, struct step_context *ctx, struct job_budget *budget,
    struct bool_option (*scan)(void *context, struct layout_tree *, struct node_key), void *context) {
    uint32_t steps = 0;
    while (budget->remaining > 0 && steps < 64) {
        steps++;
        uint32_t before = budget->remaining;
        struct frame_step result = measured_block_frame_advance(self, ctx, budget, scan, context);
        if (before == budget->remaining)
            job_budget_charge(budget, 1);
        if (result.kind != FRAME_STEP_CONTINUE)
            return result;
    }
    return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
}

// The releases of a list of fragments, which the arena frees a step at a time.
struct fragment_release_steps {
    struct fragment_steps steps;
    struct fragment_arena arena;
    struct fragment_id_list ids;
    uint32_t next;
};

static bool fragment_release_step(void *context) {
    struct fragment_release_steps *release = context;
    if (release->next == release->ids.count)
        return false;
    fragment_arena_release(&release->arena, release->ids.at[release->next++]);
    return true;
}

// A list of more than eight fragments is released a step at a time from the arena's queue; a shorter
// one is released now.
static void release_fragments_later(const struct fragment_arena *arena, struct fragment_id_list ids) {
    if (ids.count <= 8) {
        EACH (id, ids)
            fragment_arena_release(arena, *id);
        return;
    }
    struct fragment_release_steps *release = NEW(struct fragment_release_steps);
    release->steps = (struct fragment_steps){release, fragment_release_step};
    release->arena = fragment_arena_clone(arena);
    release->ids = ids;
    fragment_arena_queue(arena, &release->steps);
}

// lib.rs:1441-1463
void measured_block_frame_drop(struct measured_block_frame *self) {
    if (!self->arena.some)
        return;
    const struct fragment_arena *arena = &self->arena.value;
    struct block_extras *ex = self->extras;
    if (ex) {
        // A frame that ends before its release phase holds a reference for each child it placed, and
        // its lines: the arena takes them, one a step.
        if (ex->refs.count)
            release_fragments_later(arena, TAKE(&ex->refs));
        struct fragment_id_option root = TAKE(&ex->root);
        if (root.some)
            fragment_arena_release(arena, root.value);
        struct exclusion_space_id_option owned = TAKE(&ex->owned_exclusions);
        if (owned.some)
            fragment_arena_release_exclusions(arena, owned.value);
    }
    if (self->lines)
        self->lines->retire(self->lines->self, arena);
}
