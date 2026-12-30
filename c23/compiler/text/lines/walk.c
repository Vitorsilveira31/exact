// text/engine/src/lines/walk.rs
#include "../text.h"

static struct line_range walk_line_to_range(const struct items_flow *flow, const struct lines_line *line);
struct walk_outcome_line_range prepared_core_resolve_line_after_scan(
    const struct prepared_core *self, struct prepared_ref p, struct line_cursor *cursor,
    const struct scan_summary *summary, struct shaper *shaper, struct line_job_option *fallback_job);

// The last break candidate a scan has recorded: its index, used width and break.
struct walk_last_candidate {
    bool some;
    size_t idx;
    double used;
    struct break_point point;
};

// A scan and the state that its record callback writes.
struct walk_scan_run {
    struct prepared_ref p;
    struct lines_scan scan;
    struct walk_last_candidate last;
    bool has_earlier;
};

static void walk_record_candidate(void *context, [[maybe_unused]] size_t first, size_t i,
                                  struct break_point b, double used) {
    struct walk_scan_run *run = context;
    run->has_earlier = run->last.some;
    run->last = (struct walk_last_candidate){true, i, used, b};
}

static bool walk_scan_step(void *context, struct job_budget *budget) {
    struct walk_scan_run *run = context;
    return lines_scan_collect(&run->scan, run->p, budget, walk_record_candidate, run);
}

// walk.rs:32-51
struct line_range line_range_measured(const struct items_flow *flow, struct size_range cells,
                                      struct break_point point, struct layout_unit used,
                                      struct layout_unit height, struct layout_unit baseline) {
    size_t start = cells.start, end = cells.end;
    return (struct line_range){
        .cells = {start, end},
        .bytes = {items_flow_byte(flow, start), break_point_byte(point)},
        .source = {items_flow_source_start(flow, start), items_flow_source_end(flow, end - 1)},
        .used = used,
        .height = height,
        .baseline = baseline,
        .forced = point.kind == BREAK_KIND_FORCED,
        .next = {.cell = end},
    };
}

// walk.rs:99-134
struct scan_summary walk_scan_summary_from(struct prepared_ref p, size_t start, size_t break_hint) {
    double indent = lines_line_indent(p.settings.indent, start == 0);
    double width = layout_unit_to_f64(p.settings.width) - indent;
    struct lines_scan scan = {};
    scan.measure = lines_measure_new(p, start, indent);
    scan.origin = indent;
    scan.width = width;
    scan.next = prepared_ref_first_break(p, start, break_hint);
    scan.leading = prepared_core_leading(p.core, start);
    struct walk_scan_run run = {.p = p, .scan = scan};
    work_finish_steps_unit(walk_scan_step, &run);
    if (!run.last.some)
        UNREACHABLE("at least one break candidate");
    struct walk_last_candidate last = run.last;
    return (struct scan_summary){
        .indent = indent,
        .width = width,
        .last_idx = last.idx,
        .end = items_flow_index(&p.core->flow, break_point_byte(last.point)),
        .point = last.point,
        .last_used = last.used,
        .has_earlier = run.has_earlier,
    };
}

// walk.rs:136-149
static struct line_range walk_line_to_range(const struct items_flow *flow, const struct lines_line *line) {
    size_t start = items_flow_index(flow, line->bytes.start);
    size_t end = items_flow_index(flow, line->bytes.end);
    return (struct line_range){
        .cells = {start, end},
        .bytes = {line->bytes.start, line->bytes.end},
        .source = {line->source.start, line->source.end},
        .used = line->used,
        .height = line->height,
        .baseline = line->baseline,
        .forced = line->forced,
        .next = {.cell = end},
    };
}

// Whether the bytes `first_byte` to `last_byte` of a fast line may start and end where they do. Advances `rc`
// past the runs that end before the line.
static bool walk_line_edge_safe(const struct prepared_core *self, struct break_point b,
                                bool prev_was_emergency, size_t first_byte, size_t last_byte, size_t *rc) {
    if (self->soft_breaks_prefix_exact && !prev_was_emergency && b.kind != BREAK_KIND_EMERGENCY)
        return true;
    size_t count = self->runs.values.count;
    while (*rc < count && self->runs.values.at[*rc].run.bytes.end <= first_byte)
        *rc += 1;
    size_t er = *rc;
    while (er < count && self->runs.values.at[er].run.bytes.end < last_byte)
        er += 1;
    return *rc < count && lines_safe_line_edge(&self->runs.values.at[*rc], first_byte) && er < count
           && lines_safe_line_edge(&self->runs.values.at[er], last_byte);
}

