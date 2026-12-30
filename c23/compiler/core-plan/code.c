// engine/core-plan/src/code.rs
#include "core-plan.h"

#define COPY_TEXT TEXT("copyText")

static bool code_has_save_file(const struct plan *plan);
static bool code_clipboard_command_for(const struct plan *plan, struct slice name);
static bool code_clipboard_required_for(const struct plan *plan);
static bool code_settlement_order(const struct plan *p, bool track_joins,
                                  bool (*deferred)(void *context, size_t), void *context,
                                  struct size_list_size_list_pair *out, struct slice *error);

struct any_instruction_search {
    const struct plan *plan;
    bool (*pred)(void *context, struct bytecode_instruction);
    void *context;
    bool hit;
};

static void any_instruction_in_code(void *context, struct plan_code code) {
    struct any_instruction_search *search = context;
    if (search->hit)
        return;
    struct bytecode_instruction_list list = code_scan_instructions(plan_code_at(search->plan, code));
    EACH (ins, list) {
        if (search->pred(search->context, *ins)) {
            search->hit = true;
            break;
        }
    }
}

// code.rs:11-19
bool code_any_instruction(const struct plan *plan, bool (*pred)(void *context, struct bytecode_instruction),
                          void *context) {
    struct any_instruction_search search = {plan, pred, context, false};
    plan_each_code(plan, any_instruction_in_code, &search);
    return search.hit;
}

// Contract inlines ordinary action calls. Inspect the resulting body once at
// admission or mount, never while delivering a key.
// code.rs:23-31
bool code_action_command(const struct plan *plan, uint32_t id,
                         bool (*matches)(void *context, struct slice, uint64_t), void *context) {
    struct u8_list_u32_option_option_pair body = plan_read_code_at(plan, plan_action(plan, id)->body);
    struct bytecode_instruction_list list = code_scan_instructions(body.first);
    EACH (ins, list) {
        if (ins->op == OPCODE_COMMAND
            && matches(context, plan_str(plan, (struct str_id){(uint32_t)ins->args.at[0]}), ins->args.at[1]))
            return true;
    }
    return false;
}

static bool matches_stop_propagation(void *context, struct slice name, uint64_t n) {
    (void)context;
    (void)n;
    return slice_is(name, "stopPropagation");
}

// code.rs:38-44
bool code_non_key_stop(const struct plan *plan) {
    EACH (h, plan->handlers) {
        if (h->event != EVENT_KIND_KEY && h->event != EVENT_KIND_KEYCAPTURE && h->event != EVENT_KIND_KEYUP
            && code_action_command(plan, h->action, matches_stop_propagation, nullptr))
            return true;
    }
    return false;
}

static bool matches_bubbling_command(void *context, struct slice name, uint64_t n) {
    (void)context;
    (void)n;
    return slice_is(name, "stopPropagation") || slice_is(name, "preventDefault");
}

#if !EXACT_CORE_PRODUCT || EXACT_HOST_APPKIT || EXACT_KEY_ROUTES
// A scalar shortcut owns the key unless its action controls event handling.
// A detailed handler can pass an unhandled key to its parent.
// code.rs:49-67
struct u32_set code_bubbling_keys(const struct plan *plan) {
    struct u32_set out = {};
    EACH (h, plan->handlers) {
        if (h->event != EVENT_KIND_KEY && h->event != EVENT_KIND_KEYUP)
            continue;
        if (plan_action(plan, h->action)->params.len > h->args.len + 1
            || code_action_command(plan, h->action, matches_bubbling_command, nullptr))
            u32_set_add(&out, h->action);
    }
    return out;
}
#endif

static void native_action_add(struct u32_list *out, struct u32_set *seen, uint32_t action) {
    if (u32_set_add(seen, action))
        PUSH(out, action);
}

// Distinct action bodies that native hosts can invoke. Contract inlines calls
// between actions. Component action arguments retain their target row.
// code.rs:71-89
struct u32_list code_native_action_entries(const struct plan *plan) {
    struct u32_list out = {};
    struct u32_set seen = {};
    EACH (h, plan->handlers)
        native_action_add(&out, &seen, h->action);
    EACH (a, plan->component_use_actions)
        native_action_add(&out, &seen, a->target);
    EACH (e, plan->module_events)
        native_action_add(&out, &seen, e->action);
    EACH (t, plan->timers)
        native_action_add(&out, &seen, t->action);
    EACH (t, plan->tools)
        native_action_add(&out, &seen, t->action);
    EACH (s, plan->sequences) {
        if (s->ended.some)
            native_action_add(&out, &seen, s->ended.value);
    }
    EACH (m, plan->mutations) {
        if (m->then.some)
            native_action_add(&out, &seen, m->then.value);
    }
    EACH (f, plan->mutation_failures)
        native_action_add(&out, &seen, f->action);
    if (REVEAL_RESULTS) {
        struct u32_list results = plan_result_actions(plan);
        EACH (action, results)
            native_action_add(&out, &seen, *action);
    }
    return out;
}

