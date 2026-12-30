// web/src/binding-constants.rs and plan/tree.rs
#include "routes.h"
#include "native-route.h"
#include "timers.h"
#include "resources.h"

// Reads from a single page, component invocation and row. Keep the cache local to that scope.
struct web_read {
    struct web_projection *page;
    struct core_eval_scope scope;
    struct u32_plan_value_map slots, derives, gates;
    struct web_reads *reads;
    struct web_link_probe *probe;
    struct fuel fuel;
    uint32_t depth;
    bool missing_scale;
    struct slice failure;
};

static bool document_call(enum stdlib f) {
    switch (f) {
    case STDLIB_TOP:
    case STDLIB_STACK:
    case STDLIB_DEPTH:
    case STDLIB_PARAMS:
    case STDLIB_SEARCH_PARAM:
    case STDLIB_FRAGMENT:
    case STDLIB_T:
        return true;
    default:
        return calls_pure(f);
    }
}

// Refuse a body needing live services before executing its first instruction.
static void document_read(void *raw, enum opcode op, struct stdlib_option call, struct slice name) {
    struct slice *unsupported = raw;
    if (unsupported->length)
        return;
    switch (op) {
    case OPCODE_NUMBER:
    case OPCODE_BOOL:
    case OPCODE_STR:
    case OPCODE_NONE:
    case OPCODE_SOME:
    case OPCODE_UNIT:
    case OPCODE_RECORD:
    case OPCODE_NATIVE_PROPS:
    case OPCODE_LIST:
    case OPCODE_LOAD_SLOT:
    case OPCODE_LOAD_RESOURCE:
    case OPCODE_PENDING_RESOURCE:
    case OPCODE_CURRENT_RESOURCE:
    case OPCODE_HAS_MORE_RESOURCE:
    case OPCODE_CAPPED_RESOURCE:
    case OPCODE_PENDING_MORE_RESOURCE:
    case OPCODE_FAILED_MORE_RESOURCE:
    case OPCODE_FAILURE_MORE_RESOURCE:
    case OPCODE_FAILED_RESOURCE:
    case OPCODE_FAILURE_RESOURCE:
    case OPCODE_PENDING_MUTATION:
    case OPCODE_FAILED_MUTATION:
    case OPCODE_FAILURE_MUTATION:
    case OPCODE_PENDING_KEY:
    case OPCODE_LOAD_DERIVE:
    case OPCODE_LOAD_ITEM:
    case OPCODE_LOAD_INDEX:
    case OPCODE_LOAD_BOUND:
    case OPCODE_LOAD_PARAM:
    case OPCODE_LOAD_LOCAL:
    case OPCODE_BIND_LOCAL:
    case OPCODE_DROP_LOCAL:
    case OPCODE_POP:
    case OPCODE_FIELD:
    case OPCODE_ADD:
    case OPCODE_SUB:
    case OPCODE_MUL:
    case OPCODE_DIV:
    case OPCODE_REM:
    case OPCODE_NEG:
    case OPCODE_EQ:
    case OPCODE_NE:
    case OPCODE_LT:
    case OPCODE_LE:
    case OPCODE_GT:
    case OPCODE_GE:
    case OPCODE_NOT:
    case OPCODE_CONCAT:
    case OPCODE_JUMP:
    case OPCODE_JUMP_IF_FALSE:
    case OPCODE_JUMP_IF_NONE:
    case OPCODE_UNWRAP:
    case OPCODE_MAP:
    case OPCODE_FILTER:
    case OPCODE_CALL_FN:
    case OPCODE_COUNT_SCALARS:
    case OPCODE_RETURN:
        return;
    case OPCODE_CALL:
        if (call.some && document_call(call.value))
            return;
        break;
    default:
        break;
    }
    *unsupported = name;
}

