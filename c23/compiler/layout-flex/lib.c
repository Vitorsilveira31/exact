// layout/flex/src/lib.rs
#include "layout-flex.h"

static bool flex_frame_check_nested_scroll_break(struct layout_tree *tree, struct node_key node);
static struct frame_step_option flex_frame_init_state(struct flex_frame *self, const struct step_context *ctx,
                                                      const struct style_box_style *parent);
static struct frame_step flex_frame_step_intrinsic(struct intrinsic *frame, const struct step_context *ctx,
                                                   struct job_budget *budget, uint32_t limit);

const struct layout_flex_links MEASURED_LINKS = {LAYOUT_FLEX_FLEX_MODE_FAST, box_children_measured, nullptr};

// Dropping a `Box<dyn Resuming>` drops its `Resume`, whose list releases the fragments it holds.
static void flex_frame_drop_resume(struct layout_flex_resume_resuming *resume) {
    if (resume)
        child_list_drop(&((struct layout_flex_resume_resume *)resume->self)->list);
}

// lib.rs:57-62
struct flex_frame flex_frame_new(const struct question_kind *kind, const struct layout_flex_links *links) {
    struct flex_frame frame = {};
    frame.state.kind = LAYOUT_FLEX_STATE_INITIAL;
    frame.state.initial.first = question_kind_clone(kind);
    frame.links = links;
    return frame;
}

// lib.rs:64-65 (`FlexFrame::is_nested_row`, the closure of `check_nested_scroll_break` and `init_state`)
static bool flex_frame_is_nested_row(const struct style_box_style *s) {
    return s->display == STYLE_DISPLAY_FLEX && style_box_style_is_scroll_container(s)
           && s->align_items == STYLE_ALIGN_ITEMS_BASELINE;
}

// lib.rs:66-80
static bool flex_frame_check_nested_scroll_break(struct layout_tree *tree, struct node_key node) {
    struct node_key_option parent = tree->parent(tree->self, node);
    if (!parent.some || !flex_frame_is_nested_row(tree->style(tree->self, parent.value)))
        return false;
    bool forced = false;
    struct node_key_list kids = tree->children(tree->self, node);
    EACH (n, kids) {
        const struct style_box_style *s = tree->style(tree->self, *n);
        const struct column_style *columns = style_box_style_column_style(s);
        if (s->display != STYLE_DISPLAY_NONE
            && (columns->breaks.at[0] == COLUMN_BREAK_FORCE || columns->breaks.at[1] == COLUMN_BREAK_FORCE)) {
            forced = true;
            break;
        }
    }
    if (!forced)
        return false;
    struct node_key_option ancestor = tree->parent(tree->self, node);
    while (ancestor.some) {
        if (style_box_style_establishes_columns(tree->style(tree->self, ancestor.value)))
            return true;
        ancestor = tree->parent(tree->self, ancestor.value);
    }
    return false;
}

// lib.rs:83-131
static struct frame_step_option flex_frame_init_state(struct flex_frame *self, const struct step_context *ctx,
                                                      const struct style_box_style *parent) {
    if (self->state.kind != LAYOUT_FLEX_STATE_INITIAL)
        return (struct frame_step_option){};
    if (flex_frame_is_nested_row(parent) && flex_frame_check_nested_scroll_break(ctx->tree, ctx->node)) {
        struct layout_refusal refusal = {
            LAYOUT_REFUSAL_UNSUPPORTED_FRAGMENTATION,
            .unsupported_fragmentation = TEXT("forced breaks inside nested baseline-aligned scrolling rows")};
        return (struct frame_step_option){true, {.kind = FRAME_STEP_REFUSE, .refuse = refusal}};
    }
    switch (self->state.initial.first.kind) {
    case QUESTION_KIND_LAYOUT:
    case QUESTION_KIND_MEASURE: {
        const struct constraint_space *kept = self->state.initial.first.kind == QUESTION_KIND_LAYOUT
                                                  ? &self->state.initial.first.layout
                                                  : &self->state.initial.first.measure;
        struct constraint_space space = *kept;
        struct flex_scratch scratch = TAKE(&self->state.initial.second);
        struct layout_flex_resume_resuming *resume = TAKE(&self->state.initial.third);
        struct layout layout = {};
        enum unit_diagnostic error;
        if (!layout_new_with_scratch(ctx->node, parent, space, ctx, self->links, resume,
                                     self->links->children(ctx->node), scratch, &layout, &error))
            return (struct frame_step_option){true, frame_step_from_unit_diagnostic(error)};
        self->state.kind = LAYOUT_FLEX_STATE_LAYOUT;
        self->state.layout = layout;
        break;
    }
    case QUESTION_KIND_INTRINSIC: {
        struct intrinsic_input input = self->state.initial.first.intrinsic;
        struct intrinsic frame = {};
        enum unit_diagnostic error;
        if (!intrinsic_new(ctx->node, input, ctx, self->links->children(ctx->node), &frame, &error))
            return (struct frame_step_option){true, frame_step_from_unit_diagnostic(error)};
        struct flex_scratch scratch = TAKE(&self->state.initial.second);
        self->state.kind = LAYOUT_FLEX_STATE_INTRINSIC;
        self->state.intrinsic.first = BOX(frame);
        self->state.intrinsic.second = scratch;
        break;
    }
    }
    return (struct frame_step_option){};
}

