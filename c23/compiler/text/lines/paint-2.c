// text/engine/src/lines/paint.rs
#include "../text.h"

// Defined in paint-3.c; text.h does not declare them.
bool paint_job_justifiable_space(const struct paint_job *self, struct prepared_ref p, size_t i);
size_t paint_run_of(struct prepared_ref p, size_t i);

// paint.rs:661-713
void paint_job_start_run(struct paint_job *self, struct prepared_ref p, struct shaper *shaper) {
    size_t first = items_flow_byte(&p.core->flow, self->first);
    size_t last = items_flow_byte(&p.core->flow, self->ink_end);
    struct cached_run_list runs = cached_runs_deref(&p.core->runs);
    const struct cached_run *cache = self->run < runs.count ? &runs.at[self->run] : nullptr;
    if (!cache || !(cache->run.bytes.start < last)) {
        self->cursor = 0;
        if (self->needs_alignment) {
            if (self->alignment.some)
                alignment_alignment_reset(&self->alignment.value, p,
                                          (struct size_range){self->start, self->end});
            else
                self->alignment = (struct alignment_alignment_option){
                    true, alignment_alignment_new(p, (struct size_range){self->start, self->end})};
            self->phase = (struct paint_phase){.kind = PAINT_PHASE_ALIGN};
        } else {
            self->alignment = (struct alignment_alignment_option){};
            self->phase = (struct paint_phase){.kind = PAINT_PHASE_WIDTH};
        }
        return;
    }
    size_t start = cache->run.bytes.start > first ? cache->run.bytes.start : first;
    size_t end = cache->run.bytes.end < last ? cache->run.bytes.end : last;
    if (!(start < end)) {
        self->run++;
        return;
    }
    self->run_start = items_flow_index(&p.core->flow, start);
    self->cursor = items_flow_index(&p.core->flow, end);
    self->cluster_end = self->cursor;
    bool alone = self->cursor == self->run_start + 1;
    struct items_cell start_cell = p.core->flow.cells.at[self->run_start];
    if (items_cell_is_atomic(start_cell) || items_cell_is_forced_break(start_cell)
        || items_cell_is_tab(start_cell) || (alone && items_cell_is_empty_inline(start_cell))) {
        self->phase = (struct paint_phase){.kind = PAINT_PHASE_METRICS};
        return;
    }
    // The text run can contain trailing paint positions after the break.
    if (self->hyphen_end.some && start < self->hyphen_end.value && self->hyphen_end.value < end)
        end = self->hyphen_end.value;
    struct size_range range = {start, end};
    struct shaping_edges edges = prepared_ref_shaping_edges(
        p, cache, range, self->hyphen_end.some && self->hyphen_end.value == range.end);
    struct line_source source =
        cached_run_line_source(cache, &p.core->styles->at[cache->run.style], range, p.settings.joining, edges,
                               shaper->capabilities(shaper->self));
    if (source.kind == LINE_SOURCE_CACHED)
        self->phase = (struct paint_phase){
            .kind = PAINT_PHASE_GLYPHS,
            .glyphs = {.first = {.kind = GLYPHS_CACHED, .cached = source.cached}, .second = 0}};
    else
        self->phase = (struct paint_phase){.kind = PAINT_PHASE_SHAPE, .shape = source.shape};
}

