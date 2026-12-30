// engine/core/src/demand.rs
#include "core.h"

enum : size_t { QUERY_DEPTH = 64 };

static bool demand_fault(struct core_fault *error, enum core_fault_kind kind) {
    *error = (struct core_fault){.kind = kind};
    return false;
}

// demand.rs:22-27
bool demand_value_integer(struct demand_value self, int64_t *out, struct core_fault *error) {
    if (self.kind != DEMAND_VALUE_INT)
        return demand_fault(error, CORE_FAULT_TYPE_MISMATCH);
    *out = self.int_;
    return true;
}

// demand.rs:28-33
bool demand_value_boolean(struct demand_value self, bool *out, struct core_fault *error) {
    if (self.kind != DEMAND_VALUE_BOOL)
        return demand_fault(error, CORE_FAULT_TYPE_MISMATCH);
    *out = self.bool_;
    return true;
}

// demand.rs:57-62
bool demand_expr_guarded(struct demand_expr self) {
    return self.kind == DEMAND_EXPR_IF || self.kind == DEMAND_EXPR_AND || self.kind == DEMAND_EXPR_OR
           || self.kind == DEMAND_EXPR_INDEX;
}

// demand.rs:63-74
struct demand_cell_id demand_expr_first(struct demand_expr self) {
    switch (self.kind) {
    case DEMAND_EXPR_READ:
        return self.read;
    case DEMAND_EXPR_ADD:
        return self.add.first;
    case DEMAND_EXPR_DIVIDE:
        return self.divide.first;
    case DEMAND_EXPR_EQUAL:
        return self.equal.first;
    case DEMAND_EXPR_AND:
        return self.and.first;
    case DEMAND_EXPR_OR:
        return self.or.first;
    case DEMAND_EXPR_IF:
        return self.if_.guard;
    case DEMAND_EXPR_INDEX:
        return self.index.index;
    }
    UNREACHABLE("demand expression kind");
}

// Shared by execution and by the scheduler's live-path proof. Validate the first operand before giving
// authority to execute the second.
// demand.rs:78-99
bool demand_expr_second(struct demand_expr self, struct demand_value first, struct demand_cell_id_option *out,
                        struct core_fault *error) {
    switch (self.kind) {
    case DEMAND_EXPR_READ:
        *out = (struct demand_cell_id_option){};
        return true;
    case DEMAND_EXPR_ADD: {
        int64_t integer;
        TRY(demand_value_integer(first, &integer, error));
        *out = (struct demand_cell_id_option){true, self.add.second};
        return true;
    }
    case DEMAND_EXPR_DIVIDE: {
        int64_t integer;
        TRY(demand_value_integer(first, &integer, error));
        *out = (struct demand_cell_id_option){true, self.divide.second};
        return true;
    }
    case DEMAND_EXPR_EQUAL:
        *out = (struct demand_cell_id_option){true, self.equal.second};
        return true;
    case DEMAND_EXPR_IF: {
        bool guard;
        TRY(demand_value_boolean(first, &guard, error));
        *out = (struct demand_cell_id_option){true, guard ? self.if_.yes : self.if_.no};
        return true;
    }
    case DEMAND_EXPR_AND: {
        bool flag;
        TRY(demand_value_boolean(first, &flag, error));
        *out =
            flag ? (struct demand_cell_id_option){true, self.and.second} : (struct demand_cell_id_option){};
        return true;
    }
    case DEMAND_EXPR_OR: {
        bool flag;
        TRY(demand_value_boolean(first, &flag, error));
        *out =
            !flag ? (struct demand_cell_id_option){true, self.or.second} : (struct demand_cell_id_option){};
        return true;
    }
    case DEMAND_EXPR_INDEX: {
        int64_t index;
        TRY(demand_value_integer(first, &index, error));
        if (index < 0)
            return demand_fault(error, CORE_FAULT_OUT_OF_BOUNDS);
        size_t i = index;
        if (i >= self.index.len)
            return demand_fault(error, CORE_FAULT_OUT_OF_BOUNDS);
        if (i > SIZE_MAX - self.index.first.value)
            return demand_fault(error, CORE_FAULT_OUT_OF_BOUNDS);
        *out = (struct demand_cell_id_option){true, {self.index.first.value + i}};
        return true;
    }
    }
    UNREACHABLE("demand expression kind");
}

