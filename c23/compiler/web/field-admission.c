// web/src/control/admission.rs. Only an independent set of readers can replay edits in order.
#include "field-admission.h"
#include "action-body.h"
#include "source-range.h"
#include "regions.h"
#include "routes.h"
#include <stdlib.h>

enum control_kind_web { NO_CONTROL, TEXT_CONTROL, CHOICE_CONTROL, UNKNOWN_CONTROL };

static struct slice input_type(const struct plan *plan, const struct nodes_row *node) {
    return sites_literal_text(plan, node, GENERATED_PROP_ID_TYPE).value;
}

static enum control_kind_web control(const struct plan *plan, const struct nodes_row *node) {
    if (node->node_type == GENERATED_NODE_TYPE_TEXT_INPUT)
        return TEXT_CONTROL;
    if (node->node_type != GENERATED_NODE_TYPE_CONTROL)
        return NO_CONTROL;
    struct slice type = input_type(plan, node);
    if (slice_is(type, "button"))
        return NO_CONTROL;
    if (slice_in(type, "checkbox", "switch", "range", "select", "date", "time"))
        return CHOICE_CONTROL;
    return UNKNOWN_CONTROL;
}

bool web_control_button(const struct plan *plan, const struct nodes_row *node) {
    if (node->node_type == GENERATED_NODE_TYPE_CONTROL)
        return slice_is(input_type(plan, node), "button");
    if (node->node_type != GENERATED_NODE_TYPE_PRESSABLE)
        return false;
    EACH (binding, sites_node_bindings(plan, node))
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_HREF))
            return false;
    return true;
}

static bool reader(enum event_kind kind) {
    return kind == EVENT_KIND_INPUT || kind == EVENT_KIND_CHANGE;
}

static bool gesture(enum event_kind kind) {
    return kind == EVENT_KIND_PRESS || kind == EVENT_KIND_SUBMIT || kind == EVENT_KIND_KEY
           || kind == EVENT_KIND_KEYCAPTURE || kind == EVENT_KIND_KEYUP;
}

static bool model(const struct bindings_row *binding) {
    return bindings_row_is_prop(*binding, GENERATED_PROP_ID_VALUE)
           || bindings_row_is_prop(*binding, GENERATED_PROP_ID_CHECKED);
}

static struct u32_option bound_slot(const struct plan *plan, const struct nodes_row *node, struct plan_code code) {
    struct bytecode_instruction_bytecode_decode_error_result_list ops = bytecode_instructions(plan_code(plan, code));
    if ((ops.count != 2 && ops.count != 3) || !ops.at[0].ok || ops.at[0].value.op != OPCODE_LOAD_SLOT
        || !ops.at[ops.count - 1].ok || ops.at[ops.count - 1].value.op != OPCODE_RETURN)
        return (struct u32_option){};
    if (ops.count == 3 && (!ops.at[1].ok || ops.at[1].value.op != OPCODE_CALL
                           || ops.at[1].value.args.at[0] != STDLIB_TO_STRING || !slice_is(input_type(plan, node), "range")))
        return (struct u32_option){};
    return (struct u32_option){true, ops.at[0].value.args.at[0]};
}

static bool stores_argument(const struct plan *plan, const struct handlers_row *handler, uint32_t slot) {
    const struct actions_row *action = plan_action(plan, handler->action);
    if (handler->args.len || action->params.len != 1 || action->writes.len != 1
        || plan_write(plan, action->writes.start)->slot != slot)
        return false;
    struct bytecode_instruction_bytecode_decode_error_result_list ops =
        bytecode_instructions(plan_code(plan, action->body));
    return ops.count == 3 && ops.at[0].ok && ops.at[1].ok && ops.at[2].ok
        && ops.at[0].value.op == OPCODE_LOAD_PARAM && ops.at[0].value.args.at[0] == 0
        && ops.at[1].value.op == OPCODE_STORE_SLOT && ops.at[1].value.args.at[0] == slot
        && ops.at[2].value.op == OPCODE_RETURN;
}

static bool resource(enum opcode op) {
    struct generated_operand_list operands = opcode_operands(op);
    return operands.count == 1 && operands.at[0].kind == GENERATED_OPERAND_IDX
        && slice_is(operands.at[0].idx, "resources");
}

