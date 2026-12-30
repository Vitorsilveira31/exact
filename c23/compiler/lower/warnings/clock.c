// contract/lower/src/warnings/clock.rs
#include "../lower.h"

enum : uint8_t { TIME = 1 };
enum : uint8_t { CONST = 4 };
enum : uint8_t { UNSEEN = 8 };
enum : uint8_t { EPOCH = 16 };
static const uint8_t CLOCK_ALL_1[] = {TIME, CLOCK_SPAN, CONST, UNSEEN, EPOCH};
const struct u8_list CLOCK_ALL = {(void *)CLOCK_ALL_1, 5, 0};

// clock.rs:31-49
uint8_t clock_pair(enum bin_op op, uint8_t x, uint8_t y) {
    uint8_t join = x | y;
    if (x == y || y == CONST)
        join = x;
    else if (x == CONST)
        join = y;
    switch (op) {
    case BIN_OP_ADD:
        if ((x | y) == (TIME | EPOCH))
            return UNSEEN;
        if ((x | y) == (TIME | CLOCK_SPAN))
            return TIME;
        break;
    case BIN_OP_SUB:
        if (x == TIME)
            return y == TIME || y == UNSEEN ? CLOCK_SPAN : TIME;
        if (y == TIME)
            return TIME;
        break;
    default:
        break;
    }
    return join;
}

// clock.rs:53-61
uint8_t clock_arith(enum bin_op op, uint8_t a, uint8_t b) {
    uint8_t out = 0;
    EACH (x, CLOCK_ALL) {
        if (!(a & *x))
            continue;
        EACH (y, CLOCK_ALL) {
            if (!(b & *y))
                continue;
            out |= clock_pair(op, *x, *y);
        }
    }
    return out;
}

// clock.rs:73-75
bool clock_mark(const struct clock *self, const struct expr *e, struct slice_u8_pair_list locals,
                uint32_t depth) {
    return (clock_kinds(self, e, locals, depth) & TIME) != 0;
}

// The function of the expanded root that `name` calls, or null.
static const struct fn_decl *clock_fn(const struct clock *self, struct slice name) {
    EACH (f, self->fns) {
        if (slice_equal(f->name, name))
            return f;
    }
    return nullptr;
}

