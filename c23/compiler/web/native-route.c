// web/src/native_route.rs
#include "native-route.h"
#include "route-loading.h"
#include "persistence.h"
#include "routes.h"
#include "development.h"
#include "tab-keys.h"
#include "../base/file.h"

struct proof {
    struct web_projection *context;
    struct u32_set persisted, written, actions;
};

static struct slice authored(const struct plan *plan, struct str_id id) {
    struct slice name = plan_str(plan, id), base;
    return slice_split_once(name, TEXT("#"), &base, nullptr) && base.length ? base : name;
}

static struct json reason(struct slice kind, struct slice key, struct slice value) {
    struct json why = OBJECT({TEXT("kind"), json_text(kind)});
    if (key.length)
        json_set(&why, key, json_text(value));
    return why;
}

static struct json unproved(struct slice why) {
    return reason(TEXT("unproved"), TEXT("why"), why);
}

static struct json located(const struct web_projection *context, uint32_t site, struct json why) {
    json_set(&why, TEXT("node"), json_u64(site));
    if (!context->sites || site >= context->sites->nodes.count)
        return why;
    const struct node_site *node = &context->sites->nodes.at[site];
    json_set(&why, TEXT("line"), json_u64(node->span.line));
    json_set(&why, TEXT("column"), json_u64(node->span.col));
    if (context->sources && node->span.source_id < context->sources->paths.count) {
        struct slice source = context->sources->paths.at[node->span.source_id];
        struct slice_option file = path_strip_prefix(source, context->directory);
        if (file.some)
            json_set(&why, TEXT("file"), json_text(file.value));
    }
    return why;
}

static bool resource_read(enum opcode op) {
    return op == OPCODE_LOAD_RESOURCE || op == OPCODE_PENDING_RESOURCE || op == OPCODE_CURRENT_RESOURCE
           || op == OPCODE_FAILED_RESOURCE || op == OPCODE_FAILURE_RESOURCE
           || (op >= OPCODE_HAS_MORE_RESOURCE && op <= OPCODE_FAILURE_MORE_RESOURCE);
}

static struct json slot_reason(const struct plan *plan, uint32_t id) {
    const struct slots_row *slot = plan_slot(plan, id);
    return OBJECT({TEXT("kind"), json_text(TEXT("slot"))}, {TEXT("slot"), json_text(authored(plan, slot->name))},
                  {TEXT("why"), json_text(slot->owner.some ? TEXT("owner") : TEXT("persist"))});
}

static struct json check_read(const struct proof *proof, struct plan_code code, struct u32_option site,
                              struct u32_set *visiting) {
    const struct plan *plan = proof->context->plan;
    struct u32_set slots = {};
    struct slice input = {}, mutation = {}, field = {};
    bool entry = false;
    EACH (instruction, bytecode_input_instructions(plan, plan_code(plan, code))) {
        if (!instruction->ok)
            continue;
        enum opcode op = instruction->value.op;
        uint32_t id = instruction->value.args.at[0];
        if (resource_read(op))
            return reason(TEXT("resource"), TEXT("resource"), authored(plan, plan->resources.at[id].name));
        if (opcode_reads_mutation(op) && !mutation.length)
            mutation = authored(plan, plan->mutations.at[id].name);
        if (op == OPCODE_LOAD_SLOT && id != plan->router.value)
            u32_set_add(&slots, id);
        if (op == OPCODE_CALL && !input.length) {
            if (id == STDLIB_SEARCH_PARAM)
                input = TEXT("query");
            if (id == STDLIB_FRAGMENT)
                input = TEXT("fragment");
        }
        entry |= (op == OPCODE_LOAD_SLOT && id == plan->router.value) || op == OPCODE_LOAD_ITEM;
        if (op == OPCODE_FIELD && u32_set_has(proof->context->location_fields, id))
            EACH (ty, plan->types)
                if (slice_is(plan_str(plan, ty->name), "Entry") && id < ty->fields.len)
                    field = plan_str(plan, plan_field(plan, ty->fields.start + id)->name);
    }
    if (mutation.length)
        return reason(TEXT("mutation"), TEXT("mutation"), mutation);
    EACH (id, slots) {
        EACH (row, plan->mutations)
            if (row->slot == *id)
                return reason(TEXT("mutation"), TEXT("mutation"), authored(plan, row->name));
        const struct slots_row *row = plan_slot(plan, *id);
        if (row->owner.some || row->persist || u32_set_has(proof->persisted, *id))
            return slot_reason(plan, *id);
        if (u32_set_has(proof->written, *id)) {
            if (!site.some)
                return unproved(TEXT("dynamic region or guard state"));
            return located(proof->context, site.value,
                           reason(TEXT("state_binding"), TEXT("slot"), authored(plan, row->name)));
        }
        if (row->init.len && u32_set_add(visiting, *id)) {
            struct json why = check_read(proof, row->init, site, visiting);
            if (why.kind)
                return why;
        }
    }
    if (!input.length && entry)
        input = field;
    if (!input.length)
        return (struct json){};
    if (!site.some)
        return unproved(TEXT("dynamic region or guard url input"));
    return located(proof->context, site.value, reason(TEXT("url_input_binding"), TEXT("input"), input));
}

