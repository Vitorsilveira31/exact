// web/src/witness.rs and lowering.rs (LLP 1196 D5a).
#include "witness.h"
#include "emit-expr.h"
#include "../base/outside.h"
#include <float.h>
#include <math.h>

static void hash_field(struct sha256 *hash, struct slice bytes) {
    // web/src/witness.rs prefixes each field with its little-endian u64 length.
    uint64_t length = bytes.length;
    char little[8];
    for (uint32_t i = 0; i < 8; i++)
        little[i] = (char)(length >> (i * 8));
    sha256_add(hash, (struct slice){little, sizeof little});
    sha256_add(hash, bytes);
}

struct slice web_artifact_digest(struct slice_slice_map files) {
    struct sha256 hash = sha256_start();
    EACH (file, files) {
        hash_field(&hash, file->key);
        hash_field(&hash, file->value);
    }
    struct u8_x32 digest = sha256_finish(&hash);
    return hex_text(digest.at, sizeof digest.at);
}

// A witness records the standalone scalar spelling of each body. Keep identity
// through local reads so the two arms of a short-circuit share their operand.
struct witness_term {
    struct slice js;
    struct plan_value_option literal;
    struct witness_term *left, *right;
    enum opcode op;
    uint32_t slot, bound;
    bool option;
};
LIST(witness_terms, struct witness_term *);
MAP(witness_derives, uint64_t, struct witness_term *, u64_order);

struct branch_frame {
    struct witness_terms stack, locals;
    uint32_t stages;
};

struct witness_choice {
    struct witness_term *test;
    struct branch_frame frame;
    uint32_t other, join, prefix;
};
LIST(witness_choices, struct witness_choice);

struct witness_lowering {
    const struct plan *plan;
    struct u32_set used;
    struct witness_derives pure;
    struct slice_list writes;
    uint32_t params;
    bool action, checked;
};

static struct witness_term *expression(struct slice js) {
    return BOX(((struct witness_term){.js = js, .bound = UINT32_MAX, .op = OPCODE_UNIT}));
}

static struct witness_term *literal(struct plan_value value) {
    struct builder js = {};
    struct slice why;
    if (!web_emit_value(value, &js, &why))
        return nullptr;
    struct witness_term *t = expression(built(&js));
    t->literal = (struct plan_value_option){true, value};
    if (value.kind == PLAN_VALUE_STR)
        t->bound = value.str.length;
    return t;
}

static bool number(const struct witness_term *t) {
    return t->literal.some && t->literal.value.kind == PLAN_VALUE_NUMBER;
}

static bool text(const struct witness_term *t) {
    return t->literal.some && t->literal.value.kind == PLAN_VALUE_STR;
}

static bool is_text(const struct witness_term *t, const char *s) {
    return text(t) && slice_is(t->literal.value.str, s);
}

static struct witness_term *optional(struct witness_term *inner) {
    struct witness_term *t = expression(inner ? inner->js : TEXT("null"));
    t->option = true;
    t->op = inner ? OPCODE_SOME : OPCODE_NONE;
    t->left = inner;
    return t;
}

static struct witness_term *temporary(struct witness_lowering *ctx, uint32_t pc, struct witness_term *source) {
    while (!u32_set_add(&ctx->used, pc))
        pc++;
    struct witness_term *t = expression(format("c{}", pc));
    t->option = source->option;
    t->bound = source->bound;
    return t;
}

static struct slice conditional(struct slice test, struct slice yes, struct slice no) {
    bool same = slice_equal(test, no);
    bool negated = slice_starts(test, TEXT("(!")) && slice_ends(test, TEXT(")"))
                   && slice_equal(slice_range(test, 2, test.length - 1), no);
    if ((same && slice_is(yes, "true")) || (negated && slice_is(yes, "false")))
        return no;
    if (same && (slice_contains(no, TEXT("?")) || slice_contains(no, TEXT("||"))
                 || slice_contains(no, TEXT("&&"))))
        return format("({}&&{})", no, yes);
    if (negated)
        return format("({}||{})", no, yes);
    return format("({}?{}:{})", test, yes, no);
}

