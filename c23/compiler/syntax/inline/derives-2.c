// contract/syntax/src/inline/derives.rs
#include "../syntax.h"

enum : size_t { MAX_DERIVE_DEPTH = 100 };
enum : size_t { MAX_DERIVE_NODES = 4096 };
enum : uint8_t { READ_MASK = 3 };
enum : uint8_t { ALWAYS_BIT = 4 };

static bool derives_cx_place_lets(const struct derives_cx *self, const struct expr *e,
                                  struct size_list *bound, size_t depth, size_t *nodes,
                                  struct size_expr_pair_list *out, struct syntax_error *error);
static bool derives_cx_wrap_lets(const struct derives_cx *self, struct size_expr_pair_list lets,
                                 struct expr body, struct syntax_span span, struct expr *out,
                                 struct syntax_error *error);
static bool derives_cx_place_parts(const struct derives_cx *self, const struct expr *e,
                                   struct size_list *bound, size_t depth, size_t *nodes, struct expr *out,
                                   struct syntax_error *error);
static bool derives_cx_place_binary(const struct derives_cx *self, enum bin_op op, const struct expr *a,
                                    const struct expr *b, struct syntax_span span, bool sometimes,
                                    struct size_list *bound, size_t depth, size_t *nodes, struct expr *out,
                                    struct syntax_error *error);
static bool derives_cx_place_ternary(const struct derives_cx *self, const struct expr *c,
                                     const struct expr *a, const struct expr *b, struct syntax_span span,
                                     struct size_list *bound, size_t depth, size_t *nodes, struct expr *out,
                                     struct syntax_error *error);
static bool derives_cx_place_match(const struct derives_cx *self, const struct expr *e,
                                   struct size_list *bound, size_t depth, size_t *nodes, struct expr *out,
                                   struct syntax_error *error);
static bool derives_cx_place_children(const struct derives_cx *self, const struct expr *e,
                                      struct size_list *bound, size_t depth, size_t *nodes, struct expr *out,
                                      struct syntax_error *error);
static bool derives_cx_place_enum_match(const struct derives_cx *self, const struct expr *subject,
                                        const struct outcome_subject *outcome,
                                        struct enum_match_arm_list arms, struct syntax_span span,
                                        struct size_list *bound, size_t depth, size_t *nodes,
                                        struct expr *out, struct syntax_error *error);

// Whether `bound` holds the derive `d`.
static bool bound_has(const struct size_list *bound, size_t d) {
    for (uint32_t i = 0; i < bound->count; i++)
        if (bound->at[i] == d)
            return true;
    return false;
}

// Orders derives by their rank, the key of the stable sort in `place_lets`.
static int by_rank(void *context, const void *a, const void *b) {
    const struct size_list *rank = context;
    size_t x = rank->at[*(const size_t *)a], y = rank->at[*(const size_t *)b];
    return x < y ? -1 : x > y;
}

struct place_children_cx {
    const struct derives_cx *self;
    struct size_list *bound;
    size_t depth;
    size_t *nodes;
};

static bool place_child(void *context, const struct expr *child, struct expr *out,
                        struct syntax_error *error) {
    struct place_children_cx *cx = context;
    return derives_cx_place(cx->self, child, cx->bound, false, cx->depth, cx->nodes, out, error);
}

// derives.rs:419-429
void derives_branches(struct derives_summary *out, const struct derives_summary *a,
                      const struct derives_summary *b) {
    derives_summary_add_sometimes(out, a);
    derives_summary_add_sometimes(out, b);
    struct u8_list *mine = derives_summary_as_mut_slice(out);
    struct u8_list left = derives_summary_as_slice(a), right = derives_summary_as_slice(b);
    for (uint32_t i = 0; i < mine->count && i < left.count && i < right.count; i++)
        mine->at[i] |= (left.at[i] & right.at[i]) & ALWAYS_BIT;
}

// derives.rs:442-451
struct syntax_error derives_cx_too_deep(const struct derives_cx *self, struct syntax_span span) {
    return (struct syntax_error){
        TEXT("syntax-derive-depth"),
        format("derives in `{}` expand more than {} levels deep: shorten the chain or lift shared derives to "
               "the "
               "parent",
               self->component, MAX_DERIVE_DEPTH),
        span,
    };
}

// derives.rs:453-462
struct syntax_error derives_cx_too_large(const struct derives_cx *self, struct syntax_span span) {
    return (struct syntax_error){
        TEXT("syntax-derive-size"),
        format("derives in `{}` expand past {} expressions: reduce repeated conditional reads or lift shared "
               "derives "
               "to the parent",
               self->component, MAX_DERIVE_NODES),
        span,
    };
}

