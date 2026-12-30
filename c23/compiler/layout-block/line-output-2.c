// layout/block/src/line_output.rs
#include "layout-block.h"

enum : uint32_t { BOXED = 256 };

static void line_output_read_line_places(struct line_output *self, struct measured_block_frame *f,
                                         struct node_key_fragment_id_map fragments);
static bool line_output_publish_piece(const struct line_output *self, struct measured_block_frame *f,
                                      const struct step_context *ctx, const struct placed_inline *piece,
                                      struct layout_unit_x2 extent, struct node_key_u32_map *indices,
                                      struct node_key_fragment_id_map fragments, struct layout_point shift,
                                      struct layout_unit_option *out, enum unit_diagnostic *error);
bool line_output_visit_cells(struct line_output *self, const struct prepared_prepared *prepared,
                             struct size_size_layout_unit_x2_pair_list_map box_edges,
                             struct node_key_fragment_id_map fragments, struct shaper *shaper, bool *out,
                             enum unit_diagnostic *error);
bool line_output_font_extents(const struct style_text_style *style, struct shaper *shaper,
                              struct layout_unit_x2 *out, enum unit_diagnostic *error);

static bool line_output_place_atomic(const struct line_output *self, struct measured_block_frame *f,
                                     const struct step_context *ctx, const struct placed_atomic *a,
                                     struct node_key_fragment_id_map fragments, enum unit_diagnostic *error) {
    const struct lines_line *line = &self->line;
    struct layout_rect bounds = {
        .x = layout_unit_add_add(a->inline_, self->offset.x),
        .y = layout_unit_add_add(layout_unit_add_add(line->block, a->top), self->offset.y),
        .width = a->size.width,
        .height = a->size.height,
    };
    struct line_record *record = f->lines->last_mut(f->lines->self);
    PUSH(&record->atomics, {.node = a->node, .source = a->source, .bounds = bounds});
    const struct fragment_id *id = node_key_fragment_id_map_get(fragments, a->node);
    if (!id) {
        struct layout_point pos = geometry_translate(
            self->offset, geometry_point(a->inline_, layout_unit_add_add(line->block, a->top)));
        struct layout_point_writing_pair position = line_output_static_position(self, f, ctx, a->node, pos);
        struct static_position_rect_option rect = {};
        struct layout_refusal refusal;
        // The box passed admission when it joined the run.
        if (!measured_block_frame_place_alignment(f, ctx, a->node, &rect, &refusal))
            rect = (struct static_position_rect_option){};
        PUSH(&measured_block_frame_extras(f)->pending_oof, {.node = a->node,
                                                            .static_position = position.first,
                                                            .static_writing = position.second,
                                                            .static_rect = rect});
        return true;
    }
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, a->node);
    struct writing parent = ctx->tree->style(ctx->tree->self, ctx->node)->writing;
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    struct layout_sides margins;
    TRY(geometry_sides(style->margin, geometry_metrics_inner(&f->metrics, 0), calc, &margins, error));
    struct logical_margins lm = logical_margins_from_physical(parent, margins);
    struct layout_unit top =
        logical_line_offset(parent.mode, layout_unit_sub_sub(line->height, a->size.height), a->top);
    struct layout_point pos =
        geometry_translate(self->offset, geometry_point(a->inline_, layout_unit_add_add(line->block, top)));
    struct layout_point at = geometry_translate(pos, geometry_point(lm.inline_low, lm.block_start));
    if (style->position == STYLE_POSITION_RELATIVE) {
        // CSS 2 §9.4.3 moves the box after layout, leaving its advance and baseline in place.
        struct layout_point shift;
        TRY(positioned_relative_offset(style->inset, measured_block_frame_child_percent_basis(f), parent,
                                       calc, &shift, error));
        at = geometry_translate(at, logical_physical_shift_to_logical(parent, shift));
    }
    measured_block_frame_place(f, ctx, *id, at);
    return true;
}

