// layout/block/src/inline.rs
#include "layout-block.h"

// inline.rs:116-139
struct inline_paragraph inline_start(struct measured_block_frame *f, const struct step_context *ctx,
                                     struct node_key_option text) {
    struct layout_unit y =
        f->adjoins ? measured_block_frame_cursor(f)
                   : layout_unit_add_add(measured_block_frame_cursor(f), geometry_sum(f->pending));
    uint32_t run_index = f->inline_run_index;
    f->inline_run_index = f->inline_run_index + 1;
    f->own_text = false;
    f->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_INLINE};
    struct inline_paragraph p = inline_paragraph_new(ctx, geometry_point(f->metrics.start.x, y), text,
                                                     measured_block_frame_intrinsic(f), run_index,
                                                     measured_block_frame_walk(f).count == 0);
    if (measured_block_frame_intrinsic(f)) {
        p.leading_float_run = TAKE(&f->float_run);
        p.leading_float_peak = TAKE(&f->float_run_peak);
    }
    return p;
}

// inline.rs:141-143
void inline_paragraph(struct measured_block_frame *f, const struct step_context *ctx,
                      struct node_key_option text) {
    struct inline_paragraph paragraph = inline_start(f, ctx, text);
    f->paragraph = BOX(inline_paragraph_as_inline_phase(BOX(paragraph)));
}

// inline.rs:147-157
void inline_clamped_paragraph(struct measured_block_frame *f, const struct step_context *ctx,
                              struct node_key_option text) {
    struct inline_paragraph paragraph = inline_start(f, ctx, text);
    struct u32_option limit = ctx->tree->paragraph_limit(ctx->tree->self, ctx->node);
    if (limit.some) {
        struct clamped_paragraph clamped = {paragraph, limit.value};
        f->paragraph = BOX(clamped_paragraph_as_inline_phase(BOX(clamped)));
    } else {
        f->paragraph = BOX(inline_paragraph_as_inline_phase(BOX(paragraph)));
    }
}

struct inline_step inline_paragraph_finish_pass(struct inline_paragraph *self, struct measured_block_frame *f,
                                               const struct step_context *ctx);

// inline.rs:160-180
struct inline_step clamped_paragraph_step(struct clamped_paragraph *self, struct measured_block_frame *frame,
                                          const struct step_context *ctx, struct job_budget *budget,
                                          struct bool_option (*scan)(void *context, struct layout_tree *,
                                                                     struct node_key),
                                          void *context) {
    struct inline_paragraph *paragraph = &self->first;
    // A word of a hidden line counts for the least width, up to the widest line shown.
    bool least = measured_block_frame_intrinsic(frame) && paragraph->min_pass;
    bool last = !least && paragraph->committed == (size_t)self->second;
    if (last && !paragraph->emit.some)
        return inline_paragraph_finish_pass(paragraph, frame, ctx);
    struct inline_step step = inline_paragraph_own_step(paragraph, frame, ctx, budget, scan, context);
    if (least) {
        struct min_max_sizes *sizes = &frame->intrinsics;
        sizes->min_content = MIN_OF(layout_unit_compare, sizes->min_content, sizes->max_content);
    }
    return step;
}

// inline.rs:184-192
struct inline_step inline_paragraph_inline_phase_step(
    struct inline_paragraph *self, struct measured_block_frame *f, const struct step_context *ctx,
    struct job_budget *budget,
    struct bool_option (*scan)(void *context, struct layout_tree *, struct node_key), void *context) {
    return inline_paragraph_own_step(self, f, ctx, budget, scan, context);
}

void inline_paragraph_anonymous_text(struct inline_paragraph *self, const struct step_context *ctx,
                                     struct node_key node);

