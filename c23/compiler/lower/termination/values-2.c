// contract/lower/src/termination/values.rs
#include "../lower.h"

enum : uint64_t { EXAMPLE_ROWS = 256 };
static const struct u64_remedy_pair TEXT_ENDS_1[] = {
    {1024, REMEDY_SPLIT}, {256, REMEDY_SPLIT256}, {64, REMEDY_SPLIT64}};
static const struct u64_remedy_pair_list TEXT_ENDS = {(void *)TEXT_ENDS_1, 3, 0};

// The cost of a derive: the steps it takes, and the derive itself.
struct values_cost {
    uint64_t cost;
    uint32_t derive;
};
struct values_cost_option {
    bool some;
    struct values_cost value;
};
LIST(values_cost_option_list, struct values_cost_option);

static uint64_t values_saturating_add(uint64_t a, uint64_t b) {
    uint64_t sum;
    return __builtin_add_overflow(a, b, &sum) ? UINT64_MAX : sum;
}

static uint64_t values_saturating_mul(uint64_t a, uint64_t b) {
    uint64_t product;
    return __builtin_mul_overflow(a, b, &product) ? UINT64_MAX : product;
}

static struct estimate at_most_estimate(uint64_t n) {
    return (struct estimate){.kind = ESTIMATE_AT_MOST, .at_most = n};
}

static struct estimate missing_estimate(size_t source) {
    return (struct estimate){.kind = ESTIMATE_MISSING, .missing = source};
}

// The open size of every quantity, for the closures that give one size.
static struct u64_option open_fixed(void *context, const struct values_graph *self, size_t q) {
    (void)self;
    (void)q;
    return *(const struct u64_option *)context;
}

// `1 << power` for an open list, and no size for any other quantity.
static struct u64_option open_power_list(void *context, const struct values_graph *self, size_t q) {
    const enum values_open *kind = size_values_open_map_get(self->open, q);
    if (kind && *kind == VALUES_OPEN_LIST)
        return (struct u64_option){true, (uint64_t)1 << *(const uint32_t *)context};
    return (struct u64_option){};
}

// The cost of the derive of `of` repeated `by` times.
static struct values_cost_option values_times(struct values_cost_option_list costs,
                                              struct u64_option_list sizes, size_t of, size_t by) {
    if (!costs.at[of].some || !sizes.at[by].some)
        return (struct values_cost_option){};
    struct values_cost cost = costs.at[of].value;
    return (struct values_cost_option){true,
                                       {values_saturating_mul(cost.cost, sizes.at[by].value), cost.derive}};
}

// The size of a pair under `op`, where both sizes are known.
static uint64_t values_pair_size(enum values_op op, uint64_t a, uint64_t b) {
    switch (op) {
    case VALUES_OP_SUM:
    case VALUES_OP_NUMBER_SUM:
        return values_saturating_add(a, b);
    case VALUES_OP_PRODUCT:
    case VALUES_OP_NUMBER_PRODUCT:
        return values_saturating_mul(a, b);
    default:
        return a > b ? a : b;
    }
}

// values.rs:414-416
struct remedies values_graph_remedies(const struct values_graph *self, size_t q) {
    return self->remedies.at[q];
}

// values.rs:420-439
struct remedies values_graph_step_remedies(struct values_graph *self, size_t q) {
    struct remedies all = self->remedies.at[q];
    if (!remedies_contains(all, REMEDY_SPLIT))
        return all;
    if (self->trials.count == 0) {
        const struct u64_option opens[] = {{}, {true, EXAMPLE_ROWS}};
        for (size_t i = 0; i < 2; i++) {
            struct u64_option open = opens[i];
            EACH (text_end, TEXT_ENDS) {
                struct u64_option end = {true, text_end->first};
                struct u64_option_list steps = values_graph_estimates(self, end, open_fixed, &open);
                struct u64_option_remedy_u64_option_list_triple trial = {open, text_end->second, steps};
                PUSH(&self->trials, trial);
            }
        }
    }
    for (size_t i = 0; i < self->trials.count; i++) {
        const struct u64_option_remedy_u64_option_list_triple *trial = &self->trials.at[i];
        struct u64_option steps = trial->third.at[q];
        if (!steps.some || steps.value > LIST_STEP_LIMIT)
            continue;
        if (!trial->first.some)
            return remedies_including((struct remedies){}, trial->second);
        return remedies_including((struct remedies){(uint8_t)(all.value & ~REMEDY_SPLIT)}, trial->second);
    }
    return all;
}

