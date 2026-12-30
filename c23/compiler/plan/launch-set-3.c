// plan/src/launch_set.rs
#include "plan.h"

enum : uint32_t { TERM_NODES = 256 };

static uint32_t launch_set_saturating_add(uint32_t a, uint32_t b) {
    uint32_t sum = a + b;
    return sum < a ? UINT32_MAX : sum;
}

static struct abs term_of(struct launch_set_launch t) {
    return (struct abs){.kind = ABS_TERM, .term = t};
}

static struct abs literal_of(struct plan_value v) {
    return term_of((struct launch_set_launch){.kind = LAUNCH_SET_LAUNCH_LITERAL, .literal = v});
}

// Reads the operand of one kind; a number wider than its operand is read as `u64`.
static bool read_operand(struct bytes_reader *r, enum generated_operand_kind kind, uint64_t *n) {
    struct plan_error ignored = {};
    switch (kind) {
    case GENERATED_OPERAND_U8:
    case GENERATED_OPERAND_ENUM: {
        uint8_t v;
        if (!bytes_reader_u8(r, &v, &ignored))
            return false;
        *n = v;
        return true;
    }
    case GENERATED_OPERAND_U16: {
        uint16_t v;
        if (!bytes_reader_u16(r, &v, &ignored))
            return false;
        *n = v;
        return true;
    }
    case GENERATED_OPERAND_F64:
        return bytes_reader_u64(r, n, &ignored);
    case GENERATED_OPERAND_U32:
    case GENERATED_OPERAND_STR:
    case GENERATED_OPERAND_IDX: {
        uint32_t v;
        if (!bytes_reader_u32(r, &v, &ignored))
            return false;
        *n = v;
        return true;
    }
    }
    return false;
}

// Pops the top value above the base of the current body; false when there is none.
static bool pop_abs(struct scratch *scratch, size_t stack_base, struct abs *out) {
    if (scratch->stack.count <= stack_base)
        return false;
    *out = *POP(&scratch->stack);
    return true;
}

// Pops a term; any other value refuses the read as computed.
static bool pop_term(struct scratch *scratch, size_t stack_base, struct launch_set_launch *out,
                     struct slice *error) {
    struct abs top = {};
    if (pop_abs(scratch, stack_base, &top) && top.kind == ABS_TERM) {
        *out = top.term;
        return true;
    }
    *error = TEXT("computed");
    return false;
}

// The term nodes of `t` and the bytes of text it charges, added to `acc`.
static struct u32_x2 count_launch(const struct launch_set_launch *t, struct u32_x2 acc) {
    uint32_t n = acc.at[0], bytes = acc.at[1];
    switch (t->kind) {
    case LAUNCH_SET_LAUNCH_LITERAL: {
        struct slice_option text = plan_value_as_str(&t->literal);
        uint32_t text_bytes = text.some ? (uint32_t)text.value.length : 0;
        return (struct u32_x2){.at = {n + 1, bytes + text_bytes}};
    }
    case LAUNCH_SET_LAUNCH_QUERY:
        return (struct u32_x2){.at = {n + 1, bytes + (uint32_t)t->query.length}};
    case LAUNCH_SET_LAUNCH_EQ: {
        struct u32_x2 left = count_launch(t->eq.left, (struct u32_x2){.at = {n + 1, bytes}});
        return count_launch(t->eq.right, left);
    }
    case LAUNCH_SET_LAUNCH_NOT:
        return count_launch(t->not, (struct u32_x2){.at = {n + 1, bytes}});
    case LAUNCH_SET_LAUNCH_IF: {
        struct u32_x2 condition = count_launch(t->if_.condition, (struct u32_x2){.at = {n + 1, bytes}});
        struct u32_x2 yes = count_launch(t->if_.yes, condition);
        return count_launch(t->if_.no, yes);
    }
    case LAUNCH_SET_LAUNCH_RECORD: {
        struct u32_x2 sum = {.at = {n + 1, bytes}};
        for (uint32_t i = 0; i < t->record.count; i++) {
            sum = count_launch(&t->record.at[i].second, sum);
            sum.at[1] = launch_set_saturating_add(sum.at[1], (uint32_t)t->record.at[i].first.length);
        }
        return sum;
    }
    case LAUNCH_SET_LAUNCH_OPT_SOME:
        return count_launch(t->opt_some, (struct u32_x2){.at = {n + 1, bytes}});
    default:
        return (struct u32_x2){.at = {n + 1, bytes}};
    }
}

