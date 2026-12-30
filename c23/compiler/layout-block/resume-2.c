// layout/block/src/resume.rs
#include "layout-block.h"

static struct resume_step layout_block_resume_resume_finish_layout(struct layout_block_resume_resume *self,
                                                                   const struct step_context *ctx,
                                                                   const struct geometry_metrics *metrics);
static bool layout_block_resume_resume_place_and_advance(
    struct layout_block_resume_resume *self, const struct step_context *ctx,
    const struct geometry_metrics *metrics, const struct style_box_style *cs, struct fragment_id id,
    struct layout_sides m, struct margin_strut strut, bool bfc, struct layout_unit base);

// resume.rs:344-364
static struct resume_step layout_block_resume_resume_finish_layout(struct layout_block_resume_resume *self,
                                                                   const struct step_context *ctx,
                                                                   const struct geometry_metrics *metrics) {
    struct node_key_list children = ctx->tree->children(ctx->tree->self, ctx->node);
    size_t len = children.count;
    struct placed_child_option last = child_list_get(&self->list, len - 1);
    if (!last.some)
        return (struct resume_step){.kind = RESUME_STEP_ABORT};
    const struct style_box_style *last_style = ctx->tree->style(ctx->tree->self, children.at[len - 1]);
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    struct layout_unit_option inner_w = geometry_metrics_inner(metrics, 0);
    if (!inner_w.some)
        return (struct resume_step){.kind = RESUME_STEP_ABORT};
    struct layout_sum_margin_strut_pair_option after =
        resume_flow_after(ctx->arena, last.value, last_style, inner_w.value, calc);
    if (!after.some)
        return (struct resume_step){.kind = RESUME_STEP_ABORT};
    struct layout_sum end_cur = layout_sum_add_unit(after.value.first, geometry_sum(after.value.second));
    struct layout_unit height = geometry_metrics_used(
        metrics, 1, layout_sum_saturate_to_unit(layout_sum_sub_unit(end_cur, metrics->start.y)));
    struct baselines_option baselines =
        resume_compute_baselines(ctx->arena, ctx->tree, children, &self->list);
    if (!baselines.some)
        return (struct resume_step){.kind = RESUME_STEP_ABORT};
    return (struct resume_step){.kind = RESUME_STEP_DONE,
                                .done = {TAKE(&self->list), height, baselines.value}};
}

// resume.rs:366-411
static bool layout_block_resume_resume_place_and_advance(
    struct layout_block_resume_resume *self, const struct step_context *ctx,
    const struct geometry_metrics *metrics, const struct style_box_style *cs, struct fragment_id id,
    struct layout_sides m, struct margin_strut strut, bool bfc, struct layout_unit base) {
    struct layout_unit_option inner = geometry_metrics_inner(metrics, 0);
    if (!inner.some)
        return false;
    struct layout_unit inner_w = inner.value;
    struct layout_unit x = layout_unit_add_add(metrics->start.x, m.left);
    const struct fragment *f = fragment_arena_get(ctx->arena, id);
    bool ok = resume_child_placed_ok(f, cs, m, x, inner_w, metrics->start.x);
    struct layout_unit h = f->size.height;
    struct margin_strut end_strut = f->end_margin_strut;
    struct layout_unit_option bfc_off = f->bfc_block_offset;
    if (!ok)
        return false;
    struct layout_unit lead = geometry_sum(strut);
    if (!bfc && bfc_off.some)
        lead = bfc_off.value;
    struct layout_unit offset_y = layout_unit_add_add(base, lead);
    struct placed_child placed = {.fragment = id, .offset = {x, offset_y}};
    if (self->index < child_list_len(&self->list))
        child_list_replace(&self->list, ctx->arena, self->index, placed);
    else
        child_list_extend(&self->list,
                          LIST_OF(struct fragment_arena_ref_placed_child_pair_list,
                                  (struct fragment_arena_ref_placed_child_pair){ctx->arena, placed}));
    self->cursor =
        layout_sum_add_unit(layout_sum_add_unit(self->cursor, layout_unit_sub_sub(offset_y, base)), h);
    self->pending = geometry_margin(end_strut, m.bottom);
    self->index += 1;
    return true;
}

