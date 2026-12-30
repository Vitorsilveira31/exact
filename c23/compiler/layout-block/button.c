// layout/block/src/button.rs
#include "layout-block.h"

// button.rs:14-32
bool button_configure_button_content(struct style_box_style *style, struct slice *error) {
    if (style->leaf_sizing.kind != LEAF_SIZING_INTRINSIC && style->leaf_sizing.kind != LEAF_SIZING_BUTTON) {
        *error = TEXT("button-content-layout");
        return false;
    }
    switch (style->display) {
    case STYLE_DISPLAY_BLOCK:
    case STYLE_DISPLAY_INLINE_BLOCK:
        style->align_content = STYLE_ALIGN_CONTENT_CENTER;
        break;
    case STYLE_DISPLAY_NONE:
    case STYLE_DISPLAY_FLEX:
    case STYLE_DISPLAY_GRID:
    case STYLE_DISPLAY_INLINE_FLEX:
    case STYLE_DISPLAY_INLINE_GRID:
        break;
    default:
        *error = TEXT("button-content-layout");
        return false;
    }
    style->leaf_sizing = (struct leaf_sizing){.kind = LEAF_SIZING_BUTTON};
    return true;
}

// button.rs:38-46
bool button_fits(const struct style_box_style *style, struct style_display_option parent) {
    return (style->display == STYLE_DISPLAY_BLOCK || style->display == STYLE_DISPLAY_FLEX
            || style->display == STYLE_DISPLAY_GRID)
           && length_value_is_auto(style->size.at[0]) && style->float_ == FLOAT_SIDE_NONE
           && !geometry_positioned(style) && parent.some
           && (parent.value == STYLE_DISPLAY_BLOCK || parent.value == STYLE_DISPLAY_INLINE_BLOCK);
}

// button.rs:54-56
struct frame_step button_refused_step(struct button_refused *self, struct step_context *arg1,
                                      struct job_budget *arg2) {
    (void)arg1;
    (void)arg2;
    return (struct frame_step){.kind = FRAME_STEP_REFUSE, .refuse = layout_refusal_clone(self->value)};
}

// button.rs:59-61
struct solver_frame *button_build(bool (*make)(void *context, const struct question_kind *,
                                               struct solver_frame **out, struct layout_refusal *error),
                                  void *context, const struct question_kind *kind) {
    struct solver_frame *frame = nullptr;
    struct layout_refusal refusal = {};
    if (make(context, kind, &frame, &refusal))
        return frame;
    return BOX(button_refused_as_solver_frame(BOX((struct button_refused){.value = refusal})));
}

// button.rs:81-108
struct button_frame button_frame_new(const struct question_kind *kind, bool fits,
                                     bool (*make)(void *context, const struct question_kind *,
                                                  struct solver_frame **out, struct layout_refusal *error),
                                     void *context) {
    const struct constraint_space *space = nullptr;
    if (kind->kind == QUESTION_KIND_LAYOUT || kind->kind == QUESTION_KIND_MEASURE) {
        const struct constraint_space *offered =
            kind->kind == QUESTION_KIND_LAYOUT ? &kind->layout : &kind->measure;
        if (fits && !offered->fragmentainer.some && !offered->fixed.at[0].some
            && constraint_space_inline_offer(offered).some)
            space = offered;
    }
    struct solver_frame *inner = space ? nullptr : button_build(make, context, kind);
    struct fitting *fitting = nullptr;
    if (space)
        fitting = BOX((struct fitting){.space = constraint_space_clone(space),
                                       .measure = kind->kind == QUESTION_KIND_MEASURE,
                                       .make = make,
                                       .make_context = context});
    return (struct button_frame){.inner = inner, .fitting = fitting};
}

// button.rs:119-177
struct frame_step button_frame_step(struct button_frame *self, struct step_context *ctx,
                                    struct job_budget *budget) {
    if (!self->checked) {
        struct layout_refusal reason = {};
        bool checked =
            self->inline_labels
                ? button_scope_check_button_contents_with_inline_labels(ctx->tree, ctx->node, &reason)
                : button_scope_check_button_contents(ctx->tree, ctx->node, &reason);
        if (!checked)
            return (struct frame_step){.kind = FRAME_STEP_REFUSE, .refuse = reason};
        self->checked = true;
    }
    if (!self->inner) {
        struct fitting *fit = self->fitting;
        struct epoch epoch = ctx->tree->epoch(ctx->tree->self, ctx->node);
        struct question_kind kind = {.kind = QUESTION_KIND_INTRINSIC,
                                     .intrinsic = constraint_space_intrinsic_input(&fit->space, epoch)};
        self->inner = button_build(fit->make, fit->make_context, &kind);
    }
    struct frame_step step = self->inner->step(self->inner->self, ctx, budget);
    struct fragment_id id = {};
    if (step.kind == FRAME_STEP_FINISH && step.finish.kind == FRAME_ANSWER_LAYOUT) {
        id = step.finish.layout;
    } else if (step.kind == FRAME_STEP_FINISH && step.finish.kind == FRAME_ANSWER_INTRINSIC
               && self->fitting) {
        struct fitting fitted = *TAKE(&self->fitting);
        struct min_max_sizes sizes = step.finish.intrinsic;
        const struct style_box_style *style = ctx->tree->style(ctx->tree->self, ctx->node);
        const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
        struct constraint_space space = fitted.space;
        struct constraint_space fit = space;
        fit.auto_inline = AUTO_INLINE_FIT_CONTENT;
        struct layout_unit_bool_pair offer = {};
        enum unit_diagnostic error = {};
        if (!geometry_metrics_fit_offer(style, fit, calc, (struct min_max_sizes_option){true, sizes}, &offer,
                                        &error))
            return frame_step_from_unit_diagnostic(error);
        space.fixed.at[0] =
            (struct layout_unit_definite_pair_option){.some = true, .value = {offer.first, {true}}};
        struct question_kind kind = {};
        if (fitted.measure) {
            kind.kind = QUESTION_KIND_MEASURE;
            kind.measure = space;
        } else {
            kind.kind = QUESTION_KIND_LAYOUT;
            kind.layout = space;
        }
        self->inner = button_build(fitted.make, fitted.make_context, &kind);
        return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
    } else {
        return step;
    }
    const struct fragment *fragment = fragment_arena_get(ctx->arena, id);
    if (fragment->baselines.first.some || fragment->baselines.last.some)
        return (struct frame_step){.kind = FRAME_STEP_FINISH,
                                   .finish = {.kind = FRAME_ANSWER_LAYOUT, .layout = id}};
    // A line aligns a button without a baseline at its content box's block end; a flex or grid
    // container still synthesizes one from its border box, so the first baseline stays unset.
    struct fragment button = fragment_clone(fragment);
    button.baselines.last = (struct layout_unit_option){
        .some = true,
        .value = layout_unit_sub_sub(layout_unit_sub_sub(button.size.height, button.padding.bottom),
                                     button.border.bottom)};
    struct fragment_id answer = fragment_arena_insert(ctx->arena, button);
    fragment_arena_release(ctx->arena, id);
    return (struct frame_step){.kind = FRAME_STEP_FINISH,
                               .finish = {.kind = FRAME_ANSWER_LAYOUT, .layout = answer}};
}
