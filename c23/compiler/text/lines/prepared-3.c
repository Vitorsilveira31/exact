// text/engine/src/lines/prepared.rs
#include "../text.h"

static bool prepared_core_joins_next_word(const struct prepared_core *self, struct break_point b);
bool prepared_core_empty_after_place(const struct prepared_core *self, size_t i);

// The first tab whose position is not before `start` (`partition_point`).
static size_t prepared_core_tabs_before(struct size_tab_stop_pair_list tabs, size_t start) {
    size_t low = 0, high = tabs.count;
    while (low < high) {
        size_t middle = low + (high - low) / 2;
        if (tabs.at[middle].first < start)
            low = middle + 1;
        else
            high = middle;
    }
    return low;
}

// The first run that does not end before `byte` (`partition_point`).
static size_t prepared_core_runs_before(struct cached_run_list runs, size_t byte) {
    size_t low = 0, high = runs.count;
    while (low < high) {
        size_t middle = low + (high - low) / 2;
        if (runs.at[middle].run.bytes.end <= byte)
            low = middle + 1;
        else
            high = middle;
    }
    return low;
}

// prepared.rs:475-493
size_t prepared_core_before_ending_places(const struct prepared_core *self, size_t start, size_t end) {
    const struct items_cell_list *cells = &self->flow.cells;
    if (end <= start || !items_cell_is_place(cells->at[end - 1]))
        return end;
    size_t content = end;
    while (content > start) {
        if (!(items_cell_is_outside_line_breaking(cells->at[content - 1])
              || prepared_core_collapsible_space(self, content - 1)))
            break;
        content -= 1;
    }
    size_t before = content - 1;
    if (before < cells->count && content > start) {
        uint32_t ch = items_cell_ch(cells->at[before]);
        if (ch == ' ' || ch == '\t')
            return end;
    }
    return content;
}

// prepared.rs:496-519
size_t prepared_core_leading(const struct prepared_core *self, size_t start) {
    const struct items_cell_list *cells = &self->flow.cells;
    if (prepared_core_empty_after_kept_space(self, start)
        && !items_cell_is_undecorated_empty(cells->at[start]))
        return start;
    size_t i = prepared_core_trim_start_at(self, start);
    while (i < cells->count && items_cell_is_undecorated_empty(cells->at[i]))
        i = prepared_core_trim_start_at(self, i + 1);
    // On a continuation an empty inline keeps the break before a
    // wrapping word. The separator can be trimmed or preserved.
    if (start > 0 && i > start && prepared_core_empty_after_place(self, start + 1)) {
        size_t space = i - (size_t)prepared_core_collapsible_space(self, i - 1);
        if (space < cells->count && items_cell_ch(cells->at[space]) == ' ') {
            enum style_white_space mode =
                whitespace_wrapping_mode(&self->styles->at[items_flow_style(&self->flow, space)]);
            if (whitespace_wraps(mode)
                && !items_flow_opens_inline_at(&self->flow, items_cell_byte(cells->at[space])))
                return i - 1;
        } else if (prepared_core_follows_word(self, start)) {
            return start + 1;
        }
    }
    return i;
}

// prepared.rs:521-524
bool prepared_core_kept_space(const struct prepared_core *self, size_t i) {
    return i < self->flow.cells.count && items_cell_ch(self->flow.cells.at[i]) == ' '
           && self->styles->at[items_flow_style(&self->flow, i)].white_space
                  == STYLE_WHITE_SPACE_BREAK_SPACES;
}

// prepared.rs:526-529
bool prepared_core_collapsible_space(const struct prepared_core *self, size_t i) {
    return i < self->flow.cells.count && items_cell_ch(self->flow.cells.at[i]) == ' '
           && whitespace_collapses(self->styles->at[items_flow_style(&self->flow, i)].white_space);
}

// prepared.rs:531-537
bool prepared_core_hangs_at(const struct prepared_core *self, size_t i) {
    if (i >= self->flow.cells.count)
        return false;
    uint32_t ch = items_cell_ch(self->flow.cells.at[i]);
    return (ch == ' ' || ch == '\t')
           && self->styles->at[items_flow_style(&self->flow, i)].white_space == STYLE_WHITE_SPACE_PRE_WRAP;
}

