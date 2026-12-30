// contract/syntax/src/inline/derives.rs
#include "../syntax.h"

enum : size_t { MAX_DERIVE_DEPTH = 100 };
enum : size_t { MAX_DERIVE_NODES = 4096 };
enum : uint8_t { READ_MASK = 3 };
enum : uint8_t { ALWAYS_BIT = 4 };

static bool derives_share_props_trivial(const struct expr *e, struct slice_set names);
static void derives_summarize_into(const struct expr *e, struct slice_size_map indices,
                                   struct derives_summary_list summaries, struct derives_summary *out);

// derives.rs:28-105
bool derives_resolved_derives(const struct ast_component *c, struct ast_binding_ref_expr_pair_list *out,
                              struct syntax_error *error) {
    struct slice_size_map indices = {};
    for (uint32_t i = 0; i < c->derives.count; i++) {
        const struct ast_binding *derive = &c->derives.at[i];
        if (slice_size_map_has(indices, derive->name))
            return inline_err(TEXT("type-duplicate-name"), format("`{}` declared twice", derive->name),
                              derive->span, error);
        slice_size_map_put(&indices, derive->name, i);
    }
    if (c->derives.count == 0) {
        *out = (struct ast_binding_ref_expr_pair_list){};
        return true;
    }
    // Binders renamed apart first, so a `let` placed inside a `match` arm
    // can never capture a name its value reads.
    uint32_t fresh = 0;
    struct expr_list bodies = {};
    for (uint32_t i = 0; i < c->derives.count; i++)
        PUSH(&bodies, derives_freshen(&c->derives.at[i].expr, &fresh));
    struct size_set_list reads = {};
    for (uint32_t i = 0; i < bodies.count; i++) {
        struct size_set out_reads = {};
        derives_dependencies(&bodies.at[i], indices, &out_reads);
        PUSH(&reads, out_reads);
    }
    struct size_list order = {};
    struct u8_list state = {};
    for (uint32_t i = 0; i < c->derives.count; i++)
        PUSH(&state, 0);
    for (size_t i = 0; i < c->derives.count; i++)
        TRY(derives_visit(i, c, reads, &state, &order, error));
    struct size_list rank = {};
    for (uint32_t at = 0; at < order.count; at++)
        PUSH(&rank, 0);
    for (uint32_t at = 0; at < order.count; at++)
        rank.at[order.at[at]] = at;
    // Each derive's evaluation in summary, dependencies first.
    size_t n = c->derives.count;
    struct derives_summary_list summaries = {};
    for (size_t i = 0; i < n; i++)
        PUSH(&summaries, derives_summary_new(n));
    for (uint32_t k = 0; k < order.count; k++) {
        size_t i = order.at[k];
        summaries.at[i] = derives_summarize(&bodies.at[i], indices, summaries);
    }
    struct slice_list names = {};
    for (uint32_t i = 0; i < c->derives.count; i++)
        PUSH(&names, c->derives.at[i].name);
    struct derives_cx cx = {
        .component = c->name,
        .indices = indices,
        .names = names,
        .bodies = bodies,
        .summaries = summaries,
        .rank = rank,
        .resolve = true,
    };
    struct slice_set read = derives_read_outside_derives(c, indices);
    struct bool_list reachable = {};
    for (uint32_t i = 0; i < c->derives.count; i++)
        PUSH(&reachable, slice_set_has(read, c->derives.at[i].name));
    for (uint32_t k = order.count; k-- > 0;) {
        size_t i = order.at[k];
        if (reachable.at[i]) {
            EACH (dependency, reads.at[i])
                reachable.at[*dependency] = true;
        }
    }
    struct ast_binding_ref_expr_pair_list result = {};
    for (uint32_t i = 0; i < c->derives.count; i++) {
        if (!reachable.at[i])
            continue;
        size_t nodes = 0;
        struct size_list bound = {};
        struct expr placed;
        TRY(derives_cx_place(&cx, &bodies.at[i], &bound, true, 0, &nodes, &placed, error));
        PUSH(&result, {&c->derives.at[i], placed});
    }
    *out = result;
    return true;
}

// derives.rs:107-126
bool derives_expr_mentions_free(const struct expr *expr, struct slice_set names) {
    if (names.count == 0)
        return false;
    if (expr->kind == EXPR_IDENT)
        return slice_set_has(names, expr->ident.name);
    EACH (operand, expr_scoped_operands(expr)) {
        bool shadowed = false;
        EACH (bound, binds_iter(operand->second))
            shadowed |= slice_set_has(names, *bound);
        struct slice_set remaining = names;
        if (shadowed) {
            remaining = (struct slice_set){};
            EACH (name, names) {
                if (!binds_contains(operand->second, *name))
                    PUSH(&remaining, *name);
            }
        }
        if (derives_expr_mentions_free(operand->first, remaining))
            return true;
    }
    return false;
}