static bool merge(struct witness_lowering *ctx, struct witness_choice branch, struct branch_frame *no) {
    struct witness_term *test = branch.test;
    bool staged = branch.frame.stages != branch.prefix || no->stages != branch.prefix;
    for (unsigned side = 0; side < 2; side++) {
        struct witness_terms a = side ? branch.frame.locals : branch.frame.stack;
        struct witness_terms b = side ? no->locals : no->stack;
        if (a.count != b.count)
            return false;
        for (uint32_t i = 0; i < a.count; i++) {
            struct witness_term *yes = a.at[i], *other = b.at[i];
            if (yes == other)
                continue;
            struct slice otherwise = test == other ? TEXT("false")
                                     : test->op == OPCODE_NOT && test->left == other ? TEXT("true")
                                     : other->js;
            struct witness_term *value = expression(conditional(test->js, yes->js, otherwise));
            value->option = yes->option || other->option;
            value->bound = yes->bound > other->bound ? yes->bound : other->bound;
            b.at[i] = staged ? temporary(ctx, branch.join, value) : value;
        }
    }
    no->stages = branch.prefix + staged;
    return true;
}

static bool scalar_slot(const struct plan *plan, uint32_t index) {
    if (index >= plan->slots.count)
        return false;
    const struct slots_row *slot = plan_slot(plan, index);
    enum type_kind type = plan_type(plan, slot->ty)->kind;
    return !slot->persist && (type == TYPE_KIND_NUMBER || type == TYPE_KIND_BOOL || type == TYPE_KIND_STRING);
}

struct core_eval_scope pure_assert_scope_as_core_eval_scope(struct pure_assert_scope *self);

static bool evaluate(const struct plan *plan, struct u8_list code, struct plan_value_list args,
                     struct plan_value *out) {
    struct core_eval_step_list steps;
    struct slice why;
    TRY(steps_lower(code, &steps, &why));
    struct pure_assert_scope constants = pure_assert_scope_new(plan);
    struct core_eval_scope scope = pure_assert_scope_as_core_eval_scope(&constants);
    struct fuel fuel = {};
    struct trap trap = {};
    struct core_eval_frame frame = core_eval_frame_new(steps, plan, &scope, &fuel);
    frame.locals = args;
    return core_eval_execute(&frame, out, &trap);
}

// A time zone lookup is admissible only when all its inputs are constant.
static bool fixed(const struct plan *plan, const struct witness_term *t, struct plan_value *out) {
    if (t->literal.some) {
        *out = t->literal.value;
        return true;
    }
    if (t->op == OPCODE_LOAD_SLOT) {
        uint32_t id = t->slot;
        if ((plan->router.some && plan->router.value == id) || (plan->locale.some && plan->locale.value == id)
            || (plan->format.some && plan->format.value == id))
            return false;
        EACH (write, plan->writes)
            if (write->slot == id)
                return false;
        EACH (mutation, plan->mutations)
            if (mutation->slot == id)
                return false;
        const struct slots_row *slot = plan_slot(plan, id);
        struct u8_list code = plan_code(plan, slot->init);
        if (slot->owner.some)
            EACH (step, bytecode_instructions(code))
                if (!step->ok || (step->value.op != OPCODE_STR && step->value.op != OPCODE_NUMBER
                                  && step->value.op != OPCODE_BOOL && step->value.op != OPCODE_RETURN))
                    return false;
        return evaluate(plan, code, (struct plan_value_list){}, out);
    }
    if (!t->left || t->option)
        return false;
    struct asm_ body = asm__new();
    struct plan_value_list args = {};
    const struct witness_term *children[] = {t->left, t->right};
    for (unsigned i = 0; i < 2 && children[i]; i++) {
        struct plan_value value;
        TRY(fixed(plan, children[i], &value));
        asm__load_local(&body, i);
        PUSH(&args, value);
    }
    asm__simple(&body, t->op);
    return evaluate(plan, asm__finish(body), args, out);
}

static struct witness_term *fold(const struct plan *plan, enum stdlib fn, struct witness_term **args, uint32_t n, bool zone) {
    if (!n || fn == STDLIB_TO_STRING || !calls_supports(fn))
        return nullptr;
    struct asm_ body = asm__new();
    struct plan_value_list values = {};
    for (uint32_t i = 0; i < n; i++) {
        struct plan_value value;
        if (zone) {
            if (!fixed(plan, args[i], &value))
                return nullptr;
        } else if (args[i]->literal.some)
            value = args[i]->literal.value;
        else
            return nullptr;
        asm__load_local(&body, i);
        PUSH(&values, value);
    }
    asm__call(&body, fn);
    struct plan_value result;
    if (!evaluate(plan, asm__finish(body), values, &result))
        return nullptr;
    if (zone && result.kind == PLAN_VALUE_OPTION) {
        if (!result.option)
            return optional(nullptr);
        struct witness_term *inner = literal(*result.option);
        return inner && number(inner) ? optional(inner) : nullptr;
    }
    if (result.kind == PLAN_VALUE_NUMBER || result.kind == PLAN_VALUE_STR || result.kind == PLAN_VALUE_BOOL)
        return literal(result);
    return nullptr;
}

