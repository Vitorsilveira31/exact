// contract/syntax/src/dependencies.rs
#include "syntax.h"

struct free_search {
    bool (*calls)(void *context, struct slice, struct syntax_span);
    void *calls_context;
    bool (*hit)(void *context, struct slice);
    void *hit_context;
    struct slice_list bound;
};

static struct slice_syntax_span_pair_option first_free_walk(const struct expr *e,
                                                            struct free_search *search) {
    switch (e->kind) {
    case EXPR_IDENT:
        if (!slice_list_has(search->bound, e->ident.name) && search->hit(search->hit_context, e->ident.name))
            return (struct slice_syntax_span_pair_option){true, {e->ident.name, e->ident.span}};
        return (struct slice_syntax_span_pair_option){};
    case EXPR_CALL:
        if (!slice_list_has(search->bound, e->call.name)
            && search->calls(search->calls_context, e->call.name, e->call.span))
            return (struct slice_syntax_span_pair_option){true, {e->call.name, e->call.span}};
        break;
    default:
        break;
    }
    EACH (operand, expr_scoped_operands(e)) {
        uint32_t depth = search->bound.count;
        EXTEND(&search->bound, binds_iter(operand->second));
        struct slice_syntax_span_pair_option found = first_free_walk(operand->first, search);
        search->bound.count = depth;
        if (found.some)
            return found;
    }
    return (struct slice_syntax_span_pair_option){};
}

// dependencies.rs:8-38
// A `let`, `match` or arrow parameter hides a name only inside its body.
struct slice_syntax_span_pair_option dependencies_first_free(
    const struct expr *e, bool (*calls)(void *context, struct slice, struct syntax_span), void *calls_context,
    bool (*hit)(void *context, struct slice), void *hit_context) {
    struct free_search search = {calls, calls_context, hit, hit_context, {}};
    return first_free_walk(e, &search);
}

static bool no_call(void *context, struct slice name, struct syntax_span span) {
    (void)context;
    (void)name;
    (void)span;
    return false;
}

static struct bool_list falses(uint32_t count) {
    struct bool_list out = {};
    for (uint32_t i = 0; i < count; i++)
        PUSH(&out, false);
    return out;
}

static bool contains_index(struct size_list list, size_t index) {
    EACH (item, list)
        if (*item == index)
            return true;
    return false;
}

struct read_collector {
    struct slice_size_map index;
    struct size_list *out;
};

static bool collect_read(void *context, struct slice name) {
    struct read_collector *collector = context;
    const size_t *found = slice_size_map_get(collector->index, name);
    if (found)
        PUSH(collector->out, *found);
    return false;
}

// dependencies.rs:50-57
struct binding_dependencies binding_dependencies_new(struct ast_binding_list bindings) {
    struct slice_size_map index = {};
    for (uint32_t i = 0; i < bindings.count; i++)
        slice_size_map_put(&index, bindings.at[i].name, i);
    return binding_dependencies_resolve(bindings, index);
}

// dependencies.rs:59-79
struct binding_dependencies binding_dependencies_resolve(struct ast_binding_list bindings,
                                                         struct slice_size_map index) {
    struct size_list_list reads = {};
    EACH (binding, bindings) {
        struct size_list out = {};
        struct read_collector collector = {index, &out};
        dependencies_first_free(&binding->expr, no_call, nullptr, collect_read, &collector);
        PUSH(&reads, out);
    }
    struct bool_list seen = falses(bindings.count);
    struct size_list order = {};
    for (uint32_t i = 0; i < bindings.count; i++)
        dependencies_visit(i, reads, &seen, &order);
    return (struct binding_dependencies){reads, order};
}

struct cycle_marks {
    const struct binding_dependencies *self;
    struct bool_list *cyclic;
};

static void mark_cycle(void *context, struct size_list *group) {
    struct cycle_marks *marks = context;
    size_t first = group->at[0];
    if (group->count > 1 || contains_index(marks->self->reads.at[first], first))
        EACH (i, *group)
            marks->cyclic->at[*i] = true;
}

// dependencies.rs:82-92
struct bool_list binding_dependencies_cyclic(const struct binding_dependencies *self) {
    struct bool_list cyclic = falses(self->reads.count);
    struct cycle_marks marks = {self, &cyclic};
    binding_dependencies_groups(self, mark_cycle, &marks);
    return cyclic;
}

// dependencies.rs:95-112
// Reverse traversal visits strongly connected groups, readers first.
void binding_dependencies_groups(const struct binding_dependencies *self,
                                 void (*emit)(void *context, struct size_list *), void *context) {
    uint32_t n = self->reads.count;
    struct size_list_list reverse = {};
    for (uint32_t i = 0; i < n; i++)
        PUSH(&reverse, {});
    for (uint32_t i = 0; i < n; i++)
        EACH (dep, self->reads.at[i])
            PUSH(&reverse.at[*dep], i);
    struct bool_list seen = falses(n);
    struct size_list group = {};
    EACH_BACK (item, self->order) {
        size_t start = *item;
        if (seen.at[start])
            continue;
        group.count = 0;
        dependencies_visit(start, reverse, &seen, &group);
        emit(context, &group);
    }
}

// dependencies.rs:115-132
void dependencies_visit(size_t start, struct size_list_list reads, struct bool_list *seen,
                        struct size_list *order) {
    if (seen->at[start])
        return;
    seen->at[start] = true;
    struct size_list nodes = {};
    struct size_list nexts = {};
    PUSH(&nodes, start);
    PUSH(&nexts, 0);
    while (nodes.count) {
        uint32_t top = nodes.count - 1;
        size_t node = nodes.at[top];
        if (nexts.at[top] < reads.at[node].count) {
            size_t dep = reads.at[node].at[nexts.at[top]++];
            if (!seen->at[dep]) {
                seen->at[dep] = true;
                PUSH(&nodes, dep);
                PUSH(&nexts, 0);
            }
        } else {
            POP(&nodes);
            POP(&nexts);
            PUSH(order, node);
        }
    }
}

static void append_group_reversed(void *context, struct size_list *group) {
    struct size_list *order = context;
    SORT(group, size_order);
    EACH_BACK (item, *group)
        PUSH(order, *item);
}

static bool is_later_name(void *context, struct slice name) {
    struct slice_size_map *index = context;
    return slice_size_map_has(*index, name);
}

// dependencies.rs:136-170
// The first declaration of a duplicate must stay first for its diagnostic, so the index keeps the
// lowest position of each name.
void dependencies_order_states(struct ast_component *c) {
    if (c->states.count < 2)
        return;
    struct slice_size_map index = {};
    bool forward = false;
    for (uint32_t i = c->states.count; i-- > 0;) {
        const struct ast_binding *state = &c->states.at[i];
        if (!forward && index.count)
            forward = dependencies_first_free(&state->expr, no_call, nullptr, is_later_name, &index).some;
        slice_size_map_put(&index, state->name, i);
    }
    if (!forward)
        return;

    struct binding_dependencies graph = binding_dependencies_resolve(c->states, index);
    struct size_list order = {};
    binding_dependencies_groups(&graph, append_group_reversed, &order);
    REVERSE(&order);
    struct ast_binding_list old = TAKE(&c->states);
    struct ast_binding_list states = {};
    EACH (i, order)
        PUSH(&states, old.at[*i]);
    c->states = states;
}