static bool pure(const struct plan *plan, struct plan_code code, bool init) {
    EACH (step, bytecode_input_instructions(plan, plan_code(plan, code))) {
        if (!step->ok)
            return false;
        enum opcode op = step->value.op;
        uint32_t arg = step->value.args.at[0];
        if (op == OPCODE_LOAD_SLOT) {
            if (init || (plan->router.some && arg == plan->router.value))
                return false;
            const struct slots_row *slot = plan_slot(plan, arg);
            if (slot->owner.some || slot->persist || !pure(plan, slot->init, true))
                return false;
        } else if (op == OPCODE_LOAD_DERIVE) {
            const struct derives_row *derive = plan_derive(plan, arg);
            if (init || derive->owner.some || derive->unsettled)
                return false;
        } else if (op == OPCODE_LOAD_PARAM || op == OPCODE_LOAD_ITEM || op == OPCODE_LOAD_INDEX
                   || op == OPCODE_LOAD_BOUND || opcode_reads_mutation(op) || resource(op))
            return false;
        else if (op == OPCODE_CALL) {
            switch (arg) {
            case STDLIB_PERFORMANCE_NOW:
            case STDLIB_SHARED_FILES:
            case STDLIB_FRAME:
            case STDLIB_MEASURE:
            case STDLIB_RANGE_FRAME:
            case STDLIB_ELEMENT_FROM_POINT:
            case STDLIB_ELEMENTS_FROM_POINT:
            case STDLIB_QUERY_SELECTOR_ALL:
            case STDLIB_SCROLL_METRICS:
            case STDLIB_LANG_OF:
            case STDLIB_SEARCH_PARAM:
            case STDLIB_FRAGMENT:
            case STDLIB_TOP:
            case STDLIB_STACK:
            case STDLIB_DEPTH:
                return false;
            }
        }
    }
    return true;
}

// Route selection and a pure guard at the initial root state can exclude a reader from this document.
static struct u32_set absent_arms(struct web_projection *context, bool cold) {
    const struct plan *plan = context->plan;
    struct u32_set absent = {};
    // Region modules inherit the admission of the full document before projecting one route.
    if (!plan->router.some || context->client_shell || (cold && context->regions))
        return absent;
    EACH (region, plan->regions) {
        if (region->kind != REGION_KIND_WHEN && region->kind != REGION_KIND_MATCH)
            continue;
        struct slice guard = context->regions ? web_region_guard(context, region, context->scope)
                                              : web_route_guard(context, region);
        if (!guard.length && (!cold || plan->resources.count || !pure(plan, region->subject, false)))
            continue;
        struct plan_value value;
        struct slice error;
        if (!web_evaluate(context, region->subject, &value, &error))
            continue;
        uint32_t other;
        if (region->kind == REGION_KIND_WHEN && value.kind == PLAN_VALUE_BOOL)
            other = value.bool_;
        else if (region->kind == REGION_KIND_MATCH && value.kind == PLAN_VALUE_OPTION)
            other = value.option != nullptr;
        else
            continue;
        if (other < region->arms.len)
            u32_set_add(&absent, region->arms.start + other);
    }
    return absent;
}

static bool excluded(const struct plan *plan, struct u32_set absent, struct u32_option arm) {
    while (arm.some) {
        if (u32_set_has(absent, arm.value))
            return true;
        arm = plan_region(plan, plan_arm(plan, arm.value)->region)->arm;
    }
    return false;
}

static bool included(const struct plan *plan, struct u32_set absent, struct u32_option parent, struct u32_option arm) {
    return !excluded(plan, absent, arm) && (!parent.some || !excluded(plan, absent, plan->nodes.at[parent.value].arm));
}

static struct u32_option dom_parent(const struct plan *plan, struct u32_option parent, struct u32_option arm) {
    while (!parent.some && arm.some) {
        const struct regions_row *region = plan_region(plan, plan_arm(plan, arm.value)->region);
        parent = region->parent;
        arm = region->arm;
    }
    return parent;
}

static void arguments(const struct plan *plan, struct args_range args, struct plan_code_list *pending) {
    for (uint32_t i = 0; i < args.len; i++)
        PUSH(pending, plan_arg(plan, args.start + i)->expr);
}

