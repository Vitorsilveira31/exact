// layout/block/src/lib.rs
#include "layout-block.h"

// Option::max of the layout units: None is below every value, and an equal value is the second.
static struct layout_unit_option max_option(struct layout_unit_option a, struct layout_unit_option b) {
    if (!a.some || (b.some && layout_unit_compare(b.value, a.value) >= 0))
        return b;
    return a;
}

// The available space of a basis: a definite size when the basis has one, else `otherwise`.
static struct available definite_or(struct layout_unit_option basis, struct available otherwise) {
    if (!basis.some)
        return otherwise;
    return (struct available){.kind = AVAILABLE_DEFINITE, .definite = basis.value};
}

// The number of rectangles before `y`, by the binary search of Rust's `partition_point`.
static uint32_t rects_before_y(struct exclusion_rect_list rects, struct layout_unit y) {
    if (!rects.count)
        return 0;
    uint32_t size = rects.count, base = 0;
    while (size > 1) {
        uint32_t half = size / 2, mid = base + half;
        if (layout_unit_compare(rects.at[mid].rect.y, y) < 0)
            base = mid;
        size -= half;
    }
    return base + (layout_unit_compare(rects.at[base].rect.y, y) < 0);
}

// The frame asks a child with a question of the given kind, the child's solver read from its style.
static struct frame_step block_ask(const struct step_context *ctx, struct node_key node,
                                   struct question_kind kind) {
    return (struct frame_step){
        .kind = FRAME_STEP_ASK,
        .ask = {.solver = layout_block_geometry_solver(ctx->tree->style(ctx->tree->self, node)),
                .node = node,
                .kind = kind}};
}

// lib.rs:15-21
struct layout_unit_option layout_block_alignment_baseline(enum style_display display,
                                                          struct baselines baselines) {
    if (style_display_is_flex_or_grid(display))
        return baselines.first.some ? baselines.first : baselines.last;
    return baselines.last;
}

// lib.rs:164-171
bool layout_block_block_factory_with_measured_leaves(struct node_key arg0, const struct question_kind *kind,
                                                     struct solver_frame **out,
                                                     struct layout_refusal *error) {
    (void)arg0;
    (void)error;
    struct measured_block_frame frame = measured_block_frame_new(kind);
    frame.justify = &ALIGNMENT;
    *out = BOX(measured_block_frame_as_solver_frame(BOX(frame)));
    return true;
}

// lib.rs:272-279
bool block_extras_index_floats(struct block_extras *self) {
    if (!self->float_index) {
        struct float_index index = float_index_default();
        self->float_index = BOX(index);
    }
    struct float_index *index = self->float_index;
    size_t end = index->len + 16;
    if (end > self->rects.count)
        end = self->rects.count;
    for (size_t i = index->len; i < end; i++)
        float_index_append(index, SUBLIST(self->rects, 0, i + 1));
    return end < self->rects.count;
}

// A query above the retained bands restarts at the last float top
// strictly above it. Floats starting at the query share the new band.
// lib.rs:282-291
void block_extras_query_bands(struct block_extras *self, struct layout_unit y) {
    if (self->bands_from.some && layout_unit_compare(self->bands_from.value, y) <= 0)
        return;
    bool clear_above = true;
    for (size_t i = 0; i < 2; i++)
        clear_above = clear_above
                      && (!self->clear_bottom.at[i].some
                          || layout_unit_compare(self->clear_bottom.at[i].value, y) <= 0);
    if (clear_above)
        return;
    uint32_t earlier = rects_before_y(self->rects, y);
    self->bands_from =
        (struct layout_unit_option){true, earlier ? self->rects.at[earlier - 1].rect.y : LAYOUT_UNIT_MIN};
    self->dirty_exclusions = true;
}

// lib.rs:292-297
void block_extras_record_edges(struct block_extras *self, struct exclusion_rect e,
                               struct layout_unit origin) {
    struct layout_unit top = layout_unit_sub_sub(e.rect.y, origin);
    size_t side = e.side != FLOAT_SIDE_LEFT;
    self->float_top = max_option(self->float_top, (struct layout_unit_option){true, top});
    self->clear_bottom.at[side] =
        max_option(self->clear_bottom.at[side],
                   (struct layout_unit_option){true, layout_unit_add_add(e.rect.y, e.rect.height)});
}

// lib.rs:298-304
void block_extras_add_float(struct block_extras *self, struct exclusion_rect e, struct layout_unit origin) {
    block_extras_record_edges(self, e, origin);
    self->adjoining_floats |= (uint8_t)(1u << (e.side != FLOAT_SIDE_LEFT));
    self->float_bottom = MAX_OF(layout_unit_compare, self->float_bottom,
                                layout_unit_sub_sub(layout_unit_add_add(e.rect.y, e.rect.height), origin));
    PUSH(&self->rects, e);
    self->dirty_exclusions = true;
}

