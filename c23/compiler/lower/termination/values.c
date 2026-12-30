// contract/lower/src/termination/values.rs
#include "../lower.h"

static int by_termination_input(const void *a, const void *b) {
    return termination_input_compare(*(const struct termination_input *)a,
                                     *(const struct termination_input *)b);
}
SET(termination_input_set, struct termination_input, by_termination_input);

static bool cause_is_plan_value(const struct values_cause *cause) {
    return cause->kind == VALUES_CAUSE_INPUT && cause->input.kind == TERMINATION_INPUT_PLAN_VALUE;
}

// values.rs:42-44
struct remedies remedies_including(struct remedies self, enum remedy remedy) {
    return (struct remedies){self.value | remedy};
}

// values.rs:46-48
struct remedies remedies_union(struct remedies self, struct remedies other) {
    return (struct remedies){self.value | other.value};
}

// values.rs:50-52
bool remedies_contains(struct remedies self, enum remedy remedy) {
    return (self.value & remedy) != 0;
}

// values.rs:72-74
size_t inputs_root(const struct inputs *self) {
    return self->root;
}

// values.rs:77-79
struct termination_input_list inputs_values(const struct inputs *self) {
    struct visits visits = {};
    return inputs_values_counted(self, &visits);
}

// values.rs:81-98
struct termination_input_list inputs_values_counted(const struct inputs *self, struct visits *visits) {
    struct size_list pending = {};
    PUSH(&pending, self->root);
    struct size_set visited = {};
    struct termination_input_set seen = {};
    struct termination_input_list values = {};
    while (pending.count) {
        size_t source = *POP(&pending);
        visits_count(visits, 1);
        if (!size_set_add(&visited, source))
            continue;
        const struct values_cause *cause = &self->causes.at[source];
        if (cause->kind == VALUES_CAUSE_BOTH) {
            PUSH(&pending, cause->both.second);
            PUSH(&pending, cause->both.first);
        } else if (termination_input_set_add(&seen, cause->input)) {
            PUSH(&values, cause->input);
        }
    }
    return values;
}

// values.rs:102-104
bool inputs_equal(const struct inputs *self, const struct inputs *other) {
    return termination_input_list_equal(inputs_values(self), inputs_values(other));
}

// values.rs:136-148
struct size_option_x2 term_inputs(struct term self) {
    size_t q = 0;
    switch (self.kind) {
    case TERM_BOUND:
        return (struct size_option_x2){};
    case TERM_PAIR:
        return (struct size_option_x2){{{true, self.pair.second}, {true, self.pair.third}}};
    case TERM_LINK:
        q = self.link.first;
        break;
    case TERM_PROJECT:
        q = self.project.first;
        break;
    case TERM_CHARGED:
        q = self.charged.first;
        break;
    case TERM_ROWS:
        q = self.rows.first;
        break;
    case TERM_RANGE_SIZE:
        q = self.range_size;
        break;
    case TERM_SPLIT_TEXT:
        q = self.split_text;
        break;
    case TERM_REPEATED:
        q = self.repeated.first;
        break;
    }
    return (struct size_option_x2){{{true, q}}};
}

// values.rs:150-155
struct termination_input term_missing(struct term self) {
    if (self.kind == TERM_LINK)
        return self.link.second;
    return (struct termination_input){.kind = TERMINATION_INPUT_PLAN_VALUE};
}

// values.rs:176-181
void visits_count(struct visits *self, size_t _n) {
    (void)self;
    (void)_n;
}

// values.rs:213-230
struct values_graph values_graph_new(void) {
    struct values_graph self = {};
    PUSH(&self.terms, ((struct term){.kind = TERM_BOUND, .bound = {.kind = ESTIMATE_AT_MOST, .at_most = 0}}));
    PUSH(&self.terms, ((struct term){.kind = TERM_BOUND, .bound = {.kind = ESTIMATE_AT_MOST, .at_most = 1}}));
    return self;
}

// values.rs:233-235
void values_graph_count(struct values_graph *self, size_t n) {
    visits_count(&self->work, n);
}

// values.rs:237-242
size_t values_graph_add(struct values_graph *self, struct term term) {
    values_graph_count(self, 1);
    size_t id = self->terms.count;
    PUSH(&self->terms, term);
    return id;
}

// values.rs:244-250
size_t values_graph_number(struct values_graph *self, uint64_t n) {
    if (n == 0)
        return ZERO;
    if (n == 1)
        return ONE;
    return values_graph_add(
        self, (struct term){.kind = TERM_BOUND, .bound = {.kind = ESTIMATE_AT_MOST, .at_most = n}});
}