// demand.rs:100-120
bool demand_expr_eval(struct demand_expr self,
                      bool (*read)(void *context, struct demand_cell_id, struct demand_value *out,
                                   struct core_fault *error),
                      void *context, struct demand_value *out, struct core_fault *error) {
    struct demand_value a;
    TRY(read(context, demand_expr_first(self), &a, error));
    struct demand_cell_id_option next;
    TRY(demand_expr_second(self, a, &next, error));
    if (!next.some) {
        *out = a;
        return true;
    }
    struct demand_value b;
    TRY(read(context, next.value, &b, error));
    switch (self.kind) {
    case DEMAND_EXPR_ADD: {
        int64_t lhs, rhs;
        TRY(demand_value_integer(a, &lhs, error));
        TRY(demand_value_integer(b, &rhs, error));
        if ((rhs > 0 && lhs > INT64_MAX - rhs) || (rhs < 0 && lhs < INT64_MIN - rhs))
            return demand_fault(error, CORE_FAULT_INTEGER_OVERFLOW);
        *out = (struct demand_value){DEMAND_VALUE_INT, .int_ = lhs + rhs};
        return true;
    }
    case DEMAND_EXPR_DIVIDE: {
        int64_t lhs, rhs, quotient;
        TRY(demand_value_integer(a, &lhs, error));
        TRY(demand_value_integer(b, &rhs, error));
        TRY(vm_checked_divide(lhs, rhs, &quotient, error));
        *out = (struct demand_value){DEMAND_VALUE_INT, .int_ = quotient};
        return true;
    }
    case DEMAND_EXPR_EQUAL:
        *out = (struct demand_value){DEMAND_VALUE_BOOL, .bool_ = demand_value_equal(a, b)};
        return true;
    case DEMAND_EXPR_AND:
    case DEMAND_EXPR_OR: {
        bool flag;
        TRY(demand_value_boolean(b, &flag, error));
        *out = (struct demand_value){DEMAND_VALUE_BOOL, .bool_ = flag};
        return true;
    }
    default:
        *out = b;
        return true;
    }
}

// demand.rs:208-212
bool demand_push_demand_candidate(struct demand_candidate_list *v, struct demand_candidate item,
                                  struct core_fault *error) {
    (void)error;
    PUSH(v, item);
    return true;
}

// demand.rs:208-212
bool demand_push_demand_cell(struct demand_cell_list *v, struct demand_cell item, struct core_fault *error) {
    (void)error;
    PUSH(v, item);
    return true;
}

// demand.rs:208-212
bool demand_push_demand_cell_id(struct demand_cell_id_list *v, struct demand_cell_id item,
                                struct core_fault *error) {
    (void)error;
    PUSH(v, item);
    return true;
}

// demand.rs:208-212
bool demand_push_demand_cell_id_demand_value_pair(struct demand_cell_id_demand_value_pair_list *v,
                                                  struct demand_cell_id_demand_value_pair item,
                                                  struct core_fault *error) {
    (void)error;
    PUSH(v, item);
    return true;
}

// demand.rs:208-212
bool demand_push_demand_cell_id_port_option_pair(struct demand_cell_id_port_option_pair_list *v,
                                                 struct demand_cell_id_port_option_pair item,
                                                 struct core_fault *error) {
    (void)error;
    PUSH(v, item);
    return true;
}

// demand.rs:208-212
bool demand_push_demand_cell_id_root_kind_pair(struct demand_cell_id_root_kind_pair_list *v,
                                               struct demand_cell_id_root_kind_pair item,
                                               struct core_fault *error) {
    (void)error;
    PUSH(v, item);
    return true;
}

// demand.rs:208-212
bool demand_push_demand_change(struct demand_change_list *v, struct demand_change item,
                               struct core_fault *error) {
    (void)error;
    PUSH(v, item);
    return true;
}

// demand.rs:215-247
bool demand_graph_define(struct demand_graph *self, struct demand_expr_option expr,
                         struct core_demand_sample_option source, struct slot_id_option output,
                         struct demand_cell_id *out, struct core_fault *error) {
    struct demand_cell cell = {};
    cell.expr = expr;
    cell.output = output;
    if (source.some) {
        cell.state.source = (struct demand_value_option){true, source.value.value};
        cell.state.committed = (struct memo_option){true, {source.value, {}}};
    }
    struct demand_cell_id id = {self->cells.count};
    TRY(demand_push_demand_cell(&self->cells, cell, error));
    *out = id;
    return true;
}