// derives.rs:464-512
// `e` with every derive it reads resolved; `bound` are the derives an enclosing `let` binds. `whole` is
// true where no enclosing part of the same body always evaluates `e`: only there can a derive first qualify
// to be bound.
bool derives_cx_place(const struct derives_cx *self, const struct expr *e, struct size_list *bound,
                      bool whole, size_t depth, size_t *nodes, struct expr *out, struct syntax_error *error) {
    // The span of the first part placed whole, where the `let`s go.
    bool has_site = whole;
    struct syntax_span site = expr_span(e);
    // Chase direct derive aliases iteratively, so alias chains take no native stack frames.
    if (self->resolve) {
        while (e->kind == EXPR_IDENT) {
            size_t *d = slice_size_map_get(self->indices, e->ident.name);
            if (!d)
                break;
            if (bound_has(bound, *d))
                return derives_cx_counted(self, e, nodes, out, error);
            e = &self->bodies.at[*d];
            whole = true;
            if (!has_site) {
                site = expr_span(e);
                has_site = true;
            }
        }
    }
    if (depth > MAX_DERIVE_DEPTH) {
        *error = derives_cx_too_deep(self, expr_span(e));
        return false;
    }
    *nodes += 1;
    if (*nodes > MAX_DERIVE_NODES) {
        *error = derives_cx_too_large(self, expr_span(e));
        return false;
    }
    struct size_expr_pair_list lets = {};
    if (whole && !derives_cx_place_lets(self, e, bound, depth, nodes, &lets, error))
        return false;
    size_t next_depth = depth + lets.count + 1;
    struct expr body;
    bool placed = derives_cx_place_parts(self, e, bound, next_depth, nodes, &body, error);
    bound->count -= lets.count;
    if (!placed)
        return false;
    return derives_cx_wrap_lets(self, lets, body, site, out, error);
}

// derives.rs:516-522
bool derives_cx_counted(const struct derives_cx *self, const struct expr *e, size_t *nodes, struct expr *out,
                        struct syntax_error *error) {
    *nodes += 1;
    if (*nodes > MAX_DERIVE_NODES) {
        *error = derives_cx_too_large(self, expr_span(e));
        return false;
    }
    *out = expr_clone(e);
    return true;
}

// derives.rs:527-562
// The derives `e` always reads twice or more, each placed and bound (pushed on `bound`) for a
// `let` around `e`.
static bool derives_cx_place_lets(const struct derives_cx *self, const struct expr *e,
                                  struct size_list *bound, size_t depth, size_t *nodes,
                                  struct size_expr_pair_list *out, struct syntax_error *error) {
    struct derives_summary s = derives_summarize(e, self->indices, self->summaries);
    struct u8_list reads = derives_summary_as_slice(&s);
    struct size_list shared = {};
    for (size_t d = 0; d < reads.count; d++) {
        uint8_t v = reads.at[d];
        if ((v & READ_MASK) >= 2 && (v & ALWAYS_BIT) != 0 && !bound_has(bound, d))
            PUSH(&shared, d);
    }
    struct size_list rank = self->rank;
    SORT_WITH(&shared, by_rank, &rank);
    if (depth + shared.count > MAX_DERIVE_DEPTH) {
        *error = derives_cx_too_deep(self, expr_span(e));
        return false;
    }
    *nodes += shared.count;
    if (*nodes > MAX_DERIVE_NODES) {
        *error = derives_cx_too_large(self, expr_span(e));
        return false;
    }
    for (uint32_t k = 0; k < shared.count; k++) {
        size_t d = shared.at[k];
        struct expr value;
        if (self->resolve) {
            if (!derives_cx_place(self, &self->bodies.at[d], bound, true, depth + k + 1, nodes, &value,
                                  error))
                return false;
        } else {
            value = expr_clone(&self->bodies.at[d]);
        }
        PUSH(out, {d, value});
        PUSH(bound, d);
    }
    return true;
}

// derives.rs:566-581
// `body` inside a `let` for each of `lets`, the first outermost.
static bool derives_cx_wrap_lets(const struct derives_cx *self, struct size_expr_pair_list lets,
                                 struct expr body, struct syntax_span span, struct expr *out,
                                 struct syntax_error *error) {
    (void)error;
    struct expr result = body;
    EACH_BACK (let, lets)
        result =
            (struct expr){EXPR_LET, .let = {self->names.at[let->first], BOX(let->second), BOX(result), span}};
    *out = result;
    return true;
}