// clock.rs:78-172
uint8_t clock_kinds(const struct clock *self, const struct expr *e, struct slice_u8_pair_list locals,
                    uint32_t depth) {
    switch (e->kind) {
    case EXPR_NUMBER:
    case EXPR_STR:
    case EXPR_BOOL:
    case EXPR_NONE:
        return CONST;
    case EXPR_IDENT: {
        EACH_BACK (p, locals) {
            if (slice_equal(p->first, e->ident.name))
                return p->second;
        }
        uint8_t *kinds = slice_u8_map_get(self->names, e->ident.name);
        return kinds ? *kinds : UNSEEN;
    }
    case EXPR_MEMBER:
        if (slice_is(e->member.field, "epochAtZero"))
            return EPOCH;
        return UNSEEN | (clock_kinds(self, e->member.base, locals, depth) & (TIME | EPOCH));
    case EXPR_CALL: {
        const struct fn_decl *f = clock_fn(self, e->call.name);
        if (f) {
            if (depth == 0) {
                uint8_t acc = UNSEEN;
                EACH (a, e->call.args)
                    acc |= clock_kinds(self, a, locals, depth);
                return acc;
            }
            struct slice_u8_pair_list bound = {};
            for (uint32_t i = 0; i < f->params.count && i < e->call.args.count; i++)
                PUSH(&bound, {f->params.at[i].name, clock_kinds(self, &e->call.args.at[i], locals, depth)});
            return clock_kinds(self, &f->body, bound, depth - 1);
        }
        struct stdlib_option lib = stdlib_from_name(e->call.name);
        if (lib.some && lib.value == STDLIB_PERFORMANCE_NOW)
            return TIME;
        // A count, a position or a truth is no time.
        if (lib.some && slice_is(stdlib_returns(lib.value), "bool"))
            return CONST;
        if (lib.some && (lib.value == STDLIB_LENGTH || lib.value == STDLIB_INDEX_OF))
            return CONST;
        // An index chooses what is read and is not in the answer.
        if (lib.some && (lib.value == STDLIB_AT || lib.value == STDLIB_SLICE))
            return e->call.args.count ? clock_kinds(self, &e->call.args.at[0], locals, depth) : UNSEEN;
        if (!e->call.args.count)
            return UNSEEN;
        uint8_t acc = clock_kinds(self, &e->call.args.at[0], locals, depth);
        for (uint32_t i = 1; i < e->call.args.count; i++)
            acc = clock_arith(BIN_OP_MUL, acc, clock_kinds(self, &e->call.args.at[i], locals, depth));
        return acc;
    }
    case EXPR_BINARY:
        switch (e->binary.op) {
        case BIN_OP_ADD:
        case BIN_OP_SUB:
        case BIN_OP_MUL:
        case BIN_OP_DIV:
        case BIN_OP_REM:
            return clock_arith(e->binary.op, clock_kinds(self, e->binary.left, locals, depth),
                               clock_kinds(self, e->binary.right, locals, depth));
        default:
            return CONST;
        }
    case EXPR_UNARY:
        if (e->unary.op == UN_OP_NEG)
            return clock_kinds(self, e->unary.operand, locals, depth);
        return CONST;
    case EXPR_TERNARY:
        return clock_kinds(self, e->ternary.yes, locals, depth)
               | clock_kinds(self, e->ternary.no, locals, depth);
    case EXPR_MATCH: {
        struct slice_u8_pair_list inner = COPY(locals);
        PUSH(&inner, {e->match.var, clock_kinds(self, e->match.subject, locals, depth)});
        return clock_kinds(self, e->match.some, inner, depth)
               | clock_kinds(self, e->match.none, locals, depth);
    }
    case EXPR_LET: {
        struct slice_u8_pair_list inner = COPY(locals);
        PUSH(&inner, {e->let.name, clock_kinds(self, e->let.value, locals, depth)});
        return clock_kinds(self, e->let.body, inner, depth);
    }
    case EXPR_TEMPLATE: {
        uint8_t acc = CONST;
        EACH (p, e->template.parts) {
            if (p->kind == TEMPLATE_PART_EXPR)
                acc |= clock_kinds(self, &p->expr, locals, depth) & TIME;
        }
        return acc;
    }
    case EXPR_LIST:
    case EXPR_ENUM_VARIANT: {
        const struct expr_list *items = e->kind == EXPR_LIST ? &e->list.items : &e->enum_variant.args;
        uint8_t acc = 0;
        EACH (x, *items)
            acc |= clock_kinds(self, x, locals, depth);
        return acc;
    }
    case EXPR_RECORD_UPDATE: {
        uint8_t acc = clock_kinds(self, e->record_update.base, locals, depth);
        EACH (x, e->record_update.fields)
            acc |= clock_kinds(self, x, locals, depth);
        return acc;
    }
    case EXPR_SOME:
        return clock_kinds(self, e->some.value, locals, depth);
    case EXPR_NAMED_ARG:
        return clock_kinds(self, e->named_arg.value, locals, depth);
    case EXPR_TYPED:
        return clock_kinds(self, e->typed.value, locals, depth);
    case EXPR_PARSE_ID:
        return clock_kinds(self, e->parse_id.expr, locals, depth);
    case EXPR_ENUM_MATCH: {
        uint8_t subj = clock_kinds(self, e->enum_match.subject, locals, depth);
        uint8_t acc = 0;
        EACH (arm, e->enum_match.arms) {
            struct slice_u8_pair_list inner = COPY(locals);
            struct slice_list names = match_pattern_bindings(&arm->pattern);
            EACH (name, names) {
                if (!slice_is(*name, "_"))
                    PUSH(&inner, {*name, subj});
            }
            acc |= clock_kinds(self, &arm->body, inner, depth);
        }
        return acc;
    }
    case EXPR_OUTCOME_IS:
        return clock_kinds(self, e->outcome_is.subject, locals, depth);
    case EXPR_HOLE:
        return 0;
    case EXPR_ARROW:
        return clock_kinds(self, e->arrow.body, locals, depth);
    }
    UNREACHABLE("clock_kinds: every expression kind is listed above");
}

