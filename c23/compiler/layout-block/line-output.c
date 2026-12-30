// layout/block/src/line_output.rs
#include "layout-block.h"

enum : size_t { LINES_PER_CHUNK = 256 };
enum : size_t { PARTS = 256 };
enum : uint32_t { BOXED = 256 };

// The state of a publication of more than one chunk: the list being filled, and the lines
// still to move into it, taken from the chunks in order.
struct line_output_gather {
    struct line_record_list list;
    struct line_record_list_list chunks;
    size_t chunk;
    size_t at;
};

static struct layout_unit line_output_unit_min(struct layout_unit a, struct layout_unit b) {
    return a.value <= b.value ? a : b;
}

static struct layout_unit line_output_unit_max(struct layout_unit a, struct layout_unit b) {
    return a.value >= b.value ? a : b;
}

static size_t line_output_size_min(size_t a, size_t b) {
    return a <= b ? a : b;
}

// Moves up to `count` lines from the chunks into the list being filled.
static void line_output_gather_extend(struct line_output_gather *gather, size_t count) {
    while (count && gather->chunk < gather->chunks.count) {
        const struct line_record_list *chunk = &gather->chunks.at[gather->chunk];
        if (gather->at == chunk->count) {
            gather->chunk++;
            gather->at = 0;
            continue;
        }
        PUSH(&gather->list, chunk->at[gather->at]);
        gather->at++;
        count--;
    }
}

// The lines a gather has not moved yet, in order.
static struct line_record_list line_output_gather_rest(const struct line_output_gather *gather) {
    struct line_record_list rest = {};
    for (size_t c = gather->chunk; c < gather->chunks.count; c++) {
        const struct line_record_list *chunk = &gather->chunks.at[c];
        for (size_t i = c == gather->chunk ? gather->at : 0; i < chunk->count; i++)
            PUSH(&rest, chunk->at[i]);
    }
    return rest;
}

// line_output.rs:43-45
size_t line_output_pending_len(const struct line_output_pending *self) {
    return (size_t)self->full.count * LINES_PER_CHUNK + self->last.count;
}

// line_output.rs:48-58
bool line_output_pending_hashed(struct line_output_pending *self, size_t lines, size_t *left) {
    while (lines_hash_lines(&self->hash) < lines) {
        size_t line = lines_hash_lines(&self->hash);
        size_t chunk = line / LINES_PER_CHUNK;
        const struct line_record_list *list = chunk < self->full.count ? &self->full.at[chunk] : &self->last;
        if (!lines_hash_add_part(&self->hash, &list->at[line % LINES_PER_CHUNK], left))
            return false;
    }
    return true;
}

// line_output.rs:63-71
void line_output_pending_written(struct line_output_pending *self) {
    size_t left = PARTS;
    size_t len = line_output_pending_len(self);
    if (!line_output_pending_hashed(self, len ? len - 1 : 0, &left))
        return;
    if (self->last.count)
        lines_hash_add_glyphs(&self->hash, &self->last.at[self->last.count - 1], &left);
}

// line_output.rs:74-83
void line_output_pending_push(struct line_output_pending *self, struct line_record record) {
    line_output_pending_written(self);
    if (self->last.count == LINES_PER_CHUNK) {
        PUSH(&self->full, self->last);
        self->last = (struct line_record_list){};
    }
    PUSH(&self->last, record);
}

// line_output.rs:84-87
struct line_record *line_output_pending_last_mut(struct line_output_pending *self) {
    line_output_pending_written(self);
    if (!self->last.count)
        panic(TEXT("a line is being written"));
    return &self->last.at[self->last.count - 1];
}