// code.rs:91-93
bool code_text_export(struct slice name, uint64_t n) {
    return slice_is(name, "saveFile") && n == 4;
}

// code.rs:95-97
static bool code_has_save_file(const struct plan *plan) {
    bool named = false;
    EACH (s, plan->strings) {
        if (slice_is(*s, "saveFile")) {
            named = true;
            break;
        }
    }
    return named && !plan_module_named(plan, TEXT("saveFile"));
}

static bool matches_text_export(void *context, struct slice name, uint64_t n) {
    (void)context;
    return code_text_export(name, n);
}

// Only a callable text overload needs a native save panel.
// code.rs:100-103
bool code_text_export_required(const struct plan *plan) {
    if (!code_has_save_file(plan))
        return false;
    struct u32_list actions = code_native_action_entries(plan);
    EACH (action, actions) {
        if (code_action_command(plan, *action, matches_text_export, nullptr))
            return true;
    }
    return false;
}

// The native writer implements only the SDK's unit effect taking { text: string }.
// code.rs:112-133
bool code_clipboard_module(const struct plan *plan, const struct modules_row *row) {
    if (!row->send || row->live || !slice_equal(plan_str(plan, row->package), CLIPBOARD_IDENTITY_PACKAGE_ID)
        || !slice_is(plan_str(plan, row->extension), "clipboard")
        || !slice_equal(plan_str(plan, row->declared), CLIPBOARD_IDENTITY_WRITE_TEXT)
        || !slice_starts(plan_str(plan, row->request), TEXT("schema:core:")))
        return false;
    const struct sources_row *source = &plan->sources.at[row->source];
    if (source->params.len != 1 || plan_type(plan, source->ty)->kind != TYPE_KIND_UNIT)
        return false;
    const struct types_row *param = plan_type(plan, plan->source_params.at[source->params.start].ty);
    if (param->kind != TYPE_KIND_RECORD || param->fields.len != 1)
        return false;
    const struct fields_row *field = plan_field(plan, param->fields.start);
    return slice_is(plan_str(plan, field->name), "text")
           && plan_type(plan, field->ty)->kind == TYPE_KIND_STRING;
}

// Resolve the operation by its declaration, including an imported alias.
// code.rs:136-138
bool code_clipboard_command(const struct plan *plan, struct slice name) {
    return code_clipboard_command_for(plan, name);
}

// code.rs:147-152
static bool code_clipboard_command_for(const struct plan *plan, struct slice name) {
    const struct modules_row *row = plan_module_named(plan, name);
    if (row)
        return code_clipboard_module(plan, row);
    return slice_equal(name, COPY_TEXT);
}

// Whether a clipboard write can be committed by this product.
// code.rs:155-157
bool code_clipboard_writer_required(const struct plan *plan) {
    return code_clipboard_required_for(plan);
}

static bool matches_clipboard_command(void *context, struct slice name, uint64_t n) {
    (void)n;
    return code_clipboard_command_for(context, name);
}

// code.rs:159-168
static bool code_clipboard_required_for(const struct plan *plan) {
    bool copy_text = false;
    EACH (s, plan->strings) {
        if (slice_equal(*s, COPY_TEXT)) {
            copy_text = true;
            break;
        }
    }
    if (!plan->modules.count && !copy_text)
        return false;
    struct u32_list actions = code_native_action_entries(plan);
    EACH (action, actions) {
        if (code_action_command(plan, *action, matches_clipboard_command, (void *)plan))
            return true;
    }
    return false;
}

// An unused action can declare a write without granting the host a writer.
// code.rs:176-188
bool code_admit_clipboard(const struct plan *plan, struct clipboard_site site, bool linked,
                          struct bool_option *required) {
    bool recognized = site.kind == CLIPBOARD_SITE_MODULE ? code_clipboard_module(plan, site.module)
                                                         : code_clipboard_command_for(plan, site.command);
    if (!recognized)
        return false;
    if (linked)
        return true;
    if (!required->some) {
        required->some = true;
        required->value = code_clipboard_required_for(plan);
    }
    return !required->value;
}