// The line job that `resolve_line_after_scan` runs to its end, with the paragraph and shaper it reads.
struct walk_next_line {
    struct line_job *job;
    struct prepared_ref p;
    struct shaper *shaper;
};

static struct lines_line_option_option walk_next_line_step(void *context, struct job_budget *budget) {
    struct walk_next_line *next = context;
    return line_job_next_ref(next->job, next->p, next->shaper, nullptr, nullptr, budget);
}

// walk.rs:210-325
struct walk_outcome_text_block_metrics prepared_core_walk_bounded(
    const struct prepared_core *self, struct line_offer offer, struct shaper *shaper,
    struct line_job_option *fallback_job, struct size_layout_unit_pair_option stop_after,
    void (*on_line)(void *context, struct line_range), void *context) {
    struct line_cursor cursor = {};
    struct text_block_metrics metrics = {};
    bool all_exact = true;
    if (!self->flow.cells.count)
        return (struct walk_outcome_text_block_metrics){.kind = WALK_OUTCOME_TEXT_BLOCK_METRICS_EXACT,
                                                        .exact = metrics};
    struct prepared_ref p = prepared_core_query_ref(self, offer);
    struct layout_unit_layout_unit_pair_option uniform = {};
    if (!self->metrics.count || self->runs.values.count == 1) {
        struct size_list runs = {};
        if (self->metrics.count)
            PUSH(&runs, (size_t)0);
        uniform = (struct layout_unit_layout_unit_pair_option){true, prepared_core_plain_metrics(self, runs)};
    }
    bool can_use_prefix_exact =
        self->plain_prefix_header && offer.filter == BREAK_FILTER_LAYOUT
        && (!shaper || shaper_capabilities_equal(shaper->capabilities(shaper->self), self->shaper_caps));
    size_t break_cursor = 0;
    size_t run_cursor = 0;
    bool prev_was_emergency = false;
    while (cursor.cell < self->flow.cells.count) {
        size_t start = cursor.cell;
        struct scan_summary summary = walk_scan_summary_from(p, start, break_cursor);
        struct break_point b = summary.point;
        size_t end = summary.end;
        double indent = summary.indent, width = summary.width;
        break_cursor = summary.last_idx + 1;

        struct walk_outcome_line_range fast = {};
        bool has_fast = false;
        if (can_use_prefix_exact) {
            size_t first = prepared_core_trim_start_at(self, start);
            if (first > end)
                first = end;
            size_t fit_end = prepared_core_trim_end_at(self, end);
            if (fit_end < first)
                fit_end = first;
            double used = summary.last_used;
            double scaled = used * 64.0;
            double rounded = round(scaled);
            size_t first_byte = items_flow_byte(&self->flow, first);
            size_t last_byte = items_flow_byte(&self->flow, fit_end);
            bool ulp_safe =
                first < fit_end
                && ((first == 0 && indent == 0.0)
                    || (fabs(scaled - rounded) > 1e-7 && fabs(used - width) > 1e-7))
                && (layout_unit_fits(used, width) || !summary.has_earlier)
                && walk_line_edge_safe(self, b, prev_was_emergency, first_byte, last_byte, &run_cursor);
            if (ulp_safe) {
                struct layout_unit_layout_unit_pair height_baseline = {};
                if (uniform.some) {
                    height_baseline = uniform.value;
                } else {
                    while (run_cursor < self->runs.values.count
                           && self->runs.values.at[run_cursor].run.bytes.end <= first_byte)
                        run_cursor += 1;
                    struct size_list runs = {};
                    for (size_t r = run_cursor;
                         r < self->runs.values.count && self->runs.values.at[r].run.bytes.start < last_byte;
                         r++)
                        PUSH(&runs, r);
                    height_baseline = prepared_core_plain_metrics(self, runs);
                }
                struct line_range range = line_range_measured(&self->flow, (struct size_range){start, end}, b,
                                                              lines_line_width(used, width),
                                                              height_baseline.first, height_baseline.second);
                cursor = range.next;
                fast =
                    (struct walk_outcome_line_range){.kind = WALK_OUTCOME_LINE_RANGE_EXACT, .exact = range};
                has_fast = true;
            }
        }
        prev_was_emergency = !has_fast || b.kind == BREAK_KIND_EMERGENCY;
        struct walk_outcome_line_range outcome =
            has_fast
                ? fast
                : prepared_core_resolve_line_after_scan(self, p, &cursor, &summary, shaper, fallback_job);
        bool exact = outcome.kind == WALK_OUTCOME_LINE_RANGE_EXACT;
        all_exact = all_exact && exact;
        struct line_range range = exact ? outcome.exact : outcome.estimated;
        metrics.line_count += 1;
        metrics.height = layout_unit_add_add(metrics.height, range.height);
        metrics.max_line_width = MAX_OF(layout_unit_compare, metrics.max_line_width, range.used);
        on_line(context, range);
        if (stop_after.some
            && (metrics.line_count > stop_after.value.first
                || layout_unit_compare(metrics.max_line_width, stop_after.value.second) > 0))
            break;
    }
    if (all_exact)
        return (struct walk_outcome_text_block_metrics){.kind = WALK_OUTCOME_TEXT_BLOCK_METRICS_EXACT,
                                                        .exact = metrics};
    return (struct walk_outcome_text_block_metrics){.kind = WALK_OUTCOME_TEXT_BLOCK_METRICS_ESTIMATED,
                                                    .estimated = metrics};
}

