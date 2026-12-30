// text/engine/src/lines/paint/fast.rs
#include "../../text.h"

// Defined in fast.c; text.h does not declare it.
void fast_add_run_used(struct prepared_ref p, struct size_size_range_pair arg1, double *pen, bool rtl);

// The state that paints the glyphs of one run into the line being built.
struct run_painter {
    struct prepared_ref p;
    size_t fit_end;
    uint8_t base;
    struct layout_unit baseline;
    struct placed_glyph_list *glyphs;
    double *pen;
};

// fast.rs:380-411
static void paint_run_glyphs(const struct run_painter *d, struct size_size_range_pair run) {
    struct cached_run_list runs = cached_runs_deref(&d->p.core->runs);
    const struct cached_run *cache = &runs.at[run.first];
    size_t end = items_flow_index(&d->p.core->flow, cache->run.bytes.end);
    if (end > d->fit_end)
        end = d->fit_end;
    struct glyph_list glyphs = SUBLIST(cache->glyphs, run.second.start, run.second.end);
    for (uint32_t c = 0; c < glyphs.count;) {
        uint32_t cluster = glyphs.at[c].cluster;
        uint32_t next = c + 1;
        while (next < glyphs.count && glyphs.at[next].cluster == cluster)
            next++;
        size_t start = items_flow_index(&d->p.core->flow, cluster);
        // The next source boundary is the next visual cluster in
        // LTR and the previous one in RTL. Glyph order never changes.
        size_t after;
        if (d->base == 0) {
            after = next < glyphs.count ? items_flow_index(&d->p.core->flow, glyphs.at[next].cluster) : end;
        } else {
            after = end;
            end = start;
        }
        struct size_range source = {items_flow_source_start(&d->p.core->flow, start),
                                    items_flow_source_end(&d->p.core->flow, after - 1)};
        double advance = 0.;
        double inline_at = *d->pen;
        for (uint32_t g = c; g < next; g++) {
            const struct glyph *glyph = &glyphs.at[g];
            PUSH(d->glyphs, ((struct placed_glyph){
                                .glyph = glyph_clone(*glyph),
                                .source = source,
                                .font = cache->font,
                                .inline_ = lines_unit(inline_at, ROUNDING_TRUNC),
                                .baseline = d->baseline,
                            }));
            inline_at += glyph->advance;
            advance += glyph->advance;
        }
        *d->pen += advance;
        c = next;
    }
}

// fast.rs:339-346
static void collect_run(void *context, struct size_size_range_pair run) {
    PUSH((struct size_size_range_pair_list *)context, run);
}

// fast.rs:266-314
void paint_job_try_start_direct_ltr(struct paint_job *self, struct prepared_ref p, struct shaper *shaper) {
    if (!p.core->plain_prefix_header || p.core->flow.has_paint_positions || p.core->default_base != 0
        || p.core->bidi.levels.count || self->first >= self->fit_end) {
        return;
    }
    enum style_text_align align = p.core->styles->at[0].text_align;
    if (align != STYLE_TEXT_ALIGN_START && align != STYLE_TEXT_ALIGN_LEFT)
        return;
    size_t first_byte = items_flow_byte(&p.core->flow, self->first);
    size_t last_byte = items_flow_byte(&p.core->flow, self->fit_end);
    struct cached_run_list runs = cached_runs_deref(&p.core->runs);
    if (self->run >= runs.count)
        return;
    const struct cached_run *cache = &runs.at[self->run];
    if (cache->run.bytes.start > first_byte || last_byte > cache->run.bytes.end)
        return;
    struct size_range seg = {first_byte, last_byte};
    struct shaping_edges edges = prepared_ref_shaping_edges(p, cache, seg, false);
    struct line_source source = cached_run_line_source(cache, &p.core->styles->at[0], seg, p.settings.joining,
                                                       edges, shaper->capabilities(shaper->self));
    if (source.kind != LINE_SOURCE_CACHED)
        return;
    struct size_range indices = source.cached;
    struct alignment_extent ext =
        paint_extents(prepared_core_run_metrics(p.core, self->run, 0), &p.core->styles->at[0]);
    self->ascent = fmax(self->ascent, ext.above);
    self->descent = fmax(self->descent, ext.below);
    self->ends = (struct ends_option){};
    self->aligned = self->origin;
    self->x = self->origin;
    self->phase = (struct paint_phase){
        .kind = PAINT_PHASE_DIRECT_LTR,
        .direct_ltr =
            {
                .indices = indices,
                .cluster_end = indices.start,
                .source = {},
                .inline_ = self->origin,
                .advance = 0.,
                .baseline = lines_unit(self->ascent, ROUNDING_TRUNC),
            },
    };
}