// resume.rs:415-536
struct resume_step layout_block_resume_resume_step(struct layout_block_resume_resume *self,
                                                   const struct step_context *ctx,
                                                   const struct geometry_metrics *metrics,
                                                   const struct constraint_space *space) {
    struct node_key_list children = ctx->tree->children(ctx->tree->self, ctx->node);
    size_t len = children.count;
    if (self->index == len)
        return layout_block_resume_resume_finish_layout(self, ctx, metrics);
    struct node_key key = children.at[self->index];
    const struct style_box_style *cs = ctx->tree->style(ctx->tree->self, key);
    if (!resume_child_style_ok(cs))
        return (struct resume_step){.kind = RESUME_STEP_ABORT};
    struct layout_unit_option inner = geometry_metrics_inner(metrics, 0);
    if (!inner.some)
        return (struct resume_step){.kind = RESUME_STEP_ABORT};
    struct layout_unit inner_w = inner.value;
    struct layout_sides m;
    enum unit_diagnostic error;
    if (!geometry_block_margins(cs, (struct layout_unit_option){true, inner_w},
                                ctx->tree->calc_table(ctx->tree->self), &m, &error))
        return (struct resume_step){.kind = RESUME_STEP_ERROR, .error = error};
    if (layout_unit_compare(m.top, LAYOUT_UNIT_ZERO) < 0
        || layout_unit_compare(m.bottom, LAYOUT_UNIT_ZERO) < 0)
        return (struct resume_step){.kind = RESUME_STEP_ABORT};
    bool bfc = geometry_separate(cs) || ctx->tree->has_measured_leaf(ctx->tree->self, key);
    struct margin_strut strut = geometry_margin(self->pending, m.top);
    struct layout_unit base = layout_sum_saturate_to_unit(self->cursor);

    // Untouched tail child: check the 4-condition margin-strut early stop or slide.
    if (self->same_len && self->index >= self->end) {
        struct placed_child_option old_opt = child_list_get(&self->list, self->index);
        if (!old_opt.some)
            return (struct resume_step){.kind = RESUME_STEP_ABORT};
        struct placed_child old = old_opt.value;
        const struct fragment *f = fragment_arena_get(ctx->arena, old.fragment);
        struct node_key old_node = f->node;
        struct space_id old_space_id = f->key.first;
        struct layout_unit old_h = f->size.height;
        struct margin_strut old_end = f->end_margin_strut;
        bool old_sc = f->self_collapsing;
        struct layout_unit_option old_bfc_off = f->bfc_block_offset;
        bool old_ok = resume_child_placed_ok(f, cs, m, old.offset.x, inner_w, metrics->start.x);
        if (!node_key_equal(old_node, key) || old_sc || !old_ok)
            return (struct resume_step){.kind = RESUME_STEP_ABORT};
        bool strut_matches =
            bfc || margin_strut_equal(fragment_arena_space(ctx->arena, old_space_id).margin_strut, strut);
        if (strut_matches) {
            struct layout_unit lead = geometry_sum(strut);
            if (!bfc && old_bfc_off.some)
                lead = old_bfc_off.value;
            struct layout_unit offset_y = layout_unit_add_add(base, lead);
            // 4-condition early stop: same length, non-self-collapsing, identical
            // incoming margin strut, and identical block offset -> untouched tail stands.
            if (self->index > 0 && layout_unit_equal(offset_y, old.offset.y))
                return layout_block_resume_resume_finish_layout(self, ctx, metrics);
            struct layout_unit x = layout_unit_add_add(metrics->start.x, m.left);
            struct placed_child placed = {.fragment = old.fragment, .offset = {x, offset_y}};
            child_list_replace(&self->list, ctx->arena, self->index, placed);
            self->cursor = layout_sum_add_unit(
                layout_sum_add_unit(self->cursor, layout_unit_sub_sub(offset_y, base)), old_h);
            self->pending = geometry_margin(old_end, m.bottom);
            self->index += 1;
            return (struct resume_step){.kind = RESUME_STEP_CONTINUE};
        }
        // Margin strut changed into a non-BFC tail child: re-layout this tail child.
    } else if (self->index < self->end) {
        // Inside edited range: reuse previous child if its observed inputs still stand.
        struct fragment_id_option previous = step_context_previous_child(ctx, key);
        if (previous.some) {
            struct fragment_id fragment = previous.value;
            bool strut_matches =
                bfc
                || margin_strut_equal(
                    fragment_arena_space(ctx->arena, fragment_arena_get(ctx->arena, fragment)->key.first)
                        .margin_strut,
                    strut);
            if (strut_matches
                && layout_block_resume_resume_place_and_advance(self, ctx, metrics, cs, fragment, m, strut,
                                                                bfc, base))
                return (struct resume_step){.kind = RESUME_STEP_CONTINUE};
        }
    }

    struct layout_unit avail_w =
        MAX_OF(layout_unit_compare, layout_unit_sub_sub(layout_unit_sub_sub(inner_w, m.left), m.right),
               LAYOUT_UNIT_ZERO);
    struct available block = {.kind = AVAILABLE_MAX_CONTENT};
    if (cs->display == STYLE_DISPLAY_BLOCK
        && constraint_space_needs_orthogonal_fallback(space, ctx->tree->deps(ctx->tree->self, key)))
        block = constraint_space_orthogonal_fallback(space);
    struct constraint_space child_space = constraint_space_default();
    child_space.available.at[0] = (struct available){.kind = AVAILABLE_DEFINITE, .definite = avail_w};
    child_space.available.at[1] = block;
    child_space.percent_basis.at[0] = (struct layout_unit_option){true, inner_w};
    child_space.percent_basis.at[1] = (struct layout_unit_option){};
    child_space.new_formatting_context = bfc;
    child_space.margin_strut = bfc ? (struct margin_strut){} : strut;
    child_space.writing = (struct writing){};
    child_space.env = space->env;
    self->asking = (struct asking_child_option){true, {key, m, strut, bfc, base}};
    return (struct resume_step){
        .kind = RESUME_STEP_ASK,
        .ask = {.solver = layout_block_geometry_solver(cs),
                .node = key,
                .kind = {.kind = QUESTION_KIND_LAYOUT, .layout = child_space}},
    };
}

