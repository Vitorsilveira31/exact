// text/balance/src/lib.rs
#include "text-balance.h"

static bool text_balance_greedy_sorted(struct size_list greedy) {
    for (uint32_t i = 1; i < greedy.count; i++)
        if (!(greedy.at[i - 1] < greedy.at[i]))
            return false;
    return true;
}

// lib.rs:26-53
struct text_balance_balance text_balance_balance_new(size_t opportunities, struct size_list greedy,
                                                     struct layout_unit width, size_t max_lines) {
    if (!(opportunities > 0 && text_balance_greedy_sorted(greedy)))
        panic(TEXT("assertion failed: opportunities > 0 && greedy.windows(2).all(|p| p[0] < p[1])"));
    size_t last = greedy.count ? greedy.at[greedy.count - 1] : 0;
    if (last != opportunities - 1)
        panic(format("assertion `left == right` failed\n  left: {}\n right: {}", last, opportunities - 1));
    bool active = greedy.count && greedy.count <= max_lines;
    size_t count = active ? opportunities : 0;
    struct f64_list previous = {};
    if (active)
        PUSH(&previous, 0.);
    return (struct text_balance_balance){
        .greedy = size_list_clone(greedy),
        .width = layout_unit_to_f64(width),
        .count = count,
        .previous = previous,
        .line = 1,
        .end = 1,
        .start = 0,
        .chunk_remaining = 0,
        .measuring = false,
    };
}

// lib.rs:66-73
struct balance_search *text_balance_search(size_t opportunities, struct size_list greedy,
                                           struct layout_unit width, size_t max_lines) {
    return BOX(text_balance_balance_as_balance_search(
        BOX(text_balance_balance_new(opportunities, greedy, width, max_lines))));
}

// lib.rs:75-152
struct size_list_option text_balance_balance_poll(
    struct text_balance_balance *self, struct job_budget *budget,
    struct f64_option (*measure)(void *context, size_t, size_t, struct job_budget *), void *context) {
    if (self->count == 0)
        return (struct size_list_option){true, size_list_clone(self->greedy)};
    while (self->line <= self->greedy.count) {
        size_t last = self->count - 1 - (self->greedy.count - self->line);
        if (self->parents.count < self->line)
            PUSH(&self->parents, (struct size_list){});
        while (self->end <= last) {
            // Row k stores the endpoints k..=last. No other cell can
            // participate in a partition with exactly k nonempty lines.
            size_t cell = self->end - self->line;
            if (self->current.count == cell) {
                PUSH(&self->current, INFINITY);
                PUSH(&self->parents.at[self->line - 1], SIZE_MAX);
            }
            while (self->start < self->end) {
                size_t i = self->start;
                size_t prior = i - (self->line - 1);
                if (!self->measuring) {
                    if (self->chunk_remaining == 0) {
                        if (!job_budget_charge(budget, 1))
                            return (struct size_list_option){};
                        self->chunk_remaining = 256;
                    }
                    self->chunk_remaining -= 1;
                    if (prior >= self->previous.count || !isfinite(self->previous.at[prior])) {
                        self->start += 1;
                        continue;
                    }
                    self->measuring = true;
                }
                struct f64_option measured = measure(context, i, self->end, budget);
                if (!measured.some)
                    return (struct size_list_option){};
                double used = measured.value;
                self->measuring = false;
                self->start += 1;
                double slack = self->width - used;
                if (!layout_unit_fits(used, self->width) && self->end != i + 1)
                    continue;
                double cost = self->previous.at[prior] + slack * slack;
                if (cost < self->current.at[cell]) {
                    self->current.at[cell] = cost;
                    self->parents.at[self->line - 1].at[cell] = i;
                }
            }
            self->end += 1;
            self->start = self->line - 1;
        }
        SWAP(&self->previous, &self->current);
        self->current.count = 0;
        self->line += 1;
        self->end = self->line;
        self->start = self->line - 1;
    }
    size_t at = self->count - 1;
    double *final_cost = LAST(self->previous);
    if (!final_cost || !isfinite(*final_cost))
        return (struct size_list_option){true, size_list_clone(self->greedy)};
    struct size_list ends = {};
    for (size_t k = self->parents.count; k-- > 0;) {
        PUSH(&ends, at);
        at = self->parents.at[k].at[at - (k + 1)];
    }
    REVERSE(&ends);
    return (struct size_list_option){true, ends};
}