// Record constructor over the top `fields.len` values of the stack, named by the type's fields.
static bool record_term(const struct plan *plan, struct launch_set_reads *reads, struct scratch *scratch,
                        size_t stack_base, uint64_t n, struct abs *out, struct slice *error) {
    if (n >= plan->types.count) {
        *error = TEXT("computed");
        return false;
    }
    const struct types_row *ty = &plan->types.at[n];
    size_t field_count = ty->fields.len;
    if (scratch->stack.count - stack_base < field_count) {
        *error = TEXT("computed");
        return false;
    }
    size_t start = scratch->stack.count - field_count;
    struct slice_launch_set_launch_pair_list pairs = {};
    uint32_t text_bytes = 0;
    for (uint32_t i = 0; i < field_count; i++) {
        const struct abs *item = &scratch->stack.at[start + i];
        if (item->kind != ABS_TERM) {
            *error = TEXT("computed");
            return false;
        }
        struct slice name = plan_str(plan, plan_field(plan, ty->fields.start + i)->name);
        text_bytes = launch_set_saturating_add(text_bytes, (uint32_t)name.length);
        struct slice_launch_set_launch_pair pair = {name, item->term};
        PUSH(&pairs, pair);
    }
    scratch->stack.count = (uint32_t)start;
    if (!launch_set_reads_spend(reads, (struct u32_x3){.at = {0, 0, text_bytes}}, error))
        return false;
    *out = term_of((struct launch_set_launch){.kind = LAUNCH_SET_LAUNCH_RECORD, .record = pairs});
    return true;
}

// A stdlib call: `top` of the router, or a query parameter of a literal name; the clock refuses.
static bool call_term(struct scratch *scratch, size_t stack_base, uint64_t n, struct abs *out,
                      struct slice *error) {
    struct abs top = {};
    bool has_top = pop_abs(scratch, stack_base, &top);
    struct stdlib_option function = stdlib_from_wire((uint8_t)n);
    if (function.some && function.value == STDLIB_TOP && has_top && top.kind == ABS_ROUTER) {
        *out = (struct abs){.kind = ABS_ENTRY};
        return true;
    }
    if (function.some && function.value == STDLIB_SEARCH_PARAM) {
        if (has_top && top.kind == ABS_TERM && top.term.kind == LAUNCH_SET_LAUNCH_LITERAL) {
            struct abs entry = {};
            bool has_entry = pop_abs(scratch, stack_base, &entry);
            struct slice_option query = plan_value_as_str(&top.term.literal);
            if (has_entry && entry.kind == ABS_ENTRY && query.some) {
                *out = term_of(
                    (struct launch_set_launch){.kind = LAUNCH_SET_LAUNCH_QUERY, .query = query.value});
                return true;
            }
        }
        *error = TEXT("a query parameter not named by a literal");
        return false;
    }
    if (function.some
        && (function.value == STDLIB_PERFORMANCE_NOW || function.value == STDLIB_FORMAT_TIME
            || function.value == STDLIB_FORMAT_DATE)) {
        *error = TEXT("reads the clock");
        return false;
    }
    *error = TEXT("computed");
    return false;
}

