// text/engine/src/lines/paint/fast.rs
#include "../../text.h"

// Rust's `partition_point` over `count` items: the same probes as its binary search, so the same index
// even when `before` is not monotone.
static size_t fast_partition_point(size_t count, bool (*before)(void *context, size_t i), void *context) {
    if (!count)
        return 0;
    size_t base = 0, size = count;
    while (size > 1) {
        size_t mid = base + size / 2;
        if (before(context, mid))
            base = mid;
        size -= size / 2;
    }
    return base + before(context, base);
}

struct fast_run_end {
    struct cached_run_list runs;
    size_t byte;
};

static bool fast_run_ends_by(void *context, size_t i) {
    const struct fast_run_end *c = context;
    return c->runs.at[i].run.bytes.end <= c->byte;
}

struct fast_cluster_tail {
    const struct glyph *glyphs;
    size_t from;
    uint32_t cluster;
};

static bool fast_cluster_tail_matches(void *context, size_t i) {
    const struct fast_cluster_tail *t = context;
    return t->glyphs[t->from + i].cluster == t->cluster;
}

static bool fast_level_is(const struct prepared_core *core, size_t i, uint8_t level) {
    struct u8_option value = bidi_paragraph_level(&core->bidi, i);
    return value.some && value.value == level;
}

static bool fast_any_level_not(const struct prepared_core *core, size_t from, size_t to, uint8_t level) {
    for (size_t i = from; i < to; i++)
        if (!fast_level_is(core, i, level))
            return true;
    return false;
}

static bool fast_all_text_cells(struct items_cell_list cells, size_t from, size_t to) {
    for (size_t i = from; i < to; i++)
        if (!items_cell_is_text(cells.at[i]))
            return false;
    return true;
}

// A cell at either edge of the line that is neither text nor a forced break, or that has text in its range.
static bool fast_edge_cell_refused(struct prepared_ref p, size_t i) {
    struct items_cell cell = p.core->flow.cells.at[i];
    return !(items_cell_is_text(cell) || items_cell_is_forced_break(cell))
           || paint_has_text_range(&p.core->flow, i, p.settings);
}

// fast.rs:18-33 <exact_text::lines::prepared::PreparedCore>::plain_metrics
struct layout_unit_layout_unit_pair prepared_core_plain_metrics(const struct prepared_core *self,
                                                                struct size_list runs) {
    const struct style_text_style *style = &self->styles->at[0];
    struct alignment_extent line = paint_extents(self->strut, style);
    EACH (run, runs) {
        struct alignment_extent extent = paint_extents(prepared_core_run_metrics(self, *run, 0), style);
        line.above = fmax(line.above, extent.above);
        line.below = fmax(line.below, extent.below);
    }
    return (struct layout_unit_layout_unit_pair){
        lines_unit(line.above + line.below, ROUNDING_CEIL),
        lines_unit(line.above, ROUNDING_TRUNC),
    };
}

