// text/engine/src/lines/paint.rs
#include "../text.h"

// The remaining phases of the same paint job live in paint-2.c and paint-3.c.
size_t paint_run_of(struct prepared_ref p, size_t i);
struct size_option paint_job_order_at(const struct paint_job *self, size_t cursor);
void paint_job_place_metrics(struct paint_job *self, struct prepared_ref p);
void paint_job_place_width(struct paint_job *self, struct prepared_ref p);
void paint_job_start_visual(struct paint_job *self, struct prepared_ref p);
void paint_job_start_emit(struct paint_job *self, struct prepared_ref p, size_t i);
void paint_job_emit_glyphs(struct paint_job *self, struct prepared_ref p, size_t i,
                           struct layout_unit baseline, double inline_, struct f64_option range_end);
void paint_job_push_placed_glyph(struct paint_job *self, struct glyph glyph, struct size_range source,
                                 struct font_instance font, double inline_, struct layout_unit baseline,
                                 double expansion, struct f64_option range_end, bool is_last);

// paint.rs:23-26
bool slot_glyphs_is_empty(struct slot_glyphs self) {
    return self.kind == SLOT_GLYPHS_EMPTY;
}

// paint.rs:28-37
void slot_glyphs_push(struct slot_glyphs *self, struct glyph glyph, struct glyph_list_list *spills) {
    switch (self->kind) {
    case SLOT_GLYPHS_EMPTY:
        *self = (struct slot_glyphs){.kind = SLOT_GLYPHS_ONE, .one = glyph};
        break;
    case SLOT_GLYPHS_ONE: {
        struct glyph first = self->one;
        *self = (struct slot_glyphs){.kind = SLOT_GLYPHS_MANY, .many = spills->count};
        PUSH(spills, LIST_OF(struct glyph_list, first, glyph));
        break;
    }
    case SLOT_GLYPHS_MANY:
        PUSH(&spills->at[self->many], glyph);
        break;
    }
}

// paint.rs:58-71
struct alignment_extent paint_extents(struct font_metrics m, const struct style_text_style *s) {
    struct layout_unit_option used = style_text_style_used_line_height(s);
    double leading =
        used.some ? layout_unit_to_f64(used.value) - (double)(m.ascent + m.descent) : (double)m.line_gap;
    double half = floor(leading * 0.5);
    double above = (double)m.ascent + half;
    return (struct alignment_extent){above, lines_height(m, s) - above};
}

// paint.rs:129-134
struct font_instance_glyph_list_pair glyphs_parts(const struct glyphs *self, const struct cached_run *cache) {
    if (self->kind == GLYPHS_CACHED)
        return (struct font_instance_glyph_list_pair){
            cache->font, SUBLIST(cache->glyphs, self->cached.start, self->cached.end)};
    return (struct font_instance_glyph_list_pair){self->shaped.font, self->shaped.glyphs};
}

// paint.rs:225-231
void paint_job_drop(struct paint_job *self) {
    // Cancellation can leave unconsumed glyph and piece buffers.
    if (self->releases.some) {
        fragment_arena_retire_list_glyph_list(&self->releases.value, TAKE(&self->spills));
        pieces_retire(&self->pieces, &self->releases.value);
    }
}