// A field of the top entry: its route name (1) or its parameters (4); a parameter of the record.
static bool field_term(struct scratch *scratch, size_t stack_base, uint64_t n, struct abs *out,
                       struct slice *error) {
    struct abs top = {};
    bool has_top = pop_abs(scratch, stack_base, &top);
    if (has_top && top.kind == ABS_ENTRY && n == 1) {
        *out = term_of((struct launch_set_launch){.kind = LAUNCH_SET_LAUNCH_ROUTE_NAME});
        return true;
    }
    if (has_top && top.kind == ABS_ENTRY && n == 4) {
        *out = (struct abs){.kind = ABS_PARAMS};
        return true;
    }
    if (has_top && top.kind == ABS_PARAMS) {
        *out = term_of((struct launch_set_launch){.kind = LAUNCH_SET_LAUNCH_PARAM, .param = (uint16_t)n});
        return true;
    }
    *error = TEXT("reads the launch URL beyond its route name and parameters");
    return false;
}

// `Eq` and `Ne` of two values of one kind, and `Not` of a boolean.
static bool compare_term(struct scratch *scratch, size_t stack_base, enum opcode op, struct abs *out,
                         struct slice *error) {
    struct launch_set_launch b = {}, t = {};
    if (!pop_term(scratch, stack_base, &b, error))
        return false;
    if (op == OPCODE_NOT) {
        t = b;
    } else {
        struct launch_set_launch a = {};
        if (!pop_term(scratch, stack_base, &a, error))
            return false;
        // The machine traps comparing two kinds, refusing `Open`.
        struct u8_option kind_a = launch_set_kind(&a);
        struct u8_option kind_b = launch_set_kind(&b);
        if (!kind_a.some || !kind_b.some || kind_a.value != kind_b.value) {
            *error = TEXT("compares values of different kinds");
            return false;
        }
        if (a.kind == LAUNCH_SET_LAUNCH_LITERAL && b.kind == LAUNCH_SET_LAUNCH_LITERAL) {
            bool same = plan_value_equal(&a.literal, &b.literal);
            t = (struct launch_set_launch){.kind = LAUNCH_SET_LAUNCH_LITERAL,
                                           .literal = {.kind = PLAN_VALUE_BOOL, .bool_ = same}};
        } else {
            struct launch_set_launch *left = BOX(a);
            struct launch_set_launch *right = BOX(b);
            t = (struct launch_set_launch){.kind = LAUNCH_SET_LAUNCH_EQ, .eq = {left, right}};
        }
    }
    if (op == OPCODE_EQ) {
        *out = term_of(t);
        return true;
    }
    if (t.kind == LAUNCH_SET_LAUNCH_LITERAL && t.literal.kind == PLAN_VALUE_BOOL) {
        *out = literal_of((struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = !t.literal.bool_});
        return true;
    }
    struct launch_set_launch *inner = BOX(t);
    *out = term_of((struct launch_set_launch){.kind = LAUNCH_SET_LAUNCH_NOT, .not = inner});
    return true;
}

// The values above both bases, for the term nodes of a branch and the text they charge.
static struct abs_ref_list scope_refs(const struct scratch *scratch, size_t stack_base, size_t locals_base) {
    struct abs_ref_list refs = {};
    for (uint32_t i = (uint32_t)stack_base; i < scratch->stack.count; i++)
        PUSH(&refs, &scratch->stack.at[i]);
    for (uint32_t i = (uint32_t)locals_base; i < scratch->locals.count; i++)
        PUSH(&refs, &scratch->locals.at[i].first);
    return refs;
}