// walk.rs:327-369
struct walk_outcome_line_range prepared_core_resolve_line_after_scan(
    const struct prepared_core *self, struct prepared_ref p, struct line_cursor *cursor,
    const struct scan_summary *summary, struct shaper *shaper, struct line_job_option *fallback_job) {
    size_t start = cursor->cell;
    struct break_point b = summary->point;
    size_t end = summary->end;
    double indent = summary->indent, width = summary->width;
    struct shaper_capabilities caps = shaper ? shaper->capabilities(shaper->self) : self->shaper_caps;
    struct line_range_f64_pair_option fast = fast_simple_ltr_line_range(p, start, b, indent, width, caps);
    if (fast.some) {
        double used = fast.value.second;
        if (layout_unit_fits(used, width) || !summary->has_earlier) {
            *cursor = fast.value.first.next;
            return (struct walk_outcome_line_range){.kind = WALK_OUTCOME_LINE_RANGE_EXACT,
                                                    .exact = fast.value.first};
        }
    }
    if (shaper) {
        if (!fallback_job->some) {
            fallback_job->some = true;
            fallback_job->value = line_job_synchronous();
        }
        struct walk_next_line next = {.job = &fallback_job->value, .p = p, .shaper = shaper};
        line_job_reset_for_walk(next.job, start);
        struct lines_line_option line = work_finish_steps_lines_line_option(walk_next_line_step, &next);
        if (!line.some)
            UNREACHABLE("non-empty line");
        struct line_range range = walk_line_to_range(&self->flow, &line.value);
        *cursor = range.next;
        return (struct walk_outcome_line_range){.kind = WALK_OUTCOME_LINE_RANGE_EXACT, .exact = range};
    }
    struct layout_unit_layout_unit_pair height_baseline =
        prepared_core_plain_metrics(self, (struct size_list){});
    struct line_range range = line_range_measured(&self->flow, (struct size_range){start, end}, b,
                                                  lines_line_width(summary->last_used, width),
                                                  height_baseline.first, height_baseline.second);
    *cursor = range.next;
    return (struct walk_outcome_line_range){.kind = WALK_OUTCOME_LINE_RANGE_ESTIMATED, .estimated = range};
}

// The state that the probes of `prepared_core_tight_width_exact` share.
struct walk_tight_search {
    const struct prepared_core *self;
    struct shaper *shaper;
    struct line_job_option *fallback_job;
    bool can_early_stop;
    bool overflow;
    struct text_block_metrics base;
};

static void walk_ignore_line([[maybe_unused]] void *context, [[maybe_unused]] struct line_range range) {}