// values.rs:252-255
size_t values_graph_input(struct values_graph *self, struct termination_input input) {
    size_t leaf = values_graph_leaf(self, input);
    return values_graph_add(
        self, (struct term){.kind = TERM_BOUND, .bound = {.kind = ESTIMATE_MISSING, .missing = leaf}});
}

// values.rs:257-264
size_t values_graph_leaf(struct values_graph *self, struct termination_input input) {
    values_graph_count(self, 1);
    bool fresh;
    size_t *at = termination_input_size_map_entry(&self->leaves, input, &fresh);
    if (fresh) {
        *at = self->causes.count;
        PUSH(&self->causes, ((struct values_cause){VALUES_CAUSE_INPUT, .input = input}));
    }
    return *at;
}

// values.rs:266-278
size_t values_graph_both(struct values_graph *self, size_t a, size_t b) {
    values_graph_count(self, 1);
    if (cause_is_plan_value(&self->causes.at[a]))
        return b;
    if (cause_is_plan_value(&self->causes.at[b]))
        return a;
    if (a == b)
        return a;
    size_t at = self->causes.count;
    PUSH(&self->causes, ((struct values_cause){VALUES_CAUSE_BOTH, .both = {a, b}}));
    return at;
}

// values.rs:280-286
size_t values_graph_project(struct values_graph *self, size_t of, struct termination_input input) {
    size_t id = values_graph_add(self, (struct term){.kind = TERM_PROJECT, .project = {of, input}});
    if (size_values_open_map_has(self->open, of))
        size_values_open_map_put(&self->open, id, VALUES_OPEN_INSIDE);
    return id;
}

// values.rs:289-291
void values_graph_list_length(struct values_graph *self, size_t q) {
    bool fresh;
    enum values_open *kind = size_values_open_map_entry(&self->open, q, &fresh);
    if (fresh)
        *kind = VALUES_OPEN_LIST;
}

// values.rs:293-295
size_t values_graph_repeat(struct values_graph *self, size_t steps, uint32_t derive) {
    return values_graph_add(self, (struct term){.kind = TERM_REPEATED, .repeated = {steps, derive}});
}

// values.rs:297-303
size_t values_graph_charge(struct values_graph *self, size_t q, enum remedy remedy) {
    if (q == ZERO)
        return q;
    return values_graph_add(self, (struct term){.kind = TERM_CHARGED, .charged = {q, remedy}});
}

// values.rs:305-307
size_t values_graph_range_size(struct values_graph *self, size_t q) {
    return values_graph_add(self, (struct term){.kind = TERM_RANGE_SIZE, .range_size = q});
}

// values.rs:309-311
size_t values_graph_split_text(struct values_graph *self, size_t q) {
    return values_graph_add(self, (struct term){.kind = TERM_SPLIT_TEXT, .split_text = q});
}

// values.rs:313-322
size_t values_graph_rows(struct values_graph *self, size_t q) {
    enum remedy remedy = self->terms.at[q].kind == TERM_RANGE_SIZE ? REMEDY_RANGE : REMEDY_LIST;
    if (q == ZERO || q == ONE)
        return q;
    return values_graph_add(self, (struct term){.kind = TERM_ROWS, .rows = {q, remedy}});
}

// values.rs:324-327
void values_graph_link(struct values_graph *self, size_t from, size_t to, struct termination_input fallback) {
    values_graph_count(self, 1);
    self->terms.at[from] = (struct term){.kind = TERM_LINK, .link = {to, fallback}};
}

// values.rs:329-342
size_t values_graph_pair(struct values_graph *self, enum values_op op, size_t a, size_t b) {
    bool sum_like = op == VALUES_OP_SUM || op == VALUES_OP_MAXIMUM;
    if ((op == VALUES_OP_PRODUCT || op == VALUES_OP_MINIMUM) && (a == ZERO || b == ZERO))
        return ZERO;
    if (sum_like && a == ZERO)
        return b;
    if (op == VALUES_OP_PRODUCT && a == ONE)
        return b;
    if (sum_like && b == ZERO)
        return a;
    if (op == VALUES_OP_PRODUCT && b == ONE)
        return a;
    if ((op == VALUES_OP_MINIMUM || op == VALUES_OP_MAXIMUM) && a == b)
        return a;
    return values_graph_add(self, (struct term){.kind = TERM_PAIR, .pair = {op, a, b}});
}

