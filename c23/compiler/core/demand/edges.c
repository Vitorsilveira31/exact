// engine/core/src/demand/edges.rs
#include "../core.h"

static struct bool_option demand_turn_known_live(const struct demand_turn *self,
                                                 const struct demand_graph *graph, struct demand_cell_id id);

static bool edges_fault(struct core_fault *error, enum core_fault_kind kind) {
    *error = (struct core_fault){.kind = kind};
    return false;
}

// A cell that Rust reaches by indexing; an index out of range ends the compile there.
static struct demand_cell *edges_cell_at(struct demand_graph *graph, struct demand_cell_id id) {
    if (id.value >= graph->cells.count)
        UNREACHABLE("index out of bounds");
    return &graph->cells.at[id.value];
}

// Each live reader has two input positions. Its index in Vec<Cell> is small enough to double, and zero
// leaves room for a missing link.
// edges.rs:10-13
struct port port_new(struct demand_cell_id reader, size_t index) {
    return (struct port){2 * reader.value + index + 1};
}

// edges.rs:14-16
struct demand_cell_id port_reader(struct port self) {
    return (struct demand_cell_id){(self.value - 1) / 2};
}

// edges.rs:17-19
size_t port_index(struct port self) {
    return (self.value - 1) % 2;
}

// edges.rs:37-39
bool cell_state_rooted(const struct cell_state *self) {
    for (size_t i = 0; i < sizeof self->roots.at / sizeof self->roots.at[0]; i++)
        if (self->roots.at[i] != 0)
            return true;
    return false;
}

// edges.rs:40-42
bool cell_state_unused(const struct cell_state *self) {
    return !self->links.head.some && !cell_state_rooted(self);
}

// edges.rs:46-55
bool demand_graph_edge(const struct demand_graph *self, struct port port, struct edges_edge *out,
                       struct core_fault *error) {
    const struct demand_cell *cell;
    TRY(demand_graph_get(self, port_reader(port), &cell, error));
    struct edges_edge_option edge = cell->state.links.inputs.at[port_index(port)];
    if (!edge.some)
        return edges_fault(error, CORE_FAULT_INVALID_PLAN);
    *out = edge.value;
    return true;
}

// edges.rs:57-74
bool demand_graph_proof(struct demand_graph *self, struct demand_cell_id id, bool add,
                        struct txn_journal *journal, struct core_fault *error) {
    struct demand_cell_id_option next = {true, id};
    while (next.some) {
        struct cell_state *cell;
        TRY(demand_graph_edit(self, next.value, journal, &cell, error));
        struct edges_links *links = &cell->links;
        size_t count = links->proven;
        if (add ? count == SIZE_MAX : count == 0)
            return edges_fault(error, CORE_FAULT_INTEGER_OVERFLOW);
        links->proven = add ? count + 1 : count - 1;
        if ((count == 0) == (links->proven == 0))
            break;
        next = links->inputs.at[0].some
                   ? (struct demand_cell_id_option){true, links->inputs.at[0].value.input}
                   : (struct demand_cell_id_option){};
    }
    return true;
}

// edges.rs:76-91
bool demand_graph_root(struct demand_graph *self, struct demand_cell_id id, enum root_kind kind, bool add,
                       struct txn_journal *journal, struct core_fault *error) {
    struct cell_state *cell;
    TRY(demand_graph_edit(self, id, journal, &cell, error));
    uint32_t *count = &cell->roots.at[kind];
    if (add ? *count == UINT32_MAX : *count == 0)
        return edges_fault(error, CORE_FAULT_INVALID_PLAN);
    *count = add ? *count + 1 : *count - 1;
    return demand_graph_proof(self, id, add, journal, error);
}

// edges.rs:93-100
bool demand_graph_neighbour(struct demand_graph *self, struct port port, struct txn_journal *journal,
                            struct edges_edge **out, struct core_fault *error) {
    struct cell_state *cell;
    TRY(demand_graph_edit(self, port_reader(port), journal, &cell, error));
    struct edges_edge_option *edge = &cell->links.inputs.at[port_index(port)];
    if (!edge->some)
        return edges_fault(error, CORE_FAULT_INVALID_PLAN);
    *out = &edge->value;
    return true;
}

// edges.rs:102-127
bool demand_graph_link(struct demand_graph *self, struct port port, struct demand_cell_id input,
                       struct txn_journal *journal, struct core_fault *error) {
    const struct demand_cell *cell;
    TRY(demand_graph_get(self, input, &cell, error));
    struct port_option head = cell->state.links.head;
    struct cell_state *reader;
    TRY(demand_graph_edit(self, port_reader(port), journal, &reader, error));
    reader->links.inputs.at[port_index(port)] = (struct edges_edge_option){true, {input, {}, head}};
    if (head.some) {
        struct edges_edge *old;
        TRY(demand_graph_neighbour(self, head.value, journal, &old, error));
        old->prev = (struct port_option){true, port};
    }
    struct cell_state *input_cell;
    TRY(demand_graph_edit(self, input, journal, &input_cell, error));
    input_cell->links.head = (struct port_option){true, port};
    TRY(demand_graph_get(self, port_reader(port), &cell, error));
    if (cell->state.links.proven != 0 && port_index(port) == 0)
        TRY(demand_graph_proof(self, input, true, journal, error));
    return true;
}