// lib.rs:462-471
struct measured_block_frame measured_block_frame_new(const struct question_kind *kind) {
    struct measured_block_frame frame = measured_block_frame_default();
    switch (kind->kind) {
    case QUESTION_KIND_INTRINSIC:
        frame.kind = QUESTION_TAG_INTRINSIC;
        frame.space = intrinsic_input_constraint_space(&kind->intrinsic);
        break;
    case QUESTION_KIND_LAYOUT:
        frame.kind = QUESTION_TAG_LAYOUT;
        frame.space = kind->layout;
        break;
    case QUESTION_KIND_MEASURE:
        frame.kind = QUESTION_TAG_MEASURE;
        frame.space = kind->measure;
        break;
    }
    frame.measured = true;
    return frame;
}

// lib.rs:484-494
bool measured_block_frame_applies(const struct measured_block_frame *self, struct block_rule rule) {
    (void)self;
    (void)rule;
    return true;
}

// lib.rs:495-497
bool measured_block_frame_intrinsic(const struct measured_block_frame *self) {
    return self->kind == QUESTION_TAG_INTRINSIC;
}

// lib.rs:498-500
struct layout_point measured_block_frame_origin(const struct measured_block_frame *self) {
    return self->space.bfc_offset.some ? self->space.bfc_offset.value : (struct layout_point){};
}

// lib.rs:501-503
struct layout_unit measured_block_frame_cursor(const struct measured_block_frame *self) {
    return layout_sum_saturate_to_unit(self->cursor);
}

// lib.rs:505-507
struct block_extras *measured_block_frame_extras(struct measured_block_frame *self) {
    if (!self->extras)
        self->extras = BOX((struct block_extras){});
    return self->extras;
}

// lib.rs:509-511
struct exclusion_rect_list measured_block_frame_rects(const struct measured_block_frame *self) {
    return self->extras ? self->extras->rects : (struct exclusion_rect_list){};
}

// lib.rs:513-515
struct node_key_size_pair_list measured_block_frame_walk(const struct measured_block_frame *self) {
    return self->extras ? self->extras->walk : (struct node_key_size_pair_list){};
}

// lib.rs:517-521
struct scroll_content_option measured_block_frame_scroll_content(const struct measured_block_frame *self) {
    if (self->extras && self->extras->scroll_content.some)
        return (struct scroll_content_option){true, self->extras->scroll_content.value};
    return (struct scroll_content_option){};
}

// lib.rs:523-527
struct scroll_content *measured_block_frame_scroll_content_mut(struct measured_block_frame *self) {
    if (self->extras && self->extras->scroll_content.some)
        return &self->extras->scroll_content.value;
    return nullptr;
}

// lib.rs:532-534
struct layout_size measured_block_frame_border_box_size(const struct measured_block_frame *self,
                                                        struct writing writing) {
    return types_physical_size(
        writing,
        (struct layout_unit_x2){{geometry_metrics_used(&self->metrics, 0, self->width), self->height}});
}

// The width that percentages inside resolve against. While the content is measured
// for the minimum of a width from the ratio, that width is not known.
// lib.rs:537-541
struct layout_unit_option measured_block_frame_inline_basis(const struct measured_block_frame *self) {
    struct layout_unit_option inner = geometry_metrics_inner(&self->metrics, 0);
    if (measured_block_frame_intrinsic(self) && self->metrics.grows.at[0])
        return (struct layout_unit_option){};
    return inner;
}

// lib.rs:542-551
struct layout_unit_option_x2 measured_block_frame_child_percent_basis(
    const struct measured_block_frame *self) {
    struct layout_unit_option inline_basis = measured_block_frame_inline_basis(self);
    struct layout_unit_option block_basis =
        measured_block_frame_column_content(self)
            ? self->space.percent_basis.at[1]
            : geometry_metrics_child_block_basis(&self->metrics, &self->space);
    return (struct layout_unit_option_x2){{inline_basis, block_basis}};
}

// lib.rs:552-556
bool measured_block_frame_column_content(const struct measured_block_frame *self) {
    return self->space.fragmentainer.some
           && break_rules_equal(self->space.fragmentainer.value.break_rules, BREAK_RULES_COLUMN_CONTENT);
}