// The kinds of the value a statement binds or tests, for `visit_clock_statements`.
static uint8_t clock_statement_value(void *context, const struct stmt *s, struct slice_u8_pair_list locals) {
    const struct clock *self = context;
    switch (s->kind) {
    case STMT_LET:
        return clock_kinds(self, &s->let.expr, locals, 4);
    case STMT_MATCH:
        return clock_kinds(self, &s->match.subject, locals, 4);
    case STMT_MATCH_ARMS:
        return clock_kinds(self, &s->match_arms.subject, locals, 4);
    default:
        return 0;
    }
}

// clock.rs:175-188
void clock_visit_clock_statements(
    const struct clock *clock, struct stmt_list body, struct slice_u8_pair_list *locals,
    void (*visit)(void *context, const struct stmt *, struct slice_u8_pair_list), void *context) {
    clock_visit_statements_u8(body, locals, clock_statement_value, (void *)clock, visit, context);
}

// clock.rs:192-238
void clock_visit_statements_lower_stale_answer_value(
    struct stmt_list body, struct slice_lower_stale_answer_value_pair_list *locals,
    struct lower_stale_answer_value (*of)(void *context, const struct stmt *,
                                          struct slice_lower_stale_answer_value_pair_list),
    void *of_context,
    void (*visit)(void *context, const struct stmt *, struct slice_lower_stale_answer_value_pair_list),
    void *visit_context) {
    uint32_t scope = locals->count;
    EACH (s, body) {
        visit(visit_context, s, *locals);
        if (s->kind == STMT_LET) {
            PUSH(locals, {s->let.name, of(of_context, s, *locals)});
            continue;
        }
        if (s->kind == STMT_CALL) {
            clock_visit_statements_lower_stale_answer_value(s->call.body, locals, of, of_context, visit,
                                                            visit_context);
            continue;
        }
        if (s->kind != STMT_IF && s->kind != STMT_MATCH && s->kind != STMT_MATCH_ARMS)
            continue;
        struct lower_stale_answer_value value = of(of_context, s, *locals);
        uint32_t arm_count = s->kind == STMT_MATCH_ARMS ? s->match_arms.arms.count : 2;
        for (uint32_t i = 0; i < arm_count; i++) {
            struct slice_list names = {};
            struct stmt_list arm_body = {};
            switch (s->kind) {
            case STMT_IF:
                arm_body = i == 0 ? s->if_.then : s->if_.otherwise;
                break;
            case STMT_MATCH:
                if (i == 0) {
                    names = (struct slice_list){&s->match.some.first, 1, 1};
                    arm_body = s->match.some.second;
                } else {
                    arm_body = s->match.none;
                }
                break;
            default:
                names = match_pattern_bindings(&s->match_arms.arms.at[i].pattern);
                arm_body = s->match_arms.arms.at[i].body;
                break;
            }
            uint32_t mark = locals->count;
            PUSH(locals, {{}, lower_stale_answer_value_clone(&value)});
            EACH (name, names) {
                if (!slice_is(*name, "_"))
                    PUSH(locals, {*name, lower_stale_answer_value_clone(&value)});
            }
            clock_visit_statements_lower_stale_answer_value(arm_body, locals, of, of_context, visit,
                                                            visit_context);
            locals->count = mark;
        }
    }
    locals->count = scope;
}