// line_output.rs:490-663
bool line_output_step(struct line_output *self, struct measured_block_frame *f,
                      const struct step_context *ctx, struct node_key_fragment_id_map fragments,
                      struct node_key_u32_map *piece_indices, const struct prepared_prepared *prepared,
                      struct size_size_layout_unit_x2_pair_list_map box_edges, const struct shifts *shifts,
                      struct shaper *shaper, struct job_budget *_budget, bool *out,
                      enum unit_diagnostic *error) {
    (void)_budget;
    *out = false;
    bool visited;
    TRY(line_output_visit_cells(self, prepared, box_edges, fragments, shaper, &visited, error));
    if (!visited)
        return true;
    if (self->out_of_flow.count)
        line_output_read_line_places(self, f, fragments);
    struct line_record *record = f->lines->last_mut(f->lines->self);
    const struct lines_line *line = &self->line;
    const struct items_flow *flow = &prepared->core->flow;
    const struct style_text_style_list *styles = prepared->core->styles;
    struct layout_unit base_y = layout_unit_add_add(self->offset.y, line->block);
    bool plain = styles->count == 1 && !shifts->relative;
    size_t end = self->glyph + 128;
    if (end > line->glyphs.count)
        end = line->glyphs.count;
    for (size_t i = self->glyph; i < end; i++) {
        const struct placed_glyph *g = &line->glyphs.at[i];
        size_t cell = plain ? 0 : items_flow_index(flow, g->glyph.cluster);
        size_t style = plain ? 0 : items_flow_style(flow, cell);
        if (!self->font_edges.some || self->font_edges.value.first != style) {
            struct layout_unit_x2 edges;
            TRY(line_output_font_extents(&styles->at[style], shaper, &edges, error));
            self->font_edges = (struct size_layout_unit_x2_pair_option){true, {style, edges}};
        }
        struct layout_unit_x2 edges = self->font_edges.value.second;
        struct layout_unit top = layout_unit_add_add(g->baseline, edges.at[0]);
        struct layout_unit bottom = layout_unit_add_add(g->baseline, edges.at[1]);
        self->block_extent.at[0] = MIN_OF(layout_unit_compare, self->block_extent.at[0], top);
        self->block_extent.at[1] = MAX_OF(layout_unit_compare, self->block_extent.at[1], bottom);
        struct layout_point position = geometry_point(layout_unit_add_add(self->offset.x, g->inline_),
                                                      layout_unit_add_add(base_y, g->baseline));
        if (!plain)
            position = geometry_translate(position, shifts_cell(shifts, prepared, cell));
        PUSH(&record->glyphs,
             {.glyph = g->glyph, .face = g->font.first, .source = g->source, .position = position});
    }
    self->glyph = end;
    if (end < line->glyphs.count)
        return true;
    size_t first = record->text_ranges.count;
    end = first + 128;
    if (end > self->ranges.count)
        end = self->ranges.count;
    for (size_t i = first; i < end; i++) {
        const struct placed_text_range *item = &self->ranges.at[i];
        struct layout_point shift = shifts_cell(shifts, prepared, items_flow_index(flow, item->byte));
        struct line_text_range range = item->range;
        struct layout_point offset = geometry_point(layout_unit_add_add(self->offset.x, shift.x),
                                                    layout_unit_add_add(base_y, shift.y));
        range.position = geometry_translate(range.position, offset);
        PUSH(&record->text_ranges, range);
    }
    if (end < self->ranges.count)
        return true;
    if (self->piece < line->pieces.count) {
        const struct placed_inline *piece = &line->pieces.at[self->piece];
        struct layout_unit_x2 extent;
        TRY(line_output_font_extents(&styles->at[piece->style], shaper, &extent, error));
        struct layout_point shift =
            shifts_node(shifts, piece->extent_of.some ? piece->extent_of.value : piece->node);
        struct layout_unit_option point;
        TRY(line_output_publish_piece(self, f, ctx, piece, extent, piece_indices, fragments, shift, &point,
                                      error));
        if (point.some) {
            self->inline_extent.at[0] = MIN_OF(layout_unit_compare, self->inline_extent.at[0], point.value);
            self->inline_extent.at[1] = MAX_OF(layout_unit_compare, self->inline_extent.at[1], point.value);
        }
        self->piece++;
        return true;
    }
    if (self->atomic == 0) {
        record->inline_extent = self->inline_extent;
        if (!self->placeholders)
            line_output_publish_overflow(self, f, ctx);
    }
    if (self->atomic < line->atomics.count) {
        TRY(line_output_place_atomic(self, f, ctx, &line->atomics.at[self->atomic], fragments, error));
        self->atomic++;
    }
    *out = self->atomic == line->atomics.count;
    return true;
}

