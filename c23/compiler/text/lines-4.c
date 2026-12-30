// text/engine/src/lines.rs
#include "text.h"

// Defined in lines-3.c; no header declares it.
struct break_point_size_pair_option_option lines_scan_fit_edges(struct lines_scan *self,
                                                                struct prepared_ref p, struct break_point b,
                                                                size_t end, bool soft,
                                                                struct job_budget *budget);

// Painting retains the choices for refitting. A glyphless walk needs only the last choice and whether an
// earlier one exists.
// lines.rs:1116-1192
bool lines_scan_collect(struct lines_scan *self, struct prepared_ref p, struct job_budget *budget,
                        void (*record)(void *context, size_t, size_t, struct break_point, double),
                        void *context) {
    for (;;) {
        if (!self->measuring.some && !job_budget_charge(budget, 1))
            return false;
        size_t i = self->next;
        struct break_point_option line_break =
            prepared_ref_line_break(p, p.core->breaks.at[i], self->measure.start, self->width);
        if (!line_break.some) {
            self->next++;
            continue;
        }
        struct break_point b = line_break.value;
        size_t end = items_flow_index(&p.core->flow, b.byte);
        bool soft = b.kind == BREAK_KIND_SOFT || b.kind == BREAK_KIND_EMERGENCY;
        if (!self->measuring.some) {
            if ((end <= self->leading && soft)
                || !prepared_core_allowed_with(p.core, b, p.settings.joining)) {
                self->next++;
                continue;
            }
            self->measuring = (struct size_option){true, end};
        }
        if (p.filter == BREAK_FILTER_LAYOUT && p.core->itemization.edges.count > 0) {
            struct break_point_size_pair_option_option fit =
                lines_scan_fit_edges(self, p, b, end, soft, budget);
            if (!fit.some)
                return false;
            if (!fit.value.some)
                return true;
            b = fit.value.value.first;
            end = fit.value.value.second;
        }
        struct f64_option used_opt = lines_measure_through(&self->measure, p, end, soft,
                                                           (struct f64_option){true, self->width}, budget);
        if (!used_opt.some)
            return false;
        double used = used_opt.value;
        bool fits_line = layout_unit_fits(used, self->width);
        if (fits_line && soft && !p.core->plain_measure) {
            double width = self->width + FIT_ALLOWANCE;
            bool rewind = self->seen.at[0];
            fits_line = !prepared_ref_inline_edge_overflows(p, rewind, end, used, width);
        }
        // A plain soft break has no inline edges or out-of-flow positions that could override the prefix fit.
        enum candidate_action action;
        if (b.kind == BREAK_KIND_SOFT && p.core->plain_measure && fits_line) {
            action = CANDIDATE_ACTION_PUSH;
        } else {
            struct candidate_action_option classified =
                lines_classify_candidate(self, p, b, end, used, fits_line, budget);
            if (!classified.some)
                return false;
            action = classified.value;
        }
        self->measuring = (struct size_option){};
        self->next++;
        if (action == CANDIDATE_ACTION_STOP)
            return true;
        if (action == CANDIDATE_ACTION_SKIP)
            continue;
        if (action == CANDIDATE_ACTION_WRAP_NEWLINE)
            b = break_point_new(items_flow_byte(&p.core->flow, end - 1), BREAK_KIND_SOFT);
        size_t kind = b.kind == BREAK_KIND_EMERGENCY;
        // Only emergency breaks before the first regular choice can become a fallback when final shaping
        // overflows.
        if (kind == 0 || !self->seen.at[0]) {
            self->seen.at[kind] = true;
            record(context, kind, i, b, used);
        }
        if (action != CANDIDATE_ACTION_PUSH)
            return true;
    }
}

// lines.rs:1194-1200
struct line_job line_job_synchronous(void) {
    return (struct line_job){.synchronous = true};
}