static bool reads(const struct plan *plan, struct plan_code code, struct u32_set slots, bool only_derived) {
    if (!code.len || !slots.count)
        return false;
    struct plan_code_list pending = LIST_OF(struct plan_code_list, code);
    struct u64_set seen = {};
    while (pending.count) {
        struct plan_code body = *POP(&pending);
        uint64_t key = ((uint64_t)body.offset << 32) | body.len;
        if (!u64_set_add(&seen, key))
            continue;
        EACH (step, bytecode_instructions(plan_code(plan, body))) {
            if (!step->ok)
                continue;
            uint32_t arg = step->value.args.at[0];
            enum opcode op = step->value.op;
            if (op == OPCODE_LOAD_SLOT && !only_derived && u32_set_has(slots, arg))
                return true;
            if (op == OPCODE_LOAD_DERIVE) {
                struct plan_code derive = plan_derive(plan, arg)->body;
                if (only_derived && reads(plan, derive, slots, false))
                    return true;
                PUSH(&pending, derive);
            }
            if (plan->resources.count && resource(op)) {
                const struct resources_row *r = &plan->resources.at[arg];
                arguments(plan, r->args, &pending);
                arguments(plan, r->gate, &pending);
                arguments(plan, r->each, &pending);
                EACH (page, plan->resource_pages) {
                    if (page->resource == arg) {
                        PUSH(&pending, page->query_key_expr);
                        PUSH(&pending, page->next_expr);
                    }
                }
            }
        }
        EACH (result, plan->route_results) {
            struct plan_code action = plan_action(plan, result->action)->body;
            if (action.offset == body.offset && action.len == body.len) {
                arguments(plan, result->args, &pending);
                if (result->receiver.some)
                    PUSH(&pending, plan_action(plan, result->receiver.value)->body);
            }
        }
    }
    return false;
}

enum origin_kind { AT_NODE, AT_BINDING, AT_HANDLER, AT_SLOT, AT_ACTION, AT_REGION };
struct field_origin {
    enum origin_kind kind;
    uint32_t index;
    enum event_kind event;
    const struct bindings_row *binding;
};
struct field_fact {
    struct slice key;
    struct field_origin source;
};
LIST(field_facts, struct field_fact);

struct admission {
    struct u32_set absent, sites, judged, controls, replayed;
    struct u32_set deferred, live, asynchronous;
    struct u32_u32_map owners, readers, user;
    struct field_facts facts;
    bool recorded;
};

static const struct field_origin *find(const struct admission *a, struct slice key) {
    EACH (item, a->facts)
        if (slice_equal(item->key, key))
            return &item->source;
    return nullptr;
}

static void fact(struct admission *a, struct slice key, struct field_origin source) {
    if (!find(a, key))
        PUSH(&a->facts, ((struct field_fact){key, source}));
}

static struct field_origin handler_at(uint32_t site, enum event_kind event) {
    return (struct field_origin){.kind = AT_HANDLER, .index = site, .event = event};
}

static void control_facts(const struct plan *plan, struct admission *a, uint32_t site) {
    const struct nodes_row *node = &plan->nodes.at[site];
    enum control_kind_web kind = control(plan, node);
    if (kind == NO_CONTROL)
        return;
    u32_set_add(&a->judged, site);
    bool input = sites_handles(plan, node, EVENT_KIND_INPUT);
    bool change = sites_handles(plan, node, EVENT_KIND_CHANGE);
    struct field_origin listener = handler_at(site, input ? EVENT_KIND_INPUT : EVENT_KIND_CHANGE);
    if (kind == TEXT_CONTROL && change && !input)
        fact(a, TEXT("change-only"), listener);
    const struct bindings_row *binding = nullptr;
    bool multiple = false;
    EACH (item, sites_node_bindings(plan, node)) {
        if (!model(item) || unsettled_is_literal(plan, plan_code(plan, item->expr)))
            continue;
        if (binding)
            multiple = true;
        else
            binding = item;
    }
    if (!binding && !input && !change) {
        if (kind == UNKNOWN_CONTROL && node->handlers.len)
            fact(a, TEXT("indirect"), (struct field_origin){.kind = AT_NODE, .index = site});
        return;
    }
    if (input || change)
        fact(a, kind == TEXT_CONTROL ? TEXT("text") : TEXT("choice"), listener);
    struct field_origin at = binding ? (struct field_origin){.kind = AT_BINDING, .index = site, .binding = binding} : listener;
    struct u32_option slot = binding && !multiple && kind != UNKNOWN_CONTROL
                                 ? bound_slot(plan, node, binding->expr) : (struct u32_option){};
    if (!slot.some || plan_slot(plan, slot.value)->owner.some || plan_slot(plan, slot.value)->persist) {
        fact(a, TEXT("indirect"), at);
        return;
    }
    for (struct u32_option arm = node->arm; arm.some;) {
        const struct regions_row *region = plan_region(plan, plan_arm(plan, arm.value)->region);
        if (region->kind == REGION_KIND_EACH)
            fact(a, TEXT("repeated"), at);
        arm = region->arm;
    }
    if (!u32_set_add(&a->controls, slot.value))
        fact(a, TEXT("shared"), at);
    if (!input && !change)
        fact(a, TEXT("reader"), at);
    u32_u32_map_put(&a->owners, site, slot.value);
    u32_set_add(&a->replayed, slot.value);
    for (uint32_t i = 0; i < node->handlers.len; i++) {
        const struct handlers_row *h = plan_handler(plan, node->handlers.start + i);
        if (!reader(h->event))
            continue;
        if (!stores_argument(plan, h, slot.value))
            fact(a, TEXT("reader"), (struct field_origin){.kind = AT_ACTION, .index = h->action});
        const uint32_t *prior = u32_u32_map_get(a->readers, h->action);
        if (prior && *prior != slot.value)
            fact(a, TEXT("foreign"), handler_at(site, h->event));
        u32_u32_map_put(&a->readers, h->action, slot.value);
        u32_u32_map_put(&a->user, h->action, site);
    }
}

