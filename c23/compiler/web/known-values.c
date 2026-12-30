// web/src/known_values.rs
#include "known-values.h"
#include "address-check.h"
#include <math.h>

enum output_kind {
    KEEP_OP, KNOWN_VALUE, READ_DERIVE, READ_LOCAL, WRITE_LOCAL, END_LOCAL, JUMP_TO, PLACE_LABEL, OMIT
};

struct output_op {
    enum output_kind kind;
    uint32_t index;
    enum opcode jump;
    struct plan_value value;
};
LIST(output_ops, struct output_op);

struct value_ref {
    struct plan_value_option value;
    struct u32_option simple;
};
LIST(value_refs, struct value_ref);

struct folded_local {
    struct value_ref from;
    struct u32_option outer;
    struct u32_list steps;
    uint32_t loads, end, hidden_until;
    bool gone;
};
LIST(folded_locals, struct folded_local);

struct folded_derive {
    bool open, done;
    uint32_t source;
    struct plan_value_option value;
};

struct constants {
    const struct plan *plan;
    const struct sites *sites;
    struct folded_derive *derives;
    struct plan_builder builder;
    struct u64_u64_map codes;
    uint32_t depth;
};

struct call_site {
    uint32_t end;
    struct u32_list params;
};
LIST(call_sites, struct call_site);

struct call_point {
    struct call_sites calls;
    bool known, decided;
};

struct fold_body {
    struct constants *cx;
    struct u8_list code;
    struct bytecode_instruction_list ops;
    struct output_ops items;
    struct value_refs stack;
    struct u32_list locals;
    struct folded_locals bounds;
    struct call_point *points;
    uint32_t labels;
    bool changed, replay;
};

static bool read_body(struct fold_body *body, struct plan_code code);
static bool run(struct fold_body *body, uint32_t start, uint32_t end, uint32_t floor, uint32_t depth);

static bool paged(const struct plan *plan, uint32_t id) {
    return plan->resource_pages.count && bytecode_page_derive(plan, id).some;
}

static struct folded_derive read_derive(struct constants *cx, uint32_t id) {
    const struct plan *plan = cx->plan;
    struct folded_derive *cached = &cx->derives[id];
    if (cached->done)
        return *cached;
    if (cached->open || cx->depth >= 64)
        return (struct folded_derive){.source = id};
    cached->open = true;
    cached->source = id;
    if (!plan_component_prop(plan, id).some && !paged(plan, id)) {
        const struct derives_row *row = plan_derive(plan, id);
        struct fold_body nested = {.cx = cx};
        cx->depth++;
        if (read_body(&nested, row->body)) {
            cached->value = nested.stack.at[0].value;
            const struct output_op *only = nullptr;
            EACH (item, nested.items) {
                if (item->kind == OMIT)
                    continue;
                if (only) {
                    only = nullptr;
                    break;
                }
                only = item;
            }
            if (only && only->kind == READ_DERIVE) {
                const struct derives_row *other = plan_derive(plan, only->index);
                if (row->ty == other->ty && (row->unsettled || !other->unsettled)
                    && !paged(plan, only->index))
                    cached->source = only->index;
            }
        }
        cx->depth--;
    }
    cached->open = false;
    cached->done = true;
    return *cached;
}

static bool writable(const struct plan_value *value) {
    while (value->kind == PLAN_VALUE_OPTION && value->option)
        value = value->option;
    return value->kind == PLAN_VALUE_BOOL || value->kind == PLAN_VALUE_OPTION
           || (value->kind == PLAN_VALUE_NUMBER && isfinite(value->number))
           || (value->kind == PLAN_VALUE_STR && value->str.length <= 256);
}

static void original(struct fold_body *body, struct asm_ *out, uint32_t at) {
    struct bytecode_instruction op = body->ops.at[at];
    uint32_t next = body->ops.at[at + 1].pc;
    asm__emit(out, op.op, SUBLIST(body->code, op.pc + 1, next));
}