static struct slice joined(struct witness_term **args, uint32_t n) {
    struct slice_list fields = {};
    for (uint32_t i = 0; i < n; i++)
        PUSH(&fields, args[i]->js);
    return slice_join(fields, TEXT(","));
}

static struct slice localized(enum stdlib fn, struct witness_term **args, uint32_t n) {
    bool local = !is_text(args[n - 1], "") && !(fn == STDLIB_FORMAT_DATE && is_text(args[2], "iso"));
    struct slice style = n > 2 && text(args[2]) ? args[2]->literal.value.str : (struct slice){};
    struct slice name;
    switch (fn) {
    case STDLIB_FORMAT_DATE:
        if (local) {
            bool standalone = slice_starts(style, TEXT("weekday"))
                              || (slice_list_has(GENERATED_DATE_STYLES, style) && !slice_is(style, "full"));
            name = standalone ? TEXT("$dateName") : TEXT("$localDate");
        } else
            name = slice_starts(style, TEXT("weekday")) ? TEXT("$weekday") : TEXT("$date");
        break;
    case STDLIB_FORMAT_NUMBER:
        if (is_text(args[1], "file"))
            return local ? format("$localFileSize({},{})", args[0]->js, args[3]->js)
                         : format("$fileSize({})", args[0]->js);
        if (!local && is_text(args[1], "decimal") && is_text(args[2], ""))
            return format("$decimal({})", args[0]->js);
        name = local ? TEXT("$localNumber") : TEXT("$styled");
        break;
    case STDLIB_FORMAT_DAY: name = local ? TEXT("$localDay") : TEXT("$day"); break;
    case STDLIB_FORMAT_DATE_RANGE: name = local ? TEXT("$localRange") : TEXT("$dateRange"); break;
    case STDLIB_FORMAT_TIME: name = local ? TEXT("$localTime") : TEXT("$time"); break;
    case STDLIB_FORMAT_DURATION: name = local ? TEXT("$localDuration") : TEXT("$duration"); break;
    case STDLIB_RELATIVE_TIME: name = local ? TEXT("$localRelativeTime") : TEXT("$relativeTime"); break;
    default: return (struct slice){};
    }
    return format("{}({})", name, joined(args, local ? n : n - 1));
}

static struct witness_term *call(const struct plan *plan, enum stdlib fn, struct witness_term **args, uint32_t n) {
    static const char *const names[STDLIB_IS_IDEOGRAPHIC + 1] = {
        [STDLIB_TO_STRING] = "String", [STDLIB_FLOOR] = "Math.floor", [STDLIB_CEIL] = "Math.ceil",
        [STDLIB_ROUND] = "Math.round", [STDLIB_MAX] = "Math.max", [STDLIB_MIN] = "Math.min",
        [STDLIB_SQRT] = "Math.sqrt", [STDLIB_SIN] = "$sin", [STDLIB_COS] = "$cos",
        [STDLIB_CBRT] = "$cbrt", [STDLIB_ATAN2] = "$atan2", [STDLIB_EXP] = "$exp",
        [STDLIB_LOG] = "$log", [STDLIB_POW] = "$pow", [STDLIB_FIRST_GRAPHEMES] = "$graphemes",
        [STDLIB_CANONICAL_LOCALE] = "$locale", [STDLIB_ESCAPE_HTML] = "$escapeHtml",
        [STDLIB_SLICE] = "$slice", [STDLIB_IS_IDEOGRAPHIC] = "/\\p{Ideographic}/u.test"
    };
    if (!n || fn > STDLIB_IS_IDEOGRAPHIC)
        return nullptr;
    if (fn == STDLIB_UTC_OFFSET_AT || fn == STDLIB_TIMESTAMP_AT)
        return fold(plan, fn, args, n, true);
    struct slice js;
    if (stdlib_localized(fn))
        js = localized(fn, args, n);
    else if (names[fn]) {
        bool end = fn == STDLIB_SLICE && number(args[2]) && args[2]->literal.value.number == DBL_MAX;
        js = format("{}({})", slice_of(names[fn]), joined(args, n - end));
    } else {
        struct slice base = args[0]->js;
        switch (fn) {
        case STDLIB_IS_EMPTY: js = format("({}.length===0)", base); break;
        case STDLIB_LENGTH: js = format("{}.length", base); break;
        case STDLIB_TRIM: js = format("{}.trim()", base); break;
        case STDLIB_STARTS_WITH: js = format("{}.startsWith({})", base, args[1]->js); break;
        case STDLIB_ENDS_WITH: js = format("{}.endsWith({})", base, args[1]->js); break;
        case STDLIB_INCLUDES: js = format("{}.includes({})", base, args[1]->js); break;
        case STDLIB_INDEX_OF: js = format("{}.indexOf({})", base, args[1]->js); break;
        default: return nullptr;
        }
    }
    if (!js.length)
        return nullptr;
    struct witness_term *constant = fold(plan, fn, args, n, false);
    return constant ? constant : expression(js);
}