static void writers(const struct web_projection *context, struct admission *a) {
    const struct plan *plan = context->plan;
    EACH (m, plan->mutations) {
        if (m->then.some)
            u32_set_add(&a->deferred, m->then.value);
    }
    EACH (m, plan->mutation_failures)
        u32_set_add(&a->deferred, m->action);
    if (context->actions) {
        EACH (action, context->actions->result_actions)
            u32_set_add(&a->deferred, *action);
    }
    EACH (timer, plan->timers)
        u32_set_add(&a->asynchronous, timer->action);
    EACH (event, plan->module_events)
        u32_set_add(&a->asynchronous, event->action);
    EACH (tool, plan->tools)
        u32_set_add(&a->asynchronous, tool->action);
    EACH (sequence, plan->sequences)
        if (sequence->ended.some)
            u32_set_add(&a->asynchronous, sequence->ended.value);
    for (uint32_t i = 0; i < plan->actions.count; i++) {
        bool asynchronous = u32_set_has(a->asynchronous, i);
        if (!asynchronous && u32_set_has(a->deferred, i) && !u32_set_has(a->live, i))
            continue;
        const uint32_t *slot = u32_u32_map_get(a->readers, i);
        if (asynchronous && slot)
            fact(a, TEXT("foreign"), (struct field_origin){.kind = AT_ACTION, .index = i});
        struct writes_range writes = plan_action(plan, i)->writes;
        for (uint32_t j = 0; j < writes.len; j++) {
            uint32_t target = plan_write(plan, writes.start + j)->slot;
            if (u32_set_has(a->controls, target) && (!slot || *slot != target))
                fact(a, TEXT("foreign"), (struct field_origin){.kind = AT_ACTION, .index = i});
        }
    }
    EACH (m, plan->mutations)
        if (u32_set_has(a->controls, m->slot))
            fact(a, TEXT("foreign"), (struct field_origin){.kind = AT_SLOT, .index = m->slot});
}

static void gestures(const struct plan *plan, struct admission *a) {
    EACH (site, a->sites) {
        const struct nodes_row *node = &plan->nodes.at[*site];
        for (uint32_t i = 0; i < node->handlers.len; i++) {
            const struct handlers_row *h = plan_handler(plan, node->handlers.start + i);
            const uint32_t *owner = u32_u32_map_get(a->user, h->action);
            if (owner && (*owner != *site || !reader(h->event)))
                fact(a, TEXT("foreign"), handler_at(*site, h->event));
            if (!gesture(h->event))
                continue;
            u32_set_add(&a->judged, *site);
            if (h->event == EVENT_KIND_PRESS && !web_control_button(plan, node)
                && !(plan->router.some && control(plan, node) == CHOICE_CONTROL))
                fact(a, TEXT("other-target"), handler_at(*site, h->event));
            const struct actions_row *action = plan_action(plan, h->action);
            if (h->event == EVENT_KIND_PRESS || h->event == EVENT_KIND_SUBMIT) {
                a->recorded = true;
                for (uint32_t j = 0; j < action->writes.len; j++)
                    u32_set_add(&a->replayed, plan_write(plan, action->writes.start + j)->slot);
            }
            if (reads(plan, action->body, a->controls, true))
                fact(a, TEXT("derived"), handler_at(*site, h->event));
            for (uint32_t j = 0; j < h->args.len; j++)
                if (reads(plan, plan_arg(plan, h->args.start + j)->expr, a->controls, true))
                    fact(a, TEXT("derived"), handler_at(*site, h->event));
        }
    }
    const struct field_origin *choice = find(a, TEXT("choice"));
    if (!a->recorded && choice)
        fact(a, TEXT("unrecorded"), *choice);
    if (plan->router.some && u32_set_has(a->replayed, plan->router.value))
        fact(a, TEXT("dependent-presence"), (struct field_origin){.kind = AT_SLOT, .index = plan->router.value});
}