// line_output.rs:88-126
struct lines_id_option line_output_pending_publish(struct line_output_pending *self,
                                                   const struct fragment_arena *arena,
                                                   struct job_budget *budget) {
    if (!self->lookup.some) {
        // The hash is finished over the lines where they stand, before they are
        // gathered: `PARTS` parts with the call, and as many more for its one charge.
        if (!self->gather) {
            size_t lines = line_output_pending_len(self);
            size_t left = PARTS;
            if (!line_output_pending_hashed(self, lines, &left)) {
                left = PARTS;
                if (!job_budget_charge(budget, 1) || !line_output_pending_hashed(self, lines, &left))
                    return (struct lines_id_option){};
            }
        }
        struct line_record_list records;
        if (!self->full.count && !self->gather) {
            records = self->last;
            self->last = (struct line_record_list){};
        } else {
            if (!self->gather) {
                size_t lines = line_output_pending_len(self);
                struct line_output_gather *created = allocate(sizeof *created);
                created->list.at = allocate(lines * sizeof *created->list.at);
                created->list.room = (uint32_t)lines;
                created->chunks = self->full;
                PUSH(&created->chunks, self->last);
                self->full = (struct line_record_list_list){};
                self->last = (struct line_record_list){};
                self->gather = created;
            }
            struct line_output_gather *gather = self->gather;
            if (gather->list.count < gather->list.room) {
                if (!job_budget_charge(budget, 1))
                    return (struct lines_id_option){};
                line_output_gather_extend(gather, LINES_PER_CHUNK);
                if (gather->list.count < gather->list.room)
                    return (struct lines_id_option){};
            }
            records = gather->list;
            self->gather = nullptr;
        }
        self->lookup = (struct line_intern_option){true, line_intern_new(records, &self->hash)};
    }
    return fragment_arena_poll_lines(arena, &self->lookup.value, budget);
}

// line_output.rs:127-137
void line_output_pending_retire(struct line_output_pending *self, const struct fragment_arena *arena) {
    fragment_arena_retire_values_line_record(arena, self->last);
    self->last = (struct line_record_list){};
    struct line_record_list full = {};
    EACH (chunk, self->full)
        EXTEND(&full, *chunk);
    self->full = (struct line_record_list_list){};
    fragment_arena_retire_values_line_record(arena, full);
    if (self->gather) {
        struct line_output_gather *gather = self->gather;
        self->gather = nullptr;
        fragment_arena_retire_values_line_record(arena, gather->list);
        fragment_arena_retire_values_line_record(arena, line_output_gather_rest(gather));
    }
    if (self->lookup.some) {
        struct line_intern lookup = self->lookup.value;
        self->lookup = (struct line_intern_option){};
        struct line_record_list_option records = line_intern_into_records(lookup);
        if (records.some)
            fragment_arena_retire_values_line_record(arena, records.value);
    }
}

// line_output.rs:138-169
bool line_output_pending_shift_one(struct line_output_pending *self, size_t *index, size_t *coordinate,
                                   struct layout_unit dy) {
    if (*index >= line_output_pending_len(self))
        return false;
    if (!lines_hash_is_empty(&self->hash))
        self->hash = lines_hash_default();
    size_t chunk = *index / LINES_PER_CHUNK;
    struct line_record_list *list = chunk < self->full.count ? &self->full.at[chunk] : &self->last;
    struct line_record *line = &list->at[*index % LINES_PER_CHUNK];
    size_t i = *coordinate;
    struct layout_unit *y;
    if (i == 0)
        y = &line->origin.y;
    else if (i <= line->glyphs.count)
        y = &line->glyphs.at[i - 1].position.y;
    else if (i <= line->glyphs.count + line->text_ranges.count)
        y = &line->text_ranges.at[i - line->glyphs.count - 1].position.y;
    else
        y = &line->atomics.at[i - line->glyphs.count - line->text_ranges.count - 1].bounds.y;
    *y = layout_unit_add_add(*y, dy);
    *coordinate += 1;
    if (*coordinate == 1 + line->glyphs.count + line->atomics.count + line->text_ranges.count) {
        *coordinate = 0;
        *index += 1;
    }
    return true;
}