// A concrete static URL fixes the parameters, but its query and fragment belong to
// the browser. Recognize direct Entry reads and typed slots or derives carrying an Entry.
static bool reads_location(const struct web_projection *page, struct core_eval_step_list steps) {
    const struct plan *plan = page->plan;
    if (!plan->router.some)
        return false;
    struct core_eval_operation slot_load = core_eval_select(OPCODE_LOAD_SLOT).value.first;
    struct core_eval_operation derive_load = core_eval_select(OPCODE_LOAD_DERIVE).value.first;
    const struct types_row *type = nullptr;
    bool top = false;
    EACH (step, steps) {
        if (step->run == expressions_field) {
            uint32_t index = (uint32_t)step->operand;
            if (top && u32_set_has(page->location_fields, index))
                return true;
            if (type && index < type->fields.len) {
                const struct fields_row *field = plan_field(plan, type->fields.start + index);
                if (slice_is(plan_str(plan, type->name), "Entry")
                    && slice_in(plan_str(plan, field->name), "url", "fragment"))
                    return true;
                type = plan_type(plan, field->ty);
            } else {
                type = nullptr;
            }
        } else if (step->run == slot_load.call && step->operand < plan->slots.count) {
            type = plan_type(plan, plan_slot(plan, (uint32_t)step->operand)->ty);
        } else if (step->run == derive_load.call && step->operand < plan->derives.count) {
            type = plan_type(plan, plan_derive(plan, (uint32_t)step->operand)->ty);
        } else {
            type = nullptr;
        }
        top = step->run == calls_top;
    }
    return false;
}

static bool lower_expression(struct web_read *read, struct plan_code code, struct core_eval_step_list *out) {
    const struct plan *plan = read->page->plan;
    struct slice unsupported = {};
    TRY(steps_resolve_symbols(plan_code(plan, code), plan, document_read, &unsupported, out, &read->failure));
    if (plan->query_params.count && !read->page->page.hidden && !read->page->page.reads_query) {
        EACH (ins, bytecode_instructions(plan_code(plan, code)))
            if (ins->ok && ins->value.op == OPCODE_CALL && ins->value.args.at[0] == STDLIB_SEARCH_PARAM)
                read->page->page.reads_query = true;
    }
    if (!web_route_dynamic(read->page) && reads_location(read->page, *out)) {
        read->failure = TEXT("Use the full web publisher for the browser URL or fragment");
        return false;
    }
    if (unsupported.length) {
        read->failure = format("Use the full web publisher for {}", unsupported);
        return false;
    }
    return true;
}

static struct core_route_routes *routes(void *raw) {
    struct web_projection *page = ((struct web_read *)raw)->page;
    return page->plan->router.some ? &page->launch.first : nullptr;
}

static bool bad_scope(size_t pc, uint16_t depth, struct trap *error) {
    *error = (struct trap){.kind = TRAP_BAD_SCOPE, .bad_scope = {pc, depth}};
    return false;
}

// A component body has its own root arm. A fill starts at the caller's scope.
static uint32_t lexical_region(const struct plan *plan, const struct web_scope *scope) {
    if (scope->region.some)
        return scope->region.value;
    const struct component_uses_row *use = plan_component_use(plan, scope->use_id);
    return plan_arm(plan, plan_component_def(plan, use->def)->arm)->region;
}

static struct u16_option cut(void *raw, struct u32_option owner) {
    const struct web_projection *page = ((struct web_read *)raw)->page;
    uint32_t depth = 0;
    for (const struct web_scope *frame = page->scope; frame; frame = frame->caller) {
        if (owner.some && owner.value == lexical_region(page->plan, frame))
            return (struct u16_option){true, (uint16_t)depth};
        if (++depth > UINT16_MAX)
            return (struct u16_option){};
    }
    return (struct u16_option){!owner.some, (uint16_t)depth};
}

static const struct web_scope *row_at(void *raw, uint16_t depth, enum region_kind kind) {
    const struct web_projection *page = ((struct web_read *)raw)->page;
    for (const struct web_scope *frame = page->scope; frame; frame = frame->caller) {
        if (depth == 0)
            return frame->region.some && plan_region(page->plan, frame->region.value)->kind == kind ? frame
                                                                                                    : nullptr;
        --depth;
    }
    return nullptr;
}

