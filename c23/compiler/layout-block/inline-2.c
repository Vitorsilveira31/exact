// layout/block/src/inline.rs
#include "layout-block.h"

// Paragraph methods that inline.c defines but the header does not declare.
struct style_text_style_list inline_paragraph_styles_slice(struct inline_paragraph *self);
struct style_text_style_list *inline_paragraph_styles_mut(struct inline_paragraph *self);
bool inline_paragraph_styles_full(struct inline_paragraph *self);
void inline_paragraph_move_styles(struct inline_paragraph *self);
size_t inline_paragraph_intern_style(struct inline_paragraph *self, struct style_text_style style,
                                     bool reusable);
void inline_paragraph_anonymous_text(struct inline_paragraph *self, const struct step_context *ctx,
                                     struct node_key node);
bool inline_paragraph_next_node(struct inline_paragraph *self, struct measured_block_frame *f,
                                const struct step_context *ctx,
                                struct bool_option (*scan)(void *context, struct layout_tree *,
                                                           struct node_key),
                                void *context, struct flow_child *out, struct layout_refusal *error);

// The answer that the step's child gave. A missing answer, or a refused one, stops the step.
static struct frame_answer inline_child_answer(const struct step_context *ctx, struct slice message) {
    if (!ctx->child.some)
        panic(TEXT("called `Option::unwrap()` on a `None` value"));
    if (!ctx->child.value.ok)
        panic(message);
    return ctx->child.value.value;
}

// Ok(Some(step)) of collect.
static bool inline_collect_step(struct frame_step_option *out, struct frame_step step) {
    *out = (struct frame_step_option){true, step};
    return true;
}

// The edge at the start of a box, in its writing direction.
static struct layout_unit inline_start_edge(enum types_direction direction, struct layout_sides sides) {
    return direction == TYPES_DIRECTION_LTR ? sides.left : sides.right;
}

// The edge at the end of a box, in its writing direction.
static struct layout_unit inline_end_edge(enum types_direction direction, struct layout_sides sides) {
    return direction == TYPES_DIRECTION_LTR ? sides.right : sides.left;
}

// The index of the character boundary at or before `index`, as `str::floor_char_boundary`.
static size_t inline_floor_boundary(struct slice text, size_t index) {
    if (index >= text.length)
        return text.length;
    while (index > 0 && ((uint8_t)text.at[index] & 0xC0) == 0x80)
        index--;
    return index;
}

// The atomic inline item of collect, with the sizes it is given.
static struct items_item_kind inline_atomic_kind(struct node_key node, struct layout_unit width,
                                                 struct layout_unit height, struct layout_unit baseline,
                                                 struct style_vertical_align vertical_align) {
    return (struct items_item_kind){.kind = ITEMS_ITEM_KIND_ATOMIC_INLINE,
                                    .atomic_inline = {.node = node,
                                                      .width = width,
                                                      .height = height,
                                                      .baseline = baseline,
                                                      .vertical_align = vertical_align,
                                                      .out_of_flow = false}};
}

