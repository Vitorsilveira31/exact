// text/engine/src/lines.rs
#include "text.h"

static struct f64_option lines_measure_hanging_run(struct lines_measure *self, struct prepared_ref p,
                                                   size_t first, size_t end, double width,
                                                   struct job_budget *budget);
static bool lines_measure_advance_tabs(struct lines_measure *self, struct prepared_ref p, size_t end,
                                       struct job_budget *budget);
bool lines_wrap_before_newline(struct prepared_ref p, size_t start, size_t end, double used, double width,
                               bool earlier);

// lines.rs:704-827
struct candidate_action_option lines_classify_candidate(struct lines_scan *scan, struct prepared_ref p,
                                                        struct break_point b, size_t end, double used,
                                                        bool fits_line, struct job_budget *budget) {
    const struct prepared_core *c = p.core;
    size_t start = scan->leading;
    double width = scan->width;
    const struct lines_measure *measure = &scan->measure;
    bool regular = scan->seen.at[0];
    bool emergency = scan->seen.at[1];
    bool has_any = regular || emergency;
    if (!has_any && b.kind == BREAK_KIND_SOFT && prepared_core_joins_continuation(c, start, end)) {
        return (struct candidate_action_option){true, CANDIDATE_ACTION_SKIP};
    }
    // An opening margin can pull the preceding kept space back onto
    // the line if the next space also fits.
    if (!fits_line && b.kind == BREAK_KIND_SOFT && p.filter == BREAK_FILTER_LAYOUT
        && prepared_core_kept_space(c, end - 1) && prepared_core_kept_space(c, end)
        && !prepared_ref_emergency_at(p, end - 1) && prepared_core_edge_width_at(c, end).first < 0.
        && layout_unit_fits(used + (c->prefix.at[end + 1] - c->prefix.at[end]), width)) {
        return (struct candidate_action_option){true, CANDIDATE_ACTION_SKIP};
    }
    if (b.kind == BREAK_KIND_EMERGENCY && !fits_line
        && prepared_ref_trims_between_edges(p, end, used, width)) {
        return (struct candidate_action_option){true, CANDIDATE_ACTION_SKIP};
    }
    // A leading space must fit with its own closing edge. The next
    // empty box can overflow or pull that edge back with a negative margin.
    if (b.kind == BREAK_KIND_EMERGENCY && prepared_core_empty_after_kept_space(c, end)) {
        size_t next = end + (items_cell_is_closing_edge(c->flow.cells.at[end]) ? 1 : 0);
        double through = used + c->prefix.at[next] - c->prefix.at[end];
        if (next < c->flow.cells.count && items_cell_is_empty_inline(c->flow.cells.at[next])) {
            struct f64_f64_pair edges = prepared_core_edge_width_at(c, next);
            through += fmin(edges.first + edges.second, 0.);
        }
        if (layout_unit_fits(through, width)) {
            return (struct candidate_action_option){true, CANDIDATE_ACTION_SKIP};
        }
        return (struct candidate_action_option){true, has_any ? CANDIDATE_ACTION_STOP : CANDIDATE_ACTION_END};
    }
    // Prefer an earlier soft break to separating the newline. An
    // emergency opportunity does not move a fitting run of spaces.
    bool wrap_newline;
    if (measure->hanging.some) {
        const struct hanging *hang = &measure->hanging.value;
        size_t first = prepared_core_trim_end_at(c, end);
        if (first < measure->start) {
            first = measure->start;
        }
        bool tab = items_cell_is_tab(c->flow.cells.at[first]);
        bool separate = first <= start || tab || !items_flow_same_text_item(&c->flow, first - 1, first);
        bool can_wrap = (first <= start && !tab) || has_any || (tab && prepared_ref_emergency_at(p, first));
        bool overflow =
            !layout_unit_fits(measure->x - measure->origin, width)
            && ((separate && hang->opening_overflows)
                || ((hang->resumed || (separate && can_wrap)) && layout_unit_fits(hang->through, width)));
        if (overflow && regular) {
            return (struct candidate_action_option){true, CANDIDATE_ACTION_STOP};
        }
        wrap_newline = overflow;
    } else {
        wrap_newline = !fits_line && b.kind == BREAK_KIND_FORCED
                       && lines_wrap_before_newline(p, start, end, used, width, has_any);
    }
    bool stop = !fits_line || b.kind == BREAK_KIND_FORCED || b.kind == BREAK_KIND_END;
    if (b.kind == BREAK_KIND_SOFT && p.filter == BREAK_FILTER_LAYOUT && !layout_unit_fits(used, width)
        && items_flow_has_atomics(&c->flow)) {
        size_t cut = prepared_core_trim_end_at(c, end);
        const struct items_cell *cells = c->flow.cells.at;
        size_t last = scan->measuring.value;
        if (cut < last) {
            last = cut;
        }
        // The break follows the bidi controls, but the adjoining box
        // precedes them. Keep the opening edge at the actual break.
        while (last > start && items_cell_is_bidi_control(cells[last - 1])) {
            if (!job_budget_charge(budget, 1)) {
                scan->measuring = (struct size_option){true, last};
                return (struct candidate_action_option){};
            }
            last -= 1;
        }
        if (last > start && items_cell_is_atomic(cells[last - 1]) && !items_cell_is_place(cells[last - 1])) {
            // An opening edge can pull the atomic back before the next word.
            // Another atomic can do so only if no earlier break fits.
            double advance;
            if (has_any || items_flow_opens_inline_at(&c->flow, items_flow_byte(&c->flow, cut))) {
                advance = prepared_core_edge_width_at(c, cut).first;
            } else {
                const struct atomic_cell *atomic = items_flow_atomic(&c->flow, cut);
                advance = atomic ? layout_unit_to_f64(atomic->width) : 0.;
            }
            stop = !layout_unit_fits(used + advance, width);
            // Both the preceding separator and an enclosing inline's
            // opening edge must fit before the atomic arrives.
            double before = used - (c->prefix.at[cut] - c->prefix.at[last - 1]);
            double open = prepared_core_edge_width_at(c, last - 1).first;
            if (!stop && has_any && layout_unit_fits(before + fmax(open, 0.), width)) {
                return (struct candidate_action_option){true, CANDIDATE_ACTION_SKIP};
            }
        }
    }
    if (!fits_line && has_any && !wrap_newline) {
        return (struct candidate_action_option){true, CANDIDATE_ACTION_STOP};
    }
    // An overflowing first character keeps its trailing spaces. An
    // emergency break before them could leave a line of edges alone.
    if (!fits_line
        && ((b.kind == BREAK_KIND_EMERGENCY
             && (prepared_core_hangs_at(c, end)
                 || (prepared_core_collapsible_space(c, end)
                     && items_flow_same_text_item(&c->flow, end - 1, end))))
            || (p.filter == BREAK_FILTER_LAYOUT
                && prepared_core_keeps_separator_group(c, end, p.settings)))) {
        return (struct candidate_action_option){true, CANDIDATE_ACTION_SKIP};
    }
    if (wrap_newline) {
        return (struct candidate_action_option){true, CANDIDATE_ACTION_WRAP_NEWLINE};
    }
    if (stop) {
        return (struct candidate_action_option){true, CANDIDATE_ACTION_END};
    }
    return (struct candidate_action_option){true, CANDIDATE_ACTION_PUSH};
}