// lib.rs:558-633
struct constraint_space measured_block_frame_child_space(const struct measured_block_frame *self,
                                                         const struct step_context *ctx, struct node_key n) {
    const struct style_box_style *child = ctx->tree->style(ctx->tree->self, n);
    struct writing writing = child->writing;
    const struct style_box_style *parent = ctx->tree->style(ctx->tree->self, ctx->node);
    bool orthogonal = logical_is_orthogonal(parent->writing, writing);
    struct layout_unit_option_x2 basis = measured_block_frame_child_percent_basis(self);
    struct available_x2 available = {{
        definite_or(basis.at[0], self->space.available.at[0]),
        definite_or(basis.at[1], (struct available){.kind = AVAILABLE_MAX_CONTENT}),
    }};
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    basis.at[1] = geometry_metrics_cell_basis(&self->metrics, parent, child, basis.at[1], calc);
    if (measured_block_frame_intrinsic(self) && !basis.at[1].some)
        basis.at[1] = geometry_metrics_cell_height(&self->metrics, parent, calc);
    if (orthogonal) {
        // CSS Writing Modes 4 §7.3.1. A definite height is the room for the lines, else a
        // maximum. It holds also while the block is measured without its bounds. Browsers
        // take no percentage as a bound here.
        struct layout_unit_option bound = {};
        if (!basis.at[1].some) {
            struct constraint_space limit_space = self->space;
            limit_space.percent_basis = (struct layout_unit_option_x2){};
            struct layout_unit edges = self->metrics.edges.at[1];
            struct layout_unit_x2 limits = {};
            enum unit_diagnostic limit_error;
            if (constraint_space_border_limits(&limit_space, parent, 1, edges, calc, &limits, &limit_error)) {
                struct layout_unit min = limits.at[0], max = limits.at[1];
                if (!layout_unit_equal(max, LAYOUT_UNIT_MAX))
                    bound = (struct layout_unit_option){
                        true, MAX_OF(layout_unit_compare,
                                     layout_unit_sub_sub(MAX_OF(layout_unit_compare, max, min), edges),
                                     GEOMETRY_Z)};
            }
            if (bound.some)
                available.at[1] = (struct available){.kind = AVAILABLE_DEFINITE, .definite = bound.value};
        }
        struct layout_sides margins = {};
        enum unit_diagnostic margin_error;
        bool margins_ok = geometry_block_margins(child, basis.at[0], calc, &margins, &margin_error);
        if (available.at[1].kind == AVAILABLE_DEFINITE && margins_ok) {
            struct logical_margins m = logical_margins_from_physical(parent->writing, margins);
            struct layout_unit room = available.at[1].definite;
            available.at[1] = (struct available){
                .kind = AVAILABLE_DEFINITE,
                .definite = MAX_OF(layout_unit_compare,
                                   layout_unit_sub_sub(layout_unit_sub_sub(room, m.block_start), m.block_end),
                                   GEOMETRY_Z)};
        }
        // Only calculations needing a definite inline basis use the root's offer.
        // Auto sizing still fits content.
        struct layout_unit_option offer = bound;
        struct available fallback = constraint_space_orthogonal_fallback(&self->space);
        if (fallback.kind == AVAILABLE_DEFINITE) {
            struct layout_unit cap = bound.some ? bound.value : fallback.definite;
            offer = (struct layout_unit_option){true, MIN_OF(layout_unit_compare, fallback.definite, cap)};
        }
        if (!basis.at[1].some)
            basis.at[1] = offer;
        struct layout_unit_option first_basis = basis.at[0];
        basis.at[0] = basis.at[1];
        basis.at[1] = first_basis;
        struct available first_available = available.at[0];
        available.at[0] = available.at[1];
        available.at[1] = first_available;
    } else if (layout_block_geometry_solver(child) == SOLVER_BLOCK
               && constraint_space_needs_orthogonal_fallback(&self->space,
                                                             ctx->tree->deps(ctx->tree->self, n))) {
        // Parallel blocks pass the root offer through independently of
        // the local percentage basis, even through fixed-height ancestors.
        available.at[1] = constraint_space_orthogonal_fallback(&self->space);
    }
    struct constraint_space space = constraint_space_default();
    space.available = available;
    space.percent_basis = basis;
    space.orthogonal_flow = orthogonal;
    space.new_formatting_context = orthogonal;
    space.writing = writing;
    space.env = self->space.env;
    // An automatic wrapper passes on the percentage basis without
    // offering that height as available space. Stretch ends the walk.
    if (self->quirks_percentage_heights && !orthogonal
        && parent->writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB && parent->display == STYLE_DISPLAY_BLOCK
        && parent->position == STYLE_POSITION_STATIC && length_value_is_auto(parent->size.at[1])
        && !basis.at[1].some)
        space.percent_basis.at[1] = self->space.percent_basis.at[1];
    return space;
}