// resume.rs:538-547
struct resume_step layout_block_resume_resume_receive(struct layout_block_resume_resume *self,
                                                      const struct step_context *ctx,
                                                      const struct geometry_metrics *metrics,
                                                      struct fragment_id id) {
    struct asking_child_option ask = TAKE(&self->asking);
    if (!ask.some)
        return (struct resume_step){.kind = RESUME_STEP_ABORT};
    const struct style_box_style *cs = ctx->tree->style(ctx->tree->self, ask.value.node);
    if (!layout_block_resume_resume_place_and_advance(self, ctx, metrics, cs, id, ask.value.m,
                                                      ask.value.strut, ask.value.bfc, ask.value.base))
        return (struct resume_step){.kind = RESUME_STEP_ABORT};
    return (struct resume_step){.kind = RESUME_STEP_CONTINUE};
}

// resume.rs:553-578
bool measured_block_frame_try_resume(struct measured_block_frame *self, const struct saved_children *saved) {
    if (self->kind != QUESTION_TAG_LAYOUT)
        return false;
    struct child_list_baselines_scroll_content_triple_option resized = saved_children_resized_scroll(saved);
    if (resized.some) {
        struct child_list children = resized.value.first;
        struct block_extras *ex = measured_block_frame_extras(self);
        ex->scroll_content = (struct scroll_content_option){true, resized.value.third};
        ex->shared_chunks = (uint32_t)((child_list_len(&children) + CHUNK_SIZE - 1) / CHUNK_SIZE);
        self->children = children;
        self->baselines = resized.value.second;
        return true;
    }
    struct child_resume_option placements = saved_children_placements(saved);
    struct layout_block_resume_resume_option resumed = {};
    if (placements.some)
        resumed = layout_block_resume_resume_new(placements.value, &self->space);
    if (!resumed.some)
        return false;
    measured_block_frame_extras(self)->resume =
        BOX(layout_block_resume_resume_as_layout_block_resume_resuming(BOX(resumed.value)));
    return true;
}

// resume.rs:582-635
struct frame_step measured_block_frame_step_resume(struct measured_block_frame *self,
                                                   const struct step_context *ctx, bool answering) {
    struct layout_block_resume_resuming *resume = TAKE(&measured_block_frame_extras(self)->resume);
    if (!resume)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    struct resume_step step;
    if (answering) {
        if (!ctx->child.some)
            UNREACHABLE("called `Option::unwrap()` on a `None` value");
        if (!ctx->child.value.ok)
            UNREACHABLE("resumed block child answer");
        struct frame_answer answer = ctx->child.value.value;
        if (answer.kind != FRAME_ANSWER_LAYOUT)
            UNREACHABLE("internal error: entered unreachable code");
        step = resume->receive(resume->self, ctx, &self->metrics, answer.layout);
    } else {
        step = resume->step(resume->self, ctx, &self->metrics, &self->space);
    }
    switch (step.kind) {
    case RESUME_STEP_CONTINUE:
        measured_block_frame_extras(self)->resume = resume;
        self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_RESUME};
        return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
    case RESUME_STEP_ASK:
        measured_block_frame_extras(self)->resume = resume;
        self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_RESUME_ANSWER};
        return (struct frame_step){.kind = FRAME_STEP_ASK, .ask = step.ask};
    case RESUME_STEP_DONE:
        self->children = step.done.first;
        self->height = step.done.second;
        self->baselines = step.done.third;
        self->has_content = true;
        self->adjoins = false;
        self->independent = true;
        self->measured = true;
        self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_PUBLISH};
        return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
    case RESUME_STEP_ERROR:
        return frame_step_from_unit_diagnostic(step.error);
    default:
        self->children = child_list_with_hint(ctx->tree->children(ctx->tree->self, ctx->node).count);
        self->index = 0;
        self->cursor = layout_sum_add_unit(LAYOUT_SUM_ZERO, self->metrics.start.y);
        self->pending = (struct margin_strut){};
        self->has_content = false;
        self->adjoins = !self->separate && layout_unit_equal(self->metrics.start.y, LAYOUT_UNIT_ZERO);
        if (self->adjoins)
            self->pending = self->leading;
        self->baselines = (struct baselines){};
        self->overflow = (struct layout_rect){};
        self->independent = false;
        self->measured = true;
        self->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_CHILDREN};
        return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
    }
}