// line_output.rs:216-250
bool shifts_advance(struct shifts *self, const struct measured_block_frame *f, const struct step_context *ctx,
                    const struct prepared_prepared *prepared, bool *out, enum unit_diagnostic *error) {
    const struct itemize_inline_box_list *boxes = &prepared->core->itemization.boxes;
    if (!self->relative) {
        size_t end = line_output_size_min(self->scanned + 32, boxes->count);
        for (size_t i = self->scanned; i < end && !self->relative; i++)
            self->relative =
                ctx->tree->style(ctx->tree->self, boxes->at[i].node)->position == STYLE_POSITION_RELATIVE;
        self->scanned = end;
        if (!self->relative) {
            *out = end == boxes->count;
            return true;
        }
    }
    size_t at = self->by_box.count;
    size_t end = line_output_size_min(at + 32, boxes->count);
    struct layout_unit_option_x2 basis = measured_block_frame_child_percent_basis(f);
    struct writing writing = ctx->tree->style(ctx->tree->self, ctx->node)->writing;
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    for (size_t i = at; i < end; i++) {
        const struct itemize_inline_box *b = &boxes->at[i];
        struct layout_point shift = {};
        if (b->parent.some)
            shift = self->by_box.at[b->parent.value];
        const struct style_box_style *style = ctx->tree->style(ctx->tree->self, b->node);
        if (style->position == STYLE_POSITION_RELATIVE) {
            struct layout_point relative;
            if (!positioned_relative_offset(style->inset, basis, writing, calc, &relative, error))
                return false;
            shift = geometry_translate(shift, relative);
        }
        PUSH(&self->by_box, shift);
        node_key_layout_point_map_put(&self->by_node, b->node, shift);
    }
    *out = end == boxes->count;
    return true;
}

// line_output.rs:252-257
struct layout_point shifts_cell(const struct shifts *self, const struct prepared_prepared *prepared,
                                size_t cell) {
    struct size_option context = itemization_context(&prepared->core->itemization, cell);
    if (context.some && self->by_box.count)
        return self->by_box.at[context.value];
    return (struct layout_point){};
}

// line_output.rs:259-261
struct layout_point shifts_node(const struct shifts *self, struct node_key node) {
    const struct layout_point *at = node_key_layout_point_map_get(self->by_node, node);
    return at ? *at : (struct layout_point){};
}

// line_output.rs:265-271
bool line_output_font_extents(const struct style_text_style *style, struct shaper *shaper,
                              struct layout_unit_x2 *out, enum unit_diagnostic *error) {
    struct font_metrics metrics = shaper->metrics(shaper->self, style->font.font);
    return layout_unit_saturating_from_f64(-(double)metrics.ascent, ROUNDING_FLOOR, &out->at[0], error)
           && layout_unit_saturating_from_f64((double)metrics.descent, ROUNDING_CEIL, &out->at[1], error);
}