// inline.rs:415-729
bool inline_paragraph_collect(struct inline_paragraph *self, struct measured_block_frame *f,
                              const struct step_context *ctx,
                              struct bool_option (*scan)(void *context, struct layout_tree *,
                                                         struct node_key),
                              void *context, struct frame_step_option *out, enum unit_diagnostic *error) {
    if (inline_paragraph_styles_full(self)) {
        inline_paragraph_move_styles(self);
        return inline_collect_step(out, (struct frame_step){.kind = FRAME_STEP_CONTINUE});
    }
    if (self->text_cursor.some) {
        struct node_key_size_size_triple cursor = TAKE(&self->text_cursor).value;
        struct slice s = ctx->tree->text(ctx->tree->self, cursor.first);
        size_t limit = cursor.second + 1024 < s.length ? cursor.second + 1024 : s.length;
        size_t end = inline_floor_boundary(s, limit);
        inline_paragraph_text(self, slice_range(s, cursor.second, end), cursor.third);
        if (end < s.length)
            self->text_cursor =
                (struct node_key_size_size_triple_option){true, {cursor.first, end, cursor.third}};
        return inline_collect_step(out, (struct frame_step){.kind = FRAME_STEP_CONTINUE});
    }
    if (self->intrinsic_float.some) {
        struct size_node_key_pair taken = TAKE(&self->intrinsic_float).value;
        struct frame_answer answer =
            inline_child_answer(ctx, TEXT("called `Result::unwrap()` on an `Err` value"));
        if (answer.kind != FRAME_ANSWER_INTRINSIC)
            UNREACHABLE("internal error: entered unreachable code");
        struct min_max_sizes outer = {};
        TRY(measured_block_frame_intrinsic_child_contribution(f, ctx, taken.second, answer.intrinsic, &outer,
                                                              error));
        f->intrinsics.min_content = MAX_OF(layout_unit_compare, f->intrinsics.min_content, outer.min_content);
        PUSH(&self->inline_floats,
             ((struct size_node_key_layout_unit_triple){taken.first, taken.second, outer.max_content}));
        return inline_collect_step(out, (struct frame_step){.kind = FRAME_STEP_CONTINUE});
    }
    if (self->float_.some) {
        struct layout_block_flow_child child = TAKE(&self->float_).value;
        struct frame_step step = layout_block_flow_child_step(&child, f, ctx);
        if (f->phase.kind == LAYOUT_BLOCK_PHASE_CHILDREN)
            f->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_INLINE};
        else
            self->float_ = (struct layout_block_flow_child_option){true, child};
        return inline_collect_step(out, step);
    }
    if (self->shrink.some) {
        struct node_key_size_pair taken = TAKE(&self->shrink).value;
        struct node_key n = taken.first;
        size_t style = taken.second;
        struct writing parent_writing = ctx->tree->style(ctx->tree->self, ctx->node)->writing;
        struct frame_answer answer =
            inline_child_answer(ctx, TEXT("called `Result::unwrap()` on an `Err` value"));
        struct min_max_sizes intr = {};
        if (answer.kind == FRAME_ANSWER_INTRINSIC) {
            intr = answer.intrinsic;
        } else {
            const struct fragment *frag = fragment_arena_borrow(ctx->arena, answer.layout);
            intr = min_max_sizes_fixed(types_logical_size(parent_writing, frag->size).at[0]);
        }
        struct constraint_space space = measured_block_frame_child_space(f, ctx, n);
        space.new_formatting_context = true;
        const struct style_box_style *child_style = ctx->tree->style(ctx->tree->self, n);
        struct layout_sides m = {};
        TRY(geometry_sides(child_style->margin, space.percent_basis.at[0],
                           ctx->tree->calc_table(ctx->tree->self), &m, error));
        struct logical_margins lm = logical_margins_from_physical(parent_writing, m);
        if (!logical_is_orthogonal(parent_writing, child_style->writing)) {
            struct available offer = space.available.at[0];
            if (offer.kind == AVAILABLE_DEFINITE)
                offer = (struct available){
                    .kind = AVAILABLE_DEFINITE,
                    .definite = layout_unit_sub_sub(layout_unit_sub_sub(offer.definite, lm.inline_low),
                                                    lm.inline_high)};
            space.fixed.at[0] =
                (struct layout_unit_definite_pair_option){true, {min_max_sizes_fit(intr, offer), {false}}};
        }
        self->atomic = (struct node_key_size_pair_option){true, {n, style}};
        return inline_collect_step(out, measured_block_frame_ask_box(f, ctx, n, space));
    }
    if (self->atomic.some) {
        struct node_key_size_pair taken = TAKE(&self->atomic).value;
        struct node_key n = taken.first;
        size_t style = taken.second;
        struct frame_answer answer = inline_child_answer(ctx, TEXT("completed atomic child answer"));
        struct min_max_sizes sizes = {};
        struct layout_unit h = GEOMETRY_Z, base = GEOMETRY_Z;
        if (answer.kind == FRAME_ANSWER_LAYOUT) {
            const struct style_box_style *s = ctx->tree->style(ctx->tree->self, n);
            const struct style_box_style *parent = ctx->tree->style(ctx->tree->self, ctx->node);
            struct writing parent_writing = parent->writing;
            struct layout_sides m = {};
            TRY(geometry_sides(s->margin, measured_block_frame_inline_basis(f),
                               ctx->tree->calc_table(ctx->tree->self), &m, error));
            struct logical_margins lm = logical_margins_from_physical(parent_writing, m);
            const struct fragment *frag = fragment_arena_borrow(ctx->arena, answer.layout);
            struct layout_size frag_size = frag->size;
            struct baselines baselines = frag->baselines;
            struct layout_unit_x2 dims = types_logical_size(parent_writing, frag_size);
            struct layout_unit width = dims.at[0], height = dims.at[1];
            measured_block_frame_hold(f, ctx, answer.layout);
            node_key_fragment_id_map_put(&self->fragments, n, answer.layout);
            h = layout_unit_add_add(layout_unit_add_add(height, lm.block_start), lm.block_end);
            enum types_writing_mode mode = parent_writing.mode;
            struct layout_unit_option baseline = {};
            if (mode == s->writing.mode && s->overflow.at[0] == OVERFLOW_VISIBLE
                && s->overflow.at[1] == OVERFLOW_VISIBLE)
                baseline = layout_block_alignment_baseline(s->display, baselines);
            if (baseline.some)
                base = logical_line_offset(mode, h, layout_unit_add_add(lm.block_start, baseline.value));
            // The midpoint truncates from the left. Line-over is on the right in both vertical writing modes.
            else if (text_orientation_uses_central_baseline(parent->text_orientation, mode))
                base = layout_unit_sub_sub(h, layout_unit_from_raw(layout_unit_raw(h) / 2));
            else
                base = h;
            sizes = min_max_sizes_fixed(
                layout_unit_add_add(layout_unit_add_add(width, lm.inline_low), lm.inline_high));
        } else {
            TRY(measured_block_frame_intrinsic_child_contribution(f, ctx, n, answer.intrinsic, &sizes,
                                                                  error));
        }
        struct style_vertical_align vertical_align =
            inline_paragraph_styles_slice(self).at[style].vertical_align;
        items_items_push(&self->items, inline_atomic_kind(n, sizes.max_content, h, base, vertical_align),
                         (struct size_range){self->source, self->source + 1}, style);
        if (!layout_unit_equal(sizes.min_content, sizes.max_content))
            self->has_varying_atomic = true;
        if (self->minimum_items)
            items_items_push(self->minimum_items,
                             inline_atomic_kind(n, sizes.min_content, h, base, vertical_align),
                             (struct size_range){self->source, self->source + 1}, style);
        self->source += 1;
    }
    struct flow_child next = {};
    struct layout_refusal refusal = {};
    if (!inline_paragraph_next_node(self, f, ctx, scan, context, &next, &refusal))
        return inline_collect_step(out, (struct frame_step){.kind = FRAME_STEP_REFUSE, .refuse = refusal});
    struct node_key_option node = {};
    switch (next.kind) {
    case FLOW_CHILD_BOX:
        node = (struct node_key_option){true, next.box};
        break;
    case FLOW_CHILD_TEXT:
        inline_paragraph_anonymous_text(self, ctx, next.text);
        return inline_collect_step(out, (struct frame_step){.kind = FRAME_STEP_CONTINUE});
    case FLOW_CHILD_ADVANCED:
        return inline_collect_step(out, (struct frame_step){.kind = FRAME_STEP_CONTINUE});
    case FLOW_CHILD_END:
        break;
    }
    if (node.some) {
        struct node_key n = node.value;
        // Strict default-deny (`LLP 1186.004` D3): any element child
        // (inline box, float, positioned box, atomic, display: contents,
        // or display: none) disables plain single-style PreparedCore caching.
        self->plain_cacheable = false;
        const struct style_box_style *s = ctx->tree->style(ctx->tree->self, n);
        if (s->display == STYLE_DISPLAY_NONE)
            return inline_collect_step(out, (struct frame_step){.kind = FRAME_STEP_CONTINUE});
        if (s->display == STYLE_DISPLAY_CONTENTS) {
            if (ctx->tree->text(ctx->tree->self, n).length)
                inline_paragraph_anonymous_text(self, ctx, n);
            PUSH(&self->stack, ((struct inline_span){.node = n, .next = 0, .style = {}}));
            return inline_collect_step(out, (struct frame_step){.kind = FRAME_STEP_CONTINUE});
        }
        struct style_text_style text_style =
            style_text_style_clone(ctx->tree->text_style(ctx->tree->self, n));
        if (text_style.vertical_align.kind == STYLE_VERTICAL_ALIGN_LENGTH
            && text_style.vertical_align.length.kind == LENGTH_VALUE_CALC) {
            struct calc_id id = text_style.vertical_align.length.calc;
            // The text engine resolves one linear entry against the line
            // height. Other calculation trees need the owning table.
            if (isinf(calc_table_get(ctx->tree->calc_table(ctx->tree->self), id).fraction))
                return inline_collect_step(
                    out, (struct frame_step){
                             .kind = FRAME_STEP_REFUSE,
                             .refuse = {.kind = LAYOUT_REFUSAL_UNLINKED_SOLVER,
                                        .unlinked_solver = TEXT("vertical-align calculation tree")}});
            struct calc_id at = {(uint32_t)self->vertical_calc.count};
            PUSH(&self->vertical_calc, calc_table_get(ctx->tree->calc_table(ctx->tree->self), id));
            text_style.vertical_align = (struct style_vertical_align){
                .kind = STYLE_VERTICAL_ALIGN_LENGTH, .length = {.kind = LENGTH_VALUE_CALC, .calc = at}};
        }
        if (geometry_positioned(s)) {
            if (!measured_block_frame_intrinsic(f)) {
                struct static_position_rect_option placed = {};
                if (!measured_block_frame_place_alignment(f, ctx, n, &placed, &refusal))
                    return inline_collect_step(
                        out, (struct frame_step){.kind = FRAME_STEP_REFUSE, .refuse = refusal});
            }
            // Its zero-width place can separate two intrinsic contributions.
            size_t style = inline_paragraph_intern_style(self, text_style, true);
            inline_paragraph_push(
                self,
                (struct items_item_kind){
                    .kind = ITEMS_ITEM_KIND_ATOMIC_INLINE,
                    .atomic_inline = {.node = n,
                                      .width = GEOMETRY_Z,
                                      .height = GEOMETRY_Z,
                                      .baseline = GEOMETRY_Z,
                                      .vertical_align = {.kind = STYLE_VERTICAL_ALIGN_BASELINE},
                                      .out_of_flow = measured_block_frame_applies(
                                          f, (struct block_rule){.kind =
                                                                     BLOCK_RULE_SPACE_BEFORE_PLACE_TRAILS})}},
                style);
            return inline_collect_step(out, (struct frame_step){.kind = FRAME_STEP_CONTINUE});
        }
        if (s->float_ != FLOAT_SIDE_NONE) {
            if (measured_block_frame_intrinsic(f)) {
                self->intrinsic_float = (struct size_node_key_pair_option){true, {self->source, n}};
                return inline_collect_step(out, measured_block_frame_ask_intrinsic(f, ctx, n));
            }
            // A float is placed no higher than the line holding it
            // (CSS 2 §9.5.1): one after content waits for its line.
            if (self->source > 0) {
                PUSH(&self->deferred, ((struct size_node_key_pair){self->source, n}));
            } else {
                struct layout_block_flow_child child = {};
                TRY(layout_block_flow_child_new(f, ctx, n, &child, error));
                self->float_ = (struct layout_block_flow_child_option){true, child};
            }
            return inline_collect_step(out, (struct frame_step){.kind = FRAME_STEP_CONTINUE});
        }
        bool reusable =
            s->display != STYLE_DISPLAY_INLINE || ctx->tree->has_measured_leaf(ctx->tree->self, n);
        size_t style = inline_paragraph_intern_style(self, text_style, reusable);
        if (s->display != STYLE_DISPLAY_INLINE || ctx->tree->has_measured_leaf(ctx->tree->self, n)) {
            struct writing parent_writing = ctx->tree->style(ctx->tree->self, ctx->node)->writing;
            if (measured_block_frame_intrinsic(f)) {
                self->atomic = (struct node_key_size_pair_option){true, {n, style}};
                return inline_collect_step(out, measured_block_frame_ask_intrinsic(f, ctx, n));
            }
            bool parallel = !logical_is_orthogonal(parent_writing, s->writing);
            if (parallel && length_value_is_auto(s->size.at[0]) && !leaf_sizing_is_replaced(s->leaf_sizing)) {
                self->shrink = (struct node_key_size_pair_option){true, {n, style}};
                return inline_collect_step(out, measured_block_frame_ask_intrinsic(f, ctx, n));
            }
            self->atomic = (struct node_key_size_pair_option){true, {n, style}};
            struct constraint_space space = measured_block_frame_child_space(f, ctx, n);
            space.new_formatting_context = true;
            if (parallel && leaf_sizing_is_replaced(s->leaf_sizing)) {
                if (space.available.at[0].kind == AVAILABLE_DEFINITE) {
                    struct layout_unit width = space.available.at[0].definite;
                    struct layout_sides m = {};
                    TRY(geometry_sides(s->margin, space.percent_basis.at[0],
                                       ctx->tree->calc_table(ctx->tree->self), &m, error));
                    struct logical_margins lm = logical_margins_from_physical(parent_writing, m);
                    space.available.at[0] = (struct available){
                        .kind = AVAILABLE_DEFINITE,
                        .definite = MAX_OF(
                            layout_unit_compare,
                            layout_unit_sub_sub(layout_unit_sub_sub(width, lm.inline_low), lm.inline_high),
                            GEOMETRY_Z)};
                }
            }
            return inline_collect_step(out, measured_block_frame_ask_box(f, ctx, n, space));
        }
        struct layout_unit_option basis = measured_block_frame_inline_basis(f);
        const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
        struct layout_sides p = {};
        TRY(geometry_paddings(s, basis, calc, &p, error));
        struct layout_sides m = {};
        TRY(geometry_sides(s->margin, basis, calc, &m, error));
        inline_paragraph_bidi(self, ctx, n, style, true);
        struct style_vertical_align box_va = inline_paragraph_styles_slice(self).at[style].vertical_align;
        bool paint_only = false;
        TRY(inline_culled(ctx, n, p, m, &paint_only, error));
        inline_paragraph_push(
            self,
            (struct items_item_kind){
                .kind = ITEMS_ITEM_KIND_INLINE_BOX_START,
                .inline_box_start = {.node = n,
                                     .direction = s->writing.direction,
                                     .continuation = false,
                                     .padding_start = inline_start_edge(s->writing.direction, p),
                                     .border_start = inline_start_edge(s->writing.direction, s->border),
                                     .margin_start = inline_start_edge(s->writing.direction, m),
                                     .vertical_align = box_va,
                                     .paint_only = paint_only}},
            style);
        // vertical-align is not inherited: the box shifts its text.
        size_t text = style;
        if (box_va.kind != STYLE_VERTICAL_ALIGN_BASELINE) {
            struct style_text_style inherited =
                inline_baseline(&inline_paragraph_styles_slice(self).at[style]);
            struct style_text_style_list *styles = inline_paragraph_styles_mut(self);
            text = styles->count;
            PUSH(styles, inherited);
        }
        // An inline box's border box extends its content area by its
        // block-axis padding and border (CSS Inline 3 §5, CSS Overflow 3
        // §2.2).
        // An enclosing box's edges extend the content inside it too.
        struct size_layout_unit_x2_pair_list chain = {};
        struct size_option outer = {};
        EACH_BACK (span, self->stack)
            if (span->style.some) {
                outer = span->style;
                break;
            }
        if (outer.some) {
            struct size_layout_unit_x2_pair_list *enclosing =
                size_size_layout_unit_x2_pair_list_map_get(self->box_edges, outer.value);
            if (enclosing)
                chain = size_layout_unit_x2_pair_list_clone(*enclosing);
        }
        struct layout_unit_x2 edges = {
            {layout_unit_add_add(p.top, s->border.top), layout_unit_add_add(p.bottom, s->border.bottom)}};
        if (!layout_unit_equal(edges.at[0], GEOMETRY_Z) || !layout_unit_equal(edges.at[1], GEOMETRY_Z))
            PUSH(&chain, ((struct size_layout_unit_x2_pair){text, edges}));
        if (chain.count) {
            size_size_layout_unit_x2_pair_list_map_put(&self->box_edges, style,
                                                       size_layout_unit_x2_pair_list_clone(chain));
            size_size_layout_unit_x2_pair_list_map_put(&self->box_edges, text, chain);
        }
        self->text_cursor = (struct node_key_size_size_triple_option){true, {n, 0, text}};
        PUSH(&self->stack, ((struct inline_span){.node = n, .next = 0, .style = {true, style}}));
        return inline_collect_step(out, (struct frame_step){.kind = FRAME_STEP_CONTINUE});
    }
    struct inline_span *top = POP(&self->stack);
    if (top) {
        if (!top->style.some)
            return inline_collect_step(out, (struct frame_step){.kind = FRAME_STEP_CONTINUE});
        size_t style = top->style.value;
        const struct style_box_style *s = ctx->tree->style(ctx->tree->self, top->node);
        struct layout_unit_option basis = measured_block_frame_inline_basis(f);
        const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
        struct layout_sides p = {};
        TRY(geometry_paddings(s, basis, calc, &p, error));
        struct layout_sides m = {};
        TRY(geometry_sides(s->margin, basis, calc, &m, error));
        inline_paragraph_push(
            self,
            (struct items_item_kind){
                .kind = ITEMS_ITEM_KIND_INLINE_BOX_END,
                .inline_box_end = {.node = top->node,
                                   .padding_end = inline_end_edge(s->writing.direction, p),
                                   .border_end = inline_end_edge(s->writing.direction, s->border),
                                   .margin_end = inline_end_edge(s->writing.direction, m)}},
            style);
        inline_paragraph_bidi(self, ctx, top->node, style, false);
        return inline_collect_step(out, (struct frame_step){.kind = FRAME_STEP_CONTINUE});
    }
    self->initialized = true;
    *out = (struct frame_step_option){};
    return true;
}

// inline.rs:730-733
struct inline_step inline_paragraph_request(struct inline_paragraph *self, const struct step_context *ctx) {
    self->waiting = true;
    return (struct inline_step){.kind = INLINE_STEP_WORK,
                                .work = batch_shaper_batch(&self->shaper, ctx->node)};
}