static struct witness_term *primitive(enum opcode op, struct witness_terms *stack) {
    static const char *const operators[] = {
        [OPCODE_ADD] = "+", [OPCODE_SUB] = "-", [OPCODE_MUL] = "*", [OPCODE_DIV] = "/",
        [OPCODE_REM] = "%", [OPCODE_EQ] = "===", [OPCODE_NE] = "!==", [OPCODE_LT] = "<",
        [OPCODE_LE] = "<=", [OPCODE_GT] = ">", [OPCODE_GE] = ">=", [OPCODE_CONCAT] = "+"
    };
    bool unary = op == OPCODE_NEG || op == OPCODE_NOT || op == OPCODE_COUNT_SCALARS;
    if ((!unary && (op > OPCODE_CONCAT || !operators[op])) || stack->count < (unary ? 1u : 2u))
        return nullptr;
    struct witness_term *last = *POP(stack);
    struct witness_term *first = unary ? last : *POP(stack);
    struct slice arg = last->js;
    if ((op == OPCODE_NEG || op == OPCODE_SUB) && number(last) && signbit(last->literal.value.number))
        arg = format("({})", arg);
    struct slice js;
    if (op == OPCODE_COUNT_SCALARS && text(last)) {
        struct slice source = last->literal.value.str;
        uint32_t count = 0;
        for (uint32_t i = 0; i < source.length; count++)
            next_code_point(source, &i);
        return literal((struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = count});
    } else if (op == OPCODE_COUNT_SCALARS)
        js = format("$scalars({})", arg);
    else if (op == OPCODE_NEG)
        js = format("(-{})", arg);
    else if (op == OPCODE_NOT)
        js = format("(!{})", arg);
    else
        js = format("({}{}{})", first->js, slice_of(operators[op]), arg);
    struct witness_term *t = expression(js);
    t->op = op;
    t->left = first;
    t->right = unary ? nullptr : last;
    if (op == OPCODE_CONCAT && (uint64_t)first->bound + last->bound <= MAX_STRING)
        t->bound = first->bound + last->bound;
    return t;
}

static struct witness_term *witness_lower_body(struct witness_lowering *ctx, struct plan_code code, unsigned depth,
                                               struct witness_terms locals, bool *staged);

static struct witness_term *arithmetic(const struct plan *plan, const struct functions_row *fn,
                                       struct witness_term **args, unsigned depth) {
    struct witness_terms locals = {};
    struct slice_list params = {}, inputs = {};
    for (uint32_t i = 0; i < fn->arity; i++) {
        struct slice source = args[i]->js;
        struct slice name = source;
        for (uint32_t j = 0; j < source.length; j++) {
            if (is_ascii_alphanumeric(source.at[j]) || source.at[j] == '_')
                continue;
            name = format("$f{}", i);
            PUSH(&params, name);
            PUSH(&inputs, source);
            break;
        }
        PUSH(&locals, expression(name));
    }
    struct witness_lowering ctx = {.plan = plan};
    bool staged;
    struct witness_term *value = witness_lower_body(&ctx, fn->body, depth + 1, locals, &staged);
    if (!value)
        return nullptr;
    if (!params.count)
        return expression(value->js);
    return expression(format("(({})=>{})({})", slice_join(params, TEXT(",")), value->js,
                             slice_join(inputs, TEXT(","))));
}

