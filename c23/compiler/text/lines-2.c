// text/engine/src/lines.rs
#include "text.h"

// lines.rs:34-36
struct layout_unit lines_unit(double px, enum rounding r) {
    struct layout_unit out = {};
    enum unit_diagnostic error;
    if (!layout_unit_saturating_from_f64(px, r, &out, &error))
        UNREACHABLE("defined layout length");
    return out;
}

// lines.rs:38-45
struct layout_unit lines_line_width(double used, double offer) {
    struct layout_unit rounded = lines_unit(used, ROUNDING_CEIL);
    if (layout_unit_fits(used, offer))
        return MIN_OF(layout_unit_compare, rounded, lines_unit(fmax(offer, 0.), ROUNDING_TRUNC));
    return rounded;
}

// lines.rs:47-53
double lines_line_indent(struct layout_unit indent, bool first) {
    return first ? layout_unit_to_f64(indent) : 0.;
}

// lines.rs:55-61
bool lines_safe_line_edge(const struct cached_run *cache, size_t byte) {
    if (shaping_joining_run(&cache->run))
        return byte == cache->run.bytes.start || byte == cache->run.bytes.end;
    return cached_run_safe_at(cache, byte);
}

// lines.rs:89-100
struct lines_settings lines_settings_default(void) {
    return (struct lines_settings){
        .width = LAYOUT_UNIT_MAX,
        .indent = LAYOUT_UNIT_ZERO,
        .tab_size = 8.0,
        .direction = TYPES_DIRECTION_LTR,
        .joining = SHAPING_JOINING_WHOLE_RUN,
    };
}

// lines.rs:103-113
bool lines_settings_admit(struct lines_settings *self, struct style_text_style_list styles,
                          struct layout_unit_option basis, const struct calc_table *calc,
                          struct layout_refusal *error) {
    for (uint32_t i = 0; i < styles.count; i++) {
        TRY(lines_settings_admit_style(self, &styles.at[i], i == 0, error));
    }
    return lines_settings_resolve_indent(self, styles, basis, calc, error);
}

// lines.rs:114-127
bool lines_settings_admit_style(const struct lines_settings *self, const struct style_text_style *style,
                                bool root, struct layout_refusal *error) {
    struct writing writing = {.direction = self->direction};
    if (style->properties.some) {
        struct slice_option name = shared_text_properties_unsupported(&style->properties.value, style,
                                                                      (struct writing_option){root, writing});
        if (name.some) {
            *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_UNLINKED_SOLVER,
                                             .unlinked_solver = name.value};
            return false;
        }
    }
    return true;
}

// lines.rs:128-140
bool lines_settings_resolve_indent(struct lines_settings *self, struct style_text_style_list styles,
                                   struct layout_unit_option basis, const struct calc_table *calc,
                                   struct layout_refusal *error) {
    if (styles.count && styles.at[0].properties.some) {
        const struct text_properties *properties =
            shared_text_properties_deref(&styles.at[0].properties.value);
        if (!text_indent_equal(properties->indent, text_indent_default())) {
            struct layout_unit indent = {};
            TRY(text_properties_resolve_indent(properties, basis, calc, &indent, error));
            self->indent = indent;
        }
    }
    return true;
}

// lines.rs:239-241
struct cached_run_list cached_runs_deref(const struct cached_runs *self) {
    return self->values;
}

// lines.rs:244-246
struct cached_run_list *cached_runs_deref_mut(struct cached_runs *self) {
    return &self->values;
}

// lines.rs:249-253
void cached_runs_drop(struct cached_runs *self) {
    (void)self;
}

// lines.rs:256-261
double lines_height(struct font_metrics m, const struct style_text_style *s) {
    struct layout_unit_option used = style_text_style_used_line_height(s);
    if (used.some)
        return layout_unit_to_f64(used.value);
    return (double)m.ascent + (double)m.descent + (double)m.line_gap;
}

// lines.rs:266-275
enum types_direction prepared_prepared_line_direction(const struct prepared_prepared *self,
                                                      const struct lines_line *line) {
    size_t idx = items_flow_index(&self->core->flow, line->bytes.start);
    if (idx >= self->core->flow.cells.count)
        return self->settings.direction;
    if (prepared_core_base_at(self->core, idx) == 1)
        return TYPES_DIRECTION_RTL;
    return TYPES_DIRECTION_LTR;
}

// lines.rs:276-284
bool prepared_prepared_new(struct items_items *items, struct style_text_style_list styles,
                           struct lines_settings settings, struct shaper *shaper,
                           struct prepared_prepared *out, struct layout_refusal *error) {
    TRY(lines_settings_admit(&settings, styles, (struct layout_unit_option){true, settings.width}, nullptr,
                             error));
    return prepared_prepared_prepare_mode(items, styles, settings, shaper,
                                          (struct checkpoint_ref_break_state_pair_option){}, false, out,
                                          error);
}

