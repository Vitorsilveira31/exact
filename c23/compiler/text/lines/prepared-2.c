// text/engine/src/lines/prepared.rs
#include "../text.h"

// Defined in prepared-3.c; no header declares it yet.
bool prepared_core_empty_after_place(const struct prepared_core *self, size_t i);

// `self.box_cells(i).is_some_and(|r| r.start == start)`
static bool prepared_core_box_starts_at(const struct prepared_core *core, size_t i, size_t start) {
    struct size_range_option box = prepared_core_box_cells(core, i);
    return box.some && box.value.start == start;
}

// `self.box_cells(i).is_none_or(|r| r.start < bound)`
static bool prepared_core_box_begins_before(const struct prepared_core *core, size_t i, size_t bound) {
    struct size_range_option box = prepared_core_box_cells(core, i);
    return !box.some || box.value.start < bound;
}

// A space whose bidi level differs from the cell before it.
static bool prepared_ref_separate_at(const struct prepared_core *core, size_t i) {
    return items_cell_ch(core->flow.cells.at[i]) == ' '
           && !u8_option_equal(bidi_paragraph_level(&core->bidi, i),
                               bidi_paragraph_level(&core->bidi, i - 1));
}

// `f64::clamp` for `lo <= hi`.
static double overflow_edges_clamp(double value, double lo, double hi) {
    if (value < lo)
        return lo;
    if (value > hi)
        return hi;
    return value;
}

// prepared.rs:18-20
struct break_point break_point_default(void) {
    return break_point_new(0, BREAK_KIND_SOFT);
}

// prepared.rs:148-150
struct size_range_option prepared_core_box_cells(const struct prepared_core *self, size_t i) {
    struct size_option context = itemization_context(&self->itemization, i);
    if (!context.some)
        return (struct size_range_option){};
    return (struct size_range_option){true, self->itemization.boxes.at[context.value].cells};
}

// prepared.rs:155-157
size_t prepared_core_estimated_bytes(const struct prepared_core *self) {
    return self->estimated_heap_bytes;
}

// prepared.rs:175-181
const struct spaced_hyphen *prepared_core_spaced_hyphen(const struct prepared_core *self, size_t start,
                                                        size_t end) {
    struct spaced_hyphen_list hyphens = prepared_core_spaced_hyphens(self);
    // `partition_point(|h| h.end < end)`
    size_t low = 0, high = hyphens.count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        if (hyphens.at[mid].end < end)
            low = mid + 1;
        else
            high = mid;
    }
    if (low == hyphens.count)
        return nullptr;
    const struct spaced_hyphen *hyphen = &hyphens.at[low];
    bool inside = start <= hyphen->cell
                  && (hyphen->cell + 1 < end || (end == self->flow.cells.count && hyphen->end == end));
    return inside ? hyphen : nullptr;
}

// prepared.rs:185-190
bool prepared_core_is_plain_line_output(const struct prepared_core *self) {
    return prepared_core_tabs(self).count == 0 && !self->flow.has_paint_positions
           && !items_flow_has_atomics(&self->flow) && self->itemization.boxes.count == 0;
}

// prepared.rs:195-209
size_t items_flow_trimmed_start(const struct items_flow *self, struct style_text_style_list styles,
                                struct u32_list table, size_t i) {
    if (table.count)
        return table.at[i];
    // Inline path used only when `!has_edges && !has_place && !has_paint_positions`
    // (or when precomputed `trim_start` was strictly identity).
    while (i < self->cells.count && items_cell_ch(self->cells.at[i]) == ' '
           && whitespace_collapses(styles.at[items_flow_style(self, i)].white_space))
        i++;
    return i;
}

// prepared.rs:212-229
size_t items_flow_trimmed_end(const struct items_flow *self, struct style_text_style_list styles,
                              struct u32_list table, size_t i) {
    if (table.count)
        return table.at[i];
    while (i > 0) {
        struct items_cell c = self->cells.at[i - 1];
        enum trailing trailing = whitespace_phase_two(styles.at[items_flow_style(self, i - 1)].white_space);
        uint32_t ch = items_cell_ch(c);
        if (((ch == ' ' || ch == '\t') && trailing != TRAILING_KEEP) || items_cell_is_forced_break(c))
            i--;
        else
            break;
    }
    return i;
}