static bool item(void *raw, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    const struct web_scope *row = row_at(raw, depth, REGION_KIND_EACH);
    if (!row)
        return bad_scope(pc, depth, error);
    *out = plan_value_clone(&row->item);
    return true;
}

static bool row_index(void *raw, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    const struct web_scope *row = row_at(raw, depth, REGION_KIND_EACH);
    if (!row)
        return bad_scope(pc, depth, error);
    *out = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = row->index};
    return true;
}

static bool bound(void *raw, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    const struct web_scope *row = row_at(raw, depth, REGION_KIND_MATCH);
    if (!row)
        return bad_scope(pc, depth, error);
    *out = plan_value_clone(&row->item);
    return true;
}

static bool param(void *raw, uint16_t index, size_t pc, struct plan_value *out, struct trap *error) {
    const struct web_scope *frame = ((struct web_read *)raw)->page->scope;
    while (frame && frame->region.some)
        frame = frame->caller;
    if (!frame || index >= frame->params.count) {
        *error = (struct trap){.kind = TRAP_BAD_PARAM, .bad_param = {pc, index}};
        return false;
    }
    *out = plan_value_clone(&frame->params.at[index]);
    return true;
}

static bool component_prop(void *raw, const struct plan *plan, uint32_t id, size_t pc, size_t,
                           struct plan_value_option *out, struct trap *error) {
    struct u32_u32_pair_option prop = plan_component_prop(plan, id);
    if (!prop.some) {
        *out = (struct plan_value_option){};
        return true;
    }
    const struct web_projection *page = ((struct web_read *)raw)->page;
    for (const struct web_scope *frame = page->scope; frame; frame = frame->caller) {
        if (frame->region.some || frame->use_id >= plan->component_uses.count)
            continue;
        if (plan->component_uses.at[frame->use_id].def != prop.value.first)
            continue;
        if (prop.value.second >= frame->params.count)
            break;
        *out = (struct plan_value_option){true, plan_value_clone(&frame->params.at[prop.value.second])};
        return true;
    }
    return bad_scope(pc, 0, error);
}

static bool indexes_derives(void *) {
    return false;
}

static struct shareable *shareable(void *) {
    return nullptr;
}

static struct core_eval_step_list_option executable(void *raw, uint32_t id) {
    struct web_read *read = raw;
    struct core_eval_step_list_option body = {};
    body.some = lower_expression(read, plan_derive(read->page->plan, id)->body, &body.value);
    return body;
}

static bool initial(struct web_read *read, struct u32_plan_value_map *cache, uint32_t id,
                    struct plan_code code, struct u32_option owner, size_t pc, struct plan_value *out,
                    struct trap *error) {
    const struct plan_value *known = u32_plan_value_map_get(*cache, id);
    if (known) {
        *out = plan_value_clone(known);
        return true;
    }
    if (read->depth >= MAX_CALL_DEPTH) {
        *error = (struct trap){.kind = TRAP_CALL_DEPTH, .call_depth = {pc}};
        return false;
    }
    if (++read->fuel.calls > MAX_CALLS) {
        *error = (struct trap){.kind = TRAP_CALL_LIMIT, .call_limit = {pc}};
        return false;
    }
    const struct plan *plan = read->page->plan;
    struct u32_option region = {};
    if (owner.some)
        region = (struct u32_option){true, plan_arm(plan, owner.value)->region};
    struct u16_option shift = cut(read, region);
    if (!shift.some)
        return bad_scope(pc, 0, error);
    struct core_eval_step_list steps = {};
    if (!lower_expression(read, code, &steps)) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {pc}};
        return false;
    }
    struct core_eval_frame frame = core_eval_frame_new(steps, plan, &read->scope, &read->fuel);
    frame.cut = shift.value;
    frame.depth = ++read->depth;
    bool ok = core_eval_execute(&frame, out, error);
    --read->depth;
    if (ok)
        u32_plan_value_map_put(cache, id, plan_value_clone(out));
    return ok;
}