// Walks the paragraph at width `w`; false when that walk cannot be exact without a shaper.
static bool walk_tight_probe(struct walk_tight_search *s, struct layout_unit w,
                             struct size_layout_unit_pair_option stop, struct text_block_metrics *out,
                             struct tight_width_needs_shaper *error) {
    struct walk_outcome_text_block_metrics walked = prepared_core_walk_bounded(
        s->self, line_offer_width(w), s->shaper, s->fallback_job, stop, walk_ignore_line, nullptr);
    if (walked.kind == WALK_OUTCOME_TEXT_BLOCK_METRICS_EXACT) {
        *out = walked.exact;
        return true;
    }
    *error = (struct tight_width_needs_shaper){};
    return false;
}

// Whether the paragraph at width `w` keeps the line count and no line passes the limit.
static bool walk_tight_accepts(struct walk_tight_search *s, struct layout_unit w, bool *ok,
                               struct tight_width_needs_shaper *error) {
    struct layout_unit limit = s->overflow ? s->base.max_line_width : w;
    struct size_layout_unit_pair_option stop = {};
    if (s->can_early_stop)
        stop = (struct size_layout_unit_pair_option){true, {s->base.line_count, limit}};
    struct text_block_metrics m = {};
    if (!walk_tight_probe(s, w, stop, &m, error))
        return false;
    *ok = m.line_count <= s->base.line_count && layout_unit_compare(m.max_line_width, limit) <= 0;
    return true;
}

// `i32::saturating_sub` on the raw units of a layout unit.
static int32_t walk_i32_saturating_sub(int32_t a, int32_t b) {
    int64_t d = (int64_t)a - b;
    if (d < INT32_MIN)
        return INT32_MIN;
    if (d > INT32_MAX)
        return INT32_MAX;
    return (int32_t)d;
}

// walk.rs:387-444
bool prepared_core_tight_width_exact(const struct prepared_core *self, struct layout_unit max_width,
                                     struct layout_unit precision, struct shaper *shaper,
                                     struct layout_unit *out, struct tight_width_needs_shaper *error) {
    if (!self->flow.cells.count) {
        *out = LAYOUT_UNIT_ZERO;
        return true;
    }
    precision = MAX_OF(layout_unit_compare, precision, layout_unit_from_raw(1));
    max_width = MAX_OF(layout_unit_compare, max_width, LAYOUT_UNIT_ZERO);
    struct line_job_option fallback_job = {};
    struct walk_tight_search s = {
        .self = self,
        .shaper = shaper,
        .fallback_job = &fallback_job,
        .can_early_stop = shaper != nullptr || self->all_breaks_prefix_exact,
    };
    if (!walk_tight_probe(&s, max_width, (struct size_layout_unit_pair_option){}, &s.base, error))
        return false;
    bool single = s.base.line_count <= 1;
    s.overflow = layout_unit_compare(s.base.max_line_width, max_width) > 0;
    if (single && s.overflow) {
        *out = max_width;
        return true;
    }
    struct layout_unit hi = max_width;
    bool ok = false;
    if (layout_unit_compare(s.base.max_line_width, hi) < 0) {
        if (!walk_tight_accepts(&s, s.base.max_line_width, &ok, error))
            return false;
        if (ok)
            hi = s.base.max_line_width;
    }
    // FIT_ALLOWANCE can keep a single line intact just below its width.
    // Try a whole pixel less before widening the search to zero.
    struct layout_unit lo = LAYOUT_UNIT_ZERO;
    if (single)
        lo =
            layout_unit_from_raw(walk_i32_saturating_sub(layout_unit_raw(hi), LAYOUT_UNIT_LAYOUT_UNIT_SCALE));
    if (!walk_tight_accepts(&s, lo, &ok, error))
        return false;
    if (ok) {
        if (layout_unit_equal(lo, LAYOUT_UNIT_ZERO)) {
            *out = LAYOUT_UNIT_ZERO;
            return true;
        }
        if (!walk_tight_accepts(&s, LAYOUT_UNIT_ZERO, &ok, error))
            return false;
        if (ok) {
            *out = LAYOUT_UNIT_ZERO;
            return true;
        }
        lo = LAYOUT_UNIT_ZERO;
    }
    while (layout_unit_raw(hi) - layout_unit_raw(lo) > layout_unit_raw(precision)) {
        struct layout_unit mid =
            layout_unit_from_raw(layout_unit_raw(lo) + (layout_unit_raw(hi) - layout_unit_raw(lo)) / 2);
        if (!walk_tight_accepts(&s, mid, &ok, error))
            return false;
        if (ok)
            hi = mid;
        else
            lo = mid;
    }
    *out = hi;
    return true;
}