// lines.rs:1202-1210
void line_job_reset_for_walk(struct line_job *self, size_t start) {
    self->start = start;
    self->block = LAYOUT_UNIT_ZERO;
    self->continuation = start > 0;
    self->filtering_band = false;
    self->scan = (struct lines_scan_option){};
    self->render = (struct lines_render_option){};
    self->probe_height = LAYOUT_UNIT_ZERO;
}

// lines.rs:1212-1220
struct lines_line_option_option line_job_next(
    struct line_job *self, const struct prepared_prepared *p, struct shaper *shaper,
    struct layout_unit_layout_unit_pair_list (*bands)(void *context, struct layout_unit, struct layout_unit),
    void *context, struct job_budget *budget) {
    return line_job_next_ref(self, prepared_prepared_as_ref(p), shaper, bands, context, budget);
}

// lines.rs:1221-1243
struct lines_line_option_option line_job_next_ref(
    struct line_job *self, struct prepared_ref p, struct shaper *shaper,
    struct layout_unit_layout_unit_pair_list (*bands)(void *context, struct layout_unit, struct layout_unit),
    void *context, struct job_budget *budget) {
    for (;;) {
        struct lines_line_option_option candidate =
            line_job_candidate(self, p, shaper, bands, context, budget);
        if (!candidate.some || !candidate.value.some)
            return candidate;
        struct lines_line line = candidate.value.value;
        if (bands && layout_unit_compare(line.height, self->probe_height) > 0) {
            self->probe_height = line.height;
            continue;
        }
        self->probe_height = LAYOUT_UNIT_ZERO;
        self->start = items_flow_index(&p.core->flow, line.bytes.end);
        self->block = layout_unit_add_add(self->block, line.height);
        self->continuation = true;
        return (struct lines_line_option_option){true, {true, line}};
    }
}

// The inline origin of the tab stops of a line in a band from `left` to `right`. Tab stops count from the
// paragraph's inline start, which differs from the physical origin when a float excludes one side of a
// right-to-left line.
static double line_job_tab_origin(struct prepared_ref p, size_t start, double indent, struct layout_unit left,
                                  struct layout_unit right) {
    bool from_end = prepared_core_tabs(p.core).count != 0 && prepared_core_base_at(p.core, start) == 1
                    && query_settings_applies(p.settings, PLACE_RULE_TAB_RANGE);
    struct layout_unit inset = from_end ? layout_unit_sub_sub(p.settings.width, right) : left;
    return layout_unit_to_f64(inset) + indent;
}

// Whether a band takes the line that starts at `start` and ends at `end`. A band at least as wide as the
// paragraph always does.
static bool line_job_band_fits(struct prepared_ref p, size_t start, size_t end, double indent,
                               struct layout_unit left, struct layout_unit right) {
    double width = layout_unit_to_f64(right) - layout_unit_to_f64(left);
    if (width >= layout_unit_to_f64(p.settings.width))
        return true;
    struct lines_measure measure =
        lines_measure_new(p, start, line_job_tab_origin(p, start, indent, left, right));
    struct job_budget budget = job_budget_new(UINT32_MAX);
    struct f64_option used = lines_measure_through(&measure, p, end, false, (struct f64_option){}, &budget);
    return layout_unit_fits(used.value + indent, width);
}

// Records a candidate break found by `lines_scan_collect`.
static void line_job_choice(void *context, size_t kind, size_t i, struct break_point b,
                            [[maybe_unused]] double used) {
    struct line_job *job = context;
    PUSH(&job->choices.at[kind], b);
    job->break_cursor = i + 1;
}

// The index of the choice that the next paint tries.
static size_t line_job_attempt_index(const struct lines_render *render,
                                     const struct break_point_list *choices) {
    switch (render->attempt.kind) {
    case ATTEMPT_LAST:
        return (size_t)choices->count - 1;
    case ATTEMPT_PROBE:
        return render->attempt.probe.start + (render->attempt.probe.end - render->attempt.probe.start) / 2;
    default:
        return render->attempt.best;
    }
}