static bool inside(const struct plan *plan, const struct admission *a, struct u32_option parent,
                   struct u32_option arm) {
    struct u32_option at = dom_parent(plan, parent, arm);
    while (at.some) {
        if (u32_set_has(a->judged, at.value))
            return true;
        const struct nodes_row *node = &plan->nodes.at[at.value];
        at = dom_parent(plan, node->parent, node->arm);
    }
    return false;
}

static const struct bindings_row *changed_binding(const struct plan *plan, const struct admission *a, uint32_t site, const uint32_t *owner) {
    const struct nodes_row *node = &plan->nodes.at[site];
    EACH (binding, sites_node_bindings(plan, node)) {
        if (binding->kind == BINDING_KIND_PROP) {
            if (web_inert_prop(binding->id) || binding->id == GENERATED_PROP_ID_HATCH)
                continue;
            if (owner && (!binding->written || model(binding))) {
                struct u32_option slot = bound_slot(plan, node, binding->expr);
                if (slot.some && slot.value == *owner)
                    continue;
            }
        }
        if (reads(plan, binding->expr, a->replayed, false))
            return binding;
    }
    if (node->bindings.len && node->surface.some) {
        struct surface_args_range args = plan->surfaces.at[node->surface.value].args;
        for (uint32_t i = 0; i < args.len; i++)
            if (reads(plan, plan->surface_args.at[args.start + i].expr, a->replayed, false))
                return sites_node_bindings(plan, node).at;
    }
    return nullptr;
}

static bool changed_region(const struct plan *plan, const struct admission *a, const struct regions_row *region) {
    return reads(plan, region->subject, a->replayed, false) || reads(plan, region->key, a->replayed, false);
}

static void binding_fact(const struct plan *plan, struct admission *a, uint32_t site,
                         const uint32_t *owner, struct slice key) {
    if (find(a, key))
        return;
    const struct bindings_row *binding = changed_binding(plan, a, site, owner);
    if (binding)
        fact(a, key, (struct field_origin){.kind = AT_BINDING, .index = site, .binding = binding});
}

static void tree(const struct plan *plan, struct admission *a) {
    EACH (site, a->sites) {
        const struct nodes_row *node = &plan->nodes.at[*site];
        if (!u32_set_has(a->judged, *site)) {
            if (inside(plan, a, node->parent, node->arm))
                binding_fact(plan, a, *site, nullptr, TEXT("dependent-children"));
            continue;
        }
        binding_fact(plan, a, *site, u32_u32_map_get(a->owners, *site), TEXT("dependent-attribute"));
        uint32_t first = UINT32_MAX;
        for (struct u32_option arm = node->arm; arm.some;) {
            uint32_t index = plan_arm(plan, arm.value)->region;
            const struct regions_row *region = plan_region(plan, index);
            if (index < first && changed_region(plan, a, region))
                first = index;
            arm = region->arm;
        }
        if (first != UINT32_MAX)
            fact(a, TEXT("dependent-presence"), (struct field_origin){.kind = AT_REGION, .index = first});
        struct u32_set parents = {};
        for (struct u32_option parent = dom_parent(plan, node->parent, node->arm); parent.some;) {
            u32_set_add(&parents, parent.value);
            const struct nodes_row *ancestor = &plan->nodes.at[parent.value];
            parent = dom_parent(plan, ancestor->parent, ancestor->arm);
        }
        EACH (parent, parents)
            binding_fact(plan, a, *parent, nullptr, TEXT("dependent-ancestor"));
    }
    EACH (region, plan->regions)
        if (included(plan, a->absent, region->parent, region->arm)
            && inside(plan, a, region->parent, region->arm) && changed_region(plan, a, region))
            fact(a, TEXT("dependent-children"), (struct field_origin){.kind = AT_REGION, .index = region - plan->regions.at});
}