// fast.rs:40-129
struct simple_ltr_header_option fast_check_simple_ltr(
    struct prepared_ref p, size_t start, size_t end, size_t first, size_t fit_end, struct break_point b,
    struct shaper_capabilities caps, size_t glyph_limit,
    void (*visit)(void *context, struct size_size_range_pair), void *context) {
    const struct prepared_core *core = p.core;
    if (core->styles->count != 1)
        return (struct simple_ltr_header_option){};
    const struct style_text_style *style = &core->styles->at[0];
    if (first >= fit_end || core->flow.has_place || core->flow.has_paint_positions)
        return (struct simple_ltr_header_option){};
    uint8_t base = core->default_base;
    struct size_option forced_break = {};
    if (!core->plain_prefix_header) {
        base = prepared_core_base_at(core, start);
        size_t ink_end = end;
        while (ink_end > fit_end && prepared_ref_trims_ink(p, ink_end - 1, end))
            ink_end--;
        struct items_cell_list cells = core->flow.cells;
        if (base > 1 || !core->plain_measure || core->shape_failure.some
            || style->vertical_align.kind != STYLE_VERTICAL_ALIGN_BASELINE
            || style->white_space == STYLE_WHITE_SPACE_BREAK_SPACES
            || layout_unit_compare(style->letter_spacing, LAYOUT_UNIT_ZERO) != 0
            || layout_unit_compare(style->word_spacing, LAYOUT_UNIT_ZERO) != 0
            || (style->text_align == STYLE_TEXT_ALIGN_JUSTIFY
                && (b.kind == BREAK_KIND_SOFT || b.kind == BREAK_KIND_EMERGENCY))
            || (break_point_byte(b) < shape_paragraph_as_str(&core->flow.text).length && end > start
                && items_cell_ch(cells.at[end - 1]) == 0xAD)
            || ink_end != fit_end || !fast_all_text_cells(cells, first, fit_end)
            || (base == 1 && fast_any_level_not(core, first, fit_end, 1)))
            return (struct simple_ltr_header_option){};
        if (base == 0 && fit_end + 1 == end && items_cell_is_forced_break(cells.at[end - 1])
            && fast_level_is(core, end - 1, 0) && paint_has_text_range(&core->flow, end - 1, p.settings))
            forced_break = (struct size_option){true, end - 1};
        size_t tail_end = forced_break.some ? forced_break.value : end;
        for (size_t i = start; i < first; i++)
            if (fast_edge_cell_refused(p, i))
                return (struct simple_ltr_header_option){};
        for (size_t i = fit_end; i < tail_end; i++)
            if (fast_edge_cell_refused(p, i))
                return (struct simple_ltr_header_option){};
    }
    size_t first_byte = items_flow_byte(&core->flow, first);
    size_t last_byte = items_flow_byte(&core->flow, fit_end);
    struct cached_run_list runs = cached_runs_deref(&core->runs);
    struct fast_run_end ends_before = {runs, first_byte};
    size_t start_run = fast_partition_point(runs.count, fast_run_ends_by, &ends_before);
    size_t r = start_run;
    size_t covered = first_byte;
    while (covered < last_byte) {
        if (r >= runs.count)
            return (struct simple_ltr_header_option){};
        const struct cached_run *cache = &runs.at[r];
        size_t cache_end = cache->run.bytes.end < last_byte ? cache->run.bytes.end : last_byte;
        size_t cache_start = cache->run.bytes.start > first_byte ? cache->run.bytes.start : first_byte;
        if (cache->run.level.value != base || cache_start != covered || cache_end <= covered)
            return (struct simple_ltr_header_option){};
        struct size_range seg = {covered, cache_end};
        struct shaping_edges edges = prepared_ref_shaping_edges(p, cache, seg, false);
        struct line_source source =
            cached_run_line_source(cache, style, seg, p.settings.joining, edges, caps);
        if (source.kind != LINE_SOURCE_CACHED)
            return (struct simple_ltr_header_option){};
        struct size_range indices = source.cached;
        // One cell can supply more glyphs than a poll can visit.
        size_t glyph_count = indices.end > indices.start ? indices.end - indices.start : 0;
        if (glyph_count > glyph_limit)
            return (struct simple_ltr_header_option){};
        glyph_limit -= glyph_count;
        visit(context, (struct size_size_range_pair){r, indices});
        covered = cache_end;
        r++;
    }
    return (struct simple_ltr_header_option){true, {{start_run, r}, base, forced_break}};
}

// The advances of one cluster, added in glyph order.
static void fast_add_cluster(const struct glyph *glyphs, size_t start, size_t end, double *pen) {
    double sum = 0.;
    for (size_t i = start; i < end; i++)
        sum += glyphs[i].advance;
    *pen += sum;
}

// fast.rs:131-142
void fast_add_run_used(struct prepared_ref p, struct size_size_range_pair arg1, double *pen, bool rtl) {
    const struct cached_run *cache = &cached_runs_deref(&p.core->runs).at[arg1.first];
    const struct glyph *glyphs = cache->glyphs.at + arg1.second.start;
    size_t count = arg1.second.end - arg1.second.start;
    // Add clusters in logical order, preserving glyph order within a cluster.
    if (rtl) {
        size_t end = count;
        while (end > 0) {
            size_t start = end - 1;
            while (start > 0 && glyphs[start - 1].cluster == glyphs[end - 1].cluster)
                start--;
            fast_add_cluster(glyphs, start, end, pen);
            end = start;
        }
    } else {
        for (size_t start = 0; start < count;) {
            size_t end = start + 1;
            while (end < count && glyphs[end].cluster == glyphs[start].cluster)
                end++;
            fast_add_cluster(glyphs, start, end, pen);
            start = end;
        }
    }
}

// fast.rs:144-157
struct u32_size_pair_option fast_simple_budget(size_t cells, bool synchronous, struct job_budget budget) {
    size_t cells_or_one = cells > 1 ? cells : 1;
    uint32_t units = (uint32_t)(cells_or_one / STEPS_PER_CHARGE + (cells_or_one % STEPS_PER_CHARGE != 0));
    if (synchronous)
        return (struct u32_size_pair_option){true, {units, SIZE_MAX}};
    if (units <= 4 && units <= budget.remaining)
        return (struct u32_size_pair_option){true, {units, units * STEPS_PER_CHARGE}};
    return (struct u32_size_pair_option){};
}