// demand.rs:249-251
bool demand_graph_get(const struct demand_graph *self, struct demand_cell_id id,
                      const struct demand_cell **out, struct core_fault *error) {
    if (id.value >= self->cells.count)
        return demand_fault(error, CORE_FAULT_OUT_OF_BOUNDS);
    *out = &self->cells.at[id.value];
    return true;
}

// demand.rs:253-260
bool demand_graph_edit(struct demand_graph *self, struct demand_cell_id id, struct txn_journal *journal,
                       struct cell_state **out, struct core_fault *error) {
    if (id.value >= self->cells.count)
        return demand_fault(error, CORE_FAULT_OUT_OF_BOUNDS);
    struct demand_cell *cell = &self->cells.at[id.value];
    if (!touch_stamp_equal(cell->journal_mark, txn_journal_stamp(journal))) {
        TRY(txn_journal_before_cell(journal, id, cell->state, cell->journal_mark, error));
        cell->journal_mark = txn_journal_stamp(journal);
    }
    *out = &cell->state;
    return true;
}

// demand.rs:262-272
bool demand_graph_restore(struct demand_graph *self, struct demand_cell_id id, struct cell_state state,
                          struct touch_stamp previous, struct core_fault *error) {
    if (id.value >= self->cells.count)
        return demand_fault(error, CORE_FAULT_OUT_OF_BOUNDS);
    struct demand_cell *cell = &self->cells.at[id.value];
    cell->state = state;
    cell->journal_mark = previous;
    return true;
}

// demand.rs:304-310
void demand_turn_begin(struct demand_turn *self, struct journal_revision revision, struct dedup_stamp stamp) {
    self->phase = TURN_PHASE_ACTION_SNAPSHOT;
    self->revision = revision;
    self->traversal = 0;
    self->stamp = stamp;
}

// demand.rs:312-321
void demand_turn_clear(struct demand_turn *self) {
    journal_clear_idle_demand_cell_id_demand_value_pair(&self->overlay.value);
    journal_clear_idle_demand_candidate(&self->candidates);
    journal_clear_idle_demand_cell_id_root_kind_pair(&self->scoped);
    journal_clear_idle_demand_cell_id(&self->new_roots);
    journal_clear_idle_demand_cell_id(&self->released);
    journal_clear_idle_demand_cell_id(&self->sources);
    journal_clear_idle_demand_cell_id(&self->frontier);
    journal_clear_idle_demand_change(&self->changes);
}

// demand.rs:322-343
bool demand_turn_index(struct demand_turn *self, struct demand_graph *graph, struct demand_cell_id id,
                       size_t *out, struct core_fault *error) {
    if (id.value >= graph->cells.count)
        return demand_fault(error, CORE_FAULT_OUT_OF_BOUNDS);
    struct demand_cell *cell = &graph->cells.at[id.value];
    if (cell->candidate.some && dedup_stamp_equal(cell->candidate.value.first, self->stamp)) {
        *out = cell->candidate.value.second;
        return true;
    }
    size_t index = self->candidates.count;
    struct demand_candidate candidate = {.id = id, .memo = cell->state.committed};
    TRY(demand_push_demand_candidate(&self->candidates, candidate, error));
    cell->candidate = (struct dedup_stamp_size_pair_option){true, {self->stamp, index}};
    *out = index;
    return true;
}

// demand.rs:345-353
struct core_demand_sample demand_turn_sample(const struct demand_turn *self, struct demand_value value,
                                             struct memo_option committed) {
    // An intermediate observation certifies only this candidate revision.
    bool prior = committed.some && self->phase != TURN_PHASE_INTO_VIEW
                 && demand_value_equal(committed.value.sample.value, value);
    return (struct core_demand_sample){value, prior ? committed.value.sample.changed_at : self->revision};
}

// The reads of one run of a body: what the previous memo read, what this run reads so far.
struct demand_pull_reads {
    struct demand_turn *turn;
    struct demand_graph *graph;
    size_t i;
    size_t depth;
    struct demand_read_option_x2 prefix;
    struct demand_read_option_x2 *reads;
    size_t port;
};

