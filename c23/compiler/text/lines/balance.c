// text/engine/src/lines/balance.rs
#include "../text.h"

// The lines of `greedy` end at increasing bytes, so a search finds whether one ends at `byte`.
static bool balance_greedy_ends_at(struct lines_line_list greedy, size_t byte) {
    EACH (line, greedy)
        if (line->bytes.end == byte)
            return true;
    return false;
}

// The index of the candidate that ends at `byte`. The candidates are sorted by byte, and one of them ends there.
static size_t balance_candidate_at(struct break_point_list candidates, size_t byte) {
    size_t low = 0, high = candidates.count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        if (break_point_byte(candidates.at[mid]) < byte)
            low = mid + 1;
        else
            high = mid;
    }
    if (low == candidates.count || break_point_byte(candidates.at[low]) != byte)
        panic(format("called `Result::unwrap()` on an `Err` value: {}", low));
    return low;
}

// The chosen candidates: one for each greedy line, increasing, and the last one is the end of the text.
static bool balance_selection_valid(struct size_list chosen, uint32_t greedy, uint32_t candidates) {
    const size_t *first = FIRST(chosen), *last = LAST(chosen);
    if (chosen.count != greedy || !last || *last != candidates || (first && *first == 0))
        return false;
    for (uint32_t i = 1; i < chosen.count; i++)
        if (chosen.at[i - 1] >= chosen.at[i])
            return false;
    return true;
}

struct balance_cost {
    struct balanced_lines *self;
    const struct prepared_prepared *p;
    struct shaper *shaper;
    bool synchronous;
};

// The width of the line from candidate `i` to candidate `j`, or the infinite cost of a line that crosses a forced break.
static struct f64_option balance_line_cost(void *context, size_t i, size_t j, struct job_budget *budget) {
    struct balance_cost *c = context;
    struct balanced_lines *self = c->self;
    const struct prepared_prepared *p = c->p;
    if (self->forced.at[i] != self->forced.at[j - 1])
        return (struct f64_option){true, INFINITY};
    double indent = lines_line_indent(p->settings.indent, i == 0);
    size_t start = i > 0 ? items_flow_index(&p->core->flow, break_point_byte(self->candidates.at[i - 1])) : 0;
    struct break_point b = self->candidates.at[j - 1];
    struct paint_job_option *paint = &self->paint;
    if (!paint->some) {
        size_t cells = items_flow_index(&p->core->flow, break_point_byte(b)) - start;
        struct u32_size_pair_option units = fast_simple_budget(cells, c->synchronous, *budget);
        if (units.some) {
            struct size_range_f64_pair_option used =
                fast_simple_ltr_line_used(prepared_prepared_as_ref(p), start, b, indent,
                                          c->shaper->capabilities(c->shaper->self), units.value.second);
            if (used.some)
                return job_budget_charge(budget, units.value.first)
                           ? (struct f64_option){true, indent + used.value.second}
                           : (struct f64_option){};
        }
        struct paint_job job =
            paint_job_new(prepared_prepared_as_ref(p), start, b, LAYOUT_UNIT_ZERO, indent, 0.);
        job.synchronous = c->synchronous;
        *paint = (struct paint_job_option){true, job};
    }
    struct lines_line_f64_pair_option polled =
        paint_job_poll(&paint->value, prepared_prepared_as_ref(p), c->shaper, budget);
    if (!polled.some)
        return (struct f64_option){};
    *paint = (struct paint_job_option){};
    return (struct f64_option){true, indent + polled.value.second};
}