// paint.rs:251-294
struct paint_job paint_job_new(struct prepared_ref p, size_t start, struct break_point b,
                               struct layout_unit block, double origin, double available) {
    size_t end = items_flow_index(&p.core->flow, b.byte);
    size_t trimmed_start = prepared_core_trim_start_at(p.core, start);
    size_t first = trimmed_start < end ? trimmed_start : end;
    // The final trim can extend through out-of-flow places in find_ends.
    size_t trimmed_end = prepared_core_trim_end_at(p.core, end);
    size_t fit_end = trimmed_end > first ? trimmed_end : first;
    bool space = fit_end < end;
    struct alignment_extent root = paint_extents(p.core->strut, &p.core->styles->at[0]);
    struct paint_job job = paint_job_default();
    job.start = start;
    job.end = end;
    job.first = first;
    job.fit_end = fit_end;
    job.places = fit_end;
    job.ink_end = end;
    job.run = paint_run_of(p, first);
    job.releases = fragment_arena_option_clone(p.core->runs.releases);
    job.needs_alignment = p.core->itemization.boxes.count != 0;
    job.ascent = root.above;
    job.descent = root.below;
    job.x = origin;
    job.available = available;
    job.break_spaces_text = p.core->styles->at[0].white_space == STYLE_WHITE_SPACE_BREAK_SPACES;
    if (start == 0 || items_cell_is_forced_break(p.core->flow.cells.at[start - 1]))
        job.prefix_spaces = (struct size_range){start, start};
    else
        job.prefix_spaces = (struct size_range){end, end};
    job.leading_end = first;
    job.aligned = origin;
    job.shape_failure = p.core->shape_failure;
    job.b = b;
    job.block = block;
    job.origin = origin;
    job.ends = (struct ends_option){true, {.kind = ENDS_CONTENT, .content = {false}}};
    job.space = space;
    return job;
}

// paint.rs:296-305
struct paint_job paint_job_with_scratch(struct paint_job self, struct paint_scratch scratch) {
    self.slots = scratch.slots;
    self.order = scratch.order;
    self.order_levels = scratch.order_levels;
    self.spills = scratch.spills;
    if (self.needs_alignment)
        self.alignment = scratch.alignment;
    return self;
}

// paint.rs:307-319
struct paint_scratch paint_job_take_scratch(struct paint_job *self) {
    self->slots.count = 0;
    self->order.count = 0;
    self->order_levels.count = 0;
    self->spills.count = 0;
    return (struct paint_scratch){
        .slots = TAKE(&self->slots),
        .order = TAKE(&self->order),
        .order_levels = TAKE(&self->order_levels),
        .spills = TAKE(&self->spills),
        .alignment = TAKE(&self->alignment),
    };
}

// paint.rs:321-364
struct lines_line_f64_pair_option paint_job_poll(struct paint_job *self, struct prepared_ref p,
                                                 struct shaper *shaper, struct job_budget *budget) {
    if (budget->remaining == 0)
        return (struct lines_line_f64_pair_option){};
    if (self->phase.kind == PAINT_PHASE_TRIM && self->ends.some) {
        struct lines_line_f64_pair_option_option done =
            paint_job_try_paint_simple_ltr(self, p, shaper, budget);
        if (done.some)
            return done.value;
        paint_job_try_start_direct_ltr(self, p, shaper);
    }
    while (job_budget_charge(budget, 1)) {
        if (self->phase.kind == PAINT_PHASE_DIRECT_LTR) {
            if (direct_ltr_paint(&self->phase.direct_ltr, p, self->run, self->fit_end, &self->x,
                                 &self->glyphs)) {
                self->used = self->x - self->origin;
                return (struct lines_line_f64_pair_option){true, paint_job_finish(self, p)};
            }
            continue;
        }
        for (size_t steps = 0; steps < STEPS_PER_CHARGE; steps++) {
            if (paint_job_find_ends(self, p))
                continue;
            struct bool_option step = paint_job_step(self, p, shaper);
            if (!step.some)
                return (struct lines_line_f64_pair_option){};
            if (step.value)
                return (struct lines_line_f64_pair_option){true, paint_job_finish(self, p)};
        }
    }
    return (struct lines_line_f64_pair_option){};
}