// inline.rs:195-270
struct inline_paragraph inline_paragraph_new(const struct step_context *ctx, struct layout_point start,
                                             struct node_key_option text, bool intrinsic, uint32_t run_index,
                                             bool walk_empty) {
    struct inline_paragraph p = {
        .items = preparation_batch_shaper_collect_items(fragment_arena_clone(ctx->arena)),
        .minimum_items = intrinsic
                             ? BOX(preparation_batch_shaper_collect_items(fragment_arena_clone(ctx->arena)))
                             : nullptr,
        .root_style = inline_baseline(ctx->tree->text_style(ctx->tree->self, ctx->node)),
        .styles = nullptr,
        .moving = nullptr,
        .stack = {},
        .atomic = {},
        .shrink = {},
        .float_ = {},
        .intrinsic_float = {},
        .inline_floats = {},
        .leading_float_run = {{LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO}},
        .leading_float_peak = LAYOUT_UNIT_ZERO,
        .text_cursor = {},
        .fragments = {},
        .arena = fragment_arena_clone(ctx->arena),
        .piece_indices = {},
        .prepared = {},
        .preparing = nullptr,
        .job = {},
        .min_pass = false,
        .has_varying_atomic = false,
        .min_filter = {},
        .intrinsic_width = LAYOUT_UNIT_ZERO,
        .shaper = {},
        .waiting = false,
        .configured = 0,
        .source = 0,
        .committed = 0,
        .line_start = {},
        .bands_before = {},
        .start = start,
        .initialized = false,
        .moved = false,
        .emit = {},
        .box_edges = {},
        .shifts = {},
        .vertical_calc = {},
        .deferred = {},
        .placing = {},
        .balanced = nullptr,
        .opener = !text.some,
        .inline_met = text.some,
        .run_index = run_index,
        .plain_cacheable = true,
        .text_digest = 0,
        .deferred_text = {},
    };
    if (text.some) {
        struct node_key node = text.value;
        if (ctx->inline_cache && walk_empty && node_key_equal(node, ctx->node)
            && ctx->tree->children(ctx->tree->self, ctx->node).count == 0) {
            struct slice_text_version_option_text_source_id_ref_triple source =
                ctx->tree->text_source(ctx->tree->self, node);
            p.text_digest =
                inline_cache_mix_text_node(0, node, ctx->tree->epoch(ctx->tree->self, node), source.second);
            p.source = source.first.length;
            p.deferred_text = (struct node_key_option){true, node};
            p.initialized = true;
        } else {
            inline_paragraph_anonymous_text(&p, ctx, node);
        }
    }
    return p;
}

// inline.rs:272-276
struct style_text_style_list inline_paragraph_styles_slice(struct inline_paragraph *self) {
    if (self->styles)
        return *self->styles;
    return (struct style_text_style_list){.at = &self->root_style, .count = 1, .room = 1};
}

// inline.rs:277-283
struct style_text_style_list *inline_paragraph_styles_mut(struct inline_paragraph *self) {
    if (!self->styles)
        self->styles = BOX(LIST_OF(struct style_text_style_list, style_text_style_clone(&self->root_style)));
    OWN(&self->styles, style_text_style_list_clone(*self->styles));
    return self->styles;
}

// inline.rs:287-292
bool inline_paragraph_styles_full(struct inline_paragraph *self) {
    return self->moving != nullptr
           || (self->styles && self->styles->count >= 1024 && self->styles->room - self->styles->count < 2);
}

// inline.rs:295-306
void inline_paragraph_move_styles(struct inline_paragraph *self) {
    struct style_text_style_list *moving = TAKE(&self->moving);
    struct style_text_style_list *styles = inline_paragraph_styles_mut(self);
    if (!moving) {
        moving = BOX(TAKE(styles));
        // Vec::with_capacity(2 * styles.len()): the larger place has room for twice the styles it takes.
        list_grow((void **)&styles->at, &styles->room, 0, 2 * moving->count, sizeof *styles->at);
    }
    uint32_t take = moving->count < 256 ? moving->count : 256;
    struct style_text_style_list chunk = {moving->at, take, take};
    EXTEND(styles, chunk);
    moving->at += take;
    moving->count -= take;
    if (moving->count > 0)
        self->moving = moving;
}

// inline.rs:307-313
void inline_paragraph_text(struct inline_paragraph *self, struct slice s, size_t style) {
    items_items_push_text(&self->items, s, self->source, style);
    if (self->minimum_items)
        items_items_push_text(self->minimum_items, s, self->source, style);
    self->source += s.length;
}

// inline.rs:314-319
void inline_paragraph_push(struct inline_paragraph *self, struct items_item_kind k, size_t style) {
    items_items_push(&self->items, items_item_kind_clone(&k), (struct size_range){self->source, self->source},
                     style);
    if (self->minimum_items)
        items_items_push(self->minimum_items, k, (struct size_range){self->source, self->source}, style);
}

// inline.rs:320-328
void inline_paragraph_bidi(struct inline_paragraph *self, const struct step_context *ctx, struct node_key n,
                           size_t style, bool opening) {
    struct style_text_style_list styles = inline_paragraph_styles_slice(self);
    enum unicode_bidi mode = styles.at[style].unicode_bidi;
    enum types_direction dir = ctx->tree->style(ctx->tree->self, n)->writing.direction;
    items_items_push_bidi_edge(&self->items, mode, dir, opening, self->source, style);
    if (self->minimum_items)
        items_items_push_bidi_edge(self->minimum_items, mode, dir, opening, self->source, style);
}

