// text/engine/src/lines/paint.rs
#include "../text.h"

bool paint_job_justifiable_space(const struct paint_job *self, struct prepared_ref p, size_t i);
struct u8_option paint_job_piece_level(const struct paint_job *self, struct prepared_ref p, size_t cell,
                                       size_t owner_end);
void paint_job_emit_glyphs(struct paint_job *self, struct prepared_ref p, size_t i,
                           struct layout_unit baseline, double inline_, struct f64_option range_end);

// The first run that ends at or after `byte` (`through` false), or after it (`through` true).
static size_t paint_runs_before(struct cached_run_list runs, size_t byte, bool through) {
    size_t lo = 0, hi = runs.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        size_t end = runs.at[mid].run.bytes.end;
        if (through ? end <= byte : end < byte)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

// The first break-space item that ends after `i`.
static size_t paint_break_space_at(struct size_range_list items, size_t i) {
    size_t lo = 0, hi = items.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (items.at[mid].end <= i)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

// The width of the spaced hyphen at `cell`, or 0 when there is none.
static double paint_hyphen_width_at(struct spaced_hyphen_list hyphens, size_t cell) {
    size_t lo = 0, hi = hyphens.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (hyphens.at[mid].cell == cell)
            return hyphens.at[mid].width;
        if (hyphens.at[mid].cell < cell)
            lo = mid + 1;
        else
            hi = mid;
    }
    return 0.;
}

// Whether the kept spaces of a soft break that starts at `first` stay in their shaped run.
static bool paint_keeps_spaces(const struct paint_job *self, struct prepared_ref p, size_t first, size_t i) {
    struct items_cell cell = p.core->flow.cells.at[i];
    if ((self->b.kind != BREAK_KIND_SOFT && self->b.kind != BREAK_KIND_EMERGENCY) || !items_cell_is_text(cell)
        || !prepared_core_kept_space(p.core, i)
        || !query_settings_applies(p.settings, PLACE_RULE_BREAK_SPACES_LEVEL))
        return false;
    // Keep the shaped run when breaking inside the first text item,
    // or at a fitting prefix of a later item. Rewinding across an
    // item boundary leaves trailing space at the paragraph level.
    struct size_range_list bsi = prepared_core_break_space_items(p.core);
    struct size_range item = bsi.at[paint_break_space_at(bsi, i)];
    double through = self->used + (p.core->prefix.at[item.end] - p.core->prefix.at[i + 1])
                     - fmin(prepared_core_edge_width_at(p.core, item.end - 1).second, 0.);
    if (item.end <= i + 1 || layout_unit_fits(through, self->available))
        return false;
    if (item.start <= first || layout_unit_fits(self->used, self->available))
        return true;
    // Only a fitting preceding word can rewind the overflowing
    // prefix to the paragraph level. Offer its discretionary glyph
    // with the word even when the kept space itself paints none.
    double before = self->used - (p.core->prefix.at[i + 1] - p.core->prefix.at[item.start]);
    double hyphen = paint_hyphen_width_at(prepared_core_spaced_hyphens(p.core), item.start - 1);
    return !layout_unit_fits(before + hyphen, self->available);
}

// paint.rs:903-1047
void paint_job_start_visual(struct paint_job *self, struct prepared_ref p) {
    uint8_t base = prepared_core_base_at(p.core, self->start);
    bool keep_spaces =
        self->text_ends.some
        && paint_keeps_spaces(self, p, self->text_ends.value.first, self->text_ends.value.second);
    // A fitting soft continuation consisting entirely of hanging spaces
    // exposes the first space separately if its text item continues.
    if (self->b.kind == BREAK_KIND_SOFT && self->start > 0
        && !items_cell_is_forced_break(p.core->flow.cells.at[self->start - 1])
        && query_settings_applies(p.settings, PLACE_RULE_SPACE_AFTER_PLACE)
        && layout_unit_fits(self->x - self->origin, self->available)) {
        if (self->text_ends.some) {
            size_t first = self->text_ends.value.first;
            size_t last = self->text_ends.value.second;
            if (self->fit_end <= first && last < self->ink_end
                && items_cell_ch(p.core->flow.cells.at[first]) == ' ' && self->end < p.core->flow.cells.count
                && items_cell_is_text(p.core->flow.cells.at[self->end])
                && items_flow_same_text_item(&p.core->flow, last, self->end)) {
                self->prefix_spaces = (struct size_range){first, first + 1};
            }
        }
    }
    self->content_fits = layout_unit_fits(self->used, self->available);
    double hanging = fmax(self->x - self->origin - self->used, 0.);
    double retained = 0.;
    if (self->b.kind == BREAK_KIND_FORCED || self->b.kind == BREAK_KIND_END)
        retained = fmin(hanging, fmax(self->available - self->used, 0.));
    double spare = self->available - self->used - retained;
    if (spare < -FIT_ALLOWANCE)
        spare = 0.;
    enum style_text_align text_align = p.core->styles->at[0].text_align;
    if (text_align == STYLE_TEXT_ALIGN_JUSTIFY
        && (self->b.kind == BREAK_KIND_SOFT || self->b.kind == BREAK_KIND_EMERGENCY) && spare > 0.
        && self->spaces > 0)
        self->share = spare / (double)self->spaces;
    self->aligned = paint_job_aligned_origin(self, p, base, spare);
    self->x = base == 1 ? self->aligned - (hanging - retained) : self->aligned;
    self->pen_gap = self->x - self->aligned;
    if (self->share > 0. && self->break_spaces_text) {
        // Separate the leading spaces into their own shaping item. Snap
        // the sum of each item's advances, before moving to the next.
        // The leading spaces that expand, by the predicate that expands
        // them: a skipped space takes no share.
        size_t leading_count = 0;
        for (size_t i = self->first; i < self->leading_end; i++) {
            if (paint_job_justifiable_space(self, p, i))
                leading_count++;
        }
        double leading = self->leading_end < self->fit_end
                             ? self->leading_width + self->share * (double)leading_count
                             : 0.;
        double other = self->available - leading;
        double w0 = base == 1 ? other : leading;
        double w1 = base == 1 ? leading : other;
        double first = layout_unit_to_f64(lines_unit(w0, ROUNDING_CEIL));
        double last = layout_unit_to_f64(lines_unit(w1, ROUNDING_CEIL));
        self->justification_edges = (struct f64_x2_option){true, {{self->x + first, self->x + first + last}}};
    }
    bool uniform = p.core->bidi.levels.count == 0 && base == 0;
    if (uniform && !self->hyphen_end.some && !self->justification_edges.some) {
        self->direct_ltr = true;
        self->phase = (struct paint_phase){
            .kind = p.core->itemization.boxes.count == 0 ? PAINT_PHASE_EMIT : PAINT_PHASE_OBSERVE};
        return;
    }
    struct u8_option_list levels_buf = TAKE(&self->order_levels);
    struct size_list order_buf = TAKE(&self->order);
    struct size_u8_pair_option hyphen = {};
    if (self->hyphen_end.some) {
        size_t end = self->hyphen_end.value;
        size_t run = paint_runs_before(p.core->runs.values, end, false);
        hyphen = (struct size_u8_pair_option){
            true, {items_flow_index(&p.core->flow, end) - 1, p.core->runs.values.at[run].run.level.value}};
    }
    struct visual_order visual = visual_order_with_buffers((struct size_range){self->start, self->end}, base,
                                                           hyphen, levels_buf, order_buf);
    visual = visual_order_with_paint_positions(
        visual, query_settings_applies(p.settings, PLACE_RULE_REMOVED_BESIDE_NEXT));
    visual = visual_order_with_kept_spaces(visual, keep_spaces);
    // White space the line keeps before or among the places
    // that end it is the line's trailing white space (UAX #9
    // L1). Where the line removed it, a place stays beside the
    // run it follows.
    size_t trailing = query_settings_applies(p.settings, PLACE_RULE_RESET)
                              && (self->places < self->fit_end || self->ink_end > self->fit_end)
                          ? self->places
                          : self->end;
    visual = visual_order_with_trailing_places(visual, trailing);
    self->phase = (struct paint_phase){.kind = PAINT_PHASE_VISUAL, .visual = visual};
}

// paint.rs:1049-1131
void paint_job_start_emit(struct paint_job *self, struct prepared_ref p, size_t i) {
    double expansion = paint_job_expansion(self, p, i);
    struct f64_option range_end = paint_job_justification_end(self, i);
    struct paint_slot *slot = &self->slots.at[i - self->start];
    double offset =
        self->ascent
        + (self->alignment.some ? alignment_alignment_offset(&self->alignment.value, slot->attachment) : 0.);
    struct layout_unit baseline = lines_unit(offset, ROUNDING_TRUNC);
    double inline_ = self->x + slot->visual_edges.at[0];
    struct items_cell cell = p.core->flow.cells.at[i];
    if (items_cell_is_atomic(cell)) {
        struct atomic_cell *a = items_flow_atomic(&p.core->flow, i);
        struct placed_atomic atomic = {
            .node = a->node,
            .source = items_flow_source(&p.core->flow, i),
            .inline_ = lines_unit(inline_, ROUNDING_TRUNC),
            .top = layout_unit_sub_sub(baseline, a->baseline),
            .size = {a->width, a->height},
        };
        PUSH(&self->atomics, atomic);
    }
    double advance = slot->advance + expansion;
    struct f64_f64_pair ew = prepared_core_edge_width_at(p.core, i);
    double content = advance - ew.first - ew.second;
    double end = range_end.some ? range_end.value : inline_ + content;
    if (i >= self->fit_end && i < self->ink_end
        && (items_cell_ch(cell) == ' '
            || (items_cell_is_tab(cell) && query_settings_applies(p.settings, PLACE_RULE_TAB_RANGE)))) {
        if (!self->hanging.some)
            self->hanging = (struct f64_x2_option){true, {{inline_, end}}};
        self->hanging.value.at[0] = fmin(self->hanging.value.at[0], inline_);
        self->hanging.value.at[1] = fmax(self->hanging.value.at[1], end);
    }
    if (paint_has_text_range(&p.core->flow, i, p.settings)) {
        struct layout_unit left = lines_unit(inline_, ROUNDING_TRUNC);
        struct placed_text_range text_range = {
            .byte = items_cell_byte(cell),
            .glyphs_before = self->glyphs.count,
            .gap = lines_unit(self->pen_gap + slot->visual_edges.at[0], ROUNDING_NEAREST_AWAY),
            .advance = lines_unit(content, ROUNDING_NEAREST_AWAY),
            .range =
                {
                    .character = items_cell_ch(cell),
                    .source = items_flow_source(&p.core->flow, i),
                    .position = {left, baseline},
                    .width = layout_unit_sub_sub(lines_unit(end, ROUNDING_TRUNC), left),
                },
        };
        PUSH(&self->text_ranges, text_range);
        self->pen_gap = slot->visual_edges.at[1];
    } else if (slot_glyphs_is_empty(slot->glyphs)) {
        self->pen_gap += slot->visual_edges.at[0] + content + slot->visual_edges.at[1];
    }
    self->x = end + slot->visual_edges.at[1];
    struct size_option box = itemization_context(&p.core->itemization, i);
    if (box.some) {
        double extra = 0.;
        if (self->selection_extension.some
            && items_flow_source_end(&p.core->flow, i) == self->selection_extension.value.first.source.end
            && items_cell_is_text(cell))
            extra = layout_unit_to_f64(self->selection_extension.value.first.advance);
        struct f64_x2 bounds = {{inline_ + fmin(extra, 0.), end + fmax(extra, 0.)}};
        self->phase =
            (struct paint_phase){.kind = PAINT_PHASE_EMIT_BOX,
                                 .emit_box = {
                                     .cell = i,
                                     .index = box.value,
                                     .baseline = baseline,
                                     .interval = bounds,
                                     .inline_ = inline_,
                                     .content = bounds,
                                     .visual = self->visual_cursor,
                                     .up = {},
                                     .piece_level = paint_job_piece_level(
                                         self, p, i, p.core->itemization.boxes.at[box.value].cells.end),
                                     .range_end = range_end,
                                 }};
    } else {
        paint_job_emit_glyphs(self, p, i, baseline, inline_, range_end);
    }
}

// paint.rs:1135-1168
struct u8_option paint_job_piece_level(const struct paint_job *self, struct prepared_ref p, size_t cell,
                                       size_t owner_end) {
    struct items_cell c = p.core->flow.cells.at[cell];
    size_t style = items_flow_style(&p.core->flow, cell);
    // A space hanging at a soft wrap is a rectangle of its
    // own, like a run at another bidi level.
    bool continues = items_cell_ch(c) == ' ' && owner_end > self->end
                     && items_flow_same_text_item(&p.core->flow, cell, self->end);
    bool hanging =
        (self->b.kind == BREAK_KIND_SOFT || self->b.kind == BREAK_KIND_EMERGENCY) && cell >= self->fit_end
        && cell < self->ink_end
        && (!query_settings_applies(p.settings, PLACE_RULE_SPACE_AFTER_PLACE) || continues
            || (self->content_fits
                && !self->slots.at[(owner_end < self->end ? owner_end : self->end) - 1 - self->start]
                        .fits_line));
    // Leading preserved spaces form a separate shaping item.
    bool leading = (cell >= self->prefix_spaces.start && cell < self->prefix_spaces.end)
                   || (self->justification_edges.some && cell >= self->first && cell < self->leading_end);
    if (leading)
        return (struct u8_option){true, UINT8_MAX - 1};
    if (hanging && self->selection_extension.some)
        return paint_order_level_at(self->direct_ltr, self->order_levels, cell - self->start);
    if (hanging)
        return (struct u8_option){true, UINT8_MAX};
    bool spaced = false;
    if (items_cell_ch(c) == ' ') {
        enum style_white_space white_space = p.core->styles->at[style].white_space;
        if (white_space == STYLE_WHITE_SPACE_BREAK_SPACES)
            spaced = query_settings_applies(p.settings, PLACE_RULE_BREAK_SPACES_LEVEL);
        else if (white_space == STYLE_WHITE_SPACE_PRE_WRAP)
            spaced = !continues && query_settings_applies(p.settings, PLACE_RULE_SPACE_AFTER_PLACE);
    }
    if (spaced)
        return paint_order_level_at(self->direct_ltr, self->order_levels, cell - self->start);
    return bidi_paragraph_level(&p.core->bidi, cell);
}

// paint.rs:1171-1177
struct size_option paint_job_order_at(const struct paint_job *self, size_t cursor) {
    if (self->direct_ltr) {
        if (cursor < self->end - self->start)
            return (struct size_option){true, self->start + cursor};
        return (struct size_option){};
    }
    if (cursor < self->order.count)
        return (struct size_option){true, self->order.at[cursor]};
    return (struct size_option){};
}

// paint.rs:1181-1204
void paint_job_push_placed_glyph(struct paint_job *self, struct glyph glyph, struct size_range source,
                                 struct font_instance font, double inline_, struct layout_unit baseline,
                                 double expansion, struct f64_option range_end, bool is_last) {
    struct layout_unit origin = lines_unit(inline_, ROUNDING_TRUNC);
    if (is_last && (expansion != 0. || range_end.some)) {
        double end = range_end.some ? range_end.value : inline_ + (double)glyph.advance + expansion;
        glyph.advance =
            (float)layout_unit_to_f64(layout_unit_sub_sub(lines_unit(end, ROUNDING_TRUNC), origin));
    }
    struct placed_glyph placed = {
        .glyph = glyph,
        .source = source,
        .font = font,
        .inline_ = origin,
        .baseline = baseline,
    };
    PUSH(&self->glyphs, placed);
}

// paint.rs:1206-1252
void paint_job_emit_glyphs(struct paint_job *self, struct prepared_ref p, size_t i,
                           struct layout_unit baseline, double inline_, struct f64_option range_end) {
    double expansion = paint_job_expansion(self, p, i);
    struct paint_slot *slot = &self->slots.at[i - self->start];
    if (slot_glyphs_is_empty(slot->glyphs)) {
        self->phase = (struct paint_phase){.kind = PAINT_PHASE_EMIT};
        return;
    }
    // A visible hyphen owns its source even if the preceding cluster
    // covered it during shaping.
    if (self->hyphen_end.some) {
        size_t h_idx = items_flow_index(&p.core->flow, self->hyphen_end.value) - 1;
        if (items_cell_byte(p.core->flow.cells.at[i]) < items_cell_byte(p.core->flow.cells.at[h_idx])) {
            size_t start = items_flow_source_start(&p.core->flow, h_idx);
            if (start < slot->source_end)
                slot->source_end = start;
        }
    }
    struct size_range source = {items_flow_source_start(&p.core->flow, i), slot->source_end};
    struct font_instance font = slot->font;
    struct slot_glyphs glyphs = TAKE(&slot->glyphs);
    switch (glyphs.kind) {
    case SLOT_GLYPHS_EMPTY:
        UNREACHABLE("empty slot glyphs are not painted");
    case SLOT_GLYPHS_ONE:
        paint_job_push_placed_glyph(self, glyphs.one, source, font, inline_, baseline, expansion, range_end,
                                    true);
        {
            const struct placed_glyph *last = &self->glyphs.at[self->glyphs.count - 1];
            self->pen_gap = self->x - layout_unit_to_f64(last->inline_) - (double)last->glyph.advance;
        }
        self->phase = (struct paint_phase){.kind = PAINT_PHASE_EMIT};
        break;
    case SLOT_GLYPHS_MANY:
        self->phase = (struct paint_phase){.kind = PAINT_PHASE_EMIT_GLYPHS,
                                           .emit_glyphs = {
                                               .glyphs = TAKE(&self->spills.at[glyphs.many]),
                                               .source = source,
                                               .baseline = baseline,
                                               .inline_ = inline_,
                                               .font = font,
                                               .expansion = expansion,
                                               .range_end = range_end,
                                           }};
        break;
    }
}

// paint.rs:1254-1260
double paint_job_expansion(const struct paint_job *self, struct prepared_ref p, size_t i) {
    return paint_job_justifiable_space(self, p, i) ? self->share : 0.;
}

// paint.rs:1262-1268
bool paint_job_justifiable_space(const struct paint_job *self, struct prepared_ref p, size_t i) {
    return self->first <= i && i < self->fit_end && i != self->skipped_space
           && !self->slots.at[i - self->start].trimmed
           // A no-break space separates words too (CSS Text 3 §7.1).
           && (items_cell_ch(p.core->flow.cells.at[i]) == ' '
               || items_cell_ch(p.core->flow.cells.at[i]) == 0xa0);
}

// paint.rs:1270-1277
struct f64_option paint_job_justification_end(const struct paint_job *self, size_t cell) {
    if (!self->justification_edges.some)
        return (struct f64_option){};
    struct f64_x2 edges = self->justification_edges.value;
    struct size_option next = paint_job_order_at(self, self->visual_cursor);
    if (!next.some)
        return (struct f64_option){true, edges.at[1]};
    if ((cell < self->leading_end) != (next.value < self->leading_end))
        return (struct f64_option){true, edges.at[0]};
    return (struct f64_option){};
}

// paint.rs:1279-1334
struct lines_line_f64_pair paint_job_finish(struct paint_job *self, struct prepared_ref p) {
    // A forced break ends a line box with its strut, whatever it holds
    // (CSS Text 3 §4.1.2: a preserved segment break is a forced break).
    bool empty_inline_line =
        self->has_empty_inline && !self->has_line_content && self->b.kind != BREAK_KIND_FORCED;
    double height = 0., baseline = 0.;
    if (!empty_inline_line) {
        height = self->ascent + self->descent;
        baseline = self->ascent;
    }
    // Refit at the natural width, before justification adds space.
    double painted = self->share > 0. ? self->available : self->used;
    struct layout_unit typed = lines_line_width(painted, self->available);
    bool wraps = self->b.kind == BREAK_KIND_SOFT || self->b.kind == BREAK_KIND_EMERGENCY;
    struct layout_unit scrollable_width =
        self->justification_edges.some
            ? lines_unit(self->justification_edges.value.at[1] - self->aligned, ROUNDING_TRUNC)
            : typed;
    struct layout_unit max_content_used = typed;
    if (self->hanging.some && (self->b.kind == BREAK_KIND_FORCED || self->b.kind == BREAK_KIND_END))
        max_content_used =
            lines_unit(self->used + (self->hanging.value.at[1] - self->hanging.value.at[0]), ROUNDING_CEIL);
    struct size_option discretionary = {};
    if (self->hyphen_end.some) {
        // U+00AD takes two bytes in UTF-8.
        discretionary = (struct size_option){true, self->hyphen_end.value - 2};
    }
    struct layout_unit_x2_option hanging = {};
    if (self->hanging.some) {
        hanging.some = true;
        hanging.value.at[0] = lines_unit(self->hanging.value.at[0], ROUNDING_TRUNC);
        hanging.value.at[1] = lines_unit(self->hanging.value.at[1], ROUNDING_TRUNC);
    }
    bool shifted = self->alignment.some && self->alignment.value.shifted;
    struct line_selection_extension_layout_unit_pair_option selection_extension =
        TAKE(&self->selection_extension);
    struct lines_line line = {
        .bytes = {items_flow_byte(&p.core->flow, self->start), self->b.byte},
        .source = {items_flow_source_start(&p.core->flow, self->start),
                   items_flow_source_end(&p.core->flow, self->end - 1)},
        .block = self->block,
        .origin = lines_unit(self->aligned, ROUNDING_TRUNC),
        .height = lines_unit(height, ROUNDING_CEIL),
        .baseline = lines_unit(baseline, ROUNDING_TRUNC),
        .used = typed,
        .available = lines_unit(self->available, ROUNDING_NEAREST_AWAY),
        .scrollable_width = scrollable_width,
        .selection_extension = selection_extension,
        .discretionary = discretionary,
        .forced = self->b.kind == BREAK_KIND_FORCED,
        .empty_inline_line = empty_inline_line,
        .hanging = hanging,
        .max_content_used = max_content_used,
        .shifted_baselines = shifted,
        .glyphs = TAKE(&self->glyphs),
        .text_ranges = TAKE(&self->text_ranges),
        .atomics = TAKE(&self->atomics),
        .pieces = TAKE(&self->placed_pieces),
        .shape_failure = self->shape_failure,
    };
    return (struct lines_line_f64_pair){
        line, self->used - prepared_ref_overflow_edges(&p, self->fit_end, self->end, wraps)};
}

// paint.rs:1340-1353
bool paint_has_text_range(const struct items_flow *flow, size_t i, struct query_settings settings) {
    struct items_cell cell = flow->cells.at[i];
    struct size_range source = items_flow_source(flow, i);
    if (!(source.start < source.end))
        return false;
    if (items_cell_is_forced_break(cell))
        return query_settings_applies(settings, PLACE_RULE_NEWLINE_RANGE);
    if (items_cell_is_tab(cell))
        return query_settings_applies(settings, PLACE_RULE_TAB_RANGE);
    if (items_cell_is_bidi_control(cell)
        && (items_cell_ch(cell) == 0x200e || items_cell_ch(cell) == 0x200f || items_cell_ch(cell) == 0x61c))
        return query_settings_applies(settings, PLACE_RULE_DIRECTIONAL_MARK);
    return false;
}

// paint.rs:1360-1363
size_t paint_run_of(struct prepared_ref p, size_t i) {
    return paint_runs_before(p.core->runs.values, items_flow_byte(&p.core->flow, i), true);
}

// ==== Generic helpers without a C function: apply their bodies where they are called. ====

// layout/api/src/fragment.rs:770-773 <exact_layout::fragment::FragmentArena>::with
// pub fn with<R>(&self, id : FragmentId, f : impl FnOnce(&Fragment)->R) -> R {
//     let store = self.store.borrow();
//     f(&store.fragments.get(&id).expect("unknown fragment") .0)
// }