static bool slot(void *raw, uint32_t id, size_t pc, struct plan_value *out, struct trap *error) {
    struct web_read *read = raw;
    if (read->reads)
        u32_set_add(&read->reads->slots, id);
    const struct plan *plan = read->page->plan;
    if (plan->router.some && plan->router.value == id) {
        *out = plan_value_clone(&read->page->launch.second);
        return true;
    }
    const struct slots_row *row = plan_slot(plan, id);
    if ((row->persist && row->owner.some) || !row->init.len)
        return bad_scope(pc, 0, error);
    return initial(read, &read->slots, id, row->init, row->owner, pc, out, error);
}

static bool derive(void *raw, uint32_t id, size_t pc, struct plan_value *out, struct trap *error) {
    struct web_read *read = raw;
    const struct derives_row *row = plan_derive(read->page->plan, id);
    return initial(read, &read->derives, id, row->body, row->owner, pc, out, error);
}

static void track_reply(struct web_read *read) {
    if (read->reads)
        read->reads->replies = true;
}

// engine/core-engine/src/style_snapshot/index.rs. A route, a saved value or a
// locale may differ between publication and the browser opening the document.
static bool opens_alike(const struct plan *plan, struct plan_code gate) {
    struct plan_code_list pending = {};
    struct u64_set seen = {};
    PUSH(&pending, gate);
    while (pending.count) {
        struct plan_code body = pending.at[--pending.count];
        if (!u64_set_add(&seen, ((uint64_t)body.offset << 32) | body.len))
            continue;
        EACH (step, bytecode_instructions(plan_code(plan, body))) {
            if (!step->ok)
                return false;
            uint32_t id = (uint32_t)step->value.args.at[0];
            enum opcode op = step->value.op;
            switch (op) {
            case OPCODE_LOAD_SLOT: {
                const struct slots_row *row = plan_slot(plan, id);
                if (row->owner.some || row->persist || (plan->router.some && plan->router.value == id)
                    || (plan->locale.some && plan->locale.value == id)
                    || (plan->format.some && plan->format.value == id))
                    return false;
                PUSH(&pending, row->init);
                break;
            }
            case OPCODE_LOAD_DERIVE:
                PUSH(&pending, plan_derive(plan, id)->body);
                break;
            case OPCODE_CALL: {
                struct stdlib_option call = stdlib_from_wire((uint8_t)id);
                if (!call.some || !calls_pure(call.value))
                    return false;
                break;
            }
            case OPCODE_LOAD_ITEM:
            case OPCODE_LOAD_INDEX:
            case OPCODE_LOAD_BOUND:
            case OPCODE_LOAD_PARAM:
            case OPCODE_COMMAND:
            case OPCODE_NATIVE_PROPS:
                return false;
            default:
                if (core_eval_reads_resource(op) || opcode_reads_mutation(op))
                    return false;
            }
        }
    }
    return true;
}

static bool missing_scale(const struct plan *plan, const struct resources_row *row,
                          const struct plan_value *sample) {
    if (sample->kind != PLAN_VALUE_RECORD)
        return false;
    struct fields_range fields = plan_type(plan, row->ty)->fields;
    for (uint32_t i = 0; i < fields.len && i < sample->record.count; ++i) {
        const struct plan_value *value = &sample->record.at[i];
        if (value->kind != PLAN_VALUE_OPTION || value->option)
            continue;
        const struct fields_row *field = plan_field(plan, fields.start + i);
        if (plan_type(plan, field->ty)->kind == TYPE_KIND_NUMBER
            && slice_is(plan_str(plan, field->name), "devicePixelRatio"))
            return true;
    }
    return false;
}