// lines.rs:325-356
struct layout_unit prepared_prepared_minimum_segment_width(const struct prepared_prepared *self, size_t start,
                                                           size_t end, struct layout_unit used_unit) {
    const struct prepared_core *core = self->core;
    if (core->runs.values.count != 1)
        return used_unit;
    const struct cached_run *run = &core->runs.values.at[0];
    size_t first = prepared_core_trim_start_at(core, start);
    size_t last = prepared_core_trim_end_at(core, end);
    if (first >= last || items_flow_byte(&core->flow, first) < run->run.bytes.start
        || items_flow_byte(&core->flow, last) > run->run.bytes.end || prepared_core_tabs(core).count != 0
        || prepared_core_edge_prefix(core).count != 0 || (run->run.level.value & 1) != 0)
        return used_unit;
    double scale = (double)LAYOUT_UNIT_LAYOUT_UNIT_SCALE;
    double run_start = core->prefix.at[items_flow_index(&core->flow, run->run.bytes.start)];
    double from = (core->prefix.at[first] - run_start) * scale;
    double to = (core->prefix.at[last] - run_start) * scale;
    // Rounding the two ends can save one unit. A reshaped segment
    // or a line with another contribution keeps its measured width.
    double measured = (double)layout_unit_raw(used_unit);
    if (ceil(to - from) == measured && ceil(to) - ceil(from) < measured)
        return layout_unit_sub_sub(used_unit, layout_unit_from_raw(1));
    return used_unit;
}

// lines.rs:317-323
struct layout_unit prepared_prepared_minimum_line_width(const struct prepared_prepared *self,
                                                        const struct lines_line *line) {
    return prepared_prepared_minimum_segment_width(
        self, items_flow_index(&self->core->flow, line->bytes.start),
        items_flow_index(&self->core->flow, line->bytes.end), line->used);
}

// lines.rs:360-364
bool prepared_ref_preserved_newline(struct prepared_ref self, size_t end) {
    return end > 0 && items_cell_ch(self.core->flow.cells.at[end - 1]) == '\n'
           && !whitespace_collapses(
               self.core->styles->at[items_flow_style(&self.core->flow, end - 1)].white_space);
}

// lines.rs:366-378
bool prepared_ref_trims_ink(struct prepared_ref self, size_t i, size_t end) {
    struct items_cell cell = self.core->flow.cells.at[i];
    if (items_cell_is_forced_break(cell)
        || (items_cell_is_empty_inline(cell)
            && (self.filter != BREAK_FILTER_LAYOUT || prepared_ref_opens_with_hanging_space(self, end)))
        || (items_cell_is_place(cell) && query_settings_applies(self.settings, PLACE_RULE_TRAILING_TRIM)))
        return true;
    enum style_white_space mode = self.core->styles->at[items_flow_style(&self.core->flow, i)].white_space;
    return !(self.filter == BREAK_FILTER_MAX_CONTENT && prepared_ref_preserved_newline(self, end))
           && whitespace_phase_two(mode) != TRAILING_HANG;
}

// lines.rs:382-394
size_t prepared_ref_measured_end(struct prepared_ref self, size_t fit, size_t ink) {
    if (self.filter == BREAK_FILTER_MAX_CONTENT)
        return ink;
    if (fit < ink && items_cell_ch(self.core->flow.cells.at[fit]) == ' '
        && self.core->styles->at[items_flow_style(&self.core->flow, fit)].white_space
               == STYLE_WHITE_SPACE_NOWRAP)
        return fit + 1;
    return fit;
}

// The `joined` test of `prepared_ref_shaping_edges`: whether a join falls on byte `at` of the run.
static bool shaping_edge_joined(struct prepared_ref self, const struct cached_run *cache, size_t at) {
    if (!(at >= cache->run.bytes.start && at < cache->run.bytes.end && at > cache->run.bytes.start))
        return false;
    struct slice text = shape_paragraph_as_str(&self.core->flow.text);
    uint32_t before = slice_last(slice_to(text, (uint32_t)at));
    if (before != NONE && (is_whitespace(before) || before == 0xADu))
        return false;
    uint32_t after = slice_first(slice_from(text, (uint32_t)at));
    return !(after != NONE && is_whitespace(after));
}

// lines.rs:396-417
struct shaping_edges prepared_ref_shaping_edges(struct prepared_ref self, const struct cached_run *cache,
                                                struct size_range range, bool hyphen) {
    bool joining = shaping_joining_run(&cache->run);
    bool join_start = joining && shaping_edge_joined(self, cache, range.start);
    bool join_end = joining && shaping_edge_joined(self, cache, range.end);
    return (struct shaping_edges){.join_start = join_start, .join_end = join_end, .hyphen = hyphen};
}

// lines.rs:557-559
bool prepared_prepared_allowed(const struct prepared_prepared *self, struct break_point b) {
    return prepared_core_allowed_with(self->core, b, self->settings.joining);
}

// lines.rs:560-562
struct line_job prepared_prepared_job(const struct prepared_prepared *self) {
    (void)self;
    return (struct line_job){};
}