// derives.rs:585-628
// `place`'s parts of `e`, `depth` levels down.
static bool derives_cx_place_parts(const struct derives_cx *self, const struct expr *e,
                                   struct size_list *bound, size_t depth, size_t *nodes, struct expr *out,
                                   struct syntax_error *error) {
    switch (e->kind) {
    case EXPR_IDENT:
        *out = expr_clone(e);
        return true;
    // `and`/`or`: the right is evaluated only sometimes.
    case EXPR_BINARY:
        return derives_cx_place_binary(self, e->binary.op, e->binary.left, e->binary.right, e->binary.span,
                                       e->binary.op == BIN_OP_AND || e->binary.op == BIN_OP_OR, bound, depth,
                                       nodes, out, error);
    case EXPR_TERNARY:
        return derives_cx_place_ternary(self, e->ternary.condition, e->ternary.yes, e->ternary.no,
                                        e->ternary.span, bound, depth, nodes, out, error);
    case EXPR_MATCH:
        return derives_cx_place_match(self, e, bound, depth, nodes, out, error);
    case EXPR_ENUM_MATCH:
        return derives_cx_place_enum_match(self, e->enum_match.subject, e->enum_match.outcome,
                                           e->enum_match.arms, e->enum_match.span, bound, depth, nodes, out,
                                           error);
    // Evaluated once per item, perhaps never: a part of its own.
    case EXPR_ARROW: {
        struct expr body;
        if (!derives_cx_place(self, e->arrow.body, bound, true, depth, nodes, &body, error))
            return false;
        *out =
            (struct expr){EXPR_ARROW, .arrow = {slice_list_clone(e->arrow.params), BOX(body), e->arrow.span}};
        return true;
    }
    default:
        return derives_cx_place_children(self, e, bound, depth, nodes, out, error);
    }
}

// derives.rs:632-646
static bool derives_cx_place_binary(const struct derives_cx *self, enum bin_op op, const struct expr *a,
                                    const struct expr *b, struct syntax_span span, bool sometimes,
                                    struct size_list *bound, size_t depth, size_t *nodes, struct expr *out,
                                    struct syntax_error *error) {
    struct expr left, right;
    if (!derives_cx_place(self, a, bound, false, depth, nodes, &left, error))
        return false;
    if (!derives_cx_place(self, b, bound, sometimes, depth, nodes, &right, error))
        return false;
    *out = (struct expr){EXPR_BINARY, .binary = {op, BOX(left), BOX(right), span}};
    return true;
}

// derives.rs:650-664
static bool derives_cx_place_ternary(const struct derives_cx *self, const struct expr *c,
                                     const struct expr *a, const struct expr *b, struct syntax_span span,
                                     struct size_list *bound, size_t depth, size_t *nodes, struct expr *out,
                                     struct syntax_error *error) {
    struct expr condition, yes, no;
    if (!derives_cx_place(self, c, bound, false, depth, nodes, &condition, error))
        return false;
    if (!derives_cx_place(self, a, bound, true, depth, nodes, &yes, error))
        return false;
    if (!derives_cx_place(self, b, bound, true, depth, nodes, &no, error))
        return false;
    *out = (struct expr){EXPR_TERNARY, .ternary = {BOX(condition), BOX(yes), BOX(no), span}};
    return true;
}

// derives.rs:667-694
static bool derives_cx_place_match(const struct derives_cx *self, const struct expr *e,
                                   struct size_list *bound, size_t depth, size_t *nodes, struct expr *out,
                                   struct syntax_error *error) {
    struct expr subject, some, none;
    if (!derives_cx_place(self, e->match.subject, bound, false, depth, nodes, &subject, error))
        return false;
    if (!derives_cx_place(self, e->match.some, bound, true, depth, nodes, &some, error))
        return false;
    if (!derives_cx_place(self, e->match.none, bound, true, depth, nodes, &none, error))
        return false;
    *out =
        (struct expr){EXPR_MATCH, .match = {BOX(subject), e->match.var, BOX(some), BOX(none), e->match.span}};
    return true;
}

// derives.rs:697-707
static bool derives_cx_place_children(const struct derives_cx *self, const struct expr *e,
                                      struct size_list *bound, size_t depth, size_t *nodes, struct expr *out,
                                      struct syntax_error *error) {
    struct place_children_cx cx = {self, bound, depth, nodes};
    return derives_try_map_children(e, place_child, &cx, out, error);
}

// derives.rs:711-747
static bool derives_cx_place_enum_match(const struct derives_cx *self, const struct expr *subject,
                                        const struct outcome_subject *outcome,
                                        struct enum_match_arm_list arms, struct syntax_span span,
                                        struct size_list *bound, size_t depth, size_t *nodes,
                                        struct expr *out, struct syntax_error *error) {
    struct expr placed_subject;
    if (!derives_cx_place(self, subject, bound, false, depth, nodes, &placed_subject, error))
        return false;
    struct outcome_subject *placed_outcome = nullptr;
    if (outcome) {
        placed_outcome = NEW(struct outcome_subject);
        placed_outcome->name = outcome->name;
        placed_outcome->is_mutation = outcome->is_mutation;
        if (outcome->gate) {
            struct expr gate;
            if (!derives_cx_place(self, outcome->gate, bound, false, depth, nodes, &gate, error))
                return false;
            placed_outcome->gate = BOX(gate);
        }
    }
    struct enum_match_arm_list placed = {};
    EACH (arm, arms) {
        struct expr body;
        if (!derives_cx_place(self, &arm->body, bound, true, depth, nodes, &body, error))
            return false;
        PUSH(&placed, {match_pattern_clone(&arm->pattern), body, arm->span});
    }
    *out = (struct expr){EXPR_ENUM_MATCH, .enum_match = {BOX(placed_subject), placed_outcome, placed, span}};
    return true;
}