static bool read_resource(void *raw, uint32_t id, enum resource_part part, size_t pc, struct plan_value *out,
                          struct trap *error) {
    struct web_read *read = raw;
    track_reply(read);
    const struct plan *plan = read->page->plan;
    if (id >= plan->resources.count)
        return bad_scope(pc, 0, error);
    const struct plan_value *answer = u32_plan_value_map_get(read->page->answers, id);
    if (part == RESOURCE_PART_VALUE && answer) {
        *out = plan_value_clone(answer);
        return true;
    }
    if (part == RESOURCE_PART_FAILURE_MORE) {
        *out = PLAN_VALUE_NONE;
        return true;
    }
    if (part == RESOURCE_PART_VALUE || part == RESOURCE_PART_PENDING || part == RESOURCE_PART_FAILED
        || part == RESOURCE_PART_CURRENT || part == RESOURCE_PART_HAS_MORE || part == RESOURCE_PART_CAPPED
        || part == RESOURCE_PART_PENDING_MORE || part == RESOURCE_PART_FAILED_MORE) {
        const struct resources_row *row = plan_resource(plan, id);
        struct slice source = plan_str(plan, row->source);
        bool viewport = slice_is(source, "exactViewport");
        bool current = answer || viewport || row->initial.len;
        bool pending = part == RESOURCE_PART_PENDING && !current && !read->page->snapshot;
        if (row->gate.len && (viewport || (pending && !sources_runner_owned_source(source)))) {
            struct plan_code code = plan_arg(plan, row->gate.start)->expr;
            if (viewport || opens_alike(plan, code)) {
                struct plan_value gate;
                TRY(initial(read, &read->gates, id, code, (struct u32_option){}, pc, &gate, error));
                if (gate.kind == PLAN_VALUE_BOOL && !gate.bool_) {
                    current = false;
                    pending = false;
                }
            }
        }
        if (part == RESOURCE_PART_VALUE) {
            if (viewport && !current)
                return web_resource_placeholder(plan, row, row->ty, out) || bad_scope(pc, 0, error);
            if (!web_resource_initial(plan, id, out))
                return bad_scope(pc, 0, error);
            if (viewport && missing_scale(plan, row, out))
                read->missing_scale = true;
            return true;
        }
        *out = (struct plan_value){.kind = PLAN_VALUE_BOOL,
                                   .bool_ = pending || (part == RESOURCE_PART_CURRENT && current)};
        return true;
    }
    return bad_scope(pc, 0, error);
}

static bool read_mutation(void *raw, size_t, bool, size_t, struct plan_value *out, struct trap *) {
    track_reply(raw);
    *out = (struct plan_value){.kind = PLAN_VALUE_BOOL};
    return true;
}

static bool read_failure(void *raw, size_t, size_t, struct plan_value *out, struct trap *) {
    track_reply(raw);
    *out = PLAN_VALUE_NONE;
    return true;
}

static struct core_eval_scope expression_scope(struct web_read *read) {
    return (struct core_eval_scope){.self = read,
                                    .routes = routes,
                                    .slot = slot,
                                    .resource = read_resource,
                                    .mutation = read_mutation,
                                    .resource_failure = read_failure,
                                    .mutation_failure = read_failure,
                                    .derive = derive,
                                    .indexes_derives = indexes_derives,
                                    .component_prop = component_prop,
                                    .executable = executable,
                                    .shareable = shareable,
                                    .cut = cut,
                                    .param = param,
                                    .index = row_index,
                                    .item = item,
                                    .bound = bound};
}

static bool evaluate(struct web_projection *context, struct plan_code code, struct plan_value *value,
                     struct web_reads *reads, bool prop, struct slice *error) {
    struct plan_value_option literal = computed_scalar_value(context->plan, code);
    if (literal.some) {
        *value = literal.value;
        return true;
    }
    struct web_read read = {.page = context, .reads = reads};
    read.scope = expression_scope(&read);
    struct core_eval_step_list steps = {};
    if (!lower_expression(&read, code, &steps)) {
        *error = read.failure;
        return false;
    }
    struct trap trap = {};
    struct core_eval_frame frame = core_eval_frame_new(steps, context->plan, &read.scope, &read.fuel);
    if (!core_eval_execute(&frame, value, &trap)) {
        // A binding that needs the display scale stays unset until the first browser sample.
        if (prop && read.missing_scale && trap.kind == TRAP_TYPE_MISMATCH && !read.failure.length) {
            *value = PLAN_VALUE_NONE;
            return true;
        }
        *error = read.failure.length
                     ? read.failure
                     : format("Static settlement failed: {}", trap_message(&trap, context->plan));
        return false;
    }
    return true;
}