// A branch on a test the launch URL does not decide: the yes arm is read from `pc` over a copy of
// the scope, the no arm from `target` over the scope itself; both arms must be terms.
static bool branch_term(struct plan_code code, size_t pc, size_t target, size_t stack_base,
                        size_t locals_base, struct scratch *scratch,
                        struct launch_set_reads_mut_launch_set_index_mut_pair arg5,
                        struct launch_set_launch condition, struct abs *out, struct slice *error) {
    struct launch_set_reads *reads = arg5.first;
    struct u32_x2 counts = launch_set_nodes(scope_refs(scratch, stack_base, locals_base));
    if (!launch_set_reads_spend(reads, (struct u32_x3){.at = {0, counts.at[0], counts.at[1]}}, error))
        return false;
    struct scratch fork = {};
    fork.stack = COPY(SUBLIST(scratch->stack, stack_base, scratch->stack.count));
    fork.locals = COPY(SUBLIST(scratch->locals, locals_base, scratch->locals.count));
    struct abs yes = {};
    if (!launch_set_body(code, pc, 0, 0, &fork, arg5, &yes, error))
        return false;
    struct abs no = {};
    if (!launch_set_body(code, target, stack_base, locals_base, scratch, arg5, &no, error))
        return false;
    if (yes.kind != ABS_TERM || no.kind != ABS_TERM) {
        *error = TEXT("computed");
        return false;
    }
    if (!launch_set_reads_spend(reads, (struct u32_x3){.at = {0, 1, 0}}, error))
        return false;
    struct launch_set_launch *test = BOX(condition);
    struct launch_set_launch *yes_term = BOX(yes.term);
    struct launch_set_launch *no_term = BOX(no.term);
    *out =
        term_of((struct launch_set_launch){.kind = LAUNCH_SET_LAUNCH_IF, .if_ = {test, yes_term, no_term}});
    return true;
}

// launch_set.rs:440-451
bool launch_set_decided(struct plan_code code, struct scratch *scratch,
                        struct launch_set_reads_mut_launch_set_index_mut_pair at,
                        struct launch_set_launch *out, struct slice *error) {
    scratch->stack.count = 0;
    scratch->locals.count = 0;
    struct abs value = {};
    if (!launch_set_body(code, 0, 0, 0, scratch, at, &value, error))
        return false;
    if (value.kind != ABS_TERM) {
        *error = TEXT("computed");
        return false;
    }
    *out = value.term;
    return true;
}