// prepared.rs:234-243
size_t prepared_ref_first_break(struct prepared_ref self, size_t start, size_t hint) {
    const struct prepared_core *core = self.core;
    size_t byte = items_flow_byte(&core->flow, start);
    const struct break_point_list *breaks = &core->breaks;
    // Refitting can rewind the cursor past the break found by the scan.
    if (hint < breaks->count && break_point_byte(breaks->at[hint]) > byte
        && (hint == 0 || break_point_byte(breaks->at[hint - 1]) <= byte))
        return hint;
    // `partition_point(|b| b.byte() <= byte)`
    size_t low = 0, high = breaks->count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        if (break_point_byte(breaks->at[mid]) <= byte)
            low = mid + 1;
        else
            high = mid;
    }
    return low;
}

// prepared.rs:245-280
struct break_point_option prepared_ref_line_break(struct prepared_ref self, struct break_point raw,
                                                  size_t start, double width) {
    const struct prepared_core *core = self.core;
    struct break_point_option filtered = prepared_core_filter_break(core, raw, self.filter);
    if (!filtered.some)
        return (struct break_point_option){};
    struct break_point b = filtered.value;
    if (self.filter != BREAK_FILTER_LAYOUT || !core->flow.has_place || b.kind != BREAK_KIND_SOFT)
        return (struct break_point_option){true, b};
    const struct items_cell_list *cells = &core->flow.cells;
    size_t end = items_flow_index(&core->flow, break_point_byte(b));
    // A new inline takes its empty first child with the place that
    // follows it. If the separator itself overflowed, the child stays
    // on the preceding line. A final collapsible space disappears.
    if (end > 0 && items_cell_is_empty_inline(cells->at[end - 1]) && end < cells->count
        && items_cell_is_place(cells->at[end]) && prepared_core_box_starts_at(core, end, end - 1)) {
        size_t empty = end - 1;
        // A continuation must advance past the same opportunity.
        if (empty <= start)
            return (struct break_point_option){};
        bool final_space = end + 1 == prepared_core_trim_end_at(core, cells->count)
                           && (prepared_core_collapsible_space(core, empty - 1)
                               || prepared_core_collapsible_space(core, end + 1));
        bool space_fits = items_cell_ch(cells->at[empty - 1]) == ' ' && !prepared_core_hangs_at(core, end + 1)
                          && layout_unit_fits(core->prefix.at[empty] - core->prefix.at[start], width);
        if (final_space || space_fits)
            return (struct break_point_option){true,
                                               break_point_new(items_flow_byte(&core->flow, empty), b.kind)};
    }
    return (struct break_point_option){true, b};
}

// prepared.rs:282-284
bool prepared_ref_hanging_boundary(struct prepared_ref self, size_t end) {
    return prepared_core_hangs_at(self.core, end - 1) || prepared_core_hangs_at(self.core, end);
}

// prepared.rs:286-288
bool prepared_ref_opens_with_hanging_space(struct prepared_ref self, size_t i) {
    return prepared_core_hangs_at(self.core, i)
           && items_flow_opens_inline_at(&self.core->flow, items_flow_byte(&self.core->flow, i));
}

// prepared.rs:290-292
bool prepared_ref_emergency_at(struct prepared_ref self, size_t i) {
    const struct style_text_style *style = &self.core->styles->at[items_flow_style(&self.core->flow, i)];
    return css_line_break_config_emergency(css_line_break_config_from_style_text_style_ref(style));
}

// prepared.rs:294-302
bool prepared_ref_hanging_end(struct prepared_ref self, size_t first, size_t end) {
    const struct items_cell_list *cells = &self.core->flow.cells;
    return self.filter == BREAK_FILTER_LAYOUT
           && query_settings_applies(self.settings, PLACE_RULE_WRAP_BEFORE_NEWLINE) && first + 1 < end
           && items_cell_is_empty_inline(cells->at[end - 1]) && end < cells->count
           && items_cell_is_forced_break(cells->at[end]) && prepared_core_hangs_at(self.core, first);
}