static struct witness_term *witness_lower_body(struct witness_lowering *ctx, struct plan_code code, unsigned depth,
                                               struct witness_terms locals, bool *staged) {
    if (depth > 32)
        return nullptr;
    const struct plan *plan = ctx->plan;
    struct branch_frame frame = {.locals = locals};
    struct witness_terms *stack = &frame.stack;
    struct witness_choices branches = {};
    struct u32_list fixed_arms = {};
    uint32_t skip_to = 0;
    auto ops = bytecode_instructions(plan_code(plan, code));
    for (uint32_t index = 0; index < ops.count; index++) {
        if (!ops.at[index].ok)
            return nullptr;
        struct bytecode_instruction step = ops.at[index].value;
        if (step.pc < skip_to)
            continue;
        while (branches.count && branches.at[branches.count - 1].join == step.pc)
            if (!merge(ctx, *POP(&branches), &frame))
                return nullptr;
        uint32_t id = step.args.at[0];
        const struct bytecode_instruction *next = index + 1 < ops.count && ops.at[index + 1].ok
                                                  ? &ops.at[index + 1].value : nullptr;
        struct witness_term *value;
        bool stage = step.op == OPCODE_DIV || step.op == OPCODE_REM || step.op == OPCODE_CALL_FN;
        switch (step.op) {
        case OPCODE_NUMBER:
            value = literal((struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = step.number});
            break;
        case OPCODE_STR:
            value = literal(plan_value_str(plan_str(plan, (struct str_id){id})));
            break;
        case OPCODE_BOOL:
            value = literal((struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = id != 0});
            break;
        case OPCODE_UNIT:
            value = expression(TEXT("undefined"));
            break;
        case OPCODE_NONE:
            value = optional(nullptr);
            break;
        case OPCODE_SOME:
            if (!stack->count || stack->at[stack->count - 1]->option)
                return nullptr;
            value = optional(*POP(stack));
            break;
        case OPCODE_LOAD_SLOT:
            if (!scalar_slot(plan, id))
                return nullptr;
            value = expression(format("s{}", id));
            value->op = step.op;
            value->slot = id;
            break;
        case OPCODE_LOAD_PARAM:
            if (!ctx->action || id >= ctx->params)
                return nullptr;
            value = expression(TEXT("e.target.value"));
            break;
        case OPCODE_LOAD_DERIVE: {
            if (id >= plan->derives.count)
                return nullptr;
            uint64_t key = ((uint64_t)depth << 32) | id;
            struct witness_term **known = witness_derives_get(ctx->pure, key);
            if (known) {
                value = BOX(**known);
                break;
            }
            bool nested;
            value = witness_lower_body(ctx, plan_derive(plan, id)->body, depth + 1, (struct witness_terms){}, &nested);
            if (!value)
                return nullptr;
            if (!nested)
                witness_derives_put(&ctx->pure, key, value);
            frame.stages += nested;
            value = BOX(*value);
            break;
        }
        case OPCODE_BIND_LOCAL:
            if (!stack->count)
                return nullptr;
            PUSH(&frame.locals, *POP(stack));
            continue;
        case OPCODE_LOAD_LOCAL:
            if (id >= frame.locals.count)
                return nullptr;
            PUSH(stack, frame.locals.at[id]);
            continue;
        case OPCODE_DROP_LOCAL:
            if (!POP(&frame.locals))
                return nullptr;
            continue;
        case OPCODE_POP:
            if (!POP(stack))
                return nullptr;
            continue;
        case OPCODE_JUMP_IF_NONE:
            if (!stack->count)
                return nullptr;
            value = stack->at[stack->count - 1];
            if (value->op == OPCODE_NONE)
                skip_to = id;
            else if (value->op == OPCODE_SOME)
                PUSH(&fixed_arms, id);
            else
                return nullptr;
            continue;
        case OPCODE_UNWRAP:
            if (!stack->count || stack->at[stack->count - 1]->op != OPCODE_SOME)
                return nullptr;
            value = *POP(stack);
            PUSH(stack, value->left);
            continue;
        case OPCODE_JUMP_IF_FALSE: {
            if (!stack->count)
                return nullptr;
            struct witness_term *test = *POP(stack);
            struct branch_frame snapshot = {COPY(frame.stack), COPY(frame.locals), frame.stages};
            PUSH(&branches, {.test = test, .other = id, .frame = snapshot, .prefix = frame.stages});
            continue;
        }
        case OPCODE_JUMP: {
            if (!next)
                return nullptr;
            if (fixed_arms.count && next->pc == fixed_arms.at[fixed_arms.count - 1]) {
                fixed_arms.count--;
                skip_to = id;
                continue;
            }
            if (!branches.count)
                return nullptr;
            struct witness_choice *branch = &branches.at[branches.count - 1];
            if (branch->join || next->pc != branch->other || id <= branch->other)
                return nullptr;
            struct branch_frame start = branch->frame;
            branch->frame = frame;
            branch->join = id;
            frame = start;
            continue;
        }
        case OPCODE_CALL_FN: {
            if (id >= plan->functions.count)
                return nullptr;
            const struct functions_row *fn = &plan->functions.at[id];
            if (stack->count < fn->arity)
                return nullptr;
            stack->count -= fn->arity;
            value = arithmetic(plan, fn, stack->at + stack->count, depth);
            break;
        }
        case OPCODE_CALL: {
            struct stdlib_option fn = stdlib_from_wire(id);
            if (!fn.some || stack->count < stdlib_arity(fn.value))
                return nullptr;
            uint32_t n = stdlib_arity(fn.value);
            stack->count -= n;
            value = call(plan, fn.value, stack->at + stack->count, n);
            stage = fn.value == STDLIB_ESCAPE_HTML && value && !value->literal.some;
            break;
        }
        case OPCODE_LIST:
            if (!ctx->checked || id != 1 || !stack->count || !next || next->op != OPCODE_CALL
                || next->args.at[0] != STDLIB_LENGTH)
                return nullptr;
            value = expression(format("[{}]", (*POP(stack))->js));
            break;
        case OPCODE_STORE_SLOT:
            if (depth || !stack->count || branches.count || !scalar_slot(plan, id))
                return nullptr;
            value = *POP(stack);
            PUSH(&ctx->writes, format("s{}={}", id, value->js));
            continue;
        case OPCODE_RETURN:
            if (next)
                return nullptr;
            continue;
        default:
            value = primitive(step.op, stack);
            if (step.op == OPCODE_CONCAT && value && value->bound > MAX_STRING)
                stage = true;
            break;
        }
        if (!value)
            return nullptr;
        if (stage && ctx->checked) {
            value = temporary(ctx, step.pc, value);
            frame.stages++;
        }
        PUSH(stack, value);
    }
    if (branches.count || fixed_arms.count)
        return nullptr;
    *staged = frame.stages != 0;
    if (!depth && !stack->count && ctx->writes.count)
        return expression(TEXT("undefined"));
    return stack->count == 1 ? stack->at[0] : nullptr;
}