// launch_set.rs:456-669
bool launch_set_body(struct plan_code code, size_t pc, size_t stack_base, size_t locals_base,
                     struct scratch *scratch, struct launch_set_reads_mut_launch_set_index_mut_pair arg5,
                     struct abs *out, struct slice *error) {
    struct launch_set_reads *reads = arg5.first;
    const struct plan *plan = reads->plan;
    struct u8_list bytes = plan_code_at(plan, code);
    for (;;) {
        if (!launch_set_reads_spend(reads, (struct u32_x3){.at = {1, 0, 0}}, error))
            return false;
        struct bytes_reader r = bytes_reader_at(bytes, pc);
        struct plan_error ignored = {};
        uint8_t wire = 0;
        struct opcode_option op = {};
        if (bytes_reader_u8(&r, &wire, &ignored))
            op = opcode_from_wire(wire);
        if (!op.some) {
            *error = TEXT("computed");
            return false;
        }
        uint64_t n = 0;
        struct generated_operand_list operands = opcode_operands(op.value);
        for (uint32_t i = 0; i < operands.count; i++) {
            if (!read_operand(&r, operands.at[i].kind, &n)) {
                *error = TEXT("computed");
                return false;
            }
        }
        pc = bytes_reader_position(&r);
        if (op.value == OPCODE_STR
            && launch_set_index_token(arg5.second, reads, (struct str_id){.value = (uint32_t)n})) {
            *error = TEXT("reads a Forma token");
            return false;
        }
        if (operands.count == 1 && operands.at[0].kind == GENERATED_OPERAND_IDX
            && (slice_is(operands.at[0].idx, "resources") || slice_is(operands.at[0].idx, "mutations"))) {
            *error = TEXT("reads a reply");
            return false;
        }
        struct abs pushed = {};
        switch (op.value) {
        case OPCODE_NUMBER: {
            double number = 0;
            memcpy(&number, &n, sizeof number);
            pushed = literal_of((struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = number});
            break;
        }
        case OPCODE_BOOL:
            pushed = literal_of((struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = n != 0});
            break;
        case OPCODE_NONE:
            pushed = literal_of(PLAN_VALUE_NONE);
            break;
        case OPCODE_SOME: {
            struct launch_set_launch value = {};
            if (!pop_term(scratch, stack_base, &value, error))
                return false;
            struct launch_set_launch *boxed = BOX(value);
            pushed =
                term_of((struct launch_set_launch){.kind = LAUNCH_SET_LAUNCH_OPT_SOME, .opt_some = boxed});
            break;
        }
        case OPCODE_RECORD:
            if (!record_term(plan, reads, scratch, stack_base, n, &pushed, error))
                return false;
            break;
        case OPCODE_STR: {
            struct slice s = plan_str(plan, (struct str_id){.value = (uint32_t)n});
            if (s.length > 4096) {
                *error = TEXT("a literal too long to read at launch");
                return false;
            }
            pushed = literal_of(plan_value_str(s));
            break;
        }
        case OPCODE_LOAD_SLOT:
            if (!plan->router.some || (uint64_t)plan->router.value != n) {
                *error = TEXT("reads state");
                return false;
            }
            pushed = (struct abs){.kind = ABS_ROUTER};
            break;
        case OPCODE_LOAD_DERIVE:
            if (plan->derives.at[n].owner.some) {
                *error = TEXT("reads below the root");
                return false;
            }
            if (!launch_set_body(plan->derives.at[n].body, 0, scratch->stack.count, scratch->locals.count,
                                 scratch, arg5, &pushed, error))
                return false;
            break;
        case OPCODE_LOAD_PARAM:
        case OPCODE_LOAD_ITEM:
        case OPCODE_LOAD_BOUND:
        case OPCODE_LOAD_INDEX:
            *error = TEXT("reads below the root");
            return false;
        case OPCODE_CALL:
            if (!call_term(scratch, stack_base, n, &pushed, error))
                return false;
            break;
        case OPCODE_FIELD:
            if (!field_term(scratch, stack_base, n, &pushed, error))
                return false;
            break;
        case OPCODE_EQ:
        case OPCODE_NE:
        case OPCODE_NOT:
            if (!compare_term(scratch, stack_base, op.value, &pushed, error))
                return false;
            break;
        case OPCODE_BIND_LOCAL: {
            struct abs value = {};
            if (!pop_abs(scratch, stack_base, &value)) {
                *error = TEXT("computed");
                return false;
            }
            struct abs_bool_pair local = {value, false};
            PUSH(&scratch->locals, local);
            continue;
        }
        case OPCODE_LOAD_LOCAL: {
            if (locals_base + n >= scratch->locals.count) {
                *error = TEXT("computed");
                return false;
            }
            struct abs_bool_pair *local = &scratch->locals.at[locals_base + n];
            const struct abs *one[1] = {&local->first};
            struct u32_x2 counts = launch_set_nodes((struct abs_ref_list){one, 1, 1});
            uint32_t text = local->second ? counts.at[1] : 0;
            if (!launch_set_reads_spend(reads, (struct u32_x3){.at = {0, counts.at[0], text}}, error))
                return false;
            local->second = true;
            struct abs copy = local->first;
            PUSH(&scratch->stack, copy);
            continue;
        }
        case OPCODE_DROP_LOCAL:
            if (scratch->locals.count > locals_base)
                scratch->locals.count--;
            continue;
        case OPCODE_JUMP:
            pc = (size_t)n;
            continue;
        case OPCODE_JUMP_IF_FALSE: {
            struct launch_set_launch condition = {};
            if (!pop_term(scratch, stack_base, &condition, error))
                return false;
            if (condition.kind == LAUNCH_SET_LAUNCH_LITERAL && condition.literal.kind == PLAN_VALUE_BOOL) {
                if (!condition.literal.bool_)
                    pc = (size_t)n;
                continue;
            }
            return branch_term(code, pc, (size_t)n, stack_base, locals_base, scratch, arg5, condition, out,
                               error);
        }
        case OPCODE_RETURN: {
            struct abs ret = {};
            if (!pop_abs(scratch, stack_base, &ret)) {
                *error = TEXT("computed");
                return false;
            }
            if (scratch->stack.count > stack_base)
                scratch->stack.count = (uint32_t)stack_base;
            if (scratch->locals.count > locals_base)
                scratch->locals.count = (uint32_t)locals_base;
            *out = ret;
            return true;
        }
        default:
            *error = TEXT("computed");
            return false;
        }
        // The term nodes this step made: a `!=`'s `Eq` and `Not`, and one for any other term;
        // a derive's were counted as its body made them. A string literal is charged its
        // text, which a query parameter it names takes.
        struct u32_x2 counts = {};
        if (op.value == OPCODE_STR) {
            const struct abs *one[1] = {&pushed};
            counts = launch_set_nodes((struct abs_ref_list){one, 1, 1});
        } else if (op.value == OPCODE_NE) {
            counts.at[0] = 2;
        } else if (op.value != OPCODE_LOAD_DERIVE && pushed.kind == ABS_TERM) {
            counts.at[0] = 1;
        }
        if (!launch_set_reads_spend(reads, (struct u32_x3){.at = {0, counts.at[0], counts.at[1]}}, error))
            return false;
        PUSH(&scratch->stack, pushed);
    }
}