// line_output.rs:279-362
struct line_output line_output_new(struct measured_block_frame *f, struct lines_line line,
                                   struct layout_point offset, struct layout_unit inline_shift,
                                   bool placeholders, enum types_direction direction) {
    struct placed_text_range_list ranges = line.text_ranges;
    line.text_ranges = (struct placed_text_range_list){};
    bool phantom = line.empty_inline_line || placeholders;
    if (placeholders) {
        line.height = LAYOUT_UNIT_ZERO;
        line.baseline = LAYOUT_UNIT_ZERO;
    }
    if (!phantom) {
        f->adjoins = false;
        f->has_content = true;
        f->pending = (struct margin_strut){};
        f->cleared_end_margin = false;
    }
    // A phantom line (CSS 2 §9.4.2: only empty inline boxes) is not in
    // the flow: the cursor and the pending margin stay as they were.
    if (!phantom) {
        f->cursor = layout_sum_add_unit(
            layout_sum_add_unit(layout_sum_add_unit(LAYOUT_SUM_ZERO, offset.y), line.block), line.height);
    }
    if (!placeholders)
        f->width = line_output_unit_max(
            f->width, layout_unit_add_add(layout_unit_add_add(line.origin, line.used), inline_shift));
    offset.x = layout_unit_add_add(offset.x, inline_shift);
    if (!phantom) {
        struct layout_unit baseline = logical_line_offset(f->space.writing.mode, line.height, line.baseline);
        measured_block_frame_baseline(f, (struct layout_unit_option){true, baseline},
                                      (struct layout_unit_option){true, baseline},
                                      layout_unit_add_add(offset.y, line.block));
    }
    if (!f->lines) {
        struct line_output_pending *pending = allocate(sizeof *pending);
        *pending = line_output_pending_default();
        struct pending_lines *lines = allocate(sizeof *lines);
        *lines = line_output_pending_as_pending_lines(pending);
        f->lines = lines;
    }
    struct line_selection_extension_option selection = {};
    if (line.selection_extension.some)
        selection = (struct line_selection_extension_option){true, line.selection_extension.value.first};
    struct line_record record = {
        .bytes = line.bytes,
        .source = line.source,
        .origin = {layout_unit_add_add(offset.x, line.origin), layout_unit_add_add(offset.y, line.block)},
        .height = line.height,
        .baseline = line.baseline,
        .used = line.used,
        .forced = line.forced,
        .selection_extension = selection,
        .inline_extent = {{LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO}},
    };
    f->lines->push(f->lines->self, record);

    struct layout_unit left = layout_unit_add_add(offset.x, line.origin);
    struct layout_unit scroll =
        line.selection_extension.some ? line.selection_extension.value.second : LAYOUT_UNIT_ZERO;
    return (struct line_output){
        .line = line,
        .ranges = ranges,
        .offset = offset,
        .block_extent = {{LAYOUT_UNIT_MAX, LAYOUT_UNIT_MIN}},
        .inline_extent = {{
            layout_unit_add_add(left, line_output_unit_min(scroll, LAYOUT_UNIT_ZERO)),
            layout_unit_add_add(layout_unit_add_add(left, line.scrollable_width),
                                line_output_unit_max(scroll, LAYOUT_UNIT_ZERO)),
        }},
        .cells = {{SIZE_MAX, SIZE_MAX}},
        .placeholders = placeholders,
        .direction = direction,
    };
}

// line_output.rs:364-407
void line_output_publish_overflow(const struct line_output *self, struct measured_block_frame *f,
                                  const struct step_context *ctx) {
    // CSS Overflow 3 §2.2 and CSS Inline 3 §5: the line box and its
    // inline content area contribute separately. End padding follows flow.
    struct layout_unit top = layout_unit_add_add(self->offset.y, self->line.block);
    struct layout_unit extent[2];
    if (self->block_extent.at[0].value <= self->block_extent.at[1].value) {
        extent[0] = line_output_unit_min(self->block_extent.at[0], LAYOUT_UNIT_ZERO);
        extent[1] = line_output_unit_max(self->block_extent.at[1], self->line.height);
    } else {
        extent[0] = LAYOUT_UNIT_ZERO;
        extent[1] = self->line.height;
    }
    struct layout_unit start = layout_unit_add_add(top, extent[0]);
    struct layout_unit left = self->inline_extent.at[0];
    struct layout_unit right = self->inline_extent.at[1];
    struct layout_sides parent_padding = f->metrics.padding;
    struct scroll_content *scroll = measured_block_frame_scroll_content_mut(f);
    if (scroll) {
        struct writing writing = ctx->tree->style(ctx->tree->self, ctx->node)->writing;
        struct layout_sides padding = logical_flow_sides(writing, parent_padding);
        struct layout_unit end = layout_unit_add_add(
            top, line_output_unit_max(extent[1], layout_unit_add_add(self->line.height, padding.bottom)));
        struct layout_sides flow_padding = padding;
        flow_padding.bottom = LAYOUT_UNIT_ZERO;
        scroll_content_include_flow(
            scroll, (struct layout_point){left, start},
            (struct layout_size){layout_unit_sub_sub(right, left), layout_unit_sub_sub(end, start)},
            (struct layout_sides){}, flow_padding, logical_flow_reverse(writing));
    } else {
        measured_block_frame_include_overflow(
            f,
            (struct layout_rect){left, start, layout_unit_sub_sub(right, left),
                                 layout_unit_sub_sub(layout_unit_add_add(top, extent[1]), start)},
            (struct layout_point){});
    }
}