// line_output.rs:671-722
struct layout_point_writing_pair line_output_static_position(const struct line_output *self,
                                                             const struct measured_block_frame *f,
                                                             const struct step_context *ctx,
                                                             struct node_key node, struct layout_point at) {
    struct writing writing = ctx->tree->style(ctx->tree->self, ctx->node)->writing;
    struct layout_unit top = layout_unit_add_add(self->offset.y, self->line.block);
    if (ctx->tree->style(ctx->tree->self, node)->hypothetical_inline
        && measured_block_frame_applies(f, (struct block_rule){.kind = BLOCK_RULE_INLINE_STATIC_POSITION})) {
        const uint32_t *level = node_key_u32_map_get(self->out_of_flow, node);
        bool rtl = level ? *level % 2 == 1 : writing.direction == TYPES_DIRECTION_RTL;
        enum types_direction direction = rtl ? TYPES_DIRECTION_RTL : TYPES_DIRECTION_LTR;
        return (struct layout_point_writing_pair){geometry_point(at.x, top), {writing.mode, direction}};
    }
    struct layout_unit x = f->metrics.start.x;
    struct layout_unit_option inner = geometry_metrics_inner(&f->metrics, 0);
    if (inner.some && writing.direction == TYPES_DIRECTION_RTL)
        x = layout_unit_add_add(f->metrics.start.x, inner.value);
    // Preceded: the line's content reaches past the box's place on the
    // line's inline-start side, read in visual order from that side, or
    // an empty inline box stands before the place where the place
    // reads in the line's direction: the box has a fragment on the
    // line though no extent.
    struct layout_unit start = layout_unit_add_add(self->offset.x, self->line.origin);
    bool rtl = self->direction == TYPES_DIRECTION_RTL;
    const uint32_t *level = node_key_u32_map_get(self->out_of_flow, node);
    bool boxed =
        measured_block_frame_applies(f, (struct block_rule){.kind = BLOCK_RULE_BOX_BEFORE_BLOCK_PLACE})
        && level && ((*level & BOXED) != 0) && ((*level % 2 == 1) == rtl);
    bool preceded;
    if (!measured_block_frame_applies(f,
                                      (struct block_rule){.kind = BLOCK_RULE_BLOCK_STATIC_POSITION_ON_LINE})
        || boxed)
        preceded = true;
    else if (self->direction == TYPES_DIRECTION_RTL)
        preceded = layout_unit_compare(at.x, layout_unit_add_add(start, self->line.used)) < 0;
    else
        preceded = layout_unit_compare(at.x, start) > 0;
    struct layout_unit y = preceded ? layout_unit_add_add(top, self->line.height) : top;
    return (struct layout_point_writing_pair){geometry_point(x, y), writing};
}

// line_output.rs:726-745
// The places of the line's positioned boxes, in visual order: one read of the line's atomics, for
// a line that holds a positioned box.
static void line_output_read_line_places(struct line_output *self, struct measured_block_frame *f,
                                         struct node_key_fragment_id_map fragments) {
    if (self->places_read)
        return;
    self->places_read = true;
    (void)f;
    EACH (a, self->line.atomics) {
        if (layout_unit_equal(a->size.width, GEOMETRY_Z) && !node_key_fragment_id_map_has(fragments, a->node))
            PUSH(&self->places, layout_unit_raw(a->inline_));
    }
}

// Whether a sorted list holds `key`, probing as Rust's `binary_search` does.
static bool places_contain(const struct i32_list *places, int32_t key) {
    if (!places->count)
        return false;
    uint32_t size = places->count, base = 0;
    while (size > 1) {
        uint32_t half = size / 2, mid = base + half;
        if (!(places->at[mid] > key))
            base = mid;
        size -= half;
    }
    return places->at[base] == key;
}

