// web/src/assets.rs. Follow only the values that can reach a URL, including later slot writes.
#include "asset-flow.h"

// A branch shares the values already on the stack. A join adds one choice,
// so the walk through a shared tail never enumerates paths through the body.
enum flow_kind { FLOW_LITERAL, FLOW_SOURCE, FLOW_MERGE, FLOW_RECORD, FLOW_FIELD, FLOW_CASE };
struct asset_flow;
LIST(asset_flow_list, struct asset_flow *);
struct asset_flow {
    enum flow_kind kind;
    uint32_t id;
    enum opcode op;
    bool suffix, query, local;
    struct asset_flow *left, *right;
    struct asset_flow_list fields;
};
struct asset_flow_write {
    uint32_t id, parameter;
    struct asset_flow *value;
};
LIST(asset_flow_writes, struct asset_flow_write);
struct body {
    struct asset_flow *result;
    struct asset_flow_writes writes;
};
MAP(asset_bodies, uint64_t, struct body *, u64_order);
struct asset_writer {
    uint32_t action;
    struct asset_flow *value;
};
LIST(asset_writers, struct asset_writer);
MAP(asset_outputs, uint64_t, struct asset_writers, u64_order);
struct web_asset_flow {
    const struct plan *plan;
    struct asset_bodies bodies;
    struct asset_outputs outputs;
    bool indexed;
};
struct asset_flow_state {
    struct asset_flow_list stack, locals;
};
struct program {
    const struct plan *plan;
    struct bytecode_instruction_bytecode_decode_error_result_list steps;
    struct body *body;
};

static struct asset_flow *leaf(enum flow_kind kind, uint32_t id) {
    struct asset_flow *f = NEW(struct asset_flow);
    f->kind = kind;
    f->id = id;
    return f;
}

static struct asset_flow *merge(struct asset_flow *a, struct asset_flow *b) {
    if (!a || a == b)
        return b;
    if (!b)
        return a;
    struct asset_flow *result = leaf(FLOW_MERGE, 0);
    result->left = a;
    result->right = b;
    result->local = a->local || b->local;
    result->query = a->query || b->query;
    result->suffix = a->suffix || b->suffix;
    return result;
}

static struct asset_flow *pop_flow(struct asset_flow_list *stack) {
    struct asset_flow **last = POP(stack);
    return last ? *last : nullptr;
}

static struct asset_flow *without_flags(struct asset_flow *value) {
    if (!value || (!value->suffix && !value->query))
        return value;
    struct asset_flow *copy = NEW(struct asset_flow);
    *copy = *value;
    copy->suffix = false;
    copy->query = false;
    return copy;
}

static struct asset_flow *concatenate(struct asset_flow *a, struct asset_flow *b) {
    if (!a)
        return nullptr;
    if (a->query || (a->local && b && b->suffix)) {
        struct asset_flow *copy = NEW(struct asset_flow);
        *copy = *a;
        copy->query = true;
        return copy;
    }
    if (a->suffix) {
        struct asset_flow *suffix = leaf(FLOW_MERGE, 0);
        suffix->suffix = true;
        return suffix;
    }
    // The left side of a path like assets/photos/<id> does not name a file.
    return nullptr;
}

static void join(struct asset_flow_list *dst, struct asset_flow_list src) {
    for (uint32_t i = 0; i < src.count; i++) {
        if (i >= dst->count)
            PUSH(dst, src.at[i]);
        else
            dst->at[i] = merge(dst->at[i], src.at[i]);
    }
}