// demand.rs:381-435
static bool demand_pull_read(void *context, struct demand_cell_id input, struct demand_value *out,
                             struct core_fault *error) {
    struct demand_pull_reads *r = context;
    size_t port = r->port;
    r->turn->candidates.at[r->i].trace.at[port] = (struct demand_cell_id_option){true, input};
    struct demand_read_option known = r->prefix.at[port];
    struct core_demand_sample sample;
    if (known.some && demand_cell_id_equal(known.value.id, input))
        sample = known.value.sample;
    else
        TRY(demand_turn_pull(r->turn, r->graph, input, r->depth + 1, &sample, error));
    r->reads->at[port] = (struct demand_read_option){true, {input, sample}};
    r->port++;
    *out = sample.value;
    return true;
}

// demand.rs:381-443
static bool demand_turn_pull_body(struct demand_turn *self, struct demand_graph *graph,
                                  struct demand_expr expr, struct memo_option committed, size_t i,
                                  struct memo_option previous, size_t depth,
                                  struct core_demand_sample *out, struct core_fault *error) {
    self->candidates.at[i].trace = (struct demand_cell_id_option_x2){};
    struct demand_read_option_x2 reads = {};
    bool valid = previous.some;
    if (previous.some) {
        size_t port = 0;
        for (size_t k = 0; k < 2; k++) {
            if (!previous.value.reads.at[k].some)
                continue;
            struct demand_read old = previous.value.reads.at[k].value;
            self->candidates.at[i].trace.at[port] = (struct demand_cell_id_option){true, old.id};
            struct core_demand_sample sample;
            TRY(demand_turn_pull(self, graph, old.id, depth + 1, &sample, error));
            reads.at[port] = (struct demand_read_option){true, {old.id, sample}};
            if (!demand_value_equal(sample.value, old.sample.value)) {
                valid = false;
                break;
            }
            port++;
        }
    }
    struct demand_value value;
    if (valid) {
        value = previous.value.sample.value;
    } else {
        struct demand_read_option_x2 prefix = reads;
        reads = (struct demand_read_option_x2){};
        self->candidates.at[i].trace = (struct demand_cell_id_option_x2){};
        struct demand_pull_reads eval = {self, graph, i, depth, prefix, &reads, 0};
        TRY(demand_expr_eval(expr, demand_pull_read, &eval, &value, error));
    }
    struct core_demand_sample sample = demand_turn_sample(self, value, committed);
    self->candidates.at[i].verified = self->revision;
    self->candidates.at[i].memo = (struct memo_option){true, {sample, reads}};
    *out = sample;
    return true;
}

// demand.rs:355-446
bool demand_turn_pull(struct demand_turn *self, struct demand_graph *graph, struct demand_cell_id id,
                      size_t depth, struct core_demand_sample *out, struct core_fault *error) {
    if (id.value >= graph->cells.count)
        return demand_fault(error, CORE_FAULT_OUT_OF_BOUNDS);
    const struct demand_cell *cell = &graph->cells.at[id.value];
    if (!cell->expr.some) {
        if (!cell->state.source.some)
            return demand_fault(error, CORE_FAULT_TYPE_MISMATCH);
        *out = demand_turn_sample(self, cell->state.source.value, cell->state.committed);
        return true;
    }
    struct demand_expr expr = cell->expr.value;
    struct memo_option committed = cell->state.committed;
    size_t i;
    TRY(demand_turn_index(self, graph, id, &i, error));
    if (self->candidates.at[i].active)
        return demand_fault(error, CORE_FAULT_CYCLE_DETECTED);
    if (journal_revision_equal(self->candidates.at[i].verified, self->revision)) {
        if (!self->candidates.at[i].memo.some)
            return demand_fault(error, CORE_FAULT_INVALID_PLAN);
        *out = self->candidates.at[i].memo.value.sample;
        return true;
    }
    if (depth >= QUERY_DEPTH)
        return demand_fault(error, CORE_FAULT_DEPTH_BUDGET_EXCEEDED);
    struct memo_option previous = self->candidates.at[i].memo;
    self->candidates.at[i].active = true;
    bool ok = demand_turn_pull_body(self, graph, expr, committed, i, previous, depth, out, error);
    self->candidates.at[i].active = false;
    return ok;
}