static struct json expression_reason(const struct proof *proof, struct plan_code code, struct u32_option site) {
    struct u32_set visiting = {};
    return code.len ? check_read(proof, code, site, &visiting) : (struct json){};
}

static bool gate(struct web_projection *context, struct plan_code code, bool timer) {
    if (!code.len)
        return true;
    const struct plan *plan = context->plan;
    EACH (op, bytecode_input_instructions(plan, plan_code(plan, code)))
        if (op->ok && (op->value.op == OPCODE_PENDING_RESOURCE
                       || (timer && op->value.op == OPCODE_CALL && op->value.args.at[0] == STDLIB_FRAGMENT)))
            return true;
    struct plan_value value;
    struct slice error;
    if (!web_evaluate(context, code, &value, &error) || value.kind != PLAN_VALUE_BOOL)
        return !timer;
    return value.bool_;
}

static void writes(struct proof *proof, uint32_t id) {
    const struct plan *plan = proof->context->plan;
    if (!u32_set_add(&proof->actions, id))
        return;
    const struct actions_row *action = plan_action(plan, id);
    for (uint32_t i = 0; i < action->writes.len; i++)
        u32_set_add(&proof->written, plan_write(plan, action->writes.start + i)->slot);
    EACH (ins, bytecode_input_instructions(plan, plan_code(plan, action->body)))
        if (ins->ok && ins->value.op == OPCODE_SEND) {
            const struct mutations_row *mutation = plan->mutations.at + ins->value.args.at[0];
            u32_set_add(&proof->written, mutation->slot);
            if (mutation->then.some)
                writes(proof, mutation->then.value);
        }
}

static void timer_writes(struct proof *proof) {
    size_t before;
    do {
        before = proof->actions.count;
        EACH (timer, proof->context->plan->timers)
            if (!u32_set_has(proof->actions, timer->action)
                && (!timer->gate.len || expression_reason(proof, timer->gate, (struct u32_option){}).kind
                    || (timer->change && expression_reason(proof, timer->key, (struct u32_option){}).kind)))
                writes(proof, timer->action);
    } while (before != proof->actions.count);
}

static struct json persisted_inputs(const struct proof *proof) {
    if (!proof->persisted.count)
        return (struct json){};
    const struct plan *plan = proof->context->plan;
    struct plan_code_list inputs = {};
    EACH (row, plan->resources) {
        struct args_range ranges[] = {row->args, row->gate, row->each};
        for (size_t i = 0; i < 3; i++)
            for (uint32_t j = 0; j < ranges[i].len; j++)
                PUSH(&inputs, plan_arg(plan, ranges[i].start + j)->expr);
    }
    EACH (timer, plan->timers) {
        PUSH(&inputs, timer->gate);
        PUSH(&inputs, timer->key);
    }
    EACH (code, inputs)
        EACH (ins, bytecode_input_instructions(plan, plan_code(plan, *code)))
            if (ins->ok && ins->value.op == OPCODE_LOAD_SLOT
                && u32_set_has(proof->persisted, ins->value.args.at[0]))
                return slot_reason(plan, ins->value.args.at[0]);
    return (struct json){};
}

static struct json boot(struct proof *proof, const struct web_route_page *page) {
    struct web_projection *context = proof->context;
    const struct plan *plan = context->plan;
    EACH (row, plan->redirects)
        if (slice_equal(page->url, plan_str(plan, row->from_pattern)))
            return unproved(TEXT("route redirect"));
    proof->persisted = web_persistence_slots(plan);
    if (plan->locales.count > 1) {
        if (plan->locale.some)
            u32_set_add(&proof->written, plan->locale.value);
        if (plan->format.some)
            u32_set_add(&proof->written, plan->format.value);
    }
    struct json refused = persisted_inputs(proof);
    if (refused.kind)
        return refused;
    EACH (event, plan->module_events)
        writes(proof, event->action);
    EACH (tool, plan->tools)
        writes(proof, tool->action);
    timer_writes(proof);
    EACH (guard, plan->route_guards) {
        if (page->route != guard->route)
            continue;
        struct json why = expression_reason(proof, guard->predicate, (struct u32_option){});
        if (why.kind)
            return why;
        if (!gate(context, guard->predicate, true))
            return unproved(TEXT("route redirect"));
    }
    const struct timers_row *first = nullptr;
    EACH (timer, plan->timers)
        if (!timer->change && (!first || timer->interval_ms < first->interval_ms)
            && gate(context, timer->gate, true))
            first = timer;
    if (first)
        return reason(TEXT("timer"), TEXT("task"), authored(plan, first->name));
    EACH (row, plan->resources) {
        bool active = true;
        for (uint32_t i = 0; i < row->gate.len; i++)
            active &= gate(context, plan_arg(plan, row->gate.start + i)->expr, false);
        if (active)
            return reason(TEXT("pending_request"), TEXT("resource"), authored(plan, row->name));
    }
    return (struct json){};
}