// paint.rs:715-762
void paint_job_place_metrics(struct paint_job *self, struct prepared_ref p) {
    size_t i = self->cursor;
    struct items_cell c = p.core->flow.cells.at[i];
    if (!(items_cell_is_empty_inline(c) || items_cell_is_bidi_control(c)))
        self->has_line_content = true;
    struct paint_slot *slot = &self->slots.at[i - self->start];
    if (!slot_glyphs_is_empty(slot->glyphs))
        slot->source_end = items_flow_source_end(&p.core->flow, self->cluster_end - 1);
    struct size_range source = items_flow_source(&p.core->flow, i);
    bool has_source = source.start < source.end;
    if (!slot_glyphs_is_empty(slot->glyphs) || (items_cell_is_glyphless_interval(c) && has_source)) {
        self->cluster_end = i;
    } else if (has_source && items_cell_is_bidi_control(c)) {
        uint32_t ch = items_cell_ch(c);
        // An authored mark is a glyphless interval of its own, though a
        // shaper may set no glyph for it: it ends the cluster before it.
        if (ch == 0x200e || ch == 0x200f || ch == 0x61c)
            self->cluster_end = i;
    }
    size_t style_index = items_flow_style(&p.core->flow, i);
    const struct style_text_style *style = &p.core->styles->at[style_index];
    struct font_metrics run_metrics = prepared_core_run_metrics(p.core, self->run, style_index);
    struct alignment_extent extent;
    struct style_vertical_align align;
    if (items_cell_is_atomic(c)) {
        struct atomic_cell *a = items_flow_atomic(&p.core->flow, i);
        slot->advance = layout_unit_to_f64(a->width);
        extent = (struct alignment_extent){
            layout_unit_to_f64(a->baseline),
            layout_unit_to_f64(a->height) - layout_unit_to_f64(a->baseline),
        };
        align = a->vertical_align;
    } else {
        extent = paint_extents(run_metrics, style);
        align = style->vertical_align;
    }
    slot->extent = extent;
    slot->line_height = lines_height(run_metrics, style);
    slot->align = align;
    slot->measured = true;
    self->needs_alignment |= align.kind != STYLE_VERTICAL_ALIGN_BASELINE;
    self->ascent = fmax(self->ascent, extent.above);
    self->descent = fmax(self->descent, extent.below);
    if (items_cell_is_text(c))
        items_cell_add_spacing(c, &slot->advance, style);
}