static struct asset_flow *call_flow(struct asset_flow_list *stack, enum stdlib fn) {
    size_t arity = stdlib_arity(fn);
    uint32_t from = stack->count > arity ? stack->count - (uint32_t)arity : 0;
    struct asset_flow *result = arity && stack->count >= arity ? stack->at[from] : nullptr;
    uint32_t end = stack->count;
    stack->count = from;
    switch (fn) {
    case STDLIB_TO_UPPER_CASE:
    case STDLIB_TO_LOWER_CASE: {
        struct asset_flow *applied = leaf(FLOW_CASE, fn);
        applied->left = result;
        applied->local = result && result->local;
        return applied;
    }
    case STDLIB_TO_STRING:
        return result;
    case STDLIB_CONCAT:
        for (uint32_t i = from + 1; i < end; i++)
            result = merge(result, stack->at[i]);
        return without_flags(result);
    case STDLIB_SLICE:
    case STDLIB_FIRST:
    case STDLIB_AT:
    case STDLIB_SORT_BY:
    case STDLIB_TRIM:
    case STDLIB_FLAT:
        return without_flags(result);
    default:
        return nullptr;
    }
}

static uint32_t jump_index(const struct program *program, uint32_t lo, uint32_t hi, uint32_t pc) {
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (program->steps.at[mid].value.pc < pc)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

static struct asset_flow *trace_range(const struct program *program, uint32_t start, uint32_t end,
                                      struct asset_flow_list locals) {
    struct asset_flow_state **pending = allocate((end - start + 1) * sizeof *pending);
    struct asset_flow_state state = {.locals = locals};
    struct asset_flow_list *stack = &state.stack;
    struct asset_flow *returned = nullptr;
    bool active = true;
    for (uint32_t i = start; i < end; i++) {
        struct asset_flow_state *branch = pending[i - start];
        if (branch) {
            if (active) {
                join(stack, branch->stack);
                join(&state.locals, branch->locals);
            } else {
                state = *branch;
                active = true;
            }
        }
        if (!active)
            continue;
        struct bytecode_instruction ins = program->steps.at[i].value;
        uint32_t id = (uint32_t)ins.args.at[0];
        struct asset_flow *v = nullptr;
        uint32_t discard = 0;
        switch (ins.op) {
        case OPCODE_STR: {
            v = leaf(FLOW_LITERAL, id);
            struct slice text = plan_str(program->plan, (struct str_id){id}), path, suffix;
            v->local = web_local_asset(text, &path, &suffix) && !slice_ends(path, TEXT("/"));
            v->query = v->local && suffix.length;
            v->suffix = slice_starts(text, TEXT("?")) || slice_starts(text, TEXT("#"));
            break;
        }
        case OPCODE_LOAD_DERIVE:
        case OPCODE_LOAD_SLOT:
        case OPCODE_LOAD_RESOURCE:
        case OPCODE_LOAD_ITEM:
        case OPCODE_LOAD_BOUND:
        case OPCODE_LOAD_PARAM:
            v = leaf(FLOW_SOURCE, id);
            v->op = ins.op;
            v->local = true;
            break;
        case OPCODE_FIELD:
            v = leaf(FLOW_FIELD, id);
            v->left = pop_flow(stack);
            v->local = true;
            break;
        case OPCODE_SOME:
        case OPCODE_UNWRAP:
            v = without_flags(pop_flow(stack));
            break;
        case OPCODE_RECORD: {
            uint32_t count = plan_type(program->plan, id)->fields.len;
            v = leaf(FLOW_RECORD, id);
            v->fields.at = allocate(count * sizeof *v->fields.at);
            v->fields.count = count;
            while (count)
                v->fields.at[--count] = without_flags(pop_flow(stack));
            break;
        }
        case OPCODE_NATIVE_PROPS:
        case OPCODE_LIST:
            for (uint32_t n = 0; n < id && stack->count; n++) {
                v = merge(v, without_flags(pop_flow(stack)));
                if (ins.op == OPCODE_NATIVE_PROPS)
                    pop_flow(stack);
            }
            break;
        case OPCODE_CONCAT: {
            struct asset_flow *right = pop_flow(stack);
            v = concatenate(pop_flow(stack), right);
            break;
        }
        case OPCODE_BIND_LOCAL:
            PUSH(&state.locals, pop_flow(stack));
            continue;
        case OPCODE_DROP_LOCAL:
            pop_flow(&state.locals);
            continue;
        case OPCODE_LOAD_LOCAL:
            if (id < state.locals.count)
                v = state.locals.at[id];
            break;
        case OPCODE_STORE_SLOT:
            PUSH(&program->body->writes, (struct asset_flow_write){id, NONE, pop_flow(stack)});
            continue;
        case OPCODE_CALL_ACTION_PROP:
            for (uint32_t j = (uint32_t)ins.args.at[1]; j; j--)
                PUSH(&program->body->writes, (struct asset_flow_write){id, j - 1, pop_flow(stack)});
            continue;
        case OPCODE_JUMP:
        case OPCODE_JUMP_IF_FALSE:
        case OPCODE_JUMP_IF_NONE: {
            if (ins.op == OPCODE_JUMP_IF_FALSE)
                pop_flow(stack);
            uint32_t target = jump_index(program, i + 1, end, id);
            if (target == end) {
                if (stack->count)
                    returned = merge(returned, *LAST(*stack));
            } else {
                struct asset_flow_state **next = &pending[target - start];
                if (!*next)
                    *next = NEW(struct asset_flow_state);
                join(&(*next)->stack, *stack);
                join(&(*next)->locals, state.locals);
            }
            active = ins.op != OPCODE_JUMP;
            continue;
        }
        case OPCODE_MAP:
        case OPCODE_FILTER: {
            struct asset_flow *list = pop_flow(stack);
            uint32_t target = jump_index(program, i + 1, end, id);
            struct asset_flow_list callback = {};
            EXTEND(&callback, state.locals);
            PUSH(&callback, list);
            PUSH(&callback, nullptr);
            struct asset_flow *projected = trace_range(program, i + 1, target, callback);
            v = ins.op == OPCODE_FILTER ? list : projected;
            i = target - 1;
            break;
        }
        case OPCODE_RETURN:
            returned = merge(returned, pop_flow(stack));
            active = false;
            continue;
        case OPCODE_CALL:
            v = call_flow(stack, (enum stdlib)id);
            break;
        case OPCODE_CALL_FN:
            discard = program->plan->functions.at[id].arity;
            break;
        case OPCODE_COMMAND:
        case OPCODE_SEND:
            discard = (uint32_t)ins.args.at[ins.op == OPCODE_COMMAND ? 1 : 2];
            stack->count -= min_u32(stack->count, discard);
            continue;
        case OPCODE_REFRESH:
        case OPCODE_MORE_RESOURCE:
        case OPCODE_RETRY_RESOURCE:
            continue;
        case OPCODE_SEND_KEY:
        case OPCODE_POP:
            pop_flow(stack);
            continue;
        case OPCODE_NEG:
        case OPCODE_NOT:
        case OPCODE_COUNT_SCALARS:
        case OPCODE_PENDING_KEY:
            discard = 1;
            break;
        default:
            if (ins.op >= OPCODE_ADD && ins.op <= OPCODE_GE)
                discard = 2;
            break;
        }
        stack->count -= min_u32(stack->count, discard);
        PUSH(stack, v);
    }
    return active && stack->count ? merge(returned, *LAST(*stack)) : returned;
}

static struct body *trace_body(struct web_asset_flow *cache, struct plan_code code) {
    uint64_t key = (uint64_t)code.offset << 32 | code.len;
    struct body **known = asset_bodies_get(cache->bodies, key);
    if (known)
        return *known;
    struct program program = {.plan = cache->plan,
                              .body = NEW(struct body),
                              .steps = bytecode_instructions(plan_code(cache->plan, code))};
    asset_bodies_put(&cache->bodies, key, program.body);
    EACH (step, program.steps)
        if (!step->ok)
            return program.body;
    program.body->result = trace_range(&program, 0, program.steps.count, (struct asset_flow_list){});
    return program.body;
}

struct field_path {
    uint32_t index, depth;
    const struct field_path *next;
};
struct read_path {
    const struct asset_flow *value;
    const struct field_path *field;
    uint32_t arm, use, action, parameter;
    enum stdlib transform;
};

static int read_order(const void *left, const void *right) {
    const struct read_path *a = left, *b = right;
    if (a->value != b->value)
        return (uintptr_t)a->value < (uintptr_t)b->value ? -1 : 1;
    if (a->arm != b->arm)
        return a->arm < b->arm ? -1 : 1;
    if (a->use != b->use)
        return a->use < b->use ? -1 : 1;
    if (a->action != b->action)
        return a->action < b->action ? -1 : 1;
    if (a->parameter != b->parameter)
        return a->parameter < b->parameter ? -1 : 1;
    if (a->transform != b->transform)
        return a->transform < b->transform ? -1 : 1;
    const struct field_path *x = a->field, *y = b->field;
    while (x && y) {
        if (x->index != y->index)
            return x->index < y->index ? -1 : 1;
        x = x->next;
        y = y->next;
    }
    return (x != nullptr) - (y != nullptr);
}

SET(read_paths, struct read_path, read_order);
LIST(read_queue, struct read_path);
struct asset_walk {
    struct web_asset_flow *cache;
    struct read_paths seen;
    struct read_queue queue;
    struct slice_set *out;
    bool all_literals;
};

static void enqueue(struct asset_walk *walk, struct read_path path, const struct asset_flow *value) {
    path.value = value;
    if ((value || path.parameter != NONE) && read_paths_add(&walk->seen, path))
        PUSH(&walk->queue, path);
}

static void read_code(struct asset_walk *walk, struct read_path path, struct plan_code code,
                      struct u32_option arm, uint32_t use) {
    if (!code.len)
        return;
    path.arm = arm.some ? arm.value : NONE;
    path.use = use;
    path.action = NONE;
    path.parameter = NONE;
    enqueue(walk, path, trace_body(walk->cache, code)->result);
}

static void add_source(struct asset_walk *walk, struct read_path path, struct slice text) {
    if (path.transform == STDLIB_TO_LOWER_CASE)
        text = slice_lower(text);
    else if (path.transform == STDLIB_TO_UPPER_CASE)
        text = slice_upper(text);
    struct slice name;
    if (walk->all_literals || (web_local_asset(text, &name, nullptr) && !slice_ends(name, TEXT("/"))))
        slice_set_add(walk->out, text);
}

static void read_value(struct asset_walk *walk, struct read_path path, const struct plan_value *value) {
    switch (value->kind) {
    case PLAN_VALUE_STR:
        if (!path.field)
            add_source(walk, path, value->str);
        break;
    case PLAN_VALUE_LIST:
        EACH (item, value->list)
            read_value(walk, path, item);
        break;
    case PLAN_VALUE_RECORD:
        if (!path.field) {
            EACH (field, value->record)
                read_value(walk, path, field);
        } else if (path.field->index < value->record.count) {
            const struct plan_value *selected = &value->record.at[path.field->index];
            path.field = path.field->next;
            read_value(walk, path, selected);
        }
        break;
    case PLAN_VALUE_OPTION:
        if (value->option)
            read_value(walk, path, value->option);
        break;
    default:
        break;
    }
}

static void resource_sources(struct asset_walk *walk, struct read_path path, uint32_t id) {
    const struct plan *plan = walk->cache->plan;
    struct u32_set seen = {};
    while (id < plan->resources.count && u32_set_add(&seen, id)) {
        const struct resources_row *row = &plan->resources.at[id];
        struct bytes choices[] = {row->initial, row->placeholder_value};
        for (size_t i = 0; i < 2; i++) {
            struct plan_value value;
            struct plan_error error;
            if (choices[i].len && plan_value_from_bytes(plan_bytes(plan, choices[i]), &value, &error))
                read_value(walk, path, &value);
        }
        if (!row->placeholder.some)
            break;
        id = row->placeholder.value;
    }
}

static struct u32_option caller_arm(const struct plan *plan, const struct component_uses_row *use) {
    return use->arm.some || !use->parent.some ? use->arm : plan->nodes.at[use->parent.value].arm;
}

const struct regions_row *web_frame_region(const struct plan *plan, uint32_t arm, uint32_t depth) {
    for (uint32_t n = 0; arm < plan->arms.count && n < plan->arms.count; n++) {
        const struct regions_row *region = plan_region(plan, plan_arm(plan, arm)->region);
        if (!region->arm.some) {
            bool forwarded = false;
            EACH (frame, plan->component_use_frames) {
                if (!frame->slot_arm.some || frame->slot_arm.value != arm)
                    continue;
                struct u32_option caller = caller_arm(plan, &plan->component_uses.at[frame->use_id]);
                arm = caller.some ? caller.value : NONE;
                forwarded = true;
                break;
            }
            if (forwarded)
                continue;
        }
        if (!depth)
            return region;
        depth--;
        arm = region->arm.some ? region->arm.value : NONE;
    }
    return nullptr;
}

static void derive_sources(struct asset_walk *walk, struct read_path path, uint32_t id) {
    const struct plan *plan = walk->cache->plan;
    struct u32_u32_pair_option prop = plan_component_prop(plan, id);
    if (!prop.some) {
        const struct derives_row *row = plan_derive(plan, id);
        read_code(walk, path, row->body, row->owner, path.use);
        return;
    }
    uint32_t def = prop.value.first, index = prop.value.second;
    bool specific = path.use < plan->component_uses.count && plan->component_uses.at[path.use].def == def;
    for (uint32_t uid = 0; uid < plan->component_uses.count; uid++) {
        const struct component_uses_row *use = &plan->component_uses.at[uid];
        if (use->def != def || index >= use->args.len || (specific && path.use != uid))
            continue;
        read_code(walk, path, plan_arg(plan, use->args.start + index)->expr, caller_arm(plan, use), NONE);
    }
}

static void write_sources(struct asset_walk *walk, struct read_path path, uint32_t id, uint32_t parameter) {
    struct web_asset_flow *cache = walk->cache;
    const struct plan *plan = cache->plan;
    if (!cache->indexed) {
        for (uint32_t aid = 0; aid < plan->actions.count; aid++) {
            struct body *body = trace_body(cache, plan_action(plan, aid)->body);
            EACH (write, body->writes) {
                uint64_t key = (uint64_t)write->id << 32 | write->parameter;
                struct asset_writers *writers = asset_outputs_entry(&cache->outputs, key, nullptr);
                PUSH(writers, (struct asset_writer){aid, write->value});
            }
        }
        cache->indexed = true;
    }
    uint64_t key = (uint64_t)id << 32 | parameter;
    const struct asset_writers *writers = asset_outputs_get(cache->outputs, key);
    if (!writers)
        return;
    path.parameter = NONE;
    EACH (write, *writers) {
        path.action = write->action;
        enqueue(walk, path, write->value);
    }
}

static void argument_sources(struct asset_walk *walk, struct read_path path) {
    const struct plan *plan = walk->cache->plan;
    uint32_t index = path.parameter;
    write_sources(walk, path, path.action, index);
    EACH (node, plan->nodes) {
        for (uint32_t i = 0; i < node->handlers.len; i++) {
            const struct handlers_row *handler = plan_handler(plan, node->handlers.start + i);
            if (handler->action == path.action && index < handler->args.len)
                read_code(walk, path, plan_arg(plan, handler->args.start + index)->expr, node->arm, path.use);
        }
    }
    EACH (frame, plan->component_use_frames) {
        const struct component_uses_row *use = &plan->component_uses.at[frame->use_id];
        for (uint32_t i = 0; i < frame->action_args.len; i++) {
            const struct component_use_actions_row *arg =
                plan_component_use_action(plan, frame->action_args.start + i);
            if (arg->target != path.action)
                continue;
            if (index < arg->curried.len) {
                read_code(walk, path, plan_arg(plan, arg->curried.start + index)->expr, caller_arm(plan, use),
                          NONE);
                continue;
            }
            const struct component_def_frames_row *def = plan_def_frame(plan, use->def);
            if (!def || i >= def->action_props.len)
                continue;
            struct read_path next = path;
            next.action = def->action_props.start + i;
            next.parameter = index - arg->curried.len;
            next.use = frame->use_id;
            enqueue(walk, next, nullptr);
        }
    }
}

static void visit_source(struct asset_walk *walk, struct read_path path) {
    const struct plan *plan = walk->cache->plan;
    uint32_t id = path.value->id;
    switch (path.value->op) {
    case OPCODE_LOAD_SLOT: {
        const struct slots_row *slot = plan_slot(plan, id);
        read_code(walk, path, slot->init, slot->owner, NONE);
        path.arm = slot->owner.some ? slot->owner.value : NONE;
        path.use = NONE;
        write_sources(walk, path, id, NONE);
        break;
    }
    case OPCODE_LOAD_DERIVE:
        derive_sources(walk, path, id);
        break;
    case OPCODE_LOAD_RESOURCE:
        resource_sources(walk, path, id);
        break;
    case OPCODE_LOAD_PARAM:
        if (path.action != NONE) {
            path.parameter = id;
            path.arm = NONE;
            enqueue(walk, path, nullptr);
        }
        break;
    case OPCODE_LOAD_ITEM:
    case OPCODE_LOAD_BOUND: {
        const struct regions_row *region = web_frame_region(plan, path.arm, id);
        enum region_kind kind = path.value->op == OPCODE_LOAD_ITEM ? REGION_KIND_EACH : REGION_KIND_MATCH;
        if (region && region->kind == kind)
            read_code(walk, path, region->subject, region->arm, path.use);
        break;
    }
    default:
        break;
    }
}

static void sources(struct web_asset_flow **cache, const struct plan *plan, struct plan_code code,
                    struct u32_option arm, struct slice_set *out, bool all_literals) {
    if (!*cache) {
        *cache = NEW(struct web_asset_flow);
        (*cache)->plan = plan;
    }
    struct asset_walk walk = {.cache = *cache, .out = out, .all_literals = all_literals};
    read_code(&walk, (struct read_path){}, code, arm, NONE);
    while (walk.queue.count) {
        struct read_path path = *POP(&walk.queue);
        const struct asset_flow *v = path.value;
        if (!v) {
            argument_sources(&walk, path);
            continue;
        }
        switch (v->kind) {
        case FLOW_LITERAL:
            add_source(&walk, path, plan_str(plan, (struct str_id){v->id}));
            break;
        case FLOW_MERGE:
            enqueue(&walk, path, v->left);
            enqueue(&walk, path, v->right);
            break;
        case FLOW_FIELD: {
            uint32_t depth = path.field ? path.field->depth : 0;
            if (depth < BYTECODE_MAX_VALUE_DEPTH) {
                struct field_path *field = NEW(struct field_path);
                *field = (struct field_path){v->id, depth + 1, path.field};
                path.field = field;
            }
            enqueue(&walk, path, v->left);
            break;
        }
        case FLOW_RECORD:
            if (!path.field) {
                EACH (field, v->fields)
                    enqueue(&walk, path, *field);
            } else if (path.field->index < v->fields.count) {
                uint32_t index = path.field->index;
                path.field = path.field->next;
                enqueue(&walk, path, v->fields.at[index]);
            }
            break;
        case FLOW_CASE:
            if (!path.transform)
                path.transform = (enum stdlib)v->id;
            enqueue(&walk, path, v->left);
            break;
        case FLOW_SOURCE:
            visit_source(&walk, path);
            break;
        }
    }
}

void web_asset_sources(struct web_asset_flow **cache, const struct plan *plan, struct plan_code code,
                       struct u32_option arm, struct slice_set *out) {
    sources(cache, plan, code, arm, out, false);
}

void web_color_sources(const struct plan *plan, struct plan_code code, struct u32_option arm,
                       struct slice_set *out) {
    struct web_asset_flow *cache = nullptr;
    sources(&cache, plan, code, arm, out, true);
}