// prepared.rs:541-568
bool prepared_core_keeps_separator_group(const struct prepared_core *self, size_t end,
                                         struct query_settings settings) {
    const struct items_cell_list *cells = &self->flow.cells;
    size_t word = prepared_core_trim_end_at(self, end);
    if (prepared_core_collapsible_space(self, end)) {
        // A closing inline can leave a break before the outer separator.
        size_t byte = items_cell_byte(cells->at[end]);
        return prepared_core_hangs_at(self, word) && !items_cell_is_tab(cells->at[word])
               && !items_flow_resumes_outer_text(&self->flow, byte, byte);
    }
    if (word == end)
        return false;
    uint32_t before = items_cell_ch(cells->at[end - 1]);
    if (before != ' ' && before != '\t')
        return false;
    if (end >= cells->count || !items_cell_is_place(cells->at[end]))
        return false;
    struct items_cell place = cells->at[end];
    if (!items_cell_precedes_space(place) && !items_cell_precedes_break(place))
        return false;
    size_t byte = items_cell_byte(place);
    bool separate_level = word > 0
                          && !u8_option_equal(bidi_paragraph_level(&self->bidi, word - 1),
                                              bidi_paragraph_level(&self->bidi, end - 1));
    bool separate_text = items_flow_resumes_outer_text(&self->flow, byte, byte)
                         || (word > 0
                             && !size_option_equal(itemization_context(&self->itemization, word - 1),
                                                   itemization_context(&self->itemization, end - 1)));
    bool separated = separate_level || (items_cell_precedes_space(place) && separate_text);
    return !separated || !query_settings_applies(settings, PLACE_RULE_OVERFLOWING_WORD);
}

// prepared.rs:571-582
bool prepared_core_allowed_with(const struct prepared_core *self, struct break_point b,
                                enum shaping_joining joining) {
    if (joining != SHAPING_JOINING_WHOLE_RUN || !self->has_joining_runs)
        return true;
    size_t byte = b.byte;
    struct cached_run_list runs = cached_runs_deref(&self->runs);
    size_t j = prepared_core_runs_before(runs, byte);
    if (j >= runs.count)
        return true;
    const struct cached_run *r = &runs.at[j];
    return !shaping_joining_run(&r->run) || r->run.bytes.start == byte
           || cached_run_cluster_start(r, byte) == byte;
}

// prepared.rs:592-600
struct font_metrics prepared_core_run_metrics(const struct prepared_core *self, size_t run, size_t style) {
    // A shaped run can cross a change in line height. CSS Inline 3
    // uses the first available font of each inline for explicit leading.
    if (style_text_style_used_line_height(&self->styles->at[style]).some)
        return prepared_core_style_font(self, style);
    return run < self->metrics.count ? self->metrics.at[run] : self->strut;
}

// prepared.rs:601-607
struct font_metrics prepared_core_style_font(const struct prepared_core *self, size_t style) {
    if (style == 0)
        return self->strut;
    struct font_metrics_list fonts = self->rare ? self->rare->style_fonts : (struct font_metrics_list){};
    if (style - 1 >= fonts.count)
        UNREACHABLE("style font index out of bounds");
    return fonts.at[style - 1];
}

// prepared.rs:608-612
bool prepared_core_has_tab(const struct prepared_core *self, struct size_range range) {
    struct size_tab_stop_pair_list tabs = prepared_core_tabs(self);
    size_t j = prepared_core_tabs_before(tabs, range.start);
    return j < tabs.count && tabs.at[j].first < range.end;
}

// prepared.rs:613-615
struct size_tab_stop_pair_list prepared_core_tabs(const struct prepared_core *self) {
    return self->rare ? self->rare->tabs : (struct size_tab_stop_pair_list){};
}

// prepared.rs:616-618
struct spaced_hyphen_list prepared_core_spaced_hyphens(const struct prepared_core *self) {
    return self->rare ? self->rare->spaced_hyphens : (struct spaced_hyphen_list){};
}

// prepared.rs:619-621
struct size_range_list prepared_core_break_space_items(const struct prepared_core *self) {
    return self->rare ? self->rare->break_space_items : (struct size_range_list){};
}