// inline.rs:329-344
size_t inline_paragraph_intern_style(struct inline_paragraph *self, struct style_text_style style,
                                     bool reusable) {
    if (reusable) {
        struct style_text_style_list styles = inline_paragraph_styles_slice(self);
        if (styles.count > 0 && style_text_style_equal(&styles.at[0], &style)
            && !size_size_layout_unit_x2_pair_list_map_has(self->box_edges, 0))
            return 0;
        size_t last = styles.count - 1;
        if (last > 0 && style_text_style_equal(&styles.at[last], &style)
            && !size_size_layout_unit_x2_pair_list_map_has(self->box_edges, last))
            return last;
    }
    struct style_text_style_list *styles = inline_paragraph_styles_mut(self);
    size_t index = styles->count;
    PUSH(styles, style);
    return index;
}

// inline.rs:346-363
void inline_paragraph_anonymous_text(struct inline_paragraph *self, const struct step_context *ctx,
                                     struct node_key node) {
    size_t style = 0;
    if (!node_key_equal(node, ctx->node))
        style = inline_paragraph_intern_style(
            self, inline_baseline(ctx->tree->text_style(ctx->tree->self, node)), true);
    if (style != 0)
        self->plain_cacheable = false;
    struct slice_text_version_option_text_source_id_ref_triple source =
        ctx->tree->text_source(ctx->tree->self, node);
    self->text_digest = inline_cache_mix_text_node(self->text_digest, node,
                                                   ctx->tree->epoch(ctx->tree->self, node), source.second);
    self->text_cursor = (struct node_key_size_size_triple_option){true, {node, 0, style}};
}

// inline.rs:364-414
bool inline_paragraph_next_node(struct inline_paragraph *self, struct measured_block_frame *f,
                                const struct step_context *ctx,
                                struct bool_option (*scan)(void *context, struct layout_tree *,
                                                           struct node_key),
                                void *context, struct flow_child *out, struct layout_refusal *error) {
    struct inline_span *top = LAST(self->stack);
    if (top) {
        struct node_key_list children = ctx->tree->children(ctx->tree->self, top->node);
        bool some = top->next < children.count;
        struct node_key n = some ? children.at[top->next] : (struct node_key){};
        top->next += 1;
        *out = some ? (struct flow_child){.kind = FLOW_CHILD_BOX, .box = n}
                    : (struct flow_child){.kind = FLOW_CHILD_END};
        return true;
    }
    struct flow_child peeked = measured_block_frame_peek(f, ctx, scan, context);
    if (peeked.kind == FLOW_CHILD_BOX) {
        struct node_key n = peeked.box;
        const struct style_box_style *s = ctx->tree->style(ctx->tree->self, n);
        // A positioned box of either level is in the run whose
        // in-flow inline content stands before it or follows it:
        // its hypothetical static box sits on a line (CSS 2.2
        // §10.3.7).
        bool opened = geometry_positioned(s) && TAKE(&self->opener);
        bool kept = self->inline_met
                    && measured_block_frame_applies(
                        f, (struct block_rule){.kind = BLOCK_RULE_INLINE_BEFORE_PLACE_KEEPS_IT});
        bool placed = geometry_positioned(s) && (opened || kept);
        bool decided = kept || (opened && (f->follows != nullptr || measured_block_frame_inline_place(f, s)));
        if (geometry_positioned(s) && !decided) {
            // The look-ahead decides, reading a sibling a step; a
            // frame registered without it refuses the box by name.
            if (!f->follows) {
                *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_UNLINKED_SOLVER,
                                                 .unlinked_solver = TEXT("place")};
                return false;
            }
            struct bool_option follows = f->follows(f, ctx);
            if (!follows.some) {
                *out = (struct flow_child){.kind = FLOW_CHILD_ADVANCED};
                return true;
            }
            placed = follows.value;
        }
        bool keep_float = measured_block_frame_intrinsic(f) && !geometry_positioned(s)
                          && s->float_ != FLOAT_SIDE_NONE && self->inline_met;
        if (!geometry_is_inline(s) && !placed && !keep_float && s->display != STYLE_DISPLAY_NONE) {
            *out = (struct flow_child){.kind = FLOW_CHILD_END};
            return true;
        }
        self->inline_met |= geometry_is_inline(s);
        measured_block_frame_bump(f);
        *out = (struct flow_child){.kind = FLOW_CHILD_BOX, .box = n};
        return true;
    }
    if (peeked.kind == FLOW_CHILD_TEXT)
        self->inline_met = true;
    *out = peeked;
    return true;
}
