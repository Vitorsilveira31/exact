// web/src/visit_writes.rs (LLP 1172.007.000 D5)
#include "visit-writes.h"

// A vertex names one value. Each use adds an edge from the value it reads.
// Constants share a vertex that cannot be reached from any field.
void address_edge(struct address_graph *graph, uint32_t read, uint32_t write) {
    if (read != graph->clean)
        PUSH(&graph->edges.at[read], write);
}

static uint32_t vertex(struct address_graph *graph, const uint32_t *inputs, uint32_t count) {
    uint32_t id = graph->edges.count;
    PUSH(&graph->edges, {});
    for (uint32_t i = 0; i < count; i++)
        address_edge(graph, inputs[i], id);
    return id;
}

uint32_t address_param(const struct address_graph *graph, uint32_t action, uint32_t index) {
    return graph->actions[action].params + index;
}

uint32_t address_scope(const struct address_graph *graph, struct u32_option arm) {
    return arm.some ? graph->arms + arm.value : graph->clean;
}

static uint32_t frame_at(const struct address_graph *graph, uint32_t frame, uint32_t depth) {
    const struct plan *plan = graph->plan;
    for (uint32_t i = 0; i < depth && frame != graph->clean; i++) {
        uint32_t region = plan_arm(plan, frame - graph->arms)->region;
        frame = address_scope(graph, plan_region(plan, region)->arm);
    }
    return frame;
}

static uint32_t capture(struct address_graph *graph, uint32_t action, uint32_t depth) {
    struct u32_u32_map *captures = &graph->actions[action].captures;
    const uint32_t *value = u32_u32_map_get(*captures, depth);
    if (value)
        return *value;
    uint32_t id = vertex(graph, nullptr, 0);
    u32_u32_map_put(captures, depth, id);
    return id;
}

static bool carries(enum stdlib fn) {
    switch (fn) {
    case STDLIB_LENGTH:
    case STDLIB_IS_EMPTY:
    case STDLIB_DEPTH:
    case STDLIB_INCLUDES:
    case STDLIB_STARTS_WITH:
    case STDLIB_ENDS_WITH:
    case STDLIB_INDEX_OF:
    case STDLIB_SCROLL_METRICS:
        return false;
    default:
        return true;
    }
}