// lib.rs:634-647
struct frame_step measured_block_frame_ask_box(const struct measured_block_frame *self,
                                               const struct step_context *ctx, struct node_key node,
                                               struct constraint_space space) {
    // The layout after a measurement asks a child the same, so a container is laid out now.
    bool measures = self->kind == QUESTION_TAG_MEASURE;
    struct question_kind kind = {.kind = QUESTION_KIND_LAYOUT, .layout = space};
    if (space.leading_margin_only || (measures && ctx->tree->children(ctx->tree->self, node).count == 0))
        kind = (struct question_kind){.kind = QUESTION_KIND_MEASURE, .measure = space};
    return block_ask(ctx, node, kind);
}

// lib.rs:648-659
struct frame_step measured_block_frame_ask_intrinsic(const struct measured_block_frame *self,
                                                     const struct step_context *ctx, struct node_key node) {
    struct constraint_space space = measured_block_frame_child_space(self, ctx, node);
    if (space.orthogonal_flow) {
        // An orthogonal child contributes its measured block size (CSS Writing Modes §7.3).
        return block_ask(ctx, node, (struct question_kind){.kind = QUESTION_KIND_MEASURE, .measure = space});
    }
    return measured_block_frame_intrinsic_question(ctx, node, &space);
}

// lib.rs:660-675
struct frame_step measured_block_frame_intrinsic_question(const struct step_context *ctx,
                                                          struct node_key node,
                                                          const struct constraint_space *space) {
    struct layout_unit_option_x2 percent_basis =
        constraint_space_normalize_for(space, ctx->tree->deps(ctx->tree->self, node),
                                       ctx->tree->hints(ctx->tree->self, node))
            .percent_basis;
    struct intrinsic_input input =
        constraint_space_intrinsic_input(space, ctx->tree->epoch(ctx->tree->self, node));
    input.percent_basis = percent_basis;
    return block_ask(ctx, node, (struct question_kind){.kind = QUESTION_KIND_INTRINSIC, .intrinsic = input});
}

// lib.rs:678-695
struct exclusion_space_id_option measured_block_frame_exclusion_id(struct measured_block_frame *self,
                                                                   const struct step_context *ctx) {
    struct block_extras *ex = self->extras;
    if (ex) {
        if (ex->dirty_exclusions) {
            struct exclusion_space_id_option old = TAKE(&ex->owned_exclusions);
            if (old.some)
                fragment_arena_release_exclusions(ctx->arena, old.value);
            struct exclusion_space space = {exclusion_rect_list_clone(ex->rects), ex->bands_from};
            ex->owned_exclusions = fragment_arena_intern_exclusions(ctx->arena, space);
            ex->dirty_exclusions = false;
        }
        if (ex->owned_exclusions.some)
            return ex->owned_exclusions;
    }
    return self->space.exclusions;
}

// lib.rs:697-731
void measured_block_frame_place(struct measured_block_frame *self, const struct step_context *ctx,
                                struct fragment_id id, struct layout_point offset) {
    struct placed_child placed = {offset, id};
    child_list_push(&self->children, ctx->arena, placed);
    const struct style_box_style *owner = ctx->tree->style(ctx->tree->self, ctx->node);
    bool vertical = types_writing_mode_is_vertical(owner->writing.mode);
    // Vertical flow gets physical offsets at finalization. Positioned
    // children placed afterwards already have physical offsets.
    if (vertical && self->phase.kind != LAYOUT_BLOCK_PHASE_POSITION)
        return;
    const struct fragment *child = fragment_arena_borrow(ctx->arena, id);
    if (out_of_flows_deref(&child->out_of_flow).count)
        PUSH(&measured_block_frame_extras(self)->bubbles, ((struct bubble){id, offset, 0}));
    if (vertical)
        return;
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, child->node);
    struct layout_rect r = fragment_overflow_for_parent(child, style);
    struct layout_size size = measured_block_frame_border_box_size(self, owner->writing);
    struct scroll_content *scroll = measured_block_frame_scroll_content_mut(self);
    if (scroll) {
        struct layout_rect port = style_box_style_scrollport(owner, size);
        struct bool_x2 axes = writing_reversed_physical_axes(owner->writing);
        scroll_content_include_reachable(scroll, r, offset, port, axes);
    } else if (scroll_has_scrollable_area(r)) {
        measured_block_frame_include_overflow(self, r, offset);
    }
}

// lib.rs:732-740
void measured_block_frame_include_overflow(struct measured_block_frame *self, struct layout_rect r,
                                           struct layout_point offset) {
    geometry_extend_overflow(&self->overflow, r, offset);
}