// lib.rs:134-153
static struct frame_step flex_frame_step_intrinsic(struct intrinsic *frame, const struct step_context *ctx,
                                                   struct job_budget *budget, uint32_t limit) {
    uint32_t steps = 0;
    while (steps < limit && job_budget_charge(budget, 1)) {
        steps += 1;
        struct frame_step step = intrinsic_step(frame, ctx, budget);
        if (step.kind != FRAME_STEP_CONTINUE)
            return step;
    }
    return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
}

// lib.rs:157-166
bool flex_frame_prepare_for_pool(struct flex_frame *self) {
    struct flex_scratch scratch = {};
    switch (self->state.kind) {
    case LAYOUT_FLEX_STATE_LAYOUT:
        scratch = layout_take_scratch(&self->state.layout);
        layout_drop(&self->state.layout);
        break;
    case LAYOUT_FLEX_STATE_INITIAL:
        scratch = TAKE(&self->state.initial.second);
        flex_frame_drop_resume(self->state.initial.third);
        break;
    case LAYOUT_FLEX_STATE_POOLED:
        scratch = TAKE(&self->state.pooled);
        break;
    case LAYOUT_FLEX_STATE_INTRINSIC:
        scratch = TAKE(&self->state.intrinsic.second);
        break;
    }
    self->state.kind = LAYOUT_FLEX_STATE_POOLED;
    self->state.pooled = scratch;
    return true;
}

// lib.rs:167-174
bool flex_frame_recycle(struct flex_frame *self, struct node_key _node, const struct question_kind *kind) {
    (void)_node;
    struct flex_scratch scratch = {};
    switch (self->state.kind) {
    case LAYOUT_FLEX_STATE_POOLED:
        scratch = TAKE(&self->state.pooled);
        break;
    case LAYOUT_FLEX_STATE_INITIAL:
        scratch = TAKE(&self->state.initial.second);
        flex_frame_drop_resume(self->state.initial.third);
        break;
    case LAYOUT_FLEX_STATE_LAYOUT:
        layout_drop(&self->state.layout);
        break;
    case LAYOUT_FLEX_STATE_INTRINSIC:
        break;
    }
    self->state.kind = LAYOUT_FLEX_STATE_INITIAL;
    self->state.initial.first = question_kind_clone(kind);
    self->state.initial.second = scratch;
    self->state.initial.third = nullptr;
    return true;
}

// lib.rs:175-179
void flex_frame_finished_children(const struct flex_frame *self, struct completed_children run) {
    if (self->state.kind == LAYOUT_FLEX_STATE_LAYOUT && self->state.layout.independent)
        completed_children_keep(run);
}

// lib.rs:180-189
bool flex_frame_resume(struct flex_frame *self, const struct saved_children *saved) {
    if (self->state.kind != LAYOUT_FLEX_STATE_INITIAL
        || self->state.initial.first.kind != QUESTION_KIND_LAYOUT)
        return false;
    const struct constraint_space *space = &self->state.initial.first.layout;
    struct child_resume_option placements = saved_children_placements(saved);
    struct layout_flex_resume_resume_option resume = {};
    if (placements.some)
        resume = layout_flex_resume_resume_new(placements.value, space);
    flex_frame_drop_resume(self->state.initial.third);
    self->state.initial.third =
        resume.some ? BOX(layout_flex_resume_resume_as_layout_flex_resume_resuming(BOX(resume.value)))
                    : nullptr;
    return resume.some;
}

// lib.rs:190-192
bool flex_frame_allows_cold_inline_dispatch(const struct flex_frame *self) {
    return self->links->mode == LAYOUT_FLEX_FLEX_MODE_FAST;
}

// lib.rs:193-204
struct frame_answer_layout_refusal_result_option flex_frame_try_answer_cold_inline(
    const struct flex_frame *self, const struct question_kind *kind, const struct step_context *ctx,
    struct cold_context *cold, struct job_budget *budget) {
    if (self->links->mode != LAYOUT_FLEX_FLEX_MODE_FAST)
        return (struct frame_answer_layout_refusal_result_option){};
    return entry_try_answer_simple_flex(kind, ctx, cold, budget);
}

// lib.rs:205-222
struct frame_step flex_frame_step(struct flex_frame *self, struct step_context *ctx,
                                  struct job_budget *budget) {
    uint32_t limit = 64;
    const struct style_box_style *parent = ctx->tree->style(ctx->tree->self, ctx->node);
    if (self->state.kind == LAYOUT_FLEX_STATE_INITIAL) {
        if (!job_budget_charge(budget, 1))
            return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
        limit -= 1;
        struct frame_step_option early = flex_frame_init_state(self, ctx, parent);
        if (early.some)
            return early.value;
    }
    switch (self->state.kind) {
    case LAYOUT_FLEX_STATE_INITIAL:
    case LAYOUT_FLEX_STATE_POOLED:
        UNREACHABLE("flex frame stepped while it holds no layout");
    case LAYOUT_FLEX_STATE_LAYOUT:
        return layout_step(&self->state.layout, ctx, parent, budget, limit);
    case LAYOUT_FLEX_STATE_INTRINSIC:
        return flex_frame_step_intrinsic(self->state.intrinsic.first, ctx, budget, limit);
    }
    UNREACHABLE("flex frame state is not one of its kinds");
}

// lib.rs:271-283
bool layout_flex_measured_flex_factory(struct node_key arg0, const struct question_kind *kind,
                                       struct solver_frame **out, struct layout_refusal *error) {
    (void)arg0;
    (void)error;
    *out = BOX(flex_frame_as_solver_frame(BOX(flex_frame_new(kind, &MEASURED_LINKS))));
    return true;
}
