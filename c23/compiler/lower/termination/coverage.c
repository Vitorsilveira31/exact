// contract/lower/src/termination/coverage.rs
#include "../lower.h"

// coverage.rs:30-50
struct body_counts coverage_expected(const struct plan *plan) {
    size_t keys = 0;
    EACH (row, plan->regions) {
        if (row->kind == REGION_KIND_EACH)
            keys++;
    }
    return (struct body_counts){.value = {.at = {
                                              plan->actions.count,
                                              plan->derives.count,
                                              plan->bindings.count,
                                              plan->regions.count,
                                              keys,
                                              plan->handlers.count,
                                              plan->args.count,
                                              plan->timers.count * 2,
                                              plan->timer_delays.count,
                                              plan->sequences.count * 8,
                                              plan->surface_args.count,
                                              plan->route_guards.count,
                                              plan->slots.count,
                                              plan->resource_pages.count * 2,
                                              plan->resources.count,
                                              plan->functions.count,
                                          }}};
}

// coverage.rs:81-85
void visited_record(struct visited *self, enum coverage_kind kind, uint64_t id) {
    if (coverage_kind_u64_pair_set_add(&self->bodies, (struct coverage_kind_u64_pair){kind, id}))
        self->counts.value.at[kind]++;
}

// coverage.rs:87-92
struct coverage visited_finish(struct visited self, const struct plan *plan) {
    return (struct coverage){
        .expected = coverage_expected(plan),
        .visited = self.counts,
    };
}