// A callback can reload even a scalar prop for every item. Ignore reads
// that placement already bound outside the callback in this derive.
static bool derives_loads(const struct expr *e, struct slice prop, bool repeated) {
    if (e->kind == EXPR_IDENT)
        return repeated && slice_equal(e->ident.name, prop);
    repeated = repeated || e->kind == EXPR_ARROW;
    EACH (operand, expr_scoped_operands(e)) {
        if (!binds_contains(operand->second, prop) && derives_loads(operand->first, prop, repeated))
            return true;
    }
    return false;
}

// derives.rs:130-140
bool derives_callback_loads(const struct expr *e, struct slice prop) {
    return derives_loads(e, prop, false);
}

// derives.rs:143-151
bool derives_may_spend_list_steps(const struct expr *e) {
    EACH (node, expr_walk(e)) {
        const struct expr *call = *node;
        if (call->kind == EXPR_CALL
            && !slice_in(call->call.name, "floor", "ceil", "round", "min", "max", "sin", "cos"))
            return true;
    }
    return false;
}

// derives.rs:158-189
bool derives_share_props(const struct expr *e, struct slice_set names, struct slice component,
                         struct expr *out, struct syntax_error *error) {
    if (names.count == 0 || derives_share_props_trivial(e, names)) {
        *out = expr_clone(e);
        return true;
    }
    size_t n = names.count;
    struct slice_size_map indices = {};
    struct slice_list names_list = {};
    uint32_t i = 0;
    EACH (name, names) {
        slice_size_map_put(&indices, *name, i++);
        PUSH(&names_list, *name);
    }
    struct derives_summary_list summaries = {};
    for (size_t k = 0; k < n; k++)
        PUSH(&summaries, derives_summary_new(n));
    uint32_t fresh = 0;
    struct expr freshened = derives_freshen(e, &fresh);
    struct expr_list bodies = {};
    EACH (name, names)
        PUSH(&bodies, ((struct expr){EXPR_IDENT, .ident = {*name, expr_span(&freshened)}}));
    struct size_list rank = {};
    for (size_t k = 0; k < n; k++)
        PUSH(&rank, k);
    struct derives_cx cx = {
        .component = component,
        .indices = indices,
        .names = names_list,
        .bodies = bodies,
        .summaries = summaries,
        .rank = rank,
        .resolve = false,
    };
    size_t nodes = 0;
    struct size_list bound = {};
    return derives_cx_place(&cx, &freshened, &bound, true, 0, &nodes, out, error);
}

// derives.rs:193-232
// Depth-first dependency order (dependencies first); a cycle is refused
// at the derive where it closes. Iterative so long chains fit a small stack.
bool derives_visit(size_t start, const struct ast_component *c, struct size_set_list reads,
                   struct u8_list *state, struct size_list *order, struct syntax_error *error) {
    if (state->at[start] == 2)
        return true;
    state->at[start] = 1;
    // The stack holds each node and how many of its reads are already visited.
    struct size_list stack = {};
    struct size_list visited = {};
    PUSH(&stack, start);
    PUSH(&visited, 0);
    while (stack.count) {
        size_t node = *LAST(stack);
        size_t *position = LAST(visited);
        if (*position < reads.at[node].count) {
            size_t dep = reads.at[node].at[(*position)++];
            if (state->at[dep] == 2)
                continue;
            if (state->at[dep] == 1)
                return inline_err(TEXT("type-derive-cycle"),
                                  format("cannot resolve `{}`: it depends on itself through other derives",
                                         c->derives.at[dep].name),
                                  c->derives.at[dep].span, error);
            state->at[dep] = 1;
            PUSH(&stack, dep);
            PUSH(&visited, 0);
        } else {
            POP(&stack);
            POP(&visited);
            state->at[node] = 2;
            PUSH(order, node);
        }
    }
    return true;
}

// Skip placement only when no binder needs freshening, no prop needs a
// shared value and the original expression fits both placement budgets.
static bool derives_trivial_walk(const struct expr *e, struct slice_set names, struct slice_set *seen,
                                 size_t depth, size_t *nodes) {
    if (depth > MAX_DERIVE_DEPTH)
        return false;
    *nodes += 1;
    if (*nodes > MAX_DERIVE_NODES)
        return false;
    switch (e->kind) {
    case EXPR_MATCH:
    case EXPR_ENUM_MATCH:
    case EXPR_ARROW:
        return false;
    case EXPR_IDENT:
        // The first read of a prop; a second read of it is not trivial.
        if (slice_set_has(names, e->ident.name))
            return slice_set_add(seen, e->ident.name);
        break;
    default:
        break;
    }
    EACH (child, expr_operands(e)) {
        if (!derives_trivial_walk(*child, names, seen, depth + 1, nodes))
            return false;
    }
    return true;
}

// derives.rs:236-279
// Skip placement only when no binder needs freshening, no prop needs a shared value and the
// original expression fits both placement budgets.
static bool derives_share_props_trivial(const struct expr *e, struct slice_set names) {
    struct slice_set seen = {};
    size_t nodes = 0;
    return derives_trivial_walk(e, names, &seen, 0, &nodes);
}