// prepared.rs:622-624
struct f64_list prepared_core_edge_prefix(const struct prepared_core *self) {
    return self->rare ? self->rare->edge_prefix : (struct f64_list){};
}

// prepared.rs:625-630
double prepared_core_removed_edges(const struct prepared_core *self, struct size_range cells) {
    struct f64_list prefix = self->rare ? self->rare->removed_edge_prefix : (struct f64_list){};
    if (cells.end >= prefix.count)
        return 0.;
    return prefix.at[cells.end] - prefix.at[cells.start];
}

// prepared.rs:632-634
size_t prepared_core_trim_start_at(const struct prepared_core *self, size_t i) {
    return items_flow_trimmed_start(&self->flow, *self->styles, self->trim_start, i);
}

// prepared.rs:636-638
size_t prepared_core_trim_end_at(const struct prepared_core *self, size_t i) {
    return items_flow_trimmed_end(&self->flow, *self->styles, self->trim_end, i);
}

// prepared.rs:640-645
struct f64_f64_pair prepared_core_edge_width_at(const struct prepared_core *self, size_t i) {
    struct f64_f64_pair_list widths = self->rare ? self->rare->edge_width : (struct f64_f64_pair_list){};
    return i < widths.count ? widths.at[i] : (struct f64_f64_pair){0., 0.};
}

// prepared.rs:647-652
uint8_t prepared_core_base_at(const struct prepared_core *self, size_t i) {
    struct u8_list bases = self->rare ? self->rare->bases : (struct u8_list){};
    return i < bases.count ? bases.at[i] : self->default_base;
}

// prepared.rs:655-664
struct size_option prepared_core_kept_before_place(const struct prepared_core *self, size_t end) {
    const struct items_cell_list *cells = &self->flow.cells;
    if (end < 2 || !items_cell_is_place(cells->at[end - 1]))
        return (struct size_option){};
    size_t i = end - 2;
    size_t space = i;
    if (items_cell_is_closing_edge(cells->at[i])) {
        if (i == 0)
            return (struct size_option){};
        space = i - 1;
    }
    if (!prepared_core_kept_space(self, space))
        return (struct size_option){};
    return (struct size_option){true, space};
}

// prepared.rs:666-668
bool prepared_core_follows_word(const struct prepared_core *self, size_t at) {
    return at > 0 && items_cell_is_text(self->flow.cells.at[at - 1])
           && items_cell_ch(self->flow.cells.at[at - 1]) != ' ';
}

// prepared.rs:670-674
bool prepared_core_empty_after_kept_space(const struct prepared_core *self, size_t i) {
    return i > 0 && i < self->flow.cells.count && items_cell_is_empty_inline(self->flow.cells.at[i])
           && prepared_core_kept_space(self, i - 1);
}

// prepared.rs:676-680
bool prepared_core_empty_after_place(const struct prepared_core *self, size_t i) {
    return i > 0 && i < self->flow.cells.count && items_cell_is_empty_inline(self->flow.cells.at[i])
           && items_cell_is_place(self->flow.cells.at[i - 1]);
}

// prepared.rs:684-698
bool prepared_core_joins_continuation(const struct prepared_core *self, size_t start, size_t end) {
    if (!prepared_core_empty_after_place(self, start))
        return false;
    const struct items_cell_list *cells = &self->flow.cells;
    if (end >= cells->count)
        return false;
    struct items_cell next = cells->at[end];
    struct size_option space = prepared_core_kept_before_place(self, start);
    if (space.some)
        return prepared_core_follows_word(self, space.value) && items_cell_ch(next) != ' ';
    return start > 1
           && (prepared_core_hangs_at(self, start - 2) || prepared_core_collapsible_space(self, start - 2))
           && items_cell_is_empty_inline(cells->at[end - 1])
           && (items_cell_ch(next) != ' ' || items_flow_opens_inline_at(&self->flow, items_cell_byte(next)));
}