bool address_stack_effect(const struct plan *plan, struct bytecode_instruction op, uint32_t *arity,
                          bool *produces) {
    uint32_t id = op.args.at[0];
    *produces = true;
    switch (op.op) {
    case OPCODE_JUMP:
    case OPCODE_JUMP_IF_NONE:
    case OPCODE_DROP_LOCAL:
    case OPCODE_REFRESH:
    case OPCODE_MORE_RESOURCE:
    case OPCODE_RETRY_RESOURCE:
    case OPCODE_RETURN:
        *produces = false;
        *arity = 0;
        break;
    case OPCODE_JUMP_IF_FALSE:
    case OPCODE_POP:
    case OPCODE_BIND_LOCAL:
    case OPCODE_STORE_SLOT:
    case OPCODE_SEND_KEY:
        *produces = false;
        *arity = 1;
        break;
    case OPCODE_COMMAND:
    case OPCODE_CALL_ACTION_PROP:
    case OPCODE_SEND:
        *produces = false;
        *arity = op.args.at[op.op == OPCODE_SEND ? 2 : 1];
        break;
    case OPCODE_CALL: {
        struct stdlib_option fn = stdlib_from_wire(id);
        if (!fn.some)
            return false;
        *arity = (uint32_t)stdlib_arity(fn.value);
        break;
    }
    case OPCODE_NUMBER:
    case OPCODE_BOOL:
    case OPCODE_STR:
    case OPCODE_NONE:
    case OPCODE_UNIT:
    case OPCODE_LOAD_SLOT:
    case OPCODE_LOAD_DERIVE:
    case OPCODE_LOAD_PARAM:
    case OPCODE_LOAD_ITEM:
    case OPCODE_LOAD_INDEX:
    case OPCODE_LOAD_BOUND:
    case OPCODE_LOAD_LOCAL:
    case OPCODE_LOAD_RESOURCE:
    case OPCODE_PENDING_RESOURCE:
    case OPCODE_FAILED_RESOURCE:
    case OPCODE_FAILURE_RESOURCE:
    case OPCODE_CURRENT_RESOURCE:
    case OPCODE_HAS_MORE_RESOURCE:
    case OPCODE_CAPPED_RESOURCE:
    case OPCODE_PENDING_MORE_RESOURCE:
    case OPCODE_FAILED_MORE_RESOURCE:
    case OPCODE_FAILURE_MORE_RESOURCE:
    case OPCODE_PENDING_MUTATION:
    case OPCODE_FAILED_MUTATION:
    case OPCODE_FAILURE_MUTATION:
        *arity = 0;
        break;
    case OPCODE_FIELD:
    case OPCODE_SOME:
    case OPCODE_UNWRAP:
    case OPCODE_MAP:
    case OPCODE_FILTER:
    case OPCODE_NEG:
    case OPCODE_NOT:
    case OPCODE_COUNT_SCALARS:
    case OPCODE_PENDING_KEY:
        *arity = 1;
        break;
    case OPCODE_ADD:
    case OPCODE_SUB:
    case OPCODE_MUL:
    case OPCODE_DIV:
    case OPCODE_REM:
    case OPCODE_EQ:
    case OPCODE_NE:
    case OPCODE_LT:
    case OPCODE_LE:
    case OPCODE_GT:
    case OPCODE_GE:
    case OPCODE_CONCAT:
        *arity = 2;
        break;
    case OPCODE_LIST:
        *arity = id;
        break;
    case OPCODE_CALL_FN:
        *arity = plan->functions.at[id].arity;
        break;
    case OPCODE_NATIVE_PROPS:
        *arity = id * 2;
        break;
    case OPCODE_RECORD:
        *arity = plan_type(plan, id)->fields.len;
        break;
    }
    return true;
}

struct address_branch {
    size_t end;
    uint32_t base, callbacks, locals, last_local;
    struct u32_option otherwise, yes;
    bool short_circuit;
};
LIST(address_branches, struct address_branch);

struct address_callback {
    uint32_t end, list;
    enum opcode kind;
};
LIST(address_callbacks, struct address_callback);

static bool shape(struct slice *error) {
    *error = TEXT("Visit writes need a structured expression stack");
    return false;
}