struct fast_used_width {
    struct prepared_ref p;
    double *pen;
    bool rtl;
};

static void fast_add_used_run(void *context, struct size_size_range_pair slice) {
    const struct fast_used_width *w = context;
    fast_add_run_used(w->p, slice, w->pen, w->rtl);
}

// fast.rs:159-174
struct size_range_f64_pair_option fast_simple_ltr_line_used(struct prepared_ref p, size_t start,
                                                            struct break_point b, double origin,
                                                            struct shaper_capabilities caps,
                                                            size_t glyph_limit) {
    const struct prepared_core *core = p.core;
    size_t end = items_flow_index(&core->flow, break_point_byte(b));
    size_t first = prepared_core_trim_start_at(core, start);
    first = first < end ? first : end;
    size_t fit_end = prepared_core_trim_end_at(core, end);
    fit_end = fit_end > first ? fit_end : first;
    double pen = origin;
    bool rtl = prepared_core_base_at(core, start) == 1;
    struct fast_used_width width = {p, &pen, rtl};
    struct simple_ltr_header_option line =
        fast_check_simple_ltr(p, start, end, first, fit_end, b, caps, glyph_limit, fast_add_used_run, &width);
    if (!line.some)
        return (struct size_range_f64_pair_option){};
    return (struct size_range_f64_pair_option){true, {line.value.runs, pen - origin}};
}

// fast.rs:180-200
struct line_range_f64_pair_option fast_simple_ltr_line_range(struct prepared_ref p, size_t start,
                                                             struct break_point b, double origin,
                                                             double available,
                                                             struct shaper_capabilities caps) {
    struct size_range_f64_pair_option used = fast_simple_ltr_line_used(p, start, b, origin, caps, SIZE_MAX);
    if (!used.some)
        return (struct line_range_f64_pair_option){};
    struct size_list runs = {};
    for (size_t run = used.value.first.start; run < used.value.first.end; run++)
        PUSH(&runs, run);
    struct layout_unit_layout_unit_pair metrics = prepared_core_plain_metrics(p.core, runs);
    struct size_range cells = {start, items_flow_index(&p.core->flow, break_point_byte(b))};
    struct line_range range =
        line_range_measured(&p.core->flow, cells, b, lines_line_width(used.value.second, available),
                            metrics.first, metrics.second);
    return (struct line_range_f64_pair_option){true, {range, used.value.second}};
}

// fast.rs:219-262
bool direct_ltr_paint(struct direct_ltr *self, struct prepared_ref p, size_t run, size_t fit_end, double *pen,
                      struct placed_glyph_list *out) {
    const struct cached_run *cache = &cached_runs_deref(&p.core->runs).at[run];
    const struct glyph *glyphs = cache->glyphs.at;
    size_t glyph_count = self->indices.end;
    for (size_t taken = 0; taken < STEPS_PER_CHARGE && self->indices.start < self->indices.end; taken++) {
        size_t i = self->indices.start++;
        struct glyph glyph = glyphs[i];
        if (i == self->cluster_end) {
            self->cluster_end = i + 1;
            if (i + 1 < glyph_count && glyphs[i + 1].cluster == glyph.cluster) {
                struct fast_cluster_tail tail = {glyphs, i + 1, glyph.cluster};
                self->cluster_end +=
                    fast_partition_point(glyph_count - (i + 1), fast_cluster_tail_matches, &tail);
            }
            size_t start = items_flow_index(&p.core->flow, glyph.cluster);
            size_t after = self->cluster_end < glyph_count
                               ? items_flow_index(&p.core->flow, glyphs[self->cluster_end].cluster)
                               : fit_end;
            self->source = (struct size_range){items_flow_source_start(&p.core->flow, start),
                                               items_flow_source_end(&p.core->flow, after - 1)};
            self->inline_ = *pen;
            self->advance = 0.;
        }
        struct placed_glyph placed = {glyph, self->source, cache->font,
                                      lines_unit(self->inline_, ROUNDING_TRUNC), self->baseline};
        PUSH(out, placed);
        self->inline_ += glyph.advance;
        self->advance += glyph.advance;
        if (i + 1 == self->cluster_end)
            *pen += self->advance;
    }
    return self->indices.start >= self->indices.end;
}