// code.rs:207-224
struct code_value_option code_scan_scalar(struct u8_list bytes) {
    if (bytes.count < 2 || bytes.at[bytes.count - 1] != OPCODE_RETURN)
        return (struct code_value_option){};
    const uint8_t *operands = bytes.at + 1;
    uint32_t count = bytes.count - 2;
    uint8_t op = bytes.at[0];
    if (op == OPCODE_BOOL && count == 1)
        return (struct code_value_option){true, {CODE_VALUE_BOOL, .bool_ = operands[0] != 0}};
    if (op == OPCODE_STR && count == 4) {
        uint32_t id = (uint32_t)operands[0] | (uint32_t)operands[1] << 8 | (uint32_t)operands[2] << 16
                      | (uint32_t)operands[3] << 24;
        return (struct code_value_option){true, {CODE_VALUE_STR, .str = {id}}};
    }
    if (op == OPCODE_NUMBER && count == 8) {
        uint64_t bits = 0;
        for (int i = 7; i >= 0; i--)
            bits = bits << 8 | operands[i];
        return (struct code_value_option){true, {CODE_VALUE_NUMBER, .number = bits_double(bits)}};
    }
    return (struct code_value_option){};
}

// Called only on a row range accepted by Plan::validate.
// code.rs:226-229
struct bytecode_instruction_list code_scan_instructions(struct u8_list bytes) {
    struct bytecode_instruction_list out = {};
    struct bytecode_instruction_bytecode_decode_error_result_list steps = bytecode_instructions(bytes);
    EACH (step, steps) {
        if (!step->ok)
            UNREACHABLE("validated instruction");
        PUSH(&out, step->value);
    }
    return out;
}

// code.rs:231-239
void code_scan_walk(struct code_scan *self, struct u8_list bytes,
                    void (*f)(void *context, struct bytecode_instruction), void *context) {
    (void)self;
    struct bytecode_instruction_list list = code_scan_instructions(bytes);
    EACH (ins, list)
        f(context, *ins);
}

struct code_literal_walk {
    uint32_t count;
    bool returned;
    struct code_value_option value;
    struct expression_error error;
};

static void code_literal_step(void *context, struct bytecode_instruction i) {
    struct code_literal_walk *walk = context;
    walk->count++;
    walk->returned = i.op == OPCODE_RETURN;
    switch (i.op) {
    case OPCODE_BOOL:
        walk->value = (struct code_value_option){true, {CODE_VALUE_BOOL, .bool_ = i.args.at[0] != 0}};
        break;
    case OPCODE_STR:
        walk->value = (struct code_value_option){true, {CODE_VALUE_STR, .str = {(uint32_t)i.args.at[0]}}};
        break;
    case OPCODE_NUMBER:
        walk->value = (struct code_value_option){true, {CODE_VALUE_NUMBER, .number = i.number}};
        break;
    case OPCODE_RETURN:
        break;
    default:
        walk->error = (struct expression_error){EXPRESSION_ERROR_OPCODE, .opcode = i.op};
        break;
    }
}

// code.rs:241-256
bool code_scan_literal(struct code_scan *self, struct u8_list bytes, struct code_value *out,
                       struct expression_error *error) {
    struct code_literal_walk walk = {.error = {EXPRESSION_ERROR_SHAPE}};
    code_scan_walk(self, bytes, code_literal_step, &walk);
    if (walk.value.some && walk.count == 2 && walk.returned) {
        *out = walk.value.value;
        return true;
    }
    *error = walk.error;
    return false;
}

static bool code_never_deferred(void *context, size_t i) {
    (void)context;
    (void)i;
    return false;
}

// Rank settled roots once. A successor only enters the queue after every
// referenced derive has had a chance to propagate its changed value. The same
// scan identifies families whose join can wait for a derive or resource.
// code.rs:262-267
bool code_derive_order(const struct plan *p, bool track_joins, struct size_list_size_list_pair *out,
                       struct slice *error) {
    return code_settlement_order(p, track_joins, code_never_deferred, nullptr, out, error);
}

struct code_settlement {
    const struct plan *p;
    struct dependency_order order;
    size_t derives;
    bool (*deferred)(void *context, size_t);
    void *deferred_context;
};