// line_output.rs:410-488
bool line_output_visit_cells(struct line_output *self, const struct prepared_prepared *prepared,
                             struct size_size_layout_unit_x2_pair_list_map box_edges,
                             struct node_key_fragment_id_map fragments, struct shaper *shaper, bool *out,
                             enum unit_diagnostic *error) {
    if (!box_edges.count && prepared_core_is_plain_line_output(prepared->core)) {
        *out = true;
        return true;
    }
    const struct items_flow *flow = &prepared->core->flow;
    if (self->cells.at[0] == SIZE_MAX) {
        self->cells.at[0] = items_flow_index(flow, self->line.bytes.start);
        self->cells.at[1] = items_flow_index(flow, self->line.bytes.end);
    }
    size_t start = self->cells.at[0];
    size_t end = self->cells.at[1];
    size_t stop = line_output_size_min(end, start + 128);
    for (size_t index = start; index < stop; index++) {
        struct items_cell cell = flow->cells.at[index];
        self->boxed |= items_cell_is_empty_inline(cell);
        // An atomic with no fragment of its own is a positioned box.
        const struct atomic_cell *atomic = items_flow_atomic(flow, index);
        if (atomic && !node_key_fragment_id_map_has(fragments, atomic->node)) {
            struct u8_option level = bidi_paragraph_level(&prepared->core->bidi, index);
            uint32_t bidi_level = level.some ? level.value : prepared->core->bidi.base;
            uint32_t boxed = self->boxed ? BOXED : 0;
            node_key_u32_map_put(&self->out_of_flow, atomic->node, bidi_level | boxed);
        }
        size_t cell_style = items_flow_style(flow, index);
        const struct style_text_style *style = &prepared->core->styles->at[cell_style];
        if (style->vertical_align.kind != STYLE_VERTICAL_ALIGN_BASELINE)
            continue;
        bool tab = items_cell_is_tab(cell);
        // Shifted pieces have already measured the aligned border area.
        const struct size_layout_unit_x2_pair_list *boxes = nullptr;
        if (!self->line.shifted_baselines)
            boxes = size_size_layout_unit_x2_pair_list_map_get(box_edges, cell_style);
        if (!tab && !boxes)
            continue;
        struct layout_unit_x2 extent;
        if (self->cell_extent_cache.some && self->cell_extent_cache.value.first == cell_style) {
            extent = self->cell_extent_cache.value.second;
        } else {
            if (!line_output_font_extents(style, shaper, &extent, error))
                return false;
            if (boxes) {
                EACH (edge, *boxes) {
                    struct layout_unit_x2 edges;
                    if (!line_output_font_extents(&prepared->core->styles->at[edge->first], shaper, &edges,
                                                  error))
                        return false;
                    extent.at[0] = line_output_unit_min(extent.at[0],
                                                        layout_unit_sub_sub(edges.at[0], edge->second.at[0]));
                    extent.at[1] = line_output_unit_max(extent.at[1],
                                                        layout_unit_add_add(edges.at[1], edge->second.at[1]));
                }
            }
        }
        self->cell_extent_cache = (struct size_layout_unit_x2_pair_option){true, {cell_style, extent}};
        // A glyphless tab sits on its box's placed baseline, which a
        // shifted box moves off the line's.
        struct layout_unit baseline = self->line.baseline;
        if (tab) {
            struct size_option context = itemization_context(&prepared->core->itemization, index);
            if (context.some) {
                struct node_key node = prepared->core->itemization.boxes.at[context.value].node;
                EACH (piece, self->line.pieces) {
                    if (node_key_equal(piece->node, node) && !piece->extent_of.some) {
                        baseline = piece->baseline;
                        break;
                    }
                }
            }
        }
        self->block_extent.at[0] =
            line_output_unit_min(self->block_extent.at[0], layout_unit_add_add(baseline, extent.at[0]));
        self->block_extent.at[1] =
            line_output_unit_max(self->block_extent.at[1], layout_unit_add_add(baseline, extent.at[1]));
    }
    self->cells.at[0] = stop;
    *out = stop == end;
    return true;
}