// prepared.rs:306-316
// If the word fits but the closing edge overflows, the next
// collapsible space can disappear between the two margins.
bool prepared_ref_trims_between_edges(struct prepared_ref self, size_t i, double before, double width) {
    const struct prepared_core *core = self.core;
    struct f64_f64_pair edges = prepared_core_edge_width_at(core, i);
    double open = edges.first, close = edges.second;
    return self.filter == BREAK_FILTER_LAYOUT && prepared_core_collapsible_space(core, i)
           && whitespace_wraps(whitespace_wrapping_mode(&core->styles->at[items_flow_style(&core->flow, i)]))
           && prepared_core_follows_word(core, i) && !layout_unit_fits(before, width)
           && layout_unit_fits(before - prepared_core_edge_width_at(core, i - 1).second, width)
           && !layout_unit_fits(before + open, width) && layout_unit_fits(before + open + close, width);
}

// prepared.rs:320-372
bool prepared_ref_inline_edge_overflows(struct prepared_ref self, bool can_rewind, size_t end, double used,
                                        double width) {
    const struct prepared_core *core = self.core;
    const struct items_cell_list *cells = &core->flow.cells;
    size_t i = prepared_core_trim_end_at(core, end);
    if (i == 0 || i >= end)
        return false;
    uint32_t ch = items_cell_ch(cells->at[i]);
    if (ch != ' ' && ch != '\t')
        return false;
    struct f64_f64_pair edges = prepared_core_edge_width_at(core, i);
    double open = edges.first, close = edges.second;
    double through = used + (core->prefix.at[i + 1] - core->prefix.at[i]);
    switch (whitespace_phase_two(core->styles->at[items_flow_style(&core->flow, i)].white_space)) {
    case TRAILING_REMOVE:
        return (can_rewind && used + open > width
                && used + prepared_core_removed_edges(core, (struct size_range){i, end}) > width)
               || (i + 1 == end && end < cells->count && items_cell_is_atomic(cells->at[end])
                   && through > width && through - close <= width && prepared_ref_separate_at(core, i));
    case TRAILING_HANG: {
        // A closing margin after several hanging spaces can bring
        // the whole run back inside the line.
        if (through + prepared_core_removed_edges(core, (struct size_range){i + 1, end}) <= width
            || (prepared_core_edge_width_at(core, end - 1).second < 0.
                && !prepared_core_has_tab(core, (struct size_range){i, end})
                && used + (core->prefix.at[end] - core->prefix.at[i]) <= width))
            return false;
        // An overflowing opening edge can separate two inline boxes
        // even when the spaces on both sides of the boundary hang.
        struct size_range_option box = prepared_core_box_cells(core, i);
        bool continues = box.some && box.value.end > end;
        bool sibling = i + 1 < end && prepared_core_hangs_at(core, i + 1)
                       && prepared_core_box_starts_at(core, i + 1, i + 1);
        return (used + open > width && prepared_ref_hanging_boundary(self, end)
                && (can_rewind || continues || sibling))
               || (can_rewind && i + 2 < end && items_cell_is_empty_inline(cells->at[i + 1])
                   && items_cell_ch(cells->at[end - 1]) == ' ' && through <= width
                   && prepared_ref_separate_at(core, i));
    }
    case TRAILING_KEEP:
        return false;
    }
    UNREACHABLE("trailing whitespace");
}