// values.rs:344-412
struct values_cause_list values_graph_solve(struct values_graph *self) {
    while (self->visits.count < self->terms.count)
        PUSH(&self->visits, ((struct values_visit){VALUES_VISIT_NEW}));
    while (self->remedies.count < self->terms.count)
        PUSH(&self->remedies, ((struct remedies){}));
    struct size_size_pair_list stack = {};
    for (size_t root = 0, end = self->terms.count; root < end; root++) {
        values_graph_count(self, 1);
        if (self->visits.at[root].kind != VALUES_VISIT_NEW)
            continue;
        self->visits.at[root].kind = VALUES_VISIT_ACTIVE;
        PUSH(&stack, {root, 0});
        while (stack.count) {
            values_graph_count(self, 1);
            struct size_size_pair *top = LAST(stack);
            size_t id = top->first;
            struct term term = self->terms.at[id];
            if (top->second < 2) {
                struct size_option_x2 inputs = term_inputs(term);
                struct size_option child = inputs.at[top->second];
                top->second++;
                if (child.some && self->visits.at[child.value].kind == VALUES_VISIT_NEW) {
                    self->visits.at[child.value].kind = VALUES_VISIT_ACTIVE;
                    PUSH(&stack, {child.value, 0});
                }
                continue;
            }
            struct estimate estimate = {};
            switch (term.kind) {
            case TERM_BOUND:
                estimate = term.bound;
                break;
            case TERM_PAIR: {
                struct estimate a = values_graph_estimate(self, term.pair.second);
                struct estimate b = values_graph_estimate(self, term.pair.third);
                estimate = values_graph_combine(self, term.pair.first, a, b);
                break;
            }
            case TERM_PROJECT: {
                struct estimate of = values_graph_estimate(self, term.project.first);
                struct termination_input input = term.project.second;
                if (of.kind == ESTIMATE_MISSING) {
                    const struct values_cause *cause = &self->causes.at[of.missing];
                    if (cause->kind == VALUES_CAUSE_BOTH) {
                        estimate = of;
                        break;
                    }
                    input = values_prefer(cause->input, input);
                }
                estimate =
                    (struct estimate){.kind = ESTIMATE_MISSING, .missing = values_graph_leaf(self, input)};
                break;
            }
            case TERM_LINK:
                estimate = values_graph_estimate(self, term.link.first);
                break;
            case TERM_CHARGED:
                estimate = values_graph_estimate(self, term.charged.first);
                break;
            case TERM_ROWS:
                estimate = values_graph_estimate(self, term.rows.first);
                break;
            case TERM_RANGE_SIZE:
                estimate = values_graph_estimate(self, term.range_size);
                break;
            case TERM_SPLIT_TEXT:
                estimate = values_graph_estimate(self, term.split_text);
                break;
            case TERM_REPEATED:
                estimate = values_graph_estimate(self, term.repeated.first);
                break;
            }
            if (!(estimate.kind == ESTIMATE_AT_MOST && estimate.at_most == 0)) {
                switch (term.kind) {
                case TERM_BOUND:
                case TERM_PROJECT:
                    self->remedies.at[id] = (struct remedies){};
                    break;
                case TERM_PAIR:
                    self->remedies.at[id] = remedies_union(self->remedies.at[term.pair.second],
                                                           self->remedies.at[term.pair.third]);
                    break;
                case TERM_CHARGED:
                    self->remedies.at[id] =
                        remedies_including(self->remedies.at[term.charged.first], term.charged.second);
                    break;
                case TERM_ROWS: {
                    struct remedies inner = self->remedies.at[term.rows.first];
                    self->remedies.at[id] = estimate.kind == ESTIMATE_MISSING
                                                ? remedies_including(inner, term.rows.second)
                                                : inner;
                    break;
                }
                case TERM_LINK:
                    self->remedies.at[id] = self->remedies.at[term.link.first];
                    break;
                case TERM_RANGE_SIZE:
                    self->remedies.at[id] = self->remedies.at[term.range_size];
                    break;
                case TERM_SPLIT_TEXT:
                    self->remedies.at[id] = self->remedies.at[term.split_text];
                    break;
                case TERM_REPEATED:
                    self->remedies.at[id] = self->remedies.at[term.repeated.first];
                    break;
                }
            }
            self->visits.at[id] = (struct values_visit){VALUES_VISIT_DONE, .done = estimate};
            PUSH(&self->order, id);
            (void)POP(&stack);
        }
    }
    values_graph_count(self, self->causes.count);
    return TAKE(&self->causes);
}