// balance.rs:41-202
struct lines_line_option_option balanced_lines_next(struct balanced_lines *self,
                                                    const struct prepared_prepared *p, struct shaper *shaper,
                                                    struct balance_policy policy, struct job_budget *budget) {
    bool synchronous = self->greedy_job.synchronous;
    if (!self->forced.count) {
        while (!self->fallback.some) {
            struct lines_line_option_option next =
                line_job_next(&self->greedy_job, p, shaper, nullptr, nullptr, budget);
            if (!next.some)
                return (struct lines_line_option_option){};
            if (next.value.some) {
                PUSH(&self->greedy, next.value.value);
                if (self->greedy.count > policy.max_lines)
                    self->fallback = (struct lines_line_list_option){true, TAKE(&self->greedy)};
            } else if (self->greedy.count < 2) {
                self->fallback = (struct lines_line_list_option){true, TAKE(&self->greedy)};
            } else {
                PUSH(&self->forced, 0);
                break;
            }
        }
        if (self->fallback.some) {
            struct lines_line *line = POP_FRONT(&self->fallback.value);
            if (line)
                return (struct lines_line_option_option){true, {true, *line}};
            return line_job_next(&self->greedy_job, p, shaper, nullptr, nullptr, budget);
        }
    }
    if (!self->output.some) {
        while (self->breaks_read < p->core->breaks.count) {
            if (!job_budget_charge(budget, 1))
                return (struct lines_line_option_option){};
            size_t end = self->breaks_read + 128;
            if (end > p->core->breaks.count)
                end = p->core->breaks.count;
            for (size_t i = self->breaks_read; i < end; i++) {
                struct break_point_option kept =
                    prepared_core_filter_break(p->core, p->core->breaks.at[i], p->filter);
                if (!kept.some)
                    continue;
                struct break_point b = kept.value;
                if (prepared_prepared_allowed(p, b)
                    && (b.kind != BREAK_KIND_EMERGENCY
                        || balance_greedy_ends_at(self->greedy, break_point_byte(b)))) {
                    PUSH(&self->candidates, b);
                    PUSH(&self->forced, *LAST(self->forced) + (b.kind == BREAK_KIND_FORCED));
                }
            }
            self->breaks_read = end;
        }
        if (!self->search) {
            struct size_list ends = {};
            EACH (line, self->greedy)
                PUSH(&ends, balance_candidate_at(self->candidates, line->bytes.end) + 1);
            self->search =
                policy.select(self->candidates.count + 1, ends, p->settings.width, policy.max_lines);
        }
        struct balance_cost cost = {self, p, shaper, synchronous};
        struct size_list_option chosen =
            self->search->poll(self->search->self, budget, balance_line_cost, &cost);
        if (!chosen.some)
            return (struct lines_line_option_option){};
        if (!balance_selection_valid(chosen.value, self->greedy.count, self->candidates.count))
            panic(TEXT("invalid balanced line selection"));
        self->search = nullptr;
        self->greedy.count = 0;
        self->output = (struct size_list_option){true, chosen.value};
    }
    struct size_option next_chosen = self->chosen;
    if (!next_chosen.some) {
        size_t *next = POP_FRONT(&self->output.value);
        if (!next)
            return (struct lines_line_option_option){true};
        next_chosen = (struct size_option){true, *next};
    }
    size_t j = next_chosen.value;
    self->chosen = (struct size_option){true, j};
    struct break_point b = self->candidates.at[j - 1];
    if (!self->paint.some) {
        double indent = lines_line_indent(p->settings.indent, self->start == 0);
        struct paint_job job = paint_job_new(prepared_prepared_as_ref(p), self->start, b, self->block, indent,
                                             layout_unit_to_f64(p->settings.width) - indent);
        job.synchronous = synchronous;
        self->paint = (struct paint_job_option){true, job};
    }
    struct lines_line_f64_pair_option polled =
        paint_job_poll(&self->paint.value, prepared_prepared_as_ref(p), shaper, budget);
    if (!polled.some)
        return (struct lines_line_option_option){};
    struct lines_line line = polled.value.first;
    self->block = layout_unit_add_add(self->block, line.height);
    self->start = items_flow_index(&p->core->flow, break_point_byte(b));
    self->paint = (struct paint_job_option){};
    self->chosen = (struct size_option){};
    return (struct lines_line_option_option){true, {true, line}};
}