static struct json classify(struct web_projection *context, struct admission *a) {
    const struct plan *plan = context->plan;
    a->absent = absent_arms(context, true);
    for (uint32_t site = 0; site < plan->nodes.count; site++) {
        const struct nodes_row *node = &plan->nodes.at[site];
        bool shown = included(plan, a->absent, node->parent, node->arm);
        for (uint32_t i = 0; i < node->handlers.len; i++) {
            uint32_t action = plan_handler(plan, node->handlers.start + i)->action;
            u32_set_add(shown ? &a->live : &a->deferred, action);
        }
        if (!shown)
            continue;
        u32_set_add(&a->sites, site);
        control_facts(plan, a, site);
    }
    writers(context, a);
    gestures(plan, a);
    if (a->replayed.count)
        tree(plan, a);
    static const char data[] = {
#embed "../../../web/src/control/admission.json"
    };
    struct json rules;
    struct slice error;
    if (!json_parse((struct slice){data, sizeof data}, &rules, &error))
        abort();
    EACH (rule, rules.array) {
        struct json when = json_member(rule, TEXT("when"));
        bool applies = true;
        EACH (condition, when.array)
            if (!find(a, condition->string))
                applies = false;
        if (applies)
            return *rule;
    }
    abort();
}

bool web_field_admitted(struct web_projection *context) {
    struct admission a = {};
    struct json rule = classify(context, &a);
    return !json_get(&rule, TEXT("awaited"));
}

static struct json location(const struct source_map *map, struct slice directory, struct field_origin source) {
    const struct sites *sites = map->sites;
    uint32_t id = source.index;
    if (!sites || !map->sources)
        return json_null();
    struct syntax_span span;
    if (source.kind == AT_ACTION && id < sites->actions.count)
        span = sites->actions.at[id].span;
    else if (source.kind == AT_SLOT && id < sites->slots.count)
        span = sites->slots.at[id].span;
    else if (source.kind == AT_REGION && id < sites->region_spans.count)
        span = sites->region_spans.at[id].first;
    else if (id < sites->nodes.count && source.kind <= AT_HANDLER) {
        struct slice_syntax_span_pair_option at = {};
        if (source.kind == AT_BINDING)
            at = source_map_binding_source(map, id, source.binding->kind, source.binding->id);
        if (source.kind == AT_HANDLER)
            at = source_map_handler_source(map, id, source.event);
        span = at.some ? at.value.second : sites->nodes.at[id].span;
    } else
        return json_null();
    return web_source_range(map, directory, span, span);
}

struct u32_set web_field_admission(struct web_projection *context, const struct source_map *map, struct json *report) {
    struct admission a = {};
    struct json rule = classify(context, &a);
    if (context->plan->router.some || a.judged.count) {
        struct json decision = OBJECT({TEXT("class"), json_member(&rule, TEXT("class"))});
        if (json_get(&rule, TEXT("awaited"))) {
            struct slice reason = TEXT("early-control-interference: the page delivers no ordered early input.");
            json_set(&decision, TEXT("awaited"), json_text(reason));
            json_set(&decision, TEXT("clause"), json_member(&rule, TEXT("clause")));
            struct json when = json_member(&rule, TEXT("when"));
            const struct field_origin *source = find(&a, when.array.at[0].string);
            struct json range = location(map, context->directory, *source);
            if (range.kind == JSON_OBJECT)
                json_set(report, TEXT("early_input_source"), range);
        }
        json_set(report, TEXT("early_input"), decision);
    }
    struct u32_set absent = absent_arms(context, false);
    struct u32_set controls = {};
    for (uint32_t i = 0; i < context->plan->nodes.count; i++) {
        const struct nodes_row *node = &context->plan->nodes.at[i];
        if ((node->node_type == GENERATED_NODE_TYPE_TEXT_INPUT || node->node_type == GENERATED_NODE_TYPE_CONTROL)
            && included(context->plan, absent, node->parent, node->arm))
            u32_set_add(&controls, i);
    }
    return controls;
}