// clock.rs:192-238
void clock_visit_statements_slice_f64_f64_pair_map(
    struct stmt_list body, struct slice_slice_f64_f64_pair_map_pair_list *locals,
    struct slice_f64_f64_pair_map (*of)(void *context, const struct stmt *,
                                        struct slice_slice_f64_f64_pair_map_pair_list),
    void *of_context,
    void (*visit)(void *context, const struct stmt *, struct slice_slice_f64_f64_pair_map_pair_list),
    void *visit_context) {
    uint32_t scope = locals->count;
    EACH (s, body) {
        visit(visit_context, s, *locals);
        if (s->kind == STMT_LET) {
            PUSH(locals, {s->let.name, of(of_context, s, *locals)});
            continue;
        }
        if (s->kind == STMT_CALL) {
            clock_visit_statements_slice_f64_f64_pair_map(s->call.body, locals, of, of_context, visit,
                                                          visit_context);
            continue;
        }
        if (s->kind != STMT_IF && s->kind != STMT_MATCH && s->kind != STMT_MATCH_ARMS)
            continue;
        struct slice_f64_f64_pair_map value = of(of_context, s, *locals);
        uint32_t arm_count = s->kind == STMT_MATCH_ARMS ? s->match_arms.arms.count : 2;
        for (uint32_t i = 0; i < arm_count; i++) {
            struct slice_list names = {};
            struct stmt_list arm_body = {};
            switch (s->kind) {
            case STMT_IF:
                arm_body = i == 0 ? s->if_.then : s->if_.otherwise;
                break;
            case STMT_MATCH:
                if (i == 0) {
                    names = (struct slice_list){&s->match.some.first, 1, 1};
                    arm_body = s->match.some.second;
                } else {
                    arm_body = s->match.none;
                }
                break;
            default:
                names = match_pattern_bindings(&s->match_arms.arms.at[i].pattern);
                arm_body = s->match_arms.arms.at[i].body;
                break;
            }
            uint32_t mark = locals->count;
            PUSH(locals, {{}, slice_f64_f64_pair_map_clone(value)});
            EACH (name, names) {
                if (!slice_is(*name, "_"))
                    PUSH(locals, {*name, slice_f64_f64_pair_map_clone(value)});
            }
            clock_visit_statements_slice_f64_f64_pair_map(arm_body, locals, of, of_context, visit,
                                                          visit_context);
            locals->count = mark;
        }
    }
    locals->count = scope;
}

// clock.rs:192-238
void clock_visit_statements_u8(struct stmt_list body, struct slice_u8_pair_list *locals,
                               uint8_t (*of)(void *context, const struct stmt *, struct slice_u8_pair_list),
                               void *of_context,
                               void (*visit)(void *context, const struct stmt *, struct slice_u8_pair_list),
                               void *visit_context) {
    uint32_t scope = locals->count;
    EACH (s, body) {
        visit(visit_context, s, *locals);
        if (s->kind == STMT_LET) {
            PUSH(locals, {s->let.name, of(of_context, s, *locals)});
            continue;
        }
        if (s->kind == STMT_CALL) {
            clock_visit_statements_u8(s->call.body, locals, of, of_context, visit, visit_context);
            continue;
        }
        if (s->kind != STMT_IF && s->kind != STMT_MATCH && s->kind != STMT_MATCH_ARMS)
            continue;
        uint8_t value = of(of_context, s, *locals);
        uint32_t arm_count = s->kind == STMT_MATCH_ARMS ? s->match_arms.arms.count : 2;
        for (uint32_t i = 0; i < arm_count; i++) {
            struct slice_list names = {};
            struct stmt_list arm_body = {};
            switch (s->kind) {
            case STMT_IF:
                arm_body = i == 0 ? s->if_.then : s->if_.otherwise;
                break;
            case STMT_MATCH:
                if (i == 0) {
                    names = (struct slice_list){&s->match.some.first, 1, 1};
                    arm_body = s->match.some.second;
                } else {
                    arm_body = s->match.none;
                }
                break;
            default:
                names = match_pattern_bindings(&s->match_arms.arms.at[i].pattern);
                arm_body = s->match_arms.arms.at[i].body;
                break;
            }
            uint32_t mark = locals->count;
            PUSH(locals, {{}, value});
            EACH (name, names) {
                if (!slice_is(*name, "_"))
                    PUSH(locals, {*name, value});
            }
            clock_visit_statements_u8(arm_body, locals, of, of_context, visit, visit_context);
            locals->count = mark;
        }
    }
    locals->count = scope;
}