static void record_body(const struct plan *plan, struct plan_code code, struct slice name,
                        bool action, uint32_t params, struct json_list *bodies, struct slice_list *unknown) {
    struct arena scratch = {};
    arena_open(&scratch);
    struct witness_lowering ctx = {.plan = plan, .params = params, .action = action,
                                   .checked = action && !plan->router.some};
    bool staged;
    struct witness_term *value = witness_lower_body(&ctx, code, 0, (struct witness_terms){}, &staged);
    struct slice js = {};
    if (value)
        js = action && ctx.writes.count ? slice_join(ctx.writes, TEXT(";")) : value->js;
    arena_close(&scratch);
    if (value) {
        struct u8_x32 hash = sha256(text_of_bytes(plan_code(plan, code)));
        struct json body = OBJECT({TEXT("body"), json_text(name)},
                                  {TEXT("plan_code_sha256"), json_text(hex_text(hash.at, sizeof hash.at))},
                                  {TEXT("emitted_js"), json_text(slice_copy(js))});
        PUSH(bodies, body);
    } else
        PUSH(unknown, name);
    arena_free(&scratch);
}

struct json web_lowering_witness(const struct plan *plan, struct slice_slice_map files, struct slice recipe) {
    struct json_list bodies = {};
    struct slice_list unknown = {};
    EACH (d, plan->derives)
        record_body(plan, d->body, format("derive {}", plan_str(plan, d->name)), false, 0, &bodies, &unknown);
    EACH (a, plan->actions)
        record_body(plan, a->body, format("action {}", plan_str(plan, a->name)), true, a->params.len,
                    &bodies, &unknown);
    return OBJECT({TEXT("artifact_sha256"), json_text(web_artifact_digest(files))},
                  {TEXT("build_recipe_sha256"), json_text(recipe)},
                  {TEXT("bodies"), json_array(bodies)},
                  {TEXT("unvalidated"), json_texts(unknown)});
}
