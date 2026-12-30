// layout/block/src/lib.rs
#include "layout-block.h"

static struct bool_option block_frame_scan_raw_text(struct text_scan **checkpoint, struct layout_tree *tree,
                                                    struct node_key node);
struct block_frame block_frame_without_places(const struct question_kind *kind);
struct block_frame block_frame_without_inline(const struct question_kind *kind);

// lib.rs:130-135
bool layout_block_block_factory(struct node_key arg0, const struct question_kind *kind,
                                struct solver_frame **out, struct layout_refusal *error) {
    (void)arg0;
    (void)error;
    struct block_frame frame = block_frame_new(kind);
    *out = BOX(block_frame_as_solver_frame(BOX(frame)));
    return true;
}

// lib.rs:379-383
struct block_frame block_frame_new(const struct question_kind *kind) {
    struct block_frame frame = block_frame_without_places(kind);
    frame.flow.follows = measured_block_frame_inline_follows;
    return frame;
}

// lib.rs:386-390
struct block_frame block_frame_without_places(const struct question_kind *kind) {
    struct block_frame frame = block_frame_without_inline(kind);
    frame.flow.inline_ = inline_paragraph;
    return frame;
}

// lib.rs:392-395
struct block_frame block_frame_with_paragraph_clamping(struct block_frame self) {
    self.flow.inline_ = inline_clamped_paragraph;
    return self;
}

// lib.rs:398-403
struct block_frame block_frame_without_inline(const struct question_kind *kind) {
    return (struct block_frame){.flow = measured_block_frame_new(kind)};
}

// lib.rs:405-419
static struct bool_option block_frame_scan_raw_text(struct text_scan **checkpoint, struct layout_tree *tree,
                                                    struct node_key node) {
    if (*checkpoint)
        return text_scan_step(*checkpoint, tree, node);
    struct text_scan scan = {};
    struct bool_option result = text_scan_step(&scan, tree, node);
    if (!result.some)
        *checkpoint = BOX(scan);
    return result;
}

// The scan callback of `measured_block_frame_step_with_text`, which passes its context as `void *`.
static struct bool_option block_frame_scan_raw_text_callback(void *context, struct layout_tree *tree,
                                                             struct node_key node) {
    return block_frame_scan_raw_text(context, tree, node);
}

// lib.rs:423-426
struct block_frame block_frame_with_font_services(struct block_frame self, struct shaper *host) {
    self.flow.font_services = host;
    return self;
}

// lib.rs:435-438
struct block_frame block_frame_with_block_alignment(struct block_frame self) {
    self.flow.justify = &ALIGNMENT;
    return self;
}

// lib.rs:445-458
struct block_frame block_frame_with_inline_policies(
    struct block_frame self,
    struct layout_unit_layout_unit_pair_list (*bands)(struct exclusion_rect_list, struct layout_point,
                                                      struct layout_unit, struct layout_unit,
                                                      struct layout_unit),
    struct balance_policy_option balance) {
    self.flow.shape_bands = bands;
    self.flow.held = balance.some ? (struct any){.at = BOX((struct inline_held){.balance = balance}),
                                                 .kind = ANY_INLINE_HELD}
                                  : (struct any){};
    return self;
}

// lib.rs:528-531
void measured_block_frame_hold(struct measured_block_frame *self, const struct step_context *ctx,
                               struct fragment_id id) {
    fragment_arena_retain(ctx->arena, id);
    PUSH(&measured_block_frame_extras(self)->refs, id);
}

// lib.rs:1026-1042
bool measured_block_frame_place_alignment(const struct measured_block_frame *self,
                                          const struct step_context *ctx, struct node_key n,
                                          struct static_position_rect_option *out,
                                          struct layout_refusal *error) {
    const struct style_box_style *s = ctx->tree->style(ctx->tree->self, n);
    const struct style_box_style *parent = ctx->tree->style(ctx->tree->self, ctx->node);
    *out = (struct static_position_rect_option){};
    if (measured_block_frame_inline_place(self, s)
        || !measured_block_frame_applies(self, (struct block_rule){BLOCK_RULE_PLACE_ALIGNED_ABOUT_ITS_POINT}))
        return true;
    if (self->justify) {
        *out = self->justify->positioned(s, parent, GEOMETRY_Z);
        return true;
    }
    if (flow_requests_alignment(s, parent)) {
        *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_UNLINKED_SOLVER,
                                         .unlinked_solver = TEXT("block alignment")};
        return false;
    }
    return true;
}

// lib.rs:1283-1286
bool block_frame_prepare_for_pool(struct block_frame *self) {
    self->text_checkpoint = nullptr;
    return measured_block_frame_prepare_for_pool(&self->flow);
}

// lib.rs:1287-1290
bool block_frame_recycle(struct block_frame *self, struct node_key node, const struct question_kind *kind) {
    self->text_checkpoint = nullptr;
    return measured_block_frame_recycle(&self->flow, node, kind);
}

// lib.rs:1291-1293
bool block_frame_allows_cold_inline_dispatch(const struct block_frame *self) {
    return measured_block_frame_allows_cold_inline_dispatch(&self->flow);
}

// lib.rs:1294-1296
void block_frame_finished_children(const struct block_frame *self, struct completed_children run) {
    measured_block_frame_finished_children(&self->flow, run);
}

// lib.rs:1297-1299
bool block_frame_resume(struct block_frame *self, const struct saved_children *saved) {
    return measured_block_frame_resume(&self->flow, saved);
}

// lib.rs:1300-1307
struct frame_answer_layout_refusal_result_option block_frame_try_answer_inline(
    const struct block_frame *self, const struct question_kind *kind, const struct step_context *ctx,
    struct job_budget *budget) {
    return measured_block_frame_try_answer_inline(&self->flow, kind, ctx, budget);
}

// lib.rs:1308-1316
struct frame_answer_layout_refusal_result_option block_frame_try_answer_cold_inline(
    const struct block_frame *self, const struct question_kind *kind, const struct step_context *ctx,
    struct cold_context *cold, struct job_budget *budget) {
    return measured_block_frame_try_answer_cold_inline(&self->flow, kind, ctx, cold, budget);
}

// lib.rs:1317-1322
struct frame_step block_frame_step(struct block_frame *self, struct step_context *ctx,
                                   struct job_budget *budget) {
    return measured_block_frame_step_with_text(&self->flow, ctx, budget, block_frame_scan_raw_text_callback,
                                               &self->text_checkpoint);
}