// values.rs:443-465
struct u64_option values_graph_rows_at_limit(struct values_graph *self, size_t q) {
    if (self->lengths.count == 0) {
        for (uint32_t power = 0; ((uint64_t)1 << power) <= LIST_STEP_LIMIT; power++) {
            struct u64_option_list sizes =
                values_graph_estimates(self, (struct u64_option){}, open_power_list, &power);
            PUSH(&self->lengths, sizes);
        }
    }
    if (!self->lengths.at[0].at[q].some)
        return (struct u64_option){};
    struct size_option over = {};
    for (size_t p = 0; p < self->lengths.count && !over.some; p++) {
        struct u64_option steps = self->lengths.at[p].at[q];
        if (steps.some && steps.value > LIST_STEP_LIMIT)
            over = (struct size_option){true, p};
    }
    if (!over.some)
        return (struct u64_option){true, LIST_STEP_LIMIT};
    struct u64_option above_steps = self->lengths.at[over.value].at[q];
    if (!above_steps.some)
        return (struct u64_option){};
    if (over.value == 0)
        return (struct u64_option){true, 1};
    // Steps grow as a power of the rows between two estimates.
    size_t below = over.value - 1;
    struct u64_option below_steps = self->lengths.at[below].at[q];
    if (!below_steps.some)
        return (struct u64_option){};
    double above = (double)above_steps.value;
    double start = log2((double)(below_steps.value > 1 ? below_steps.value : 1));
    double part = (log2((double)LIST_STEP_LIMIT) - start) / (log2(above) - start);
    return (struct u64_option){true, (uint64_t)exp2((double)below + part)};
}

// values.rs:469-501
struct u32_option values_graph_repeated_derive(struct values_graph *self, size_t q) {
    if (self->repeated.count == 0) {
        struct u64_option example = {true, EXAMPLE_ROWS};
        struct u64_option_list sizes =
            values_graph_estimates(self, (struct u64_option){}, open_fixed, &example);
        struct values_cost_option_list costs = {};
        for (size_t i = 0; i < self->terms.count; i++)
            PUSH(&costs, (struct values_cost_option){});
        EACH (step, self->order) {
            size_t id = *step;
            struct term term = self->terms.at[id];
            struct values_cost_option cost = {};
            switch (term.kind) {
            case TERM_REPEATED: {
                struct u64_option n = sizes.at[term.repeated.first];
                if (n.some && n.value > 0)
                    cost = (struct values_cost_option){true, {n.value, term.repeated.second}};
                break;
            }
            case TERM_PAIR:
                if (term.pair.first == VALUES_OP_SUM || term.pair.first == VALUES_OP_MAXIMUM) {
                    struct values_cost_option first = costs.at[term.pair.second];
                    struct values_cost_option second = costs.at[term.pair.third];
                    bool second_greater =
                        second.some && (!first.some || second.value.cost > first.value.cost);
                    cost = costs.at[second_greater ? term.pair.third : term.pair.second];
                } else if (term.pair.first == VALUES_OP_PRODUCT) {
                    cost = values_times(costs, sizes, term.pair.second, term.pair.third);
                    if (!cost.some)
                        cost = values_times(costs, sizes, term.pair.third, term.pair.second);
                }
                break;
            case TERM_LINK:
                cost = costs.at[term.link.first];
                break;
            case TERM_CHARGED:
                cost = costs.at[term.charged.first];
                break;
            default:
                break;
            }
            costs.at[id] = cost;
        }
        // The derive a quantity repeats, where that is at least half of its steps.
        for (size_t i = 0; i < costs.count; i++) {
            struct values_cost_option cost = costs.at[i];
            struct u64_option steps = sizes.at[i];
            struct u32_option derive = {};
            if (cost.some && steps.some && cost.value.cost >= steps.value / 2)
                derive = (struct u32_option){true, cost.value.derive};
            PUSH(&self->repeated, derive);
        }
    }
    return self->repeated.at[q];
}