// edges.rs:129-153
bool demand_graph_unlink(struct demand_graph *self, struct port port, struct txn_journal *journal,
                         struct demand_cell_id *out, struct core_fault *error) {
    struct edges_edge edge;
    TRY(demand_graph_edge(self, port, &edge, error));
    if (edge.prev.some) {
        struct edges_edge *prev;
        TRY(demand_graph_neighbour(self, edge.prev.value, journal, &prev, error));
        prev->next = edge.next;
    } else {
        struct cell_state *input_cell;
        TRY(demand_graph_edit(self, edge.input, journal, &input_cell, error));
        input_cell->links.head = edge.next;
    }
    if (edge.next.some) {
        struct edges_edge *next;
        TRY(demand_graph_neighbour(self, edge.next.value, journal, &next, error));
        next->prev = edge.prev;
    }
    struct cell_state *reader;
    TRY(demand_graph_edit(self, port_reader(port), journal, &reader, error));
    reader->links.inputs.at[port_index(port)] = (struct edges_edge_option){};
    const struct demand_cell *cell;
    TRY(demand_graph_get(self, port_reader(port), &cell, error));
    if (cell->state.links.proven != 0 && port_index(port) == 0)
        TRY(demand_graph_proof(self, edge.input, false, journal, error));
    *out = edge.input;
    return true;
}

// edges.rs:155-174
bool demand_graph_retire(struct demand_graph *self, struct demand_cell_id_list *work,
                         struct txn_journal *journal, struct core_fault *error) {
    struct demand_cell_id *popped;
    while ((popped = POP(work))) {
        struct demand_cell_id id = *popped;
        const struct demand_cell *cell;
        TRY(demand_graph_get(self, id, &cell, error));
        if (!cell->expr.some || !cell_state_unused(&cell->state))
            continue;
        struct edges_edge_option_x2 inputs = cell->state.links.inputs;
        struct cell_state *state;
        TRY(demand_graph_edit(self, id, journal, &state, error));
        state->committed = (struct memo_option){};
        for (size_t index = 0; index < 2; index++) {
            if (inputs.at[index].some) {
                struct demand_cell_id input;
                TRY(demand_graph_unlink(self, port_new(id, index), journal, &input, error));
                TRY(demand_push_demand_cell_id(work, input, error));
            }
        }
    }
    return true;
}

// edges.rs:178-187
static struct bool_option demand_turn_known_live(const struct demand_turn *self,
                                                 const struct demand_graph *graph, struct demand_cell_id id) {
    if (id.value >= graph->cells.count)
        return (struct bool_option){};
    const struct demand_cell *cell = &graph->cells.at[id.value];
    if (cell->state.links.proven != 0)
        return (struct bool_option){true, true};
    if (cell->live.some && journal_revision_equal(cell->live.value.first, self->revision))
        return (struct bool_option){true, cell->live.value.second};
    return (struct bool_option){};
}