// lines.rs:1244-1390
struct lines_line_option_option line_job_candidate(
    struct line_job *self, struct prepared_ref p, struct shaper *shaper,
    struct layout_unit_layout_unit_pair_list (*bands)(void *context, struct layout_unit, struct layout_unit),
    void *context, struct job_budget *budget) {
    if (self->start == p.core->flow.cells.count)
        return (struct lines_line_option_option){true};
    if (self->render.some)
        return line_job_render(self, p, shaper, budget);
    while (!self->scan.some) {
        if (!job_budget_charge(budget, 1))
            return (struct lines_line_option_option){};
        bool filtering = TAKE(&self->filtering_band);
        size_t next =
            filtering ? self->break_cursor : prepared_ref_first_break(p, self->start, self->break_cursor);
        double indent = lines_line_indent(p.settings.indent, !self->continuation);
        struct layout_unit_layout_unit_pair segment = {LAYOUT_UNIT_ZERO, p.settings.width};
        if (bands) {
            // A float band needs the first accepted break before it can choose a width. Resume past each
            // rejected opportunity.
            struct break_point_option first =
                prepared_core_filter_break(p.core, p.core->breaks.at[next], p.filter);
            if (!first.some) {
                self->break_cursor = next + 1;
                self->filtering_band = true;
                continue;
            }
            struct layout_unit h =
                lines_unit(lines_height(p.core->strut, &p.core->styles->at[0]), ROUNDING_CEIL);
            h = MAX_OF(layout_unit_compare, h, layout_unit_from_raw(1));
            h = MAX_OF(layout_unit_compare, h, self->probe_height);
            self->probe_height = h;
            struct layout_unit_layout_unit_pair_list available =
                bands(context, self->block, layout_unit_add_add(self->block, h));
            size_t end = items_flow_index(&p.core->flow, first.value.byte);
            struct layout_unit_layout_unit_pair *fit = nullptr;
            EACH (pair, available) {
                if (line_job_band_fits(p, self->start, end, indent, pair->first, pair->second)) {
                    fit = pair;
                    break;
                }
            }
            if (fit) {
                segment = *fit;
            } else {
                // Empty inline positions can stand beside the exclusion even when the first word must move
                // below it.
                size_t prefix = 0;
                while (self->start + prefix < end
                       && items_cell_is_empty_inline(p.core->flow.cells.at[self->start + prefix]))
                    prefix++;
                size_t boundary = self->start + prefix;
                bool closed = false;
                if (prefix > 0) {
                    struct size_option owner = itemization_context(&p.core->itemization, boundary - 1);
                    while (owner.some) {
                        const struct itemize_inline_box *box = &p.core->itemization.boxes.at[owner.value];
                        if (box->cells.end > boundary)
                            break;
                        owner = box->parent;
                    }
                    closed = !owner.some;
                }
                if (closed && available.count > 0) {
                    struct layout_unit left = available.at[0].first;
                    struct layout_unit right = available.at[0].second;
                    double width = fmax(layout_unit_to_f64(layout_unit_sub_sub(right, left)), 0.) - indent;
                    double origin = layout_unit_to_f64(left) + indent;
                    struct break_point choice = first.value;
                    if (whitespace_wraps(
                            p.core->styles->at[items_flow_style(&p.core->flow, self->start)].white_space)
                        && self->start + prefix < end)
                        choice = break_point_new(items_flow_byte(&p.core->flow, self->start + prefix),
                                                 BREAK_KIND_SOFT);
                    PUSH(&self->choices.at[0], choice);
                    self->render = (struct lines_render_option){
                        true,
                        {
                            .tab_offset = line_job_tab_origin(p, self->start, indent, left, right) - origin,
                            .origin = origin,
                            .width = width,
                        }};
                    return line_job_render(self, p, shaper, budget);
                }
                self->block = layout_unit_add_add(self->block, h);
                self->break_cursor = next;
                self->filtering_band = true;
                continue;
            }
        }
        self->scan = (struct lines_scan_option){
            true,
            {
                .measure = lines_measure_new(
                    p, self->start,
                    line_job_tab_origin(p, self->start, indent, segment.first, segment.second)),
                .origin = layout_unit_to_f64(segment.first) + indent,
                .width = layout_unit_to_f64(segment.second) - layout_unit_to_f64(segment.first) - indent,
                .next = next,
                .leading = prepared_core_leading(p.core, self->start),
            }};
    }
    struct lines_scan *scan = &self->scan.value;
    if (!lines_scan_collect(scan, p, budget, line_job_choice, self))
        return (struct lines_line_option_option){};
    struct lines_scan done = TAKE(&self->scan).value;
    if (self->choices.at[0].count == 0)
        SWAP(&self->choices.at[0], &self->choices.at[1]);
    self->render = (struct lines_render_option){true,
                                                {
                                                    .tab_offset = done.measure.origin - done.origin,
                                                    .origin = done.origin,
                                                    .width = done.width,
                                                }};
    return line_job_render(self, p, shaper, budget);
}