// Leave a refusing operation at its original place so only an executed expression can refuse.
static bool calculate(struct fold_body *body, uint32_t at, uint32_t first, struct plan_value *value) {
    struct bytecode_instruction step = body->ops.at[at];
    if (step.op == OPCODE_CALL) {
        enum stdlib fn = (enum stdlib)step.args.at[0];
        if (!calls_pure(fn) || fn == STDLIB_ENCODE_ROUTE_SEGMENT)
            return false;
    } else if (core_eval_reads_resource(step.op) || opcode_reads_mutation(step.op)
               || step.op == OPCODE_NATIVE_PROPS || step.op == OPCODE_PENDING_KEY)
        return false;
    if (body->stack.count - first > UINT16_MAX)
        return false;
    struct asm_ expr = asm__new();
    struct plan_value_list args = {};
    for (uint32_t i = first; i < body->stack.count; i++) {
        struct plan_value_option arg = body->stack.at[i].value;
        if (!arg.some)
            return false;
        asm__load_local(&expr, i - first);
        PUSH(&args, arg.value);
    }
    original(body, &expr, at);
    struct core_eval_step_list steps;
    struct slice why = {};
    TRY(steps_lower(asm__finish(expr), &steps, &why));
    struct core_eval_scope scope = {};
    struct fuel fuel = {};
    struct trap trap = {};
    struct core_eval_frame frame = core_eval_frame_new(steps, body->cx->plan, &scope, &fuel);
    frame.locals = args;
    return core_eval_execute(&frame, value, &trap) && writable(value);
}

static void known(struct fold_body *body, struct plan_value value) {
    PUSH(&body->stack, {.value = {true, value}, .simple = {true, body->items.count}});
    PUSH(&body->items, {.kind = KNOWN_VALUE, .value = value});
}

static void bind_value(struct fold_body *body, struct value_ref from) {
    struct folded_local local = {.from = from, .end = body->items.count};
    if (body->locals.count)
        local.outer = (struct u32_option){true, *LAST(body->locals)};
    PUSH(&body->locals, body->bounds.count);
    PUSH(&body->bounds, local);
}

static bool step(struct fold_body *body, uint32_t at, uint32_t floor) {
    struct bytecode_instruction op = body->ops.at[at];
    uint32_t id = op.args.at[0], pos = body->items.count;
    struct value_refs *stack = &body->stack;
    switch (op.op) {
    case OPCODE_NUMBER:
        known(body, (struct plan_value){PLAN_VALUE_NUMBER, .number = op.number});
        break;
    case OPCODE_BOOL:
        known(body, (struct plan_value){PLAN_VALUE_BOOL, .bool_ = id != 0});
        break;
    case OPCODE_STR:
        known(body, plan_value_str(plan_str(body->cx->plan, (struct str_id){id})));
        break;
    case OPCODE_NONE:
        known(body, PLAN_VALUE_NONE);
        break;
    case OPCODE_LOAD_DERIVE: {
        struct folded_derive read = read_derive(body->cx, id);
        if (read.value.some) {
            body->changed = true;
            known(body, read.value.value);
        } else {
            body->changed |= read.source != id;
            PUSH(&body->items, {.kind = READ_DERIVE, .index = read.source});
            PUSH(stack, {});
        }
        break;
    }
    case OPCODE_BIND_LOCAL:
        if (stack->count <= floor)
            return false;
        bind_value(body, stack->at[--stack->count]);
        PUSH(&LAST(body->bounds)->steps, pos);
        PUSH(&body->items, {.kind = WRITE_LOCAL});
        break;
    case OPCODE_LOAD_LOCAL: {
        if (id >= body->locals.count)
            return false;
        uint32_t index = body->locals.at[id];
        struct folded_local *local = &body->bounds.at[index];
        if (local->from.value.some && local->hidden_until <= at) {
            body->changed = true;
            known(body, local->from.value.value);
        } else {
            local->loads++;
            PUSH(&body->items, {.kind = READ_LOCAL, .index = index});
            PUSH(stack, {.simple = {true, pos}});
        }
        break;
    }
    case OPCODE_DROP_LOCAL: {
        if (!body->locals.count)
            return false;
        uint32_t local = body->locals.at[--body->locals.count];
        PUSH(&body->bounds.at[local].steps, pos);
        PUSH(&body->items, {.kind = END_LOCAL});
        if (stack->count && !LAST(*stack)->value.some)
            LAST(*stack)->simple.some = false;
        break;
    }
    case OPCODE_POP:
        if (stack->count <= floor)
            return false;
        if (LAST(*stack)->value.some)
            body->items.at[LAST(*stack)->simple.value].kind = OMIT;
        else
            PUSH(&body->items, {.kind = KEEP_OP, .index = at});
        stack->count--;
        break;
    case OPCODE_LOAD_SLOT:
    case OPCODE_LOAD_ITEM:
    case OPCODE_LOAD_BOUND:
    case OPCODE_LOAD_INDEX:
    case OPCODE_LOAD_PARAM:
        PUSH(&body->items, {.kind = KEEP_OP, .index = at});
        PUSH(stack, {.simple = {true, pos}});
        break;
    case OPCODE_FIELD:
        if (stack->count <= floor || LAST(*stack)->value.some)
            return false;
        PUSH(&body->items, {.kind = KEEP_OP, .index = at});
        break;
    default: {
        uint32_t count;
        bool produces;
        if (!address_stack_effect(body->cx->plan, op, &count, &produces) || !produces
            || stack->count < floor || stack->count - floor < count)
            return false;
        uint32_t first = stack->count - count;
        struct plan_value value;
        if (calculate(body, at, first, &value)) {
            body->changed = true;
            for (uint32_t i = first; i < stack->count; i++)
                body->items.at[stack->at[i].simple.value].kind = OMIT;
            stack->count = first;
            known(body, value);
        } else {
            stack->count = first;
            PUSH(&body->items, {.kind = KEEP_OP, .index = at});
            PUSH(stack, {});
        }
    }
    }
    return true;
}