bool address_code(struct address_graph *graph, struct plan_code code, uint32_t params, uint32_t frame,
                  struct u32_option action, uint32_t *value, struct slice *error) {
    const struct plan *plan = graph->plan;
    struct u32_list stack = {}, locals = {};
    struct address_branches branches = {};
    struct address_callbacks callbacks = {};
    EACH (instruction, bytecode_instructions(plan_code(plan, code))) {
        if (!instruction->ok)
            return shape(error);
        struct bytecode_instruction op = instruction->value;
        for (;;) {
            const struct address_branch *branch = LAST(branches);
            const struct address_callback *callback = LAST(callbacks);
            if (branch && branch->end == op.pc && branch->callbacks == callbacks.count) {
                branches.count--;
                if (branch->yes.some) {
                    if (!stack.count)
                        return shape(error);
                    uint32_t pair[] = {branch->yes.value, *LAST(stack)};
                    *LAST(stack) = branch->short_circuit ? graph->clean : vertex(graph, pair, 2);
                }
            } else if (callback && callback->end == op.pc) {
                if (!stack.count || locals.count < 2)
                    return shape(error);
                callbacks.count--;
                locals.count -= 2;
                if (callback->kind == OPCODE_FILTER)
                    *LAST(stack) = callback->list;
            } else {
                break;
            }
        }
        uint32_t id = op.args.at[0], arity;
        bool produces;
        if (!address_stack_effect(plan, op, &arity, &produces) || arity > stack.count)
            return shape(error);
        uint32_t start = stack.count - arity;
        const uint32_t *args = arity ? stack.at + start : nullptr;
        uint32_t result = graph->clean;
        switch (op.op) {
        case OPCODE_LOAD_SLOT:
            result = id;
            break;
        case OPCODE_LOAD_DERIVE:
            result = graph->derives + id;
            break;
        case OPCODE_LOAD_PARAM:
            result = params + id;
            break;
        case OPCODE_LOAD_BOUND:
        case OPCODE_LOAD_ITEM:
            result = action.some ? capture(graph, action.value, id) : frame_at(graph, frame, id);
            break;
        case OPCODE_LOAD_LOCAL:
            if (id >= locals.count)
                return shape(error);
            result = locals.at[id];
            break;
        case OPCODE_BIND_LOCAL:
            PUSH(&locals, args[0]);
            break;
        case OPCODE_DROP_LOCAL:
            if (!locals.count)
                return shape(error);
            locals.count--;
            break;
        case OPCODE_CALL_ACTION_PROP:
            if (arity != plan_action(plan, id)->params.len)
                return shape(error);
            for (uint32_t i = 0; i < arity; i++)
                address_edge(graph, args[i], address_param(graph, id, i));
            break;
        case OPCODE_COMMAND: {
            struct slice name = plan_str(plan, (struct str_id){id});
            if (!action.some || !slice_in(name, "openURL", "share"))
                break;
            uint32_t position = slice_is(name, "share") ? 2 : 0;
            if (position >= arity)
                return shape(error);
            PUSH(&graph->sinks, {.kind = ADDRESS_COMMAND, .owner = action.value, .name = {id},
                                 .pc = op.pc, .vertex = args[position]});
            break;
        }
        case OPCODE_STORE_SLOT:
            if (action.some && plan->router.some && plan->router.value == id)
                PUSH(&graph->sinks, {.kind = ADDRESS_ROUTE, .owner = action.value,
                                     .pc = op.pc, .vertex = args[0]});
            else
                address_edge(graph, args[0], id);
            break;
        case OPCODE_SEND: {
            uint32_t source = op.args.at[1];
            const struct u32_set *indices = u32_u32_set_map_get(graph->url_args, source);
            if (!action.some || !indices)
                break;
            uint32_t url = vertex(graph, nullptr, 0);
            EACH (index, *indices) {
                if (*index >= arity)
                    return shape(error);
                address_edge(graph, args[*index], url);
            }
            PUSH(&graph->sinks, {.kind = ADDRESS_MUTATION, .owner = action.value, .target = id,
                                 .name = {source}, .vertex = url});
            break;
        }
        case OPCODE_JUMP_IF_NONE:
        case OPCODE_JUMP_IF_FALSE: {
            if (!stack.count)
                return shape(error);
            uint32_t tested = stack.at[--stack.count];
            bool option = op.op == OPCODE_JUMP_IF_NONE;
            PUSH(&branches, {.end = SIZE_MAX, .base = stack.count, .callbacks = callbacks.count,
                             .locals = locals.count, .last_local = locals.count ? *LAST(locals) : 0,
                             .otherwise = {option, tested}});
            if (option)
                PUSH(&stack, tested);
            continue;
        }
        case OPCODE_JUMP: {
            struct address_branch *branch = LAST(branches);
            if (!branch || stack.count < branch->base || stack.count - branch->base > 1
                || locals.count > branch->locals || branch->locals - locals.count > 1)
                return shape(error);
            branch->end = id;
            if (stack.count != branch->base)
                branch->yes = (struct u32_option){true, stack.at[--stack.count]};
            if (branch->otherwise.some)
                PUSH(&stack, branch->otherwise.value);
            if (locals.count != branch->locals) {
                PUSH(&locals, branch->last_local);
                branch->short_circuit = true;
            }
            continue;
        }
        case OPCODE_MAP:
        case OPCODE_FILTER: {
            uint32_t list = stack.at[--stack.count];
            PUSH(&callbacks, {id, list, op.op});
            PUSH(&locals, list);
            PUSH(&locals, graph->clean);
            continue;
        }
        case OPCODE_NOT:
        case OPCODE_EQ:
        case OPCODE_NE:
        case OPCODE_LT:
        case OPCODE_LE:
        case OPCODE_GT:
        case OPCODE_GE:
            break;
        default:
            if (produces && arity && (op.op != OPCODE_CALL || carries(id)))
                result = vertex(graph, args, arity);
            break;
        }
        stack.count = start;
        if (produces)
            PUSH(&stack, result);
    }
    if (callbacks.count || branches.count || stack.count > 1)
        return shape(error);
    *value = stack.count ? *LAST(stack) : graph->clean;
    return true;
}