// values.rs:504-540
struct u64_option_list values_graph_estimates(struct values_graph *self, struct u64_option end,
                                              struct u64_option (*open)(void *context,
                                                                        const struct values_graph *, size_t),
                                              void *context) {
    values_graph_count(self, self->order.count);
    struct u64_option_list sizes = {};
    for (size_t q = 0; q < self->terms.count; q++)
        PUSH(&sizes, open(context, self, q));
    EACH (step, self->order) {
        size_t id = *step;
        struct term term = self->terms.at[id];
        switch (term.kind) {
        case TERM_BOUND:
            if (term.bound.kind == ESTIMATE_AT_MOST)
                sizes.at[id] = (struct u64_option){true, term.bound.at_most};
            break;
        case TERM_PROJECT:
            // Keeps the size that `open` gave it.
            break;
        case TERM_SPLIT_TEXT: {
            size_t text = term.split_text;
            if (!end.some) {
                sizes.at[id] = sizes.at[text];
            } else if (self->visits.at[text].kind == VALUES_VISIT_DONE
                       && self->visits.at[text].done.kind == ESTIMATE_AT_MOST) {
                uint64_t n = self->visits.at[text].done.at_most;
                sizes.at[id] = (struct u64_option){true, n < end.value ? n : end.value};
            } else {
                sizes.at[id] = end;
            }
            break;
        }
        // What a state starts from is unknown where the host kept it.
        case TERM_LINK: {
            struct u64_option to = sizes.at[term.link.first];
            sizes.at[id] = to.some ? to : sizes.at[id];
            break;
        }
        case TERM_CHARGED:
            sizes.at[id] = sizes.at[term.charged.first];
            break;
        case TERM_ROWS:
            sizes.at[id] = sizes.at[term.rows.first];
            break;
        case TERM_RANGE_SIZE:
            sizes.at[id] = sizes.at[term.range_size];
            break;
        case TERM_REPEATED:
            sizes.at[id] = sizes.at[term.repeated.first];
            break;
        case TERM_PAIR: {
            enum values_op op = term.pair.first;
            struct u64_option a = sizes.at[term.pair.second];
            struct u64_option b = sizes.at[term.pair.third];
            if ((op == VALUES_OP_PRODUCT) && ((a.some && a.value == 0) || (b.some && b.value == 0)))
                sizes.at[id] = (struct u64_option){true, 0};
            else if (op == VALUES_OP_MINIMUM && a.some && b.some)
                sizes.at[id] = (struct u64_option){true, a.value < b.value ? a.value : b.value};
            else if (op == VALUES_OP_MINIMUM)
                sizes.at[id] = a.some ? a : b;
            else if (a.some && b.some)
                sizes.at[id] = (struct u64_option){true, values_pair_size(op, a.value, b.value)};
            else
                sizes.at[id] = (struct u64_option){};
            break;
        }
        }
    }
    return sizes;
}

// values.rs:542-554
struct termination_bound values_graph_bound(const struct values_graph *self, size_t q,
                                            struct values_cause_list causes) {
    if (self->visits.at[q].kind == VALUES_VISIT_DONE) {
        struct estimate estimate = self->visits.at[q].done;
        if (estimate.kind == ESTIMATE_AT_MOST)
            return (struct termination_bound){.kind = TERMINATION_BOUND_AT_MOST, .at_most = estimate.at_most};
        size_t root = estimate.missing;
        const struct values_cause *cause = &causes.at[root];
        if (cause->kind == VALUES_CAUSE_INPUT)
            return (struct termination_bound){.kind = TERMINATION_BOUND_FROM_INPUT,
                                              .from_input = cause->input};
        return (struct termination_bound){.kind = TERMINATION_BOUND_FROM_INPUTS,
                                          .from_inputs = {causes, root}};
    }
    UNREACHABLE("quantity has not been visited");
}

// values.rs:556-562
struct estimate values_graph_estimate(struct values_graph *self, size_t q) {
    switch (self->visits.at[q].kind) {
    case VALUES_VISIT_DONE:
        return self->visits.at[q].done;
    case VALUES_VISIT_ACTIVE:
        return missing_estimate(values_graph_leaf(self, term_missing(self->terms.at[q])));
    case VALUES_VISIT_NEW:
        break;
    }
    UNREACHABLE("quantity has not been visited");
}