struct code_settlement_reads {
    struct code_settlement *settlement;
    size_t body;
    bool reads_producer;
};

static bool code_is_resource_guard(enum opcode op) {
    return op == OPCODE_LOAD_RESOURCE || op == OPCODE_CURRENT_RESOURCE || op == OPCODE_FAILED_RESOURCE
           || op == OPCODE_FAILURE_RESOURCE;
}

static void code_settlement_read(void *context, struct bytecode_instruction s) {
    struct code_settlement_reads *reads = context;
    struct code_settlement *settlement = reads->settlement;
    size_t source;
    if (s.op == OPCODE_LOAD_DERIVE) {
        source = s.args.at[0];
    } else if (code_is_resource_guard(s.op)
               && settlement->deferred(settlement->deferred_context, s.args.at[0])) {
        return;
    } else if (core_eval_reads_resource(s.op)) {
        source = settlement->derives + s.args.at[0];
    } else {
        return;
    }
    dependency_order_reads(&settlement->order, reads->body, source);
    reads->reads_producer = true;
}

static bool code_settlement_dependencies(struct code_settlement *settlement, size_t body,
                                         struct plan_code code) {
    struct code_settlement_reads reads = {settlement, body, false};
    struct code_scan scan = {};
    code_scan_walk(&scan, plan_code_at(settlement->p, code), code_settlement_read, &reads);
    return reads.reads_producer;
}

// code.rs:269-323
static bool code_settlement_order(const struct plan *p, bool track_joins,
                                  bool (*deferred)(void *context, size_t), void *context,
                                  struct size_list_size_list_pair *out, struct slice *error) {
    size_t n = p->derives.count;
    struct code_settlement settlement = {p, dependency_order_new(n + p->resources.count), n, deferred,
                                         context};
    for (size_t i = 0; i < p->derives.count; i++)
        code_settlement_dependencies(&settlement, i, p->derives.at[i].body);
    struct size_list dependent_joins = {};
    for (size_t i = 0; i < p->resources.count; i++) {
        const struct resources_row *row = &p->resources.at[i];
        for (uint32_t id = row->gate.start; id < row->gate.start + row->gate.len; id++)
            code_settlement_dependencies(&settlement, n + i, plan_arg(p, id)->expr);
        for (uint32_t id = row->args.start; id < row->args.start + row->args.len; id++)
            code_settlement_dependencies(&settlement, n + i, plan_arg(p, id)->expr);
        const struct resource_pages_row *pages = plan_pagination(p, (uint32_t)i);
        if (pages) {
            code_settlement_dependencies(&settlement, n + i, pages->query_key_expr);
            code_settlement_dependencies(&settlement, n + i, pages->next_expr);
        }
        bool dependent = false;
        for (uint32_t id = row->each.start; id < row->each.start + row->each.len; id++)
            dependent |= code_settlement_dependencies(&settlement, n + i, plan_arg(p, id)->expr);
        if (track_joins && dependent)
            PUSH(&dependent_joins, i);
    }
    struct size_list_option order = dependency_order_finish(settlement.order);
    if (!order.some) {
        *error = TEXT("derives.cycle");
        return false;
    }
    *out = (struct size_list_size_list_pair){order.value, dependent_joins};
    return true;
}

// code.rs:368-375
struct plan_value_option domain_literal(const struct plan *p, enum opcode op, uint64_t arg) {
    switch (op) {
    case OPCODE_NUMBER:
        return (struct plan_value_option){true, {PLAN_VALUE_NUMBER, .number = bits_double(arg)}};
    case OPCODE_NONE:
        return (struct plan_value_option){true, {PLAN_VALUE_OPTION, .option = nullptr}};
    case OPCODE_STR:
        return (struct plan_value_option){true, plan_value_str(plan_str(p, (struct str_id){(uint32_t)arg}))};
    default:
        return (struct plan_value_option){};
    }
}

// code.rs:379-389
struct u64_opcode_u64_triple_list_u64_pair_option domain_decode(struct u8_list code) {
    struct bytes_reader r = bytes_reader_new(code);
    struct u64_opcode_u64_triple_list steps = {};
    while (!bytes_reader_is_empty(&r)) {
        uint64_t pc = bytes_reader_position(&r);
        struct opcode_u64_x3_pair ins = {};
        struct trap error = {};
        if (!steps_instruction(&r, &ins, &error))
            return (struct u64_opcode_u64_triple_list_u64_pair_option){};
        PUSH(&steps, ((struct u64_opcode_u64_triple){pc, ins.first, ins.second.at[0]}));
    }
    struct u64_opcode_u64_triple *last = POP(&steps);
    if (!last || last->second != OPCODE_RETURN)
        return (struct u64_opcode_u64_triple_list_u64_pair_option){};
    return (struct u64_opcode_u64_triple_list_u64_pair_option){true, {steps, last->first}};
}