// prepared.rs:376-469
double prepared_ref_overflow_edges(const struct prepared_ref *self, size_t start, size_t end, bool soft) {
    const struct prepared_core *core = self->core;
    struct f64_list edges = prepared_core_edge_prefix(core);
    if (self->filter != BREAK_FILTER_LAYOUT || edges.count == 0 || start >= end)
        return 0.;
    const struct items_cell_list *cells = &core->flow.cells;
    double total = edges.at[end] - edges.at[start];
    size_t tail = end - (items_cell_is_forced_break(cells->at[end - 1]) ? 1 : 0);
    // A preserved newline takes its closing edge along after the
    // preceding content has settled the break.
    if (tail == start && prepared_ref_preserved_newline(*self, end)
        && core->styles->at[items_flow_style(&core->flow, start)].white_space
               == STYLE_WHITE_SPACE_BREAK_SPACES)
        return prepared_core_edge_width_at(core, start).second;
    bool hanging =
        prepared_ref_hanging_end(*self, start, tail)
        || (soft && prepared_core_hangs_at(core, start) && prepared_ref_hanging_boundary(*self, end));
    if (soft && total < 0. && prepared_core_follows_word(core, start)) {
        // A negative margin can offset the previous closing edge.
        // Hanging spaces still advance, collapsed spaces do not.
        double close = fmax(prepared_core_edge_width_at(core, start - 1).second, 0.);
        if (hanging && !prepared_core_has_tab(core, (struct size_range){start, end}))
            return total - overflow_edges_clamp(core->prefix.at[end] - core->prefix.at[start], -close, 0.);
        if (end == start + 1 && prepared_core_collapsible_space(core, start))
            return fmin(total + close, 0.);
    }
    if (hanging)
        return total;
    // A word must fit before a negative margin can pull it back
    // across an emergency break.
    if (items_cell_is_empty_inline(cells->at[start]) && start + 1 < cells->count
        && items_cell_is_place(cells->at[start + 1]) && prepared_core_follows_word(core, start)
        && prepared_ref_emergency_at(*self, start - 1))
        return fmin(total, 0.);
    size_t cut = end;
    if (core->flow.has_place) {
        size_t i = prepared_core_trim_end_at(core, end);
        // An opening position wraps with its own inline edges.
        if (i < end && prepared_core_empty_after_place(core, i) && tail == end
            && prepared_core_box_begins_before(core, i - 1, i - 1)) {
            // The padding must fit before a new inline opens or the
            // same bidi run continues with another hanging space.
            size_t space = prepared_core_trim_end_at(core, i - 1);
            bool joined = prepared_ref_opens_with_hanging_space(*self, end - 1)
                          || (prepared_core_hangs_at(core, space) && prepared_core_follows_word(core, space)
                              && u8_option_equal(bidi_paragraph_level(&core->bidi, space),
                                                 bidi_paragraph_level(&core->bidi, space - 1)));
            if (!prepared_ref_hanging_boundary(*self, end) || (edges.at[end] >= edges.at[i] && !joined))
                cut = i > start ? i : start;
        }
    }
    double removed = prepared_core_removed_edges(core, (struct size_range){start, cut});
    double excess;
    if (removed < 0. && start > 0 && items_cell_ch(cells->at[start - 1]) == ' '
        && items_cell_is_empty_inline(cells->at[start])) {
        // A kept space at the start of a separate inline can fit with
        // its following margin. A space joined to text must fit first.
        size_t space = start - 1;
        if (space == 0 && (!soft || (end < cells->count && items_cell_is_place(cells->at[end]))))
            excess = 0.;
        else if (space == 0
                 || size_option_equal(itemization_context(&core->itemization, space - 1),
                                      itemization_context(&core->itemization, space))
                 || (items_cell_ch(cells->at[space - 1]) == ' ' && prepared_ref_emergency_at(*self, space)))
            excess = removed;
        else {
            double advance = core->prefix.at[start] - core->prefix.at[space]
                             - prepared_core_edge_width_at(core, space).first;
            excess = fmin(removed + advance, 0.);
        }
    } else if (soft) {
        excess = removed;
    } else {
        excess = 0.;
    }
    // A place can also carry closing padding. Only the net negative
    // margin remains outside the fit once that padding is included.
    if (excess < 0. && tail > start && items_cell_is_place(cells->at[tail - 1]))
        return fmax(excess, fmin(total, 0.));
    return edges.at[end] - edges.at[cut] + excess;
}