bool web_evaluate(struct web_projection *context, struct plan_code code, struct plan_value *value,
                  struct slice *error) {
    return evaluate(context, code, value, nullptr, false, error);
}

bool web_evaluate_prop(struct web_projection *context, struct plan_code code, struct plan_value *value,
                       struct slice *error) {
    return evaluate(context, code, value, nullptr, true, error);
}

bool web_evaluate_tracking(struct web_projection *context, struct plan_code code, struct plan_value *value,
                           struct web_reads *reads, struct slice *error) {
    return evaluate(context, code, value, reads, false, error);
}

// A navigation proof sees a private copy of the cold slots. Its sends and commands
// record effects without contacting a source or a host.
static bool probe_param(void *raw, uint16_t index, size_t pc, struct plan_value *out, struct trap *error) {
    if (index)
        return bad_scope(pc, index, error);
    *out = plan_value_str(((struct web_read *)raw)->probe->target);
    return true;
}

static bool probe_store(void *raw, uint32_t id, struct plan_value value, size_t, struct trap *) {
    struct web_read *read = raw;
    u32_plan_value_map_put(&read->slots, id, value);
    read->derives = (struct u32_plan_value_map){};
    return true;
}

static bool probe_slot(void *raw, uint32_t id, size_t pc, struct plan_value *out, struct trap *error) {
    const struct plan_value *value = u32_plan_value_map_get(((struct web_read *)raw)->slots, id);
    if (!value)
        return slot(raw, id, pc, out, error);
    *out = plan_value_clone(value);
    return true;
}

static bool probe_send(void *raw, size_t, struct str_id, struct plan_value_list, size_t, struct trap *) {
    ((struct web_read *)raw)->probe->sent = true;
    return true;
}

static bool probe_command(void *raw, struct str_id, struct plan_value_list, size_t, struct trap *) {
    ((struct web_read *)raw)->probe->commanded = true;
    return true;
}

static void probe_read(void *raw, enum opcode op, struct stdlib_option call, struct slice name) {
    if (op == OPCODE_STORE_SLOT || op == OPCODE_SEND || op == OPCODE_COMMAND)
        return;
    if (op == OPCODE_CALL && call.some &&
        (call.value == STDLIB_GO || call.value == STDLIB_PUSH || call.value == STDLIB_REPLACE
         || call.value == STDLIB_BACK || call.value == STDLIB_RESET || call.value == STDLIB_SELECT))
        return;
    document_read(raw, op, call, name);
}

bool web_probe_link(struct web_projection *context, struct plan_code body, struct web_link_probe *probe) {
    const struct plan *plan = context->plan;
    struct web_read read = {.page = context, .probe = probe};
    read.scope = expression_scope(&read);
    read.scope.slot = probe_slot;
    read.scope.param = probe_param;
    read.scope.store = probe_store;
    read.scope.send = probe_send;
    read.scope.command = probe_command;
    struct core_eval_step_list steps = {};
    struct slice error = {}, unsupported = {};
    if (!steps_resolve_symbols(plan_code(plan, body), plan, probe_read, &unsupported, &steps, &error)
        || unsupported.length)
        return false;
    struct trap trap = {};
    struct plan_value result;
    struct u32_plan_value_map before = {};
    EACH (op, bytecode_instructions(plan_code(plan, body))) {
        if (!op->ok || op->value.op != OPCODE_STORE_SLOT)
            continue;
        uint32_t id = op->value.args.at[0];
        if (id != plan->router.value && slot(&read, id, 0, &result, &trap))
            u32_plan_value_map_put(&before, id, result);
    }
    if (!core_eval_run(steps, plan, &read.scope, &result, &trap))
        return false;
    EACH (old, before) {
        const struct plan_value *now = u32_plan_value_map_get(read.slots, old->key);
        if (now && !plan_value_equal(now, &old->value)) {
            probe->changed = (struct u32_option){true, old->key};
            break;
        }
    }
    return true;
}