// code.rs:407-409
bool domain_display(struct bindings_row b) {
    return bindings_row_is_style(b, GENERATED_STYLE_ID_DISPLAY);
}

// Region arms use a separate table of baked alternatives.
// code.rs:412-418
bool domain_regional(const struct plan *p, bool (*matches)(void *context, struct bindings_row),
                     void *context) {
    if (!p->regions.count)
        return false;
    EACH (node, p->nodes) {
        if (!node->arm.some)
            continue;
        struct bindings_row_list bindings = sites_node_bindings(p, node);
        EACH (b, bindings) {
            if (matches(context, *b))
                return true;
        }
    }
    return false;
}

static bool code_is_binding(void *context, struct bindings_row row) {
    return bindings_row_equal(row, *(const struct bindings_row *)context);
}

// code.rs:420-433
struct plan_value_x2_option domain_optional_display(const struct plan *p, struct bindings_row b,
                                                    struct u64_opcode_u64_triple_list steps, uint64_t ret) {
    struct u64_opcode_u64_triple_list_plan_value_x2_pair_option matched = keywords_matched(p, steps, ret);
    if (!matched.some || matched.value.first.count != 1)
        return (struct plan_value_x2_option){};
    const struct u64_opcode_u64_triple *step = &matched.value.first.at[0];
    if (step->second != OPCODE_LOAD_SLOT)
        return (struct plan_value_x2_option){};
    const struct slots_row *row = plan_slot(p, (uint32_t)step->third);
    const struct types_row *ty = plan_type(p, row->ty);
    const struct plan_value_x2 *pair = &matched.value.second;
    if (row->owner.some || row->late || ty->kind != TYPE_KIND_OPTION || !ty->elem.some
        || domain_regional(p, code_is_binding, &b) || plan_value_equal(&pair->at[0], &pair->at[1]))
        return (struct plan_value_x2_option){};
    return (struct plan_value_x2_option){true, matched.value.second};
}

// code.rs:435-450
bool domain_local_display_guard(const struct plan *p, struct bindings_row b) {
    struct u64_opcode_u64_triple_list_u64_pair_option decoded = domain_decode(plan_code_at(p, b.expr));
    if (!decoded.some)
        return false;
    struct u64_opcode_u64_triple_list steps = decoded.value.first;
    uint64_t ret = decoded.value.second;
    // A derive can hide a slot from this scan. Route enforcement writes a bool to its hold slot.
    for (size_t i = 0; i < steps.count; i++) {
        const struct u64_opcode_u64_triple *step = &steps.at[i];
        if (step->second == OPCODE_LOAD_DERIVE)
            return false;
        if (step->second != OPCODE_LOAD_SLOT)
            continue;
        uint32_t id = (uint32_t)step->third;
        const struct slots_row *slot = plan_slot(p, id);
        struct u32_option hold = plan_route_hold_slot(p);
        if (slot->owner.some || slot->late || (hold.some && hold.value == id))
            return false;
    }
    return domain_optional_display(p, b, steps, ret).some || code_string_choice(p, b).some;
}

// The literals that can be the result, whatever the conditions between them compute.
// A result of any other kind has no such list.
// code.rs:538-540
struct plan_value_list_option domain_result_literals(const struct plan *p, struct plan_code result) {
    struct plan_value_option_list results = domain_results(p, result);
    struct plan_value_list values = {};
    EACH (r, results) {
        if (!r->some)
            return (struct plan_value_list_option){};
        PUSH(&values, r->value);
    }
    return (struct plan_value_list_option){true, values};
}

// Whether some text literal that can be the result passes the test.
// code.rs:543-548
bool domain_result_has(const struct plan *p, struct plan_code result,
                       bool (*test)(void *context, struct slice), void *context) {
    struct plan_value_option_list results = domain_results(p, result);
    EACH (r, results) {
        if (!r->some)
            continue;
        struct slice_option text = plan_value_as_str(&r->value);
        if (text.some && test(context, text.value))
            return true;
    }
    return false;
}