static uint32_t index_at(const struct fold_body *body, size_t pc) {
    uint32_t lo = 0, hi = body->ops.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (body->ops.at[mid].pc == pc)
            return mid;
        if (body->ops.at[mid].pc < pc)
            lo = mid + 1;
        else
            hi = mid;
    }
    return UINT32_MAX;
}

// A call whose result and choices remain live keeps its arguments when it is shared.
static void arrive(struct fold_body *body, uint32_t at) {
    if (!body->points)
        return;
    struct call_point *point = &body->points[at];
    point->known = body->stack.count && LAST(body->stack)->value.some;
    EACH (call, point->calls) {
        uint32_t n = 0;
        EACH (local, call->params) {
            if (*local >= body->locals.count)
                continue;
            struct folded_local *bound = &body->bounds.at[body->locals.at[*local]];
            if (!bound->from.value.some)
                continue;
            if (body->replay && bound->hidden_until < call->end)
                bound->hidden_until = call->end;
            call->params.at[n++] = *local;
        }
        call->params.count = n;
    }
}

static bool run(struct fold_body *body, uint32_t start, uint32_t end, uint32_t floor, uint32_t depth) {
    if (depth > 256 || start > end)
        return false;
    for (uint32_t i = start; i < end;) {
        arrive(body, i);
        struct bytecode_instruction op = body->ops.at[i];
        if (op.op != OPCODE_JUMP_IF_FALSE && op.op != OPCODE_JUMP_IF_NONE
            && op.op != OPCODE_MAP && op.op != OPCODE_FILTER) {
            TRY(step(body, i++, floor));
            continue;
        }
        if (body->stack.count <= floor)
            return false;
        uint32_t base = body->stack.count - 1;
        uint32_t other = index_at(body, op.args.at[0]);
        if (other <= i || other > end)
            return false;
        if (op.op == OPCODE_MAP || op.op == OPCODE_FILTER) {
            uint32_t label = body->labels++, locals = body->locals.count;
            PUSH(&body->items, {.kind = JUMP_TO, .index = label, .jump = op.op});
            body->stack.count = base;
            bind_value(body, (struct value_ref){});
            bind_value(body, (struct value_ref){});
            TRY(run(body, i + 1, other, base, depth + 1));
            if (body->stack.count != base + 1 || body->locals.count != locals + 2)
                return false;
            PUSH(&body->items, {.kind = PLACE_LABEL, .index = label});
            body->locals.count = locals;
            body->stack.at[base] = (struct value_ref){};
            i = other;
            continue;
        }
        if (other <= i + 1 || body->ops.at[other - 1].op != OPCODE_JUMP)
            return false;
        uint32_t done = index_at(body, body->ops.at[other - 1].args.at[0]);
        if (done <= other || done > end)
            return false;
        struct value_ref test = body->stack.at[base];
        bool option = op.op == OPCODE_JUMP_IF_NONE;
        if (!option)
            body->stack.count--;
        if (test.value.some && test.value.value.kind == (option ? PLAN_VALUE_OPTION : PLAN_VALUE_BOOL)) {
            bool yes = option ? test.value.value.option != nullptr : test.value.value.bool_;
            if (!option)
                body->items.at[test.simple.value].kind = OMIT;
            body->changed = true;
            if (body->points)
                body->points[i].decided = true;
            TRY(run(body, yes ? i + 1 : other, yes ? other - 1 : done, base, depth + 1));
            arrive(body, yes ? other - 1 : done);
            if (body->stack.count != base + 1)
                return false;
        } else {
            uint32_t no = body->labels++, join = body->labels++;
            PUSH(&body->items, {.kind = JUMP_TO, .index = no, .jump = op.op});
            struct u32_list locals = u32_list_clone(body->locals);
            struct value_refs saved = {};
            EXTEND(&saved, body->stack);
            TRY(run(body, i + 1, other - 1, base, depth + 1));
            arrive(body, other - 1);
            if (body->stack.count != base + 1)
                return false;
            uint32_t level = body->locals.count;
            body->stack = saved;
            body->locals = locals;
            PUSH(&body->items, {.kind = JUMP_TO, .index = join, .jump = OPCODE_JUMP});
            PUSH(&body->items, {.kind = PLACE_LABEL, .index = no});
            TRY(run(body, other, done, base, depth + 1));
            if (body->stack.count != base + 1 || level != body->locals.count)
                return false;
            PUSH(&body->items, {.kind = PLACE_LABEL, .index = join});
            body->stack.at[base] = (struct value_ref){};
        }
        i = done;
    }
    return true;
}