// One live reader suffices. Prove a guarded path from its root inward before testing equality here, even
// when this cell has many readers.
// edges.rs:191-260
bool demand_turn_live(struct demand_turn *self, struct demand_graph *graph, struct demand_cell_id id,
                      bool *out, struct core_fault *error) {
    struct bool_option known = demand_turn_known_live(self, graph, id);
    if (known.some) {
        *out = known.value;
        return true;
    }
    const struct demand_cell *cell;
    TRY(demand_graph_get(graph, id, &cell, error));
    struct port_option head = cell->state.links.head;
    if (!head.some) {
        edges_cell_at(graph, id)->live =
            (struct journal_revision_bool_pair_option){true, {self->revision, false}};
        *out = false;
        return true;
    }
    // Reverse paths belong to the last committed DAG. Walking one is
    // scheduler work and does not consume the evaluator's call depth.
    if (self->traversal == UINT64_MAX)
        return edges_fault(error, CORE_FAULT_RESOURCE_EXHAUSTED);
    self->traversal += 1;
    struct dedup_stamp_u64_pair visiting = {self->stamp, self->traversal};
    edges_cell_at(graph, id)->visiting = visiting;
    struct demand_cell_id_port_option_pair_list path = {};
    TRY(demand_push_demand_cell_id_port_option_pair(&path, (struct demand_cell_id_port_option_pair){id, head},
                                                    error));
    for (;;) {
        if (!path.count)
            return edges_fault(error, CORE_FAULT_INVALID_PLAN);
        struct demand_cell_id_port_option_pair *top = &path.at[path.count - 1];
        struct demand_cell_id cell_id = top->first;
        struct port_option *next = &top->second;
        bool live = false;
        if (next->some) {
            struct port port = next->value;
            struct demand_cell_id reader_id = port_reader(port);
            struct bool_option reader_known = demand_turn_known_live(self, graph, reader_id);
            if (!reader_known.some) {
                if (reader_id.value >= graph->cells.count)
                    return edges_fault(error, CORE_FAULT_OUT_OF_BOUNDS);
                struct demand_cell *reader = &graph->cells.at[reader_id.value];
                if (dedup_stamp_equal(reader->visiting.first, visiting.first)
                    && reader->visiting.second == visiting.second)
                    return edges_fault(error, CORE_FAULT_CYCLE_DETECTED);
                reader->visiting = visiting;
                struct demand_cell_id_port_option_pair frame = {reader_id, reader->state.links.head};
                TRY(demand_push_demand_cell_id_port_option_pair(&path, frame, error));
                continue;
            }
            if (reader_known.value) {
                if (port_index(port) == 0) {
                    live = true;
                } else {
                    const struct demand_cell *reader_cell;
                    TRY(demand_graph_get(graph, reader_id, &reader_cell, error));
                    if (!reader_cell->expr.some)
                        return edges_fault(error, CORE_FAULT_INVALID_PLAN);
                    struct demand_expr expr = reader_cell->expr.value;
                    struct core_demand_sample first;
                    TRY(demand_turn_pull(self, graph, demand_expr_first(expr), 0, &first, error));
                    struct demand_cell_id_option second;
                    TRY(demand_expr_second(expr, first.value, &second, error));
                    live = second.some && demand_cell_id_equal(second.value, cell_id);
                }
            }
            if (!live) {
                struct edges_edge edge;
                TRY(demand_graph_edge(graph, port, &edge, error));
                *next = edge.next;
                continue;
            }
        }
        edges_cell_at(graph, cell_id)->live =
            (struct journal_revision_bool_pair_option){true, {self->revision, live}};
        path.count--;
        if (!path.count) {
            *out = live;
            return true;
        }
    }
}

// edges.rs:262-273
bool demand_turn_mark(struct demand_turn *self, struct demand_graph *graph, struct demand_cell_id id,
                      struct core_fault *error) {
    struct demand_cell *cell = edges_cell_at(graph, id);
    if (!journal_revision_equal(cell->frontier, self->revision)) {
        TRY(demand_push_demand_cell_id(&self->frontier, id, error));
        cell->frontier = self->revision;
    }
    return true;
}

// edges.rs:275-282
bool demand_turn_readers(struct demand_turn *self, struct demand_graph *graph, struct demand_cell_id id,
                         struct core_fault *error) {
    struct port_option port = edges_cell_at(graph, id)->state.links.head;
    while (port.some) {
        TRY(demand_turn_mark(self, graph, port_reader(port.value), error));
        struct edges_edge edge;
        TRY(demand_graph_edge(graph, port.value, &edge, error));
        port = edge.next;
    }
    return true;
}

// Remove obsolete links before installing the final DAG. An old operand can become a reader of its old
// caller when a guard changes direction.
// edges.rs:286-334
bool demand_turn_reconcile(struct demand_turn *self, struct demand_graph *graph, struct txn_journal *journal,
                           struct core_fault *error) {
    EACH (c, self->candidates) {
        if (!journal_revision_equal(c->verified, self->revision))
            continue;
        if (!c->memo.some)
            return edges_fault(error, CORE_FAULT_INVALID_PLAN);
        struct demand_read_option_x2 reads = c->memo.value.reads;
        const struct demand_cell *cell;
        TRY(demand_graph_get(graph, c->id, &cell, error));
        // The inputs are read before any of them is unlinked.
        struct edges_edge_option_x2 inputs = cell->state.links.inputs;
        for (size_t index = 0; index < 2; index++) {
            struct edges_edge_option edge = inputs.at[index];
            struct demand_read_option read = reads.at[index];
            if (edge.some && (!read.some || !demand_cell_id_equal(edge.value.input, read.value.id))) {
                struct demand_cell_id input;
                TRY(demand_graph_unlink(graph, port_new(c->id, index), journal, &input, error));
                TRY(demand_push_demand_cell_id(&self->released, input, error));
            }
        }
    }
    EACH (c, self->candidates) {
        if (!journal_revision_equal(c->verified, self->revision))
            continue;
        if (!c->memo.some)
            return edges_fault(error, CORE_FAULT_INVALID_PLAN);
        struct demand_read_option_x2 reads = c->memo.value.reads;
        for (size_t index = 0; index < 2; index++) {
            struct demand_read_option read = reads.at[index];
            if (!read.some)
                continue;
            const struct demand_cell *cell;
            TRY(demand_graph_get(graph, c->id, &cell, error));
            if (!cell->state.links.inputs.at[index].some)
                TRY(demand_graph_link(graph, port_new(c->id, index), read.value.id, journal, error));
        }
    }
    return demand_graph_retire(graph, &self->released, journal, error);
}