// paint.rs:367-659
struct bool_option paint_job_step(struct paint_job *self, struct prepared_ref p, struct shaper *shaper) {
    const struct items_flow *flow = &p.core->flow;
    switch (self->phase.kind) {
    case PAINT_PHASE_TRIM:
        if (self->ink_end > self->fit_end && prepared_ref_trims_ink(p, self->ink_end - 1, self->end)) {
            self->ink_end -= 1;
            return (struct bool_option){true, false};
        }
        self->fit_end = prepared_ref_measured_end(p, self->fit_end, self->ink_end);
        if (self->slots.room < self->end - self->start)
            array_reserve_bytes((void **)&self->slots.at, &self->slots.room, self->end - self->start,
                                sizeof *self->slots.at);
        if (self->first < self->ink_end && self->glyphs.room < self->ink_end - self->first)
            array_reserve_bytes((void **)&self->glyphs.at, &self->glyphs.room, self->ink_end - self->first,
                                sizeof *self->glyphs.at);
        self->phase = (struct paint_phase){.kind = PAINT_PHASE_SLOTS};
        break;
    case PAINT_PHASE_DIRECT_LTR:
        UNREACHABLE("internal error: entered unreachable code");
        break;
    case PAINT_PHASE_SLOTS:
        if (self->slots.count < self->end - self->start) {
            size_t i = self->start + self->slots.count;
            const struct items_cell *cell = &p.core->flow.cells.at[i];
            if (paint_has_text_range(flow, i, p.settings))
                self->range_count += 1;
            self->has_empty_inline |=
                items_cell_is_empty_inline(*cell)
                || (items_cell_is_place(*cell) && itemization_context(&p.core->itemization, i).some);
            struct size_option context = itemization_context(&p.core->itemization, i);
            size_t text_item = i;
            struct paint_slot *previous = LAST(self->slots);
            if (previous) {
                const struct items_cell *before = &p.core->flow.cells.at[i - 1];
                struct size_option before_context = itemization_context(&p.core->itemization, i - 1);
                bool same_context =
                    context.some == before_context.some && context.value == before_context.value;
                if (context.some && same_context && items_flow_style(flow, i - 1) == items_flow_style(flow, i)
                    && !(items_cell_is_atomic(*before) || items_cell_is_empty_inline(*before))
                    && !(items_cell_is_atomic(*cell) || items_cell_is_empty_inline(*cell)))
                    text_item = previous->text_item;
            }
            struct paint_slot slot = paint_slot_default();
            slot.text_item = text_item;
            PUSH(&self->slots, slot);
        } else {
            if (self->text_ranges.room < self->range_count)
                array_reserve_bytes((void **)&self->text_ranges.at, &self->text_ranges.room, self->range_count,
                                    sizeof *self->text_ranges.at);
            self->phase = (struct paint_phase){.kind = PAINT_PHASE_RUN};
        }
        break;
    case PAINT_PHASE_RUN:
        paint_job_start_run(self, p, shaper);
        break;
    case PAINT_PHASE_SHAPE: {
        struct shaped_run_shape_failure_result_option_bool_pair shape =
            isolated_shape_step(&self->phase.shape, shaper, &p.core->flow.text, self->synchronous);
        if (shape.first.some) {
            if (shape.first.value.ok) {
                self->phase = (struct paint_phase){
                    .kind = PAINT_PHASE_GLYPHS,
                    .glyphs = {.first = {.kind = GLYPHS_SHAPED, .shaped = shape.first.value.value},
                               .second = 0}};
            } else {
                self->shape_failure = (struct shape_failure_option){true, shape.first.value.error};
                self->phase = (struct paint_phase){.kind = PAINT_PHASE_METRICS};
            }
        } else if (shape.second) {
            return (struct bool_option){};
        }
        break;
    }
    case PAINT_PHASE_GLYPHS: {
        struct font_instance_glyph_list_pair parts =
            glyphs_parts(&self->phase.glyphs.first, &p.core->runs.values.at[self->run]);
        if (self->phase.glyphs.second < parts.second.count) {
            struct glyph glyph = parts.second.at[self->phase.glyphs.second];
            size_t i = items_flow_index(flow, glyph.cluster);
            struct paint_slot *slot = &self->slots.at[i - self->start];
            slot->advance += (double)glyph.advance;
            slot->font = parts.first;
            slot_glyphs_push(&slot->glyphs, glyph, &self->spills);
            self->phase.glyphs.second += 1;
        } else {
            self->phase = (struct paint_phase){.kind = PAINT_PHASE_METRICS};
        }
        break;
    }
    case PAINT_PHASE_METRICS:
        if (self->cursor > self->run_start) {
            self->cursor -= 1;
            paint_job_place_metrics(self, p);
        } else {
            self->run += 1;
            self->phase = (struct paint_phase){.kind = PAINT_PHASE_RUN};
        }
        break;
    case PAINT_PHASE_ALIGN:
        if (alignment_alignment_step(&self->alignment.value, p, self->start, &self->slots)) {
            struct alignment_extent extent = alignment_alignment_extent(&self->alignment.value);
            self->ascent = extent.above;
            self->descent = extent.below;
            self->phase = (struct paint_phase){.kind = PAINT_PHASE_WIDTH};
        }
        break;
    case PAINT_PHASE_WIDTH:
        if (self->cursor < self->slots.count)
            paint_job_place_width(self, p);
        else
            paint_job_start_visual(self, p);
        break;
    case PAINT_PHASE_VISUAL:
        if (visual_order_step(&self->phase.visual, &p.core->bidi)) {
            self->order = TAKE(&self->phase.visual.result.order);
            self->order_levels = TAKE(&self->phase.visual.result.levels);
            self->phase = (struct paint_phase){
                .kind = p.core->itemization.boxes.count == 0 ? PAINT_PHASE_EMIT : PAINT_PHASE_OBSERVE};
        }
        break;
    case PAINT_PHASE_OBSERVE: {
        struct size_option cell = paint_job_order_at(self, self->visual_cursor);
        if (cell.some) {
            self->visual_cursor += 1;
            struct size_option index = itemization_context(&p.core->itemization, cell.value);
            if (index.some)
                self->phase = (struct paint_phase){.kind = PAINT_PHASE_OBSERVE_BOX,
                                                   .observe_box = {cell.value, index.value}};
        } else {
            self->visual_cursor = 0;
            self->phase = (struct paint_phase){.kind = PAINT_PHASE_ATTACH};
        }
        break;
    }
    case PAINT_PHASE_OBSERVE_BOX: {
        size_t cell = self->phase.observe_box.cell;
        const struct itemize_inline_box *bx = &p.core->itemization.boxes.at[self->phase.observe_box.index];
        struct items_cell c = p.core->flow.cells.at[cell];
        bool has_content;
        if (items_cell_is_forced_break(c))
            has_content = cell + 1 == bx->cells.end && inline_edge_advance(bx->edges.at[1]) != 0.;
        else
            has_content = items_cell_is_place(c)
                          || (self->first <= cell && cell < self->ink_end && !items_cell_is_bidi_control(c));
        size_t box_start = bx->cells.start > self->start ? bx->cells.start : self->start;
        if (!bx->culled && box_start == cell)
            self->slots.at[cell - self->start].opening_box =
                (struct size_option){true, self->phase.observe_box.index};
        pieces_observe(&self->pieces, p, self->phase.observe_box.index, cell,
                       (struct size_range){self->start, self->end}, has_content);
        if (bx->parent.some) {
            self->phase.observe_box.index = bx->parent.value;
        } else {
            self->phase = (struct paint_phase){.kind = PAINT_PHASE_OBSERVE};
        }
        break;
    }
    case PAINT_PHASE_ATTACH: {
        struct size_inline_edge_pair_x2_option edges = pieces_attachment(&self->pieces, self->visual_cursor);
        if (edges.some) {
            for (size_t side = 0; side < 2; side++) {
                size_t cell = edges.value.at[side].first;
                struct inline_edge edge = edges.value.at[side].second;
                // A margin can cancel the advance of a real border or padding.
                self->has_line_content |= !inline_edge_equal(edge, (struct inline_edge){})
                                          && items_cell_is_outside_line_breaking(p.core->flow.cells.at[cell]);
                self->slots.at[cell - self->start].visual_edges.at[side] += inline_edge_advance(edge);
            }
            self->visual_cursor += 1;
        } else {
            self->visual_cursor = 0;
            self->phase = (struct paint_phase){.kind = PAINT_PHASE_EMIT};
        }
        break;
    }
    case PAINT_PHASE_EMIT: {
        struct size_option i = paint_job_order_at(self, self->visual_cursor);
        if (i.some) {
            self->visual_cursor += 1;
            paint_job_start_emit(self, p, i.value);
        } else {
            self->visual_cursor = 0;
            self->phase = (struct paint_phase){.kind = PAINT_PHASE_EMIT_PIECES};
        }
        break;
    }
    case PAINT_PHASE_EMIT_BOX: {
        size_t cell = self->phase.emit_box.cell;
        size_t index = self->phase.emit_box.index;
        const struct itemize_inline_box *bx = &p.core->itemization.boxes.at[index];
        struct items_cell c = p.core->flow.cells.at[cell];
        struct leaf_option_option *up = &self->phase.emit_box.up;
        bool empty = !up->some && items_cell_is_empty_inline(c);
        bool trimmed = !(self->first <= cell && cell < self->ink_end);
        if (!up->some) {
            struct leaf_option leaf = {};
            if (items_cell_is_forced_break(c))
                // A preserved newline is a zero-width rectangle of its own.
                leaf = (struct leaf_option){true, {.kind = LEAF_TAB, .tab = index}};
            else if (trimmed)
                leaf = (struct leaf_option){};
            else if (items_cell_is_atomic(c))
                leaf = (struct leaf_option){
                    true, {.kind = LEAF_ATOMIC, .atomic = items_flow_atomic(flow, cell)->node}};
            else if (items_cell_is_tab(c))
                leaf = (struct leaf_option){true, {.kind = LEAF_TAB, .tab = index}};
            else if (items_cell_is_bidi_control(c) || items_cell_is_empty_inline(c))
                leaf = (struct leaf_option){};
            else
                leaf = (struct leaf_option){true, {.kind = LEAF_TEXT, .text = index}};
            up->some = true;
            up->value = leaf;
        }
        struct leaf_option leaf = up->value;
        bool sets = pieces_sets_baseline(&self->pieces, index, cell);
        struct layout_unit_option piece_baseline = {};
        if (sets) {
            piece_baseline.some = true;
            piece_baseline.value =
                self->alignment.some
                    ? lines_unit(self->ascent + alignment_alignment_box_offset(&self->alignment.value, index),
                                 ROUNDING_TRUNC)
                    : self->phase.emit_box.baseline;
        }
        pieces_place(&self->pieces, index, cell, piece_baseline, &self->phase.emit_box.interval);
        if (!bx->culled && !trimmed && !(items_cell_is_bidi_control(c) || items_cell_is_forced_break(c))) {
            size_t i = cell - self->start;
            // The opener travels beside the next cell. Its level
            // puts it on that cell's visual left or right.
            bool opening = self->slots.at[i].opening_box.some && self->slots.at[i].opening_box.value < index;
            bool rtl =
                !self->direct_ltr && self->order_levels.at[i].some && self->order_levels.at[i].value % 2 != 0;
            struct bool_x2 boundary = {{opening && !rtl, opening && rtl}};
            pieces_fragment(&self->pieces, index, cell, self->phase.emit_box.visual, boundary,
                            self->phase.emit_box.interval);
        }
        if (bx->culled && !empty) {
            size_t style = items_flow_style(flow, cell);
            struct u8_option level = self->phase.emit_box.piece_level;
            size_t item = self->slots.at[cell - self->start].text_item;
            bool discretionary = items_cell_is_soft_hyphen(c) && leaf.some && leaf.value.kind == LEAF_TEXT
                                 && query_settings_applies(p.settings, PLACE_RULE_DISCRETIONARY_PIECE);
            if (discretionary && self->hyphen_end.some
                && self->hyphen_end.value == items_flow_byte(flow, cell + 1)) {
                struct u8_option order_level =
                    paint_order_level_at(self->direct_ltr, self->order_levels, cell - self->start);
                bool rtl = order_level.some && order_level.value % 2 != 0;
                double position = self->phase.emit_box.content.at[rtl ? 1 : 0];
                struct leaf_option parts[2] = {leaf, {true, {.kind = LEAF_HYPHEN}}};
                struct f64_x2 intervals[2] = {{{position, position}}, self->phase.emit_box.content};
                for (size_t k = 0; k < 2; k++) {
                    // A right-to-left cell takes its parts in reverse.
                    size_t part = rtl ? 1 - k : k;
                    pieces_leaf(&self->pieces, index, parts[part], item, order_level, intervals[part],
                                self->phase.emit_box.visual, self->phase.emit_box.baseline, style);
                }
            } else {
                // An untaken soft hyphen has a zero-width position in
                // its text fragment, including at a change of level.
                bool spaced = discretionary && self->b.kind == BREAK_KIND_SOFT
                              && hyphen_hidden_piece(p, cell, self->start, self->end);
                struct leaf_option kept = spaced ? (struct leaf_option){} : leaf;
                struct u8_option level_here =
                    discretionary
                        ? paint_order_level_at(self->direct_ltr, self->order_levels, cell - self->start)
                        : level;
                pieces_leaf(&self->pieces, index, kept, item, level_here, self->phase.emit_box.content,
                            self->phase.emit_box.visual, self->phase.emit_box.baseline, style);
            }
        }
        // Each owned fragment is also a rectangle of each culled
        // box around it. An empty box has one rectangle of its own.
        if (empty || !bx->culled) {
            up->some = true;
            up->value = (struct leaf_option){true, pieces_descendant(&self->pieces, index)};
        }
        if (bx->parent.some) {
            self->phase.emit_box.index = bx->parent.value;
        } else {
            paint_job_emit_glyphs(self, p, cell, self->phase.emit_box.baseline, self->phase.emit_box.inline_,
                                  self->phase.emit_box.range_end);
        }
        break;
    }
    case PAINT_PHASE_EMIT_PIECES: {
        struct placed_inline_option piece =
            pieces_next(&self->pieces, p.core->itemization.boxes, self->atomics);
        if (piece.some)
            PUSH(&self->placed_pieces, piece.value);
        else
            self->phase = (struct paint_phase){.kind = PAINT_PHASE_CLEANUP};
        break;
    }
    case PAINT_PHASE_CLEANUP:
        return (struct bool_option){true, POP(&self->spills) == nullptr};
    case PAINT_PHASE_EMIT_GLYPHS: {
        struct glyph *glyph = POP_FRONT(&self->phase.emit_glyphs.glyphs);
        if (glyph) {
            const double at = self->phase.emit_glyphs.inline_;
            self->phase.emit_glyphs.inline_ += (double)glyph->advance;
            paint_job_push_placed_glyph(self, *glyph, self->phase.emit_glyphs.source,
                                        self->phase.emit_glyphs.font, at, self->phase.emit_glyphs.baseline,
                                        self->phase.emit_glyphs.expansion, self->phase.emit_glyphs.range_end,
                                        self->phase.emit_glyphs.glyphs.count == 0);
        } else {
            struct placed_glyph *last = LAST(self->glyphs);
            if (!last)
                UNREACHABLE("expected an emitted glyph");
            self->pen_gap = self->x - layout_unit_to_f64(last->inline_) - (double)last->glyph.advance;
            self->phase = (struct paint_phase){.kind = PAINT_PHASE_EMIT};
        }
        break;
    }
    }
    return (struct bool_option){true, false};
}