// Rust's `f64::rem_euclid`. The headers have no C function for it.
static double tab_rem_euclid(double a, double b) {
    double r = fmod(a, b);
    return r < 0.0 ? r + fabs(b) : r;
}

// lines.rs:579-601
double tab_stop_advance(struct tab_stop self, double x) {
    double at = layout_unit_to_f64(lines_unit(x, ROUNDING_NEAREST_AWAY));
    double distance = 0.;
    if (self.interval > 0.)
        distance = self.interval - tab_rem_euclid(at, self.interval);
    if (distance < self.minimum)
        distance += self.interval;
    return layout_unit_to_f64(lines_unit(at + distance, ROUNDING_NEAREST_AWAY)) - x;
}

// The search of Rust's `binary_search_by_key` on `end`: whether it finds `key`.
static bool break_space_found(struct size_range_list items, size_t key) {
    if (!items.count)
        return false;
    uint32_t size = items.count, base = 0;
    while (size > 1) {
        uint32_t half = size / 2, mid = base + half;
        base = items.at[mid].end > key ? base : mid;
        size -= half;
    }
    return items.at[base].end == key;
}

// Rust's `!=` of two `Option<usize>` values.
static bool itemization_context_differs(const struct itemization *it, size_t i) {
    struct size_option a = itemization_context(it, i);
    struct size_option b = itemization_context(it, i - 1);
    return a.some != b.some || (a.some && a.value != b.value);
}

// Rust's `!=` of two `Option<u8>` values.
static bool bidi_level_differs(const struct bidi_paragraph *bidi, size_t i, size_t j) {
    struct u8_option a = bidi_paragraph_level(bidi, i);
    struct u8_option b = bidi_paragraph_level(bidi, j);
    return a.some != b.some || (a.some && a.value != b.value);
}

// lines.rs:628-692
bool lines_wrap_before_newline(struct prepared_ref p, size_t start, size_t end, double used, double width,
                               bool earlier) {
    if (end < start + 2 || !query_settings_applies(p.settings, PLACE_RULE_WRAP_BEFORE_NEWLINE))
        return false;
    const struct items_cell_list *cells = &p.core->flow.cells;
    struct items_cell newline = cells->at[end - 1];
    struct items_cell space = cells->at[end - 2];
    if (items_cell_is_forced_break(newline) && items_cell_is_empty_inline(space)
        && p.filter == BREAK_FILTER_LAYOUT) {
        size_t cut = prepared_core_trim_end_at(p.core, end);
        if (cut <= start) {
            if (prepared_core_empty_after_kept_space(p.core, cut))
                return true;
            struct size_option kept = prepared_core_kept_before_place(p.core, cut);
            return kept.some && !prepared_core_follows_word(p.core, kept.value);
        }
        size_t i = cut - 1;
        if (i > start
            && (prepared_core_kept_before_place(p.core, cut).some
                || (items_cell_is_place(cells->at[i]) && prepared_core_follows_word(p.core, i)
                    && !items_flow_opens_inline_at(&p.core->flow, items_cell_byte(cells->at[i]))))) {
            return layout_unit_fits(used - (p.core->prefix.at[end] - p.core->prefix.at[cut]), width);
        }
        if (p.core->styles->at[items_flow_style(&p.core->flow, i)].white_space
            != STYLE_WHITE_SPACE_BREAK_SPACES)
            return false;
        uint32_t ch = items_cell_ch(cells->at[i]);
        if (ch != ' ' && ch != '\t')
            return false;
        if (i == start)
            return items_cell_is_tab(cells->at[i])
                   || !layout_unit_fits(p.core->prefix.at[end] - p.core->prefix.at[start], width);
        double edges = prepared_core_removed_edges(p.core, (struct size_range){cut, end})
                       + prepared_core_edge_width_at(p.core, i).second;
        if (layout_unit_fits(used - edges, width))
            return true;
        // A tab or a new inline ends the text item. Before the first
        // opportunity, its prefix has no earlier break-spaces tab.
        return !earlier
               && (items_cell_is_tab(cells->at[i]) || itemization_context_differs(&p.core->itemization, i))
               && layout_unit_fits(p.core->prefix.at[i] - p.core->prefix.at[start]
                                       + prepared_core_edge_width_at(p.core, i).first,
                                   width);
    }
    return end >= start + 3 && !earlier && items_cell_is_forced_break(newline)
           && p.core->styles->at[items_flow_style(&p.core->flow, end - 1)].white_space
                  == STYLE_WHITE_SPACE_BREAK_SPACES
           && items_flow_opens_inline_at(&p.core->flow, items_cell_byte(newline))
           && prepared_core_kept_space(p.core, end - 2)
           && break_space_found(prepared_core_break_space_items(p.core), end - 1)
           && bidi_level_differs(&p.core->bidi, end - 2, end - 3)
           && layout_unit_fits(used - fmin(prepared_core_edge_width_at(p.core, end - 1).first, 0.)
                                   - (p.core->prefix.at[end - 1] - p.core->prefix.at[end - 2]),
                               width);
}