// prepared.rs:700-713
// An empty inline after a place contributes its edges to the next word. Only a separator can give
// it a minimum of its own.
static bool prepared_core_joins_next_word(const struct prepared_core *self, struct break_point b) {
    size_t end = items_flow_index(&self->flow, b.byte);
    size_t cut = prepared_core_trim_end_at(self, end);
    const struct items_cell_list *cells = &self->flow.cells;
    if (cut == end || !items_cell_is_empty_inline(cells->at[end - 1])
        || !prepared_core_empty_after_place(self, cut))
        return false;
    bool next_is_not_space = end >= cells->count || items_cell_ch(cells->at[end]) != ' ';
    return next_is_not_space
           || (b.kind == BREAK_KIND_EMERGENCY
               && self->styles->at[items_flow_style(&self->flow, end)].white_space
                      == STYLE_WHITE_SPACE_BREAK_SPACES)
           || (items_cell_is_leading_place(cells->at[cut - 1])
               && prepared_core_kept_before_place(self, cut).some);
}

// prepared.rs:715-760
// Applies `filter` to a raw break opportunity without mutating `breaks`.
struct break_point_option prepared_core_filter_break(const struct prepared_core *self, struct break_point b,
                                                     enum break_filter filter) {
    if (b.kind == BREAK_KIND_FORCED || b.kind == BREAK_KIND_END)
        return (struct break_point_option){true, b};
    if (filter == BREAK_FILTER_MAX_CONTENT
        || (filter == BREAK_FILTER_MIN_CONTENT && self->flow.has_place
            && prepared_core_joins_next_word(self, b)))
        return (struct break_point_option){};
    if (b.kind == BREAK_KIND_EMERGENCY) {
        size_t end = items_flow_index(&self->flow, b.byte);
        const struct items_cell_list *cells = &self->flow.cells;
        if (filter == BREAK_FILTER_MIN_CONTENT) {
            const struct style_text_style *style = &self->styles->at[items_flow_style(&self->flow, end - 1)];
            if (style->overflow_wrap != STYLE_OVERFLOW_WRAP_ANYWHERE
                && style->word_break != WORD_BREAK_BREAK_WORD)
                return (struct break_point_option){};
            // A trailing space contributes its edges to the preceding word.
            // A collapsed space that begins a text run stays with that run.
            bool trailing =
                prepared_core_hangs_at(self, end)
                || (prepared_core_collapsible_space(self, end)
                    && (end + 1 == cells->count || !items_flow_same_text_item(&self->flow, end, end + 1)));
            if (prepared_core_empty_after_kept_space(self, end)
                || (prepared_core_follows_word(self, end) && trailing))
                return (struct break_point_option){};
            b.kind = BREAK_KIND_SOFT;
        } else {
            uint32_t before = items_cell_ch(cells->at[end - 1]);
            if ((before == ' ' || before == '\t') && end < cells->count
                && items_cell_ch(cells->at[end]) == ' '
                && !whitespace_wraps(
                    whitespace_wrapping_mode(&self->styles->at[items_flow_style(&self->flow, end)]))) {
                // Wrapping can resume after a space before a nonwrapping run during layout.
                b.kind = BREAK_KIND_SOFT;
            }
        }
    }
    return (struct break_point_option){true, b};
}

// prepared.rs:834-842
bool prepared_prepared_resolve_settings(struct style_text_style_list styles, struct lines_settings settings,
                                        struct layout_unit_option basis, const struct calc_table *calc,
                                        struct lines_settings *out, struct layout_refusal *error) {
    if (!lines_settings_admit(&settings, styles, basis, calc, error))
        return false;
    *out = settings;
    return true;
}

// prepared.rs:846-856
struct prepared_prepared prepared_prepared_from_core(struct prepared_core *core,
                                                     struct lines_settings settings,
                                                     enum break_filter filter) {
    return (struct prepared_prepared){.core = core, .settings = settings, .filter = filter};
}

// prepared.rs:860-866
struct line_offer prepared_prepared_offer(const struct prepared_prepared *self) {
    return (struct line_offer){
        .width = self->settings.width, .indent = self->settings.indent, .filter = self->filter};
}

// prepared.rs:870-877
void prepared_prepared_set_filter(struct prepared_prepared *self, enum break_filter filter) {
    self->filter = filter;
    switch (filter) {
    case BREAK_FILTER_MIN_CONTENT:
        self->settings.width = LAYOUT_UNIT_ZERO;
        break;
    case BREAK_FILTER_MAX_CONTENT:
        self->settings.width = LAYOUT_UNIT_MAX;
        break;
    case BREAK_FILTER_LAYOUT:
        break;
    }
}