// clock.rs:192-238
void clock_visit_statements_unit(struct stmt_list body, struct slice_list *locals,
                                 void (*of)(void *context, const struct stmt *, struct slice_list),
                                 void *of_context,
                                 void (*visit)(void *context, const struct stmt *, struct slice_list),
                                 void *visit_context) {
    uint32_t scope = locals->count;
    EACH (s, body) {
        visit(visit_context, s, *locals);
        if (s->kind == STMT_LET) {
            of(of_context, s, *locals);
            PUSH(locals, s->let.name);
            continue;
        }
        if (s->kind == STMT_CALL) {
            clock_visit_statements_unit(s->call.body, locals, of, of_context, visit, visit_context);
            continue;
        }
        if (s->kind != STMT_IF && s->kind != STMT_MATCH && s->kind != STMT_MATCH_ARMS)
            continue;
        of(of_context, s, *locals);
        uint32_t arm_count = s->kind == STMT_MATCH_ARMS ? s->match_arms.arms.count : 2;
        for (uint32_t i = 0; i < arm_count; i++) {
            struct slice_list names = {};
            struct stmt_list arm_body = {};
            switch (s->kind) {
            case STMT_IF:
                arm_body = i == 0 ? s->if_.then : s->if_.otherwise;
                break;
            case STMT_MATCH:
                if (i == 0) {
                    names = (struct slice_list){&s->match.some.first, 1, 1};
                    arm_body = s->match.some.second;
                } else {
                    arm_body = s->match.none;
                }
                break;
            default:
                names = match_pattern_bindings(&s->match_arms.arms.at[i].pattern);
                arm_body = s->match_arms.arms.at[i].body;
                break;
            }
            uint32_t mark = locals->count;
            PUSH(locals, {});
            EACH (name, names) {
                if (!slice_is(*name, "_"))
                    PUSH(locals, *name);
            }
            clock_visit_statements_unit(arm_body, locals, of, of_context, visit, visit_context);
            locals->count = mark;
        }
    }
    locals->count = scope;
}

// clock.rs:247-267
struct u8_list clock_call_argument_kinds(const struct clock_call *self, const struct clock *clock,
                                         size_t arity) {
    struct slice_u8_pair_list locals = {};
    EACH (scope_item, self->scope) {
        uint8_t kinds = UNSEEN;
        const struct ast_node *node = scope_item->second;
        switch (node->kind) {
        case AST_NODE_LET:
            kinds = clock_kinds(clock, &node->let.value, locals, 4);
            break;
        case AST_NODE_MATCH:
            kinds = clock_kinds(clock, &node->match.subject, locals, 4);
            break;
        case AST_NODE_EACH:
            kinds = slice_equal(node->each.var, scope_item->first)
                        ? clock_kinds(clock, &node->each.list, locals, 4)
                        : CONST;
            break;
        default:
            break;
        }
        PUSH(&locals, {scope_item->first, kinds});
    }
    struct u8_list out = {};
    for (size_t i = 0; i < arity; i++) {
        uint8_t kinds = i < self->args.count ? clock_kinds(clock, &self->args.at[i], locals, 4) : UNSEEN;
        PUSH(&out, kinds);
    }
    return out;
}