// lines.rs:1392-1455
struct lines_line_option_option line_job_render(struct line_job *self, struct prepared_ref p,
                                                struct shaper *shaper, struct job_budget *budget) {
    struct lines_render *render = &self->render.value;
    struct break_point_list *choices = &self->choices.at[0];
    struct break_point_list *earlier = &self->choices.at[1];
    struct lines_line line = {};
    for (;;) {
        if (render->attempt.kind == ATTEMPT_BEST && render->best_line.some) {
            line = TAKE(&render->best_line).value;
            break;
        }
        size_t index = line_job_attempt_index(render, choices);
        if (!render->paint.some) {
            struct paint_job paint = paint_job_with_scratch(
                paint_job_new(p, self->start, choices->at[index], self->block, render->origin, render->width),
                TAKE(&self->paint_scratch));
            paint.tab_offset = render->tab_offset;
            paint.synchronous = self->synchronous;
            render->paint = (struct paint_job_option){true, paint};
        }
        struct lines_line_f64_pair_option result = paint_job_poll(&render->paint.value, p, shaper, budget);
        if (!result.some)
            return (struct lines_line_option_option){};
        struct lines_line got = result.value.first;
        double used = result.value.second;
        self->paint_scratch = paint_job_take_scratch(&render->paint.value);
        render->paint = (struct paint_job_option){};
        bool fits = layout_unit_fits(used, render->width);
        enum attempt_kind kind = render->attempt.kind;
        if (kind == ATTEMPT_LAST && !fits && choices->count > 1) {
            render->attempt = attempt_refit(0, index);
        } else if (kind == ATTEMPT_PROBE) {
            struct size_range range = render->attempt.probe;
            if (fits) {
                render->best_line = (struct lines_line_option){true, got};
                render->attempt = attempt_refit(index, range.end);
            } else {
                render->attempt = attempt_refit(range.start, index);
            }
        } else if (!fits && earlier->count > 0) {
            SWAP(choices, earlier);
            earlier->count = 0;
            render->best_line = (struct lines_line_option){};
            render->attempt = attempt_refit(0, choices->count);
        } else {
            line = got;
            break;
        }
    }
    self->render = (struct lines_render_option){};
    self->choices.at[0].count = 0;
    self->choices.at[1].count = 0;
    return (struct lines_line_option_option){true, {true, line}};
}

// The high bound excludes an ending that already overflowed during shaping.
// lines.rs:1468-1474
struct attempt attempt_refit(size_t low, size_t high) {
    if (low + 1 < high)
        return (struct attempt){.kind = ATTEMPT_PROBE, .probe = {low, high}};
    return (struct attempt){.kind = ATTEMPT_BEST, .best = low};
}