// line_output.rs:747-842
static bool line_output_publish_piece(const struct line_output *self, struct measured_block_frame *f,
                                      const struct step_context *ctx, const struct placed_inline *piece,
                                      struct layout_unit_x2 extent, struct node_key_u32_map *indices,
                                      struct node_key_fragment_id_map fragments, struct layout_point shift,
                                      struct layout_unit_option *out, enum unit_diagnostic *error) {
    // A positioned box's place on the line is no content of the culled
    // box around it: it adds no rectangle (CSS 2.2 §10.3.7).
    if (piece->atomic.some && !piece->extent_of.some && layout_unit_equal(piece->width, GEOMETRY_Z)
        && places_contain(&self->places, layout_unit_raw(piece->inline_))) {
        *out = (struct layout_unit_option){};
        return true;
    }
    // A culled box's rectangle is its own text's content area, a
    // descendant box's border area or an atomic inline's border box; its
    // own padding and border are zero.
    struct node_key source = piece->extent_of.some ? piece->extent_of.value : piece->node;
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, source);
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    struct layout_sides padding;
    TRY(geometry_paddings(style, geometry_metrics_inner(&f->metrics, 0), calc, &padding, error));
    struct layout_sides border = style->border;
    if (!piece->edges.at[0]) {
        padding.left = GEOMETRY_Z;
        border.left = GEOMETRY_Z;
    }
    if (!piece->edges.at[1]) {
        padding.right = GEOMETRY_Z;
        border.right = GEOMETRY_Z;
    }
    struct layout_unit inline_ = piece->inline_;
    struct layout_unit width = piece->width;
    const struct fragment_id *found = nullptr;
    if (piece->atomic.some && piece->extent_of.some)
        found = node_key_fragment_id_map_get(fragments, piece->extent_of.value);
    struct layout_unit top, height;
    if (self->line.empty_inline_line || self->placeholders) {
        top = GEOMETRY_Z;
        height = GEOMETRY_Z;
    } else if (piece->atomic.some && found) {
        struct layout_sides m;
        TRY(geometry_sides(style->margin, geometry_metrics_inner(&f->metrics, 0), calc, &m, error));
        struct layout_size size = fragment_arena_borrow(ctx->arena, *found)->size;
        inline_ = layout_unit_add_add(inline_, m.left);
        width = size.width;
        padding = (struct layout_sides){};
        border = (struct layout_sides){};
        top = layout_unit_add_add(piece->atomic.value.at[0], m.top);
        height = size.height;
    } else {
        top = layout_unit_sub_sub(
            layout_unit_sub_sub(layout_unit_add_add(piece->baseline, extent.at[0]), padding.top), border.top);
        height = layout_unit_add_add(
            layout_unit_add_add(
                layout_unit_add_add(
                    layout_unit_add_add(layout_unit_sub_sub(extent.at[1], extent.at[0]), padding.top),
                    padding.bottom),
                border.top),
            border.bottom);
    }
    if (piece->extent_of.some) {
        padding = (struct layout_sides){};
        border = (struct layout_sides){};
    }
    struct layout_point offset = geometry_translate(
        geometry_translate(self->offset, geometry_point(inline_, layout_unit_add_add(self->line.block, top))),
        shift);
    struct layout_size size = {width, height};
    // Hanging white space inside the piece takes no part in its
    // scrollable overflow (the pinned browser's closing-edge controls).
    struct layout_rect overflow = {.width = size.width, .height = size.height};
    if (self->line.hanging.some) {
        struct layout_unit a = self->line.hanging.value.at[0];
        struct layout_unit b = self->line.hanging.value.at[1];
        struct layout_unit right = layout_unit_add_add(inline_, width);
        struct layout_unit overlap = MAX_OF(layout_unit_compare,
                                            layout_unit_sub_sub(MIN_OF(layout_unit_compare, b, right),
                                                                MAX_OF(layout_unit_compare, a, inline_)),
                                            GEOMETRY_Z);
        if (layout_unit_compare(layout_unit_add_add(a, b),
                                layout_unit_add_add(layout_unit_add_add(inline_, inline_), width))
            > 0) {
            overflow.width = layout_unit_sub_sub(overflow.width, overlap);
        } else {
            overflow.x = overlap;
            overflow.width = layout_unit_sub_sub(overflow.width, overlap);
        }
    }
    uint32_t *index = node_key_u32_map_entry(indices, piece->node, nullptr);
    struct fragment fragment = fragment_default();
    fragment.node = piece->node;
    fragment.index = *index;
    fragment.key =
        (struct space_id_epoch_pair){ctx->key.value.first, ctx->tree->epoch(ctx->tree->self, piece->node)};
    fragment.size = size;
    fragment.padding = padding;
    fragment.border = border;
    fragment.overflow = overflow;
    struct fragment_id id = fragment_arena_insert(ctx->arena, fragment);
    *index += 1;
    PUSH(&measured_block_frame_extras(f)->refs, id);
    measured_block_frame_place(f, ctx, id, offset);
    // A zero-width inline can place a point beyond the line's text.
    // Hanging space does not move the line's scrollable edge.
    bool zero_width = layout_unit_equal(width, GEOMETRY_Z) && layout_unit_compare(height, GEOMETRY_Z) > 0
                      && !self->line.hanging.some;
    *out = zero_width ? (struct layout_unit_option){true, offset.x} : (struct layout_unit_option){};
    return true;
}