static void track_calls(struct fold_body *body) {
    if (body->cx->depth || !body->cx->sites)
        return;
    const struct asm_expansion_list *notes =
        u8_list_asm_expansion_list_map_get(body->cx->sites->expansions, body->code);
    if (!notes)
        return;
    body->points = allocate(sizeof(*body->points) * body->ops.count);
    EACH (note, *notes) {
        uint32_t start = index_at(body, note->start), end = index_at(body, note->end);
        if (start >= end || end >= body->ops.count)
            continue;
        struct call_site call = {.end = end};
        EACH (param, note->params)
            if (param->first == OPCODE_LOAD_LOCAL)
                PUSH(&call.params, param->second);
        if (call.params.count)
            PUSH(&body->points[start].calls, call);
    }
}

static bool shares_calls(struct fold_body *body) {
    if (!body->points)
        return false;
    bool replay = false;
    uint32_t next = body->ops.count;
    for (uint32_t i = body->ops.count; i > 0; i--) {
        struct call_point *point = &body->points[i - 1];
        if (point->decided)
            next = i - 1;
        EACH (call, point->calls) {
            if (body->points[call->end].known || next < call->end)
                call->params.count = 0;
            replay |= call->params.count != 0;
        }
    }
    return replay;
}

static bool read_body(struct fold_body *body, struct plan_code code) {
    body->code = plan_code_at(body->cx->plan, code);
    EACH (step, bytecode_instructions(body->code)) {
        if (!step->ok)
            return false;
        PUSH(&body->ops, step->value);
    }
    if (!body->ops.count || LAST(body->ops)->op != OPCODE_RETURN)
        return false;
    track_calls(body);
    TRY(run(body, 0, body->ops.count - 1, 0, 0));
    arrive(body, body->ops.count - 1);
    if (shares_calls(body)) {
        *body = (struct fold_body){.cx = body->cx, .code = body->code, .ops = body->ops,
                                  .points = body->points, .replay = true};
        TRY(run(body, 0, body->ops.count - 1, 0, 0));
    }
    if (body->stack.count != 1 || body->locals.count != 0)
        return false;
    // A removed local can be the last reader of an earlier one.
    for (uint32_t i = body->bounds.count; i > 0; i--) {
        struct folded_local *local = &body->bounds.at[i - 1];
        if (!local->from.simple.some || local->loads)
            continue;
        local->gone = true;
        EACH (pc, local->steps)
            body->items.at[*pc].kind = OMIT;
        for (uint32_t j = local->from.simple.value; j < local->end; j++) {
            struct output_op *item = &body->items.at[j];
            if (item->kind == READ_LOCAL)
                body->bounds.at[item->index].loads--;
            item->kind = OMIT;
        }
    }
    return true;
}