static struct json links(struct web_projection *context, const struct web_route_page *page,
                         struct u32_u32_map owners) {
    const struct plan *plan = context->plan;
    EACH (owner, owners) {
        const struct actions_row *action = plan_action(plan, owner->value);
        EACH (target, page->targets) {
            struct web_link_probe probe = {.target = *target};
            if (!web_probe_link(context, action->body, &probe))
                return reason(TEXT("link_failed"), TEXT("target"), *target);
            if (probe.sent || probe.commanded)
                return OBJECT({TEXT("kind"), json_text(TEXT("link_effect"))}, {TEXT("target"), json_text(*target)},
                              {TEXT("effect"), json_text(probe.sent ? TEXT("request") : TEXT("command"))});
            if (probe.changed.some) {
                struct slice slot = authored(plan, plan_slot(plan, probe.changed.value)->name);
                return OBJECT({TEXT("kind"), json_text(TEXT("link_slot_write"))},
                              {TEXT("target"), json_text(*target)}, {TEXT("slot"), json_text(slot)});
            }
        }
    }
    return (struct json){};
}

struct json web_static_reason(struct web_projection *context, const struct web_route_page *page) {
    const struct plan *plan = context->plan;
    const struct routes_row *route = &plan->routes.at[page->route];
    if (context->snapshot || web_development(context) || route->render != RENDER_POLICY_BUILD
        || (!slice_equal(plan_str(plan, route->pages), STATIC_PAGES)
            && slice_contains(plan_str(plan, route->pattern), TEXT(":"))))
        return (struct json){};
    if (context->page.draws)
        return unproved(TEXT("route draws"));
    if (context->window_mode)
        return unproved(TEXT("window mode"));
    if (plan_has_dials(plan))
        return unproved(TEXT("run-time dial"));
    struct proof proof = {.context = context};
    struct json why = boot(&proof, page);
    if (why.kind)
        return why;
    EACH (site, page->sites) {
        const struct nodes_row *node = &plan->nodes.at[*site];
        for (uint32_t i = 0; i < node->handlers.len; i++) {
            const struct handlers_row *handler = plan_handler(plan, node->handlers.start + i);
            if (handler->event != EVENT_KIND_NAVIGATE)
                writes(&proof, handler->action);
        }
    }
    timer_writes(&proof);
    struct u32_u32_map owners = {};
    // Reverse postorder visits each parent before its children, last sibling first.
    for (size_t i = page->visible.count; i; i--) {
        uint32_t site = page->visible.at[i - 1];
        const struct nodes_row *node = &plan->nodes.at[site];
        EACH (binding, sites_node_bindings(plan, node)) {
            why = expression_reason(&proof, binding->expr, (struct u32_option){true, site});
            if (why.kind)
                return why;
        }
        for (uint32_t j = 0; j < node->handlers.len; j++) {
            const struct handlers_row *handler = plan_handler(plan, node->handlers.start + j);
            if (handler->event == EVENT_KIND_NAVIGATE) {
                u32_u32_map_put(&owners, site, handler->action);
                continue;
            }
            struct slice action = authored(plan, plan_action(plan, handler->action)->name);
            return located(context, site, reason(TEXT("handler"), TEXT("action"), action));
        }
    }
    EACH (region, plan->regions) {
        if ((region->parent.some && !u32_set_has(page->sites, region->parent.value))
            || (region->arm.some && !u32_set_has(page->arms, region->arm.value)))
            continue;
        why = expression_reason(&proof, region->subject, region->parent);
        if (!why.kind)
            why = expression_reason(&proof, region->key, region->parent);
        if (why.kind)
            return why;
    }
    EACH (id, page->uses) {
        const struct component_uses_row *use = plan_component_use(plan, *id);
        for (uint32_t i = 0; i < use->args.len; i++) {
            why = expression_reason(&proof, plan_arg(plan, use->args.start + i)->expr, use->parent);
            if (why.kind)
                return why;
        }
    }
    why = links(context, page, owners);
    if (why.kind)
        return why;
    if (web_tab_scripted(context))
        return unproved(TEXT("tab keys helper script"));
    return unproved(page->activation ? TEXT("scalar publisher kept script") : TEXT("document helper script"));
}