// fast.rs:316-467
struct lines_line_f64_pair_option_option paint_job_try_paint_simple_ltr(struct paint_job *self,
                                                                        struct prepared_ref p,
                                                                        struct shaper *shaper,
                                                                        struct job_budget *budget) {
    struct u32_size_pair_option sized =
        fast_simple_budget(self->end - self->start, self->synchronous, *budget);
    if (!sized.some)
        return (struct lines_line_f64_pair_option_option){};
    uint32_t needed = sized.value.first;
    size_t limit = sized.value.second;
    struct size_size_range_pair_list runs = {};
    struct simple_ltr_header_option checked =
        fast_check_simple_ltr(p, self->start, self->end, self->first, self->fit_end, self->b,
                              shaper->capabilities(shaper->self), limit, collect_run, &runs);
    if (!checked.some)
        return (struct lines_line_f64_pair_option_option){};
    struct simple_ltr_header slice = checked.value;
    if (!job_budget_charge(budget, needed))
        return (struct lines_line_f64_pair_option_option){true, {}};
    self->ends = (struct ends_option){};
    const struct style_text_style *style = &p.core->styles->at[0];
    uint8_t base = slice.base;
    struct size_list run_indices = {};
    for (size_t r = slice.runs.start; r < slice.runs.end; r++)
        PUSH(&run_indices, r);
    struct layout_unit_layout_unit_pair metrics = prepared_core_plain_metrics(p.core, run_indices);
    struct layout_unit height = metrics.first;
    struct layout_unit baseline = metrics.second;
    bool direct =
        base == 0
        && (style->text_align == STYLE_TEXT_ALIGN_LEFT || style->text_align == STYLE_TEXT_ALIGN_START
            || style->text_align == STYLE_TEXT_ALIGN_JUSTIFY);
    double aligned = self->origin;
    struct f64_option precomputed_used = {};
    if (!direct) {
        double end = self->origin;
        EACH (run, runs)
            fast_add_run_used(p, *run, &end, base == 1);
        double used = end - self->origin;
        double spare = self->available - used;
        if (spare < -FIT_ALLOWANCE)
            spare = 0.;
        aligned = paint_job_aligned_origin(self, p, base, spare);
        precomputed_used = (struct f64_option){true, used};
    }
    struct placed_glyph_list glyphs = {};
    double pen = aligned;
    struct run_painter draw = {
        .p = p,
        .fit_end = self->fit_end,
        .base = base,
        .baseline = baseline,
        .glyphs = &glyphs,
        .pen = &pen,
    };
    if (base == 0) {
        EACH (run, runs)
            paint_run_glyphs(&draw, *run);
    } else {
        EACH_BACK (run, runs)
            paint_run_glyphs(&draw, *run);
    }
    double used = precomputed_used.some ? precomputed_used.value : pen - self->origin;
    struct layout_unit typed = lines_line_width(used, self->available);
    struct placed_text_range_list text_ranges = {};
    if (slice.forced_break.some) {
        struct items_cell cell = p.core->flow.cells.at[slice.forced_break.value];
        struct layout_unit gap = {};
        if (glyphs.count) {
            const struct placed_glyph *last = &glyphs.at[glyphs.count - 1];
            gap = lines_unit(pen - layout_unit_to_f64(last->inline_) - last->glyph.advance,
                             ROUNDING_NEAREST_AWAY);
        }
        struct placed_text_range range = {
            .byte = items_cell_byte(cell),
            .range =
                {
                    .character = items_cell_ch(cell),
                    .source = items_flow_source(&p.core->flow, slice.forced_break.value),
                    .position = {lines_unit(pen, ROUNDING_TRUNC), baseline},
                    .width = {},
                },
            .glyphs_before = glyphs.count,
            .gap = gap,
            .advance = {},
        };
        PUSH(&text_ranges, range);
    }
    struct lines_line line = {
        .bytes = {items_flow_byte(&p.core->flow, self->start), break_point_byte(self->b)},
        .source = {items_flow_source_start(&p.core->flow, self->start),
                   items_flow_source_end(&p.core->flow, self->end - 1)},
        .block = self->block,
        .origin = lines_unit(aligned, ROUNDING_TRUNC),
        .height = height,
        .baseline = baseline,
        .used = typed,
        .available = lines_unit(self->available, ROUNDING_NEAREST_AWAY),
        .scrollable_width = typed,
        .selection_extension = {},
        .discretionary = {},
        .forced = self->b.kind == BREAK_KIND_FORCED,
        .empty_inline_line = false,
        .hanging = {},
        .max_content_used = typed,
        .shifted_baselines = false,
        .glyphs = glyphs,
        .text_ranges = text_ranges,
        .atomics = {},
        .pieces = {},
        .shape_failure = {},
    };
    return (struct lines_line_f64_pair_option_option){true, {true, {line, used}}};
}