static uint32_t caller_scope(const struct address_graph *graph, const struct component_uses_row *use) {
    struct u32_option arm = use->arm;
    if (!arm.some && use->parent.some)
        arm = plan_node(graph->plan, use->parent.value).arm;
    return address_scope(graph, arm);
}

static bool expression(struct address_graph *graph, struct plan_code code, uint32_t frame,
                       uint32_t *value, struct slice *error) {
    return address_code(graph, code, 0, frame, (struct u32_option){}, value, error);
}

static bool component_inputs(struct address_graph *graph, struct slice *error) {
    const struct plan *plan = graph->plan;
    EACH (use, plan->component_uses) {
        const struct component_defs_row *def = plan_component_def(plan, use->def);
        uint32_t frame = caller_scope(graph, use);
        for (uint32_t i = 0; i < use->args.len && i < def->props.len; i++) {
            uint32_t value;
            TRY(expression(graph, plan_arg(plan, use->args.start + i)->expr, frame, &value, error));
            address_edge(graph, value, graph->derives + def->props.start + i);
        }
    }
    EACH (frame, plan->component_use_frames) {
        const struct component_uses_row *use = plan_component_use(plan, frame->use_id);
        const struct component_def_frames_row *def = plan_def_frame(plan, use->def);
        if (!def)
            continue;
        uint32_t scope = caller_scope(graph, use);
        for (uint32_t i = 0; i < frame->action_args.len && i < def->action_props.len; i++) {
            const struct component_use_actions_row *binding =
                plan_component_use_action(plan, frame->action_args.start + i);
            uint32_t total = plan_action(plan, binding->target)->params.len;
            uint32_t prop = def->action_props.start + i;
            uint32_t passed = plan_action(plan, prop)->params.len;
            for (uint32_t j = 0; j < total; j++) {
                uint32_t value;
                if (j < binding->curried.len) {
                    struct plan_code code = plan_arg(plan, binding->curried.start + j)->expr;
                    TRY(expression(graph, code, scope, &value, error));
                } else if (j - binding->curried.len < passed) {
                    value = address_param(graph, prop, j - binding->curried.len);
                } else {
                    break;
                }
                address_edge(graph, value, address_param(graph, binding->target, j));
            }
        }
    }
    return true;
}

static bool node_inputs(struct address_graph *graph, uint32_t site, struct slice *error) {
    const struct plan *plan = graph->plan;
    struct nodes_row node = plan_node(plan, site);
    uint32_t scope = address_scope(graph, node.arm);
    for (uint32_t i = 0; i < node.handlers.len; i++) {
        const struct handlers_row *handler = plan_handler(plan, node.handlers.start + i);
        for (uint32_t j = 0; j < handler->args.len; j++) {
            uint32_t value;
            TRY(expression(graph, plan_arg(plan, handler->args.start + j)->expr, scope, &value, error));
            address_edge(graph, value, address_param(graph, handler->action, j));
        }
        EACH (entry, graph->actions[handler->action].captures)
            address_edge(graph, frame_at(graph, scope, entry->key), entry->value);
    }
    static const enum generated_prop_id properties[] = {
        GENERATED_PROP_ID_HREF, GENERATED_PROP_ID_IMAGE_SOURCE, GENERATED_PROP_ID_SRC,
        GENERATED_PROP_ID_POSTER, GENERATED_PROP_ID_MEDIA_ARTWORK, GENERATED_PROP_ID_ACTION,
        GENERATED_PROP_ID_HEAD_IMAGE, GENERATED_PROP_ID_HEAD_CANONICAL,
    };
    for (uint32_t i = 0; i < node.bindings.len; i++) {
        struct bindings_row field = plan_binding(plan, node.bindings.start + i);
        for (size_t j = 0; j < sizeof properties / sizeof *properties; j++) {
            if (!bindings_row_is_prop(field, properties[j]))
                continue;
            uint32_t value;
            TRY(expression(graph, field.expr, scope, &value, error));
            PUSH(&graph->sinks, {.kind = ADDRESS_PROPERTY, .owner = site,
                                 .target = properties[j], .vertex = value});
            break;
        }
    }
    return true;
}