static struct asm_ assemble(struct fold_body *body) {
    struct asm_ out = asm__new();
    struct label *labels = allocate(sizeof(*labels) * body->labels);
    for (uint32_t i = 0; i < body->labels; i++)
        labels[i] = asm__label(&out);
    EACH (item, body->items) {
        uint32_t id = item->index;
        switch (item->kind) {
        case KEEP_OP:
            original(body, &out, id);
            break;
        case KNOWN_VALUE:
            plan_builder_push_literal(&body->cx->builder, &out, &item->value);
            break;
        case READ_DERIVE:
            asm__load_derive(&out, id);
            break;
        case READ_LOCAL: {
            uint16_t index = 0;
            for (struct u32_option parent = body->bounds.at[id].outer; parent.some;
                 parent = body->bounds.at[parent.value].outer)
                index += !body->bounds.at[parent.value].gone;
            asm__load_local(&out, index);
            break;
        }
        case WRITE_LOCAL:
            asm__bind_local(&out);
            break;
        case END_LOCAL:
            asm__drop_local(&out);
            break;
        case JUMP_TO:
            if (item->jump == OPCODE_JUMP)
                asm__jump(&out, labels[id]);
            else if (item->jump == OPCODE_JUMP_IF_FALSE)
                asm__jump_if_false(&out, labels[id]);
            else if (item->jump == OPCODE_JUMP_IF_NONE)
                asm__jump_if_none(&out, labels[id]);
            else
                asm__each_item(&out, item->jump, labels[id]);
            break;
        case PLACE_LABEL:
            asm__place(&out, labels[id]);
            break;
        case OMIT:
            break;
        }
    }
    return out;
}

static uint64_t address(struct plan_code code) {
    return ((uint64_t)code.offset << 32) | code.len;
}

static void settle(void *raw, struct plan_code *code) {
    struct constants *cx = raw;
    if (!code->len)
        return;
    uint64_t key = address(*code);
    const uint64_t *found = u64_u64_map_get(cx->codes, key);
    if (found) {
        *code = (struct plan_code){*found >> 32, (uint32_t)*found};
        return;
    }
    struct fold_body body = {.cx = cx};
    if (read_body(&body, *code) && body.changed)
        *code = plan_builder_code(&cx->builder, assemble(&body));
    u64_u64_map_put(&cx->codes, key, address(*code));
}

static void decide_regions(struct plan_builder *builder) {
    struct plan_code guards[2] = {};
    EACH (region, builder->plan.regions) {
        if (region->kind != REGION_KIND_WHEN)
            continue;
        struct u8_list bytes = plan_code_at(&builder->plan, region->subject);
        if (bytes.count != 3 || bytes.at[0] != OPCODE_BOOL || bytes.at[2] != OPCODE_RETURN)
            continue;
        bool yes = bytes.at[1] != 0;
        if (!guards[yes].len) {
            struct plan_value value = {PLAN_VALUE_BOOL, .bool_ = yes};
            uint32_t ty = plan_builder_primitive(builder, TYPE_KIND_BOOL);
            struct plan_code body = plan_builder_constant(builder, &value);
            struct slice name = yes ? TEXT("#app-data-guard-true") : TEXT("#app-data-guard-false");
            uint32_t id = plan_builder_derive(builder, name, ty, body);
            struct asm_ expr = asm__new();
            asm__load_derive(&expr, id);
            guards[yes] = plan_builder_code(builder, expr);
        }
        region->subject = guards[yes];
    }
}

bool web_known_values(const struct plan *plan, const struct sites *sites, struct plan *result,
                      struct slice *error) {
    struct constants cx = {.plan = plan, .sites = sites, .builder = plan_builder_from_plan(plan_clone(plan))};
    cx.derives = allocate(sizeof(*cx.derives) * plan->derives.count);
    // Source ranges of commands and writes refer to the original action body.
    EACH (action, plan->actions)
        u64_u64_map_put(&cx.codes, address(action->body), address(action->body));
    plan_each_code_mut(&cx.builder.plan, settle, &cx);
    EACH (page, cx.builder.plan.resource_pages) {
        struct asm_ key;
        TRY(bytecode_page_query_key(&cx.builder.plan, page->resource, page->next_expr, &key, error));
        page->query_key_expr = plan_builder_code(&cx.builder, key);
    }
    decide_regions(&cx.builder);
    *result = cx.builder.plan;
    return true;
}