// launch_set.rs:680-691
bool launch_set_reads_spend(struct launch_set_reads *self, struct u32_x3 n, struct slice *error) {
    static const size_t VISIT[3] = {1, 2, 7};
    for (size_t k = 0; k < 3; k++) {
        self->visits.at[VISIT[k]] = launch_set_saturating_add(self->visits.at[VISIT[k]], n.at[k]);
        self->spent.at[k] = launch_set_saturating_add(self->spent.at[k], n.at[k]);
    }
    if (self->spent.at[0] > 1024) {
        *error = TEXT("computed");
        return false;
    }
    if (self->spent.at[1] > TERM_NODES) {
        *error = TEXT("too large a term");
        return false;
    }
    if (self->spent.at[2] > 4096) {
        *error = TEXT("a literal too long to read at launch");
        return false;
    }
    return true;
}

// launch_set.rs:696-716
struct u32_x2 launch_set_nodes(struct abs_ref_list a) {
    struct u32_x2 acc = {};
    for (uint32_t i = 0; i < a.count; i++)
        if (a.at[i]->kind == ABS_TERM)
            acc = count_launch(&a.at[i]->term, acc);
    return acc;
}

// launch_set.rs:720-730
struct u8_option launch_set_kind(const struct launch_set_launch *t) {
    switch (t->kind) {
    case LAUNCH_SET_LAUNCH_LITERAL:
        switch (t->literal.kind) {
        case PLAN_VALUE_NUMBER:
            return (struct u8_option){true, 0};
        case PLAN_VALUE_BOOL:
            return (struct u8_option){true, 1};
        case PLAN_VALUE_OPTION:
            return (struct u8_option){true, 4};
        case PLAN_VALUE_STR:
            return (struct u8_option){true, 2};
        default:
            return (struct u8_option){};
        }
    case LAUNCH_SET_LAUNCH_EQ:
    case LAUNCH_SET_LAUNCH_NOT:
        return (struct u8_option){true, 1};
    case LAUNCH_SET_LAUNCH_OPT_SOME:
        return (struct u8_option){true, 4};
    case LAUNCH_SET_LAUNCH_ROUTE_NAME:
    case LAUNCH_SET_LAUNCH_PARAM:
    case LAUNCH_SET_LAUNCH_QUERY:
        return (struct u8_option){true, 2};
    case LAUNCH_SET_LAUNCH_RECORD:
        return (struct u8_option){true, 3};
    case LAUNCH_SET_LAUNCH_IF: {
        struct u8_option yes = launch_set_kind(t->if_.yes);
        struct u8_option no = launch_set_kind(t->if_.no);
        return yes.some && no.some && yes.value == no.value ? yes : (struct u8_option){};
    }
    default:
        return (struct u8_option){};
    }
}