static bool resource_inputs(struct address_graph *graph, uint32_t id, struct slice *error) {
    const struct plan *plan = graph->plan;
    const struct resources_row *row = plan_resource(plan, id);
    const struct u32_set *positions = u32_u32_set_map_get(graph->url_args, row->source.value);
    if (!positions)
        return true;
    uint32_t param = graph->clean, url = vertex(graph, nullptr, 0);
    struct plan_code_plan_code_pair_option each = plan_resource_each(plan, row);
    if (each.some)
        TRY(expression(graph, each.value.first, graph->clean, &param, error));
    EACH (i, *positions) {
        if (*i >= row->args.len)
            continue;
        uint32_t value;
        struct plan_code code = plan_arg(plan, row->args.start + *i)->expr;
        TRY(address_code(graph, code, param, graph->clean, (struct u32_option){}, &value, error));
        address_edge(graph, value, url);
    }
    PUSH(&graph->sinks, {.kind = ADDRESS_RESOURCE, .owner = id, .vertex = url});
    return true;
}

bool address_walk(struct address_graph *graph, struct slice *error) {
    const struct plan *plan = graph->plan;
    graph->derives = plan->slots.count;
    graph->arms = graph->derives + plan->derives.count;
    graph->clean = graph->arms + plan->arms.count;
    graph->actions = allocate(sizeof(*graph->actions) * plan->actions.count);
    uint32_t next = graph->clean + 1;
    for (uint32_t i = 0; i < plan->actions.count; i++) {
        graph->actions[i].params = next;
        next += plan_action(plan, i)->params.len;
    }
    graph->edges.at = allocate(sizeof(*graph->edges.at) * next);
    graph->edges.count = graph->edges.room = next;
    uint32_t value;
    for (uint32_t i = 0; i < plan->slots.count; i++) {
        const struct slots_row *slot = plan_slot(plan, i);
        TRY(expression(graph, slot->init, address_scope(graph, slot->owner), &value, error));
        address_edge(graph, value, i);
    }
    for (uint32_t i = 0; i < plan->actions.count; i++)
        TRY(address_code(graph, plan_action(plan, i)->body, graph->actions[i].params, graph->clean,
                         (struct u32_option){true, i}, &value, error));
    TRY(component_inputs(graph, error));
    for (uint32_t i = 0; i < plan->derives.count; i++) {
        const struct derives_row *derive = plan_derive(plan, i);
        TRY(expression(graph, derive->body, address_scope(graph, derive->owner), &value, error));
        address_edge(graph, value, graph->derives + i);
    }
    EACH (result, plan->route_results) {
        uint32_t params = graph->actions[result->action].params;
        for (uint32_t i = 0; i < result->args.len; i++) {
            struct plan_code code = plan_arg(plan, result->args.start + i)->expr;
            TRY(address_code(graph, code, params, graph->clean, (struct u32_option){true, result->action},
                             &value, error));
            EACH (receiver, plan->route_results)
                if (receiver->receiver.some)
                    address_edge(graph, value, address_param(graph, receiver->receiver.value, 0));
        }
    }
    for (uint32_t id = 0; id < plan->resources.count; id++)
        TRY(resource_inputs(graph, id, error));
    EACH (region, plan->regions) {
        if (region->kind == REGION_KIND_WHEN)
            continue;
        TRY(expression(graph, region->subject, address_scope(graph, region->arm), &value, error));
        if (region->arms.len)
            address_edge(graph, value, graph->arms + region->arms.start);
    }
    for (uint32_t site = 0; site < plan->nodes.count; site++)
        TRY(node_inputs(graph, site, error));
    return true;
}