// lines.rs:830-848
struct lines_measure lines_measure_new(struct prepared_ref p, size_t start, double origin) {
    const struct prepared_core *c = p.core;
    size_t first = prepared_core_trim_start_at(c, start);
    struct f64_list edges = prepared_core_edge_prefix(c);
    struct itemize_edge_list inline_edges = c->itemization.edges;
    struct lines_measure out = {
        .start = first,
        .settled = first,
        .origin = origin,
    };
    if (p.filter == BREAK_FILTER_LAYOUT && c->has_negative_edges) {
        // The first edge that starts after this byte, found by bisection.
        size_t byte = items_flow_byte(&c->flow, first);
        size_t lo = 0;
        size_t hi = inline_edges.count;
        while (lo < hi) {
            size_t mid = lo + (hi - lo) / 2;
            if (inline_edges.at[mid].byte <= byte) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        out.next_edge = lo;
    } else {
        out.next_edge = inline_edges.count;
    }
    struct size_tab_stop_pair_list tabs = prepared_core_tabs(c);
    size_t lo = 0;
    size_t hi = tabs.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (tabs.at[mid].first < first) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    out.next_tab = lo;
    out.x = origin + (first < edges.count ? edges.at[first] - edges.at[start] : 0.);
    return out;
}

// lines.rs:849-886
static struct f64_option lines_measure_hanging_run(struct lines_measure *self, struct prepared_ref p,
                                                   size_t first, size_t end, double width,
                                                   struct job_budget *budget) {
    const struct prepared_core *c = p.core;
    if (!self->hanging.some) {
        self->x += c->prefix.at[first] - c->prefix.at[self->settled];
        self->settled = first;
        self->hanging = (struct hanging_option){true, {.before = self->x - self->origin}};
    }
    struct hanging *hang = &self->hanging.value;
    struct size_tab_stop_pair_list tabs = prepared_core_tabs(c);
    while (self->settled < end) {
        if (!job_budget_charge(budget, 1)) {
            return (struct f64_option){};
        }
        size_t i = self->settled;
        struct items_cell cell = c->flow.cells.at[i];
        double before = self->x - self->origin;
        self->x += c->prefix.at[i + 1] - c->prefix.at[i];
        uint32_t ch = items_cell_ch(cell);
        if (ch == ' ' || ch == '\t') {
            struct f64_f64_pair edge = prepared_core_edge_width_at(c, i);
            double open = edge.first;
            double close = edge.second;
            if (items_cell_is_tab(cell)) {
                self->x += tab_stop_advance(tabs.at[self->next_tab].second, self->x - close);
                self->next_tab += 1;
            }
            hang->resumed |=
                i > first
                && items_flow_resumes_outer_text(&c->flow, items_cell_byte(cell), items_cell_byte(cell));
            hang->opening_overflows |=
                layout_unit_fits(before, width) && !layout_unit_fits(before + open, width);
            hang->through = self->x - self->origin - close;
        }
        self->settled += 1;
    }
    return (struct f64_option){true, hang->before};
}

// lines.rs:888-904
static bool lines_measure_advance_tabs(struct lines_measure *self, struct prepared_ref p, size_t end,
                                       struct job_budget *budget) {
    struct size_tab_stop_pair_list tabs = prepared_core_tabs(p.core);
    while (self->next_tab < tabs.count) {
        struct size_tab_stop_pair tab = tabs.at[self->next_tab];
        size_t i = tab.first;
        if (i >= end) {
            break;
        }
        if (!job_budget_charge(budget, 1)) {
            return false;
        }
        struct f64_f64_pair ew = prepared_core_edge_width_at(p.core, i);
        self->x += p.core->prefix.at[i] - p.core->prefix.at[self->settled] + ew.first;
        self->x += tab_stop_advance(tab.second, self->x) + ew.second;
        self->settled = i + 1;
        self->next_tab += 1;
    }
    return true;
}

// lines.rs:907-975
struct f64_option lines_measure_through(struct lines_measure *self, struct prepared_ref p, size_t end,
                                        bool soft, struct f64_option line_width, struct job_budget *budget) {
    const struct prepared_core *c = p.core;
    const struct items_cell *cells = c->flow.cells.at;
    size_t fit_end = prepared_core_trim_end_at(c, end);
    if (fit_end < self->start) {
        fit_end = self->start;
    }
    if (fit_end > end) {
        fit_end = end;
    }
    if (p.filter == BREAK_FILTER_LAYOUT && fit_end + 1 < end
        && (prepared_core_hangs_at(c, end - 1) || prepared_ref_preserved_newline(p, end))) {
        fit_end = prepared_ref_measured_end(p, fit_end, end);
    }
    if (c->plain_measure) {
        return (struct f64_option){true, (self->origin + (c->prefix.at[fit_end] - c->prefix.at[self->start]))
                                             - self->origin};
    }
    // A following collapsible space starts a new run. Until the
    // hanging run fits, that new inline belongs on the next line.
    if (soft && p.filter == BREAK_FILTER_LAYOUT && fit_end < end && prepared_core_hangs_at(c, fit_end)
        && prepared_core_collapsible_space(c, end - 1)) {
        fit_end = end - 1;
    }
    // Fit the separator before a preserved newline, even if paint trims it.
    if ((!soft && !prepared_ref_preserved_newline(p, end))
        || (end + 1 == c->flow.cells.count && items_cell_is_place(cells[end]))) {
        fit_end = prepared_core_before_ending_places(c, self->start, fit_end);
    }
    if (!lines_measure_advance_tabs(self, p, fit_end, budget)) {
        return (struct f64_option){};
    }
    // A float-band probe needs only the width before the hanging spaces.
    if (line_width.some) {
        double width = line_width.value;
        if (end > 0 && items_cell_is_forced_break(cells[end - 1])
            && prepared_ref_hanging_end(p, fit_end, end - 1)) {
            return lines_measure_hanging_run(self, p, fit_end, end, width, budget);
        }
    }
    struct f64_list edge_prefix = prepared_core_edge_prefix(c);
    double edges = 0.;
    if (end < edge_prefix.count) {
        edges = edge_prefix.at[end] - edge_prefix.at[fit_end]
                - prepared_ref_overflow_edges(&p, fit_end, end, soft);
    }
    double used = self->x + (c->prefix.at[fit_end] - c->prefix.at[self->settled]) + edges - self->origin;
    // A negative closing margin only applies after the separator fits.
    if (c->flow.has_place && edge_prefix.count != 0 && fit_end > self->start + 1) {
        size_t i = fit_end - 1;
        struct items_cell prev = cells[i - 1];
        size_t cut = prepared_core_trim_end_at(c, i);
        bool hangs = prepared_core_hangs_at(c, cut)
                     && (prepared_ref_hanging_boundary(p, end)
                         || (items_cell_is_forced_break(cells[end - 1]) && cut == self->start));
        bool leading =
            prepared_core_empty_after_kept_space(c, cut) && !prepared_core_follows_word(c, cut - 1);
        if (items_cell_is_place(cells[i])
            && (items_cell_ch(prev) == ' ' || (items_cell_is_empty_inline(prev) && !(leading || hangs)))) {
            used = fmax(used, self->x + (c->prefix.at[i] - c->prefix.at[self->settled]) - self->origin
                                  - prepared_core_edge_width_at(c, i - 1).second);
        }
    }
    // The breaker's word offer includes the possible discretionary ending.
    // An earlier word can wrap on that offer even if the settled line
    // removes the space and leaves its soft hyphen invisible.
    const struct spaced_hyphen *h = prepared_core_spaced_hyphen(c, self->start, end);
    if (h) {
        used = fmax(used, self->x - self->origin + (c->prefix.at[h->cell] - c->prefix.at[self->settled])
                              + h->width);
    }
    return (struct f64_option){true, used};
}

// The pen position after the text up to byte `j` of the candidate measured by `m`.
static double lines_measure_pen(const struct lines_measure *m, const struct prepared_core *c, size_t j) {
    return m->x - m->origin + (c->prefix.at[j] - c->prefix.at[m->settled]);
}

// Whether some break space starts at `at`; the list is sorted by start.
static bool lines_break_space_starts_at(struct size_range_list items, size_t at) {
    size_t lo = 0;
    size_t hi = items.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (items.at[mid].start == at) {
            return true;
        }
        if (items.at[mid].start < at) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return false;
}

// lines.rs:1012-1112
struct break_point_size_pair_option_option lines_scan_fit_edges(struct lines_scan *self,
                                                                struct prepared_ref p, struct break_point b,
                                                                size_t end, bool soft,
                                                                struct job_budget *budget) {
    const struct prepared_core *c = p.core;
    struct lines_measure *m = &self->measure;
    double width = self->width;
    bool rewind = self->seen.at[0];
    // Text must fit before a negative edge pulls the pen back.
    // A space trimmed at this break counts again at the next one.
    while (m->next_edge < c->itemization.edges.count) {
        const struct itemize_edge *edge = &c->itemization.edges.at[m->next_edge];
        if (edge->byte > break_point_byte(b)
            || (soft && edge->byte == break_point_byte(b) && prepared_core_trim_end_at(c, end) < end)) {
            break;
        }
        // A later tab or hanging run would replace the pen position
        // that determines whether the word fits at this edge.
        size_t at = items_flow_index(&c->flow, edge->byte);
        size_t visible = at;
        size_t end_trim = prepared_core_trim_end_at(c, end);
        if (end_trim < visible) {
            visible = end_trim;
        }
        if (!lines_measure_advance_tabs(m, p, visible, budget) || !job_budget_charge(budget, 1)) {
            return (struct break_point_size_pair_option_option){};
        }
        m->next_edge += 1;
        if (edge->width < 0.) {
            size_t trimmed = prepared_core_trim_end_at(c, at);
            // Hanging spaces can cross into this inline. Count the
            // preceding spaces before testing its own opening edge.
            if (!edge->start && prepared_core_hangs_at(c, at - 1)) {
                struct size_range_option owner = prepared_core_box_cells(c, at - 1);
                if (owner.some && trimmed < owner.value.start) {
                    trimmed = owner.value.start;
                }
            }
            struct f64_f64_pair ew = prepared_core_edge_width_at(c, trimmed);
            double open = ew.first;
            double close = ew.second;
            double opening = lines_measure_pen(m, c, trimmed) + open;
            if (!edge->start && rewind && visible == at && at == trimmed + 1 && trimmed > m->settled
                && prepared_ref_trims_between_edges(p, trimmed, lines_measure_pen(m, c, trimmed), width)) {
                m->x = m->origin + opening + close;
                m->settled = at;
                continue;
            }
            // A space whose opening already overflows is tried
            // with both edges. Otherwise it must fit before closing.
            size_t i = (edge->start || !layout_unit_fits(opening, width)) ? trimmed : visible;
            const struct items_cell *cells = c->flow.cells.at;
            if (i > m->settled && items_cell_is_text(cells[i - 1]) && items_cell_is_text(cells[at - 1])) {
                // A closing edge can cancel the next opening
                // edge at this boundary after the word fits.
                size_t last = i - 1;
                struct size_range_list items = prepared_core_break_space_items(c);
                bool separate = last > m->settled && prepared_core_kept_space(c, last)
                                && lines_break_space_starts_at(items, last)
                                && !prepared_ref_emergency_at(p, last);
                double before =
                    separate ? lines_measure_pen(m, c, last) + prepared_core_edge_width_at(c, last).first
                             : lines_measure_pen(m, c, i) - prepared_core_edge_width_at(c, last).second;
                if (!layout_unit_fits(before, width)) {
                    if (rewind) {
                        return (struct break_point_size_pair_option_option){true, {}};
                    }
                    m->word_overflow = true;
                }
            }
        }
    }
    // A fitting first word can leave an opening margin on the next
    // line. Include the opening edges of any trimmed leading spaces.
    size_t lead = self->leading;
    if (lead < m->start) {
        lead = m->start;
    }
    if (!rewind && !m->word_overflow && b.kind == BREAK_KIND_SOFT && end > lead + 1
        && end < c->flow.cells.count) {
        size_t space = end - 1;
        double open = prepared_core_edge_width_at(c, space).first;
        double before = lines_measure_pen(m, c, space);
        if (open > 0. && prepared_core_collapsible_space(c, space)
            && items_flow_same_text_item(&c->flow, space, end)
            && layout_unit_fits(before - prepared_core_edge_width_at(c, space - 1).second, width)
            && !layout_unit_fits(before + open, width)
            && !prepared_core_has_tab(c, (struct size_range){m->start, space})) {
            end = space;
            b = break_point_new(items_flow_byte(&c->flow, end), b.kind);
        }
    }
    return (struct break_point_size_pair_option_option){true, {true, {b, end}}};
}