// paint.rs:764-886
void paint_job_place_width(struct paint_job *self, struct prepared_ref p) {
    struct paint_slot *slot = &self->slots.at[self->cursor];
    size_t i = self->start + self->cursor;
    struct items_cell cell = p.core->flow.cells.at[i];
    size_t cell_style = items_flow_style(&p.core->flow, i);
    if (items_cell_is_soft_hyphen(cell) && self->hyphen_end.some
        && self->hyphen_end.value == items_flow_byte(&p.core->flow, i + 1)
        && hyphen_decoration_displaces(p, i, self->end, self->x - self->origin + slot->advance,
                                       self->available)) {
        self->hyphen_end = (struct size_option){};
        slot->glyphs = (struct slot_glyphs){};
        slot->advance = 0.;
    }
    if (items_cell_is_soft_hyphen(cell) && self->b.kind == BREAK_KIND_SOFT) {
        const struct spaced_hyphen *h = prepared_core_spaced_hyphen(p.core, self->start, self->end);
        if (h && h->cell == i) {
            if (h->end == self->end)
                self->selection_extension = spaced_hyphen_selection_extension(
                    h, p, slot->text_item, self->x - self->origin, self->available);
            double through_spaces =
                self->x - self->origin + (p.core->prefix.at[h->end] - p.core->prefix.at[i]);
            if (spaced_hyphen_shows(h, through_spaces, self->available)) {
                for (size_t k = 0; k < h->glyphs.glyphs.count; k++)
                    slot_glyphs_push(&slot->glyphs, h->glyphs.glyphs.at[k], &self->spills);
                slot->font = h->glyphs.font;
                slot->advance += h->width;
                slot->source_end = items_flow_source_end(&p.core->flow, i);
                self->hyphen_end = (struct size_option){true, items_flow_byte(&p.core->flow, i + 1)};
            }
        }
    }
    if (!items_cell_is_outside_line_breaking(cell)) {
        if (!self->text_ends.some)
            self->text_ends = (struct size_size_pair_option){true, {i, i}};
        self->text_ends.value.second = i;
    }
    if (i == self->prefix_spaces.end && query_settings_applies(p.settings, PLACE_RULE_LEADING_SPACE_RUN)) {
        if (self->prefix_spaces.start >= self->prefix_spaces.end
            && items_cell_is_outside_line_breaking(cell)) {
            self->prefix_spaces = (struct size_range){i + 1, i + 1};
        } else if (items_cell_ch(cell) == ' '
                   && (p.core->styles->at[cell_style].white_space == STYLE_WHITE_SPACE_PRE_WRAP
                       || p.core->styles->at[cell_style].white_space == STYLE_WHITE_SPACE_BREAK_SPACES)
                   && (self->prefix_spaces.start >= self->prefix_spaces.end
                       || items_flow_style(&p.core->flow, i - 1) == cell_style)) {
            self->prefix_spaces.end += 1;
        }
    }
    // The two ranges are shaping items: the line's text may cross an
    // undecorated inline box's edge, which does not split shaping, but no
    // other shaping boundary than the one after the leading spaces.
    self->break_spaces_text = self->break_spaces_text && items_cell_is_text(cell)
                              && (i <= self->first || i >= self->fit_end || i == self->leading_end
                                  || paint_run_of(p, i) == paint_run_of(p, i - 1));
    struct f64_f64_pair ew = prepared_core_edge_width_at(p.core, i);
    if (items_cell_is_tab(cell) && i >= self->first && i < self->ink_end) {
        struct size_tab_stop_pair_list tabs = prepared_core_tabs(p.core);
        size_t lo = 0, hi = tabs.count;
        while (lo < hi) {
            size_t mid = lo + (hi - lo) / 2;
            if (tabs.at[mid].first < i)
                lo = mid + 1;
            else
                hi = mid;
        }
        if (lo >= tabs.count || tabs.at[lo].first != i)
            UNREACHABLE("tab stop of a tab cell");
        slot->advance = tab_stop_advance(tabs.at[lo].second, self->x + self->tab_offset + ew.first);
    }
    // When the next run shares a minimum contribution with the
    // preceding word, only the inline edges survive its trailing trim.
    if (p.filter == BREAK_FILTER_MIN_CONTENT && items_cell_ch(cell) == ' '
        && (whitespace_wrapping_mode(&p.core->styles->at[cell_style]) == STYLE_WHITE_SPACE_PRE
            || whitespace_wrapping_mode(&p.core->styles->at[cell_style]) == STYLE_WHITE_SPACE_BREAK_SPACES
            || whitespace_wrapping_mode(&p.core->styles->at[cell_style]) == STYLE_WHITE_SPACE_NOWRAP)) {
        size_t cut = prepared_core_trim_end_at(p.core, i);
        if (cut < self->first)
            cut = self->first;
        if (cut < i && items_cell_ch(p.core->flow.cells.at[cut]) == ' '
            && whitespace_wraps(p.core->styles->at[items_flow_style(&p.core->flow, cut)].white_space)) {
            struct f64_list edge_prefix = prepared_core_edge_prefix(p.core);
            double edges = i < edge_prefix.count ? edge_prefix.at[i] - edge_prefix.at[cut] : 0.;
            self->x -= p.core->prefix.at[i] - p.core->prefix.at[cut] - edges;
        }
    }
    if (ew.second < 0. && i > self->first && i < self->fit_end
        && prepared_ref_trims_between_edges(p, i, self->x - self->origin, self->available)) {
        slot->glyphs = (struct slot_glyphs){};
        slot->trimmed = true;
        slot->advance = 0.;
    }
    slot->advance += ew.first + ew.second;
    double advance = slot->advance;
    self->x += advance;
    if (i >= self->fit_end && p.core->itemization.boxes.count > 0)
        slot->fits_line = layout_unit_fits(self->x - self->origin, self->available);
    if (i < self->fit_end) {
        self->used = self->x - self->origin;
        self->spaces += (size_t)paint_job_justifiable_space(self, p, i);
        if (i == self->leading_end && items_cell_ch(cell) == ' ' && self->break_spaces_text) {
            self->leading_end += 1;
            self->leading_width += advance;
        }
    } else {
        self->used += ew.first + ew.second;
    }
    self->cursor += 1;
}

// paint.rs:888-901
double paint_job_aligned_origin(const struct paint_job *self, struct prepared_ref p, uint8_t base,
                                double spare) {
    // Measurement includes the indent for tab stops. The available width
    // already reserves it on the right of a right-to-left line.
    double left = self->origin - lines_line_indent(p.settings.indent, base == 1 && self->start == 0);
    enum style_text_align align = p.core->styles->at[0].text_align;
    double offset = 0.;
    if (align == STYLE_TEXT_ALIGN_CENTER)
        offset = spare / 2.;
    else if (align == STYLE_TEXT_ALIGN_RIGHT)
        offset = spare;
    else if (align == STYLE_TEXT_ALIGN_END && base == 0)
        offset = spare;
    else if (align == STYLE_TEXT_ALIGN_START && base == 1)
        offset = spare;
    else if (align == STYLE_TEXT_ALIGN_JUSTIFY && base == 1 && self->share == 0.)
        offset = spare;
    return left + offset;
}