// derives.rs:314-320
struct derives_summary derives_summary_new(size_t n) {
    if (n <= 32)
        return (struct derives_summary){.kind = DERIVES_SUMMARY_INLINE, .inline_ = {.length = n}};
    struct u8_list heap = {};
    for (size_t i = 0; i < n; i++)
        PUSH(&heap, 0);
    return (struct derives_summary){.kind = DERIVES_SUMMARY_HEAP, .heap = heap};
}

// derives.rs:322-327
struct u8_list derives_summary_as_slice(const struct derives_summary *self) {
    if (self->kind == DERIVES_SUMMARY_HEAP)
        return self->heap;
    return (struct u8_list){.at = (uint8_t *)self->inline_.bytes.at, .count = self->inline_.length};
}

// derives.rs:329-334
struct u8_list *derives_summary_as_mut_slice(struct derives_summary *self) {
    struct u8_list *view = NEW(struct u8_list);
    if (self->kind == DERIVES_SUMMARY_HEAP)
        *view = self->heap;
    else
        *view = (struct u8_list){.at = self->inline_.bytes.at, .count = self->inline_.length};
    return view;
}

// derives.rs:336-342
void derives_summary_add(struct derives_summary *self, const struct derives_summary *other) {
    struct u8_list *mine = derives_summary_as_mut_slice(self);
    struct u8_list theirs = derives_summary_as_slice(other);
    for (uint32_t i = 0; i < mine->count && i < theirs.count; i++) {
        uint8_t reads = (mine->at[i] & READ_MASK) + (theirs.at[i] & READ_MASK);
        uint8_t always = (mine->at[i] | theirs.at[i]) & ALWAYS_BIT;
        mine->at[i] = (reads > 2 ? 2 : reads) | always;
    }
}

// derives.rs:345-350
void derives_summary_add_sometimes(struct derives_summary *self, const struct derives_summary *other) {
    struct u8_list *mine = derives_summary_as_mut_slice(self);
    struct u8_list theirs = derives_summary_as_slice(other);
    for (uint32_t i = 0; i < mine->count && i < theirs.count; i++) {
        uint8_t reads = (mine->at[i] & READ_MASK) + (theirs.at[i] & READ_MASK);
        mine->at[i] = (mine->at[i] & ALWAYS_BIT) | (reads > 2 ? 2 : reads);
    }
}

// derives.rs:354-358
struct derives_summary derives_summarize(const struct expr *e, struct slice_size_map indices,
                                         struct derives_summary_list summaries) {
    struct derives_summary out = derives_summary_new(summaries.count);
    derives_summarize_into(e, indices, summaries, &out);
    return out;
}

// derives.rs:360-415
static void derives_summarize_into(const struct expr *e, struct slice_size_map indices,
                                   struct derives_summary_list summaries, struct derives_summary *out) {
    switch (e->kind) {
    case EXPR_IDENT: {
        size_t *d = slice_size_map_get(indices, e->ident.name);
        if (d) {
            derives_summary_add(out, &summaries.at[*d]);
            uint8_t *slot = &derives_summary_as_mut_slice(out)->at[*d];
            uint8_t reads = (*slot & READ_MASK) + 1;
            *slot = (reads > 2 ? 2 : reads) | ALWAYS_BIT;
        }
        return;
    }
    case EXPR_BINARY: {
        if (e->binary.op != BIN_OP_AND && e->binary.op != BIN_OP_OR)
            break;
        derives_summarize_into(e->binary.left, indices, summaries, out);
        struct derives_summary right = derives_summarize(e->binary.right, indices, summaries);
        derives_summary_add_sometimes(out, &right);
        return;
    }
    case EXPR_TERNARY: {
        derives_summarize_into(e->ternary.condition, indices, summaries, out);
        struct derives_summary yes = derives_summarize(e->ternary.yes, indices, summaries);
        struct derives_summary no = derives_summarize(e->ternary.no, indices, summaries);
        derives_branches(out, &yes, &no);
        return;
    }
    case EXPR_MATCH: {
        derives_summarize_into(e->match.subject, indices, summaries, out);
        struct derives_summary some = derives_summarize(e->match.some, indices, summaries);
        struct derives_summary none = derives_summarize(e->match.none, indices, summaries);
        derives_branches(out, &some, &none);
        return;
    }
    case EXPR_ENUM_MATCH: {
        struct derives_summary subject = derives_summarize(e->enum_match.subject, indices, summaries);
        derives_summary_add(out, &subject);
        const struct outcome_subject *outcome = e->enum_match.outcome;
        if (outcome && outcome->gate) {
            struct derives_summary gate = derives_summarize(outcome->gate, indices, summaries);
            derives_summary_add(out, &gate);
        }
        EACH (arm, e->enum_match.arms) {
            struct derives_summary body = derives_summarize(&arm->body, indices, summaries);
            derives_summary_add_sometimes(out, &body);
        }
        return;
    }
    // A callback runs once per item, perhaps never (LLP 1017.003).
    case EXPR_ARROW: {
        struct derives_summary body = derives_summarize(e->arrow.body, indices, summaries);
        derives_summary_add_sometimes(out, &body);
        return;
    }
    default:
        break;
    }
    EACH (child, expr_operands(e))
        derives_summarize_into(*child, indices, summaries, out);
}