// values.rs:564-593
struct estimate values_graph_combine(struct values_graph *self, enum values_op op, struct estimate a,
                                     struct estimate b) {
    bool zero_absorbs = op == VALUES_OP_PRODUCT || op == VALUES_OP_MINIMUM;
    if (zero_absorbs
        && ((a.kind == ESTIMATE_AT_MOST && a.at_most == 0) || (b.kind == ESTIMATE_AT_MOST && b.at_most == 0)))
        return at_most_estimate(0);
    bool number = op == VALUES_OP_NUMBER_SUM || op == VALUES_OP_NUMBER_PRODUCT;
    if (number && a.kind == ESTIMATE_AT_MOST && b.kind == ESTIMATE_AT_MOST) {
        // Above this grid an integer ceiling may round down when
        // the VM converts it to a double for a subsequent operation.
        const uint64_t MAX_EXACT_INTEGER = (uint64_t)1 << 53;
        uint64_t n = 0;
        bool overflow = op == VALUES_OP_NUMBER_SUM ? __builtin_add_overflow(a.at_most, b.at_most, &n)
                                                   : __builtin_mul_overflow(a.at_most, b.at_most, &n);
        if (!overflow && n <= MAX_EXACT_INTEGER)
            return at_most_estimate(n);
        return missing_estimate(
            values_graph_leaf(self, (struct termination_input){.kind = TERMINATION_INPUT_PLAN_VALUE}));
    }
    if (a.kind == ESTIMATE_AT_MOST && b.kind == ESTIMATE_AT_MOST) {
        switch (op) {
        case VALUES_OP_SUM:
            return at_most_estimate(values_saturating_add(a.at_most, b.at_most));
        case VALUES_OP_PRODUCT:
            return at_most_estimate(values_saturating_mul(a.at_most, b.at_most));
        case VALUES_OP_MAXIMUM:
            return at_most_estimate(a.at_most > b.at_most ? a.at_most : b.at_most);
        case VALUES_OP_MINIMUM:
            return at_most_estimate(a.at_most < b.at_most ? a.at_most : b.at_most);
        case VALUES_OP_NUMBER_SUM:
        case VALUES_OP_NUMBER_PRODUCT:
            break;
        }
        UNREACHABLE("entered unreachable code");
    }
    if (op == VALUES_OP_MINIMUM) {
        if (a.kind == ESTIMATE_AT_MOST)
            return a;
        if (b.kind == ESTIMATE_AT_MOST)
            return b;
    }
    if (a.kind == ESTIMATE_MISSING && b.kind == ESTIMATE_MISSING)
        return missing_estimate(values_graph_both(self, a.missing, b.missing));
    return a.kind == ESTIMATE_MISSING ? a : b;
}

// values.rs:596-610
struct termination_input values_prefer(struct termination_input a, struct termination_input b) {
    if (a.kind == TERMINATION_INPUT_PLAN_VALUE)
        return b;
    if (a.kind == TERMINATION_INPUT_ROW) {
        switch (b.kind) {
        case TERMINATION_INPUT_REPLY:
        case TERMINATION_INPUT_MUTATION:
        case TERMINATION_INPUT_ROUTE:
        case TERMINATION_INPUT_ROUTE_STACK:
        case TERMINATION_INPUT_ROUTE_PARAMETER:
        case TERMINATION_INPUT_QUERY:
            return b;
        default:
            break;
        }
    }
    return a;
}

// values.rs:635-642
bool values_literal_equal(struct values_literal self, struct values_literal other) {
    if (self.kind != other.kind)
        return false;
    if (self.kind == VALUES_LITERAL_NUMBER) {
        uint64_t a, b;
        memcpy(&a, &self.number, sizeof a);
        memcpy(&b, &other.number, sizeof b);
        return a == b;
    }
    if (self.kind == VALUES_LITERAL_TEXT)
        return self.text.value == other.text.value;
    return true;
}

// values.rs:654-661
struct lower_values_value lower_values_value_measured(size_t size, struct values_form form,
                                                      struct termination_input input) {
    return (struct lower_values_value){
        .size = size, .form = form, .input = input, .literal = {.kind = VALUES_LITERAL_OTHER}};
}

// values.rs:663-669
bool lower_values_value_uses_list(struct lower_values_value self, const struct plan *plan) {
    switch (self.form.kind) {
    case VALUES_FORM_TYPED:
        return plan_type(plan, self.form.typed)->kind == TYPE_KIND_LIST;
    case VALUES_FORM_LIST:
    case VALUES_FORM_UNKNOWN:
        return true;
    default:
        return false;
    }
}

// values.rs:671-676
struct f64_option lower_values_value_number(struct lower_values_value self) {
    if (self.literal.kind == VALUES_LITERAL_NUMBER)
        return (struct f64_option){true, self.literal.number};
    return (struct f64_option){};
}

// values.rs:678-680
bool lower_values_value_nonnegative(struct lower_values_value self) {
    if (self.form.kind == VALUES_FORM_NONNEGATIVE)
        return true;
    struct f64_option number = lower_values_value_number(self);
    return number.some && number.value >= 0.0;
}
