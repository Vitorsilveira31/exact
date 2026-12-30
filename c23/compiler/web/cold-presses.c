// web/src/control/large_presses.rs
#include "cold-controls.h"
#include "measure.h"
#include "field-admission.h"
#include "source-range.h"

struct press_scan {
    const struct plan *plan;
    struct u32_set writes, actions, moving;
    struct plan_code_list pending;
    struct u64_set seen;
    bool changed, commands, initializers;
};

static void arguments(struct press_scan *scan, struct args_range args) {
    for (uint32_t i = 0; i < args.len; ++i)
        PUSH(&scan->pending, plan_arg(scan->plan, args.start + i)->expr);
}

static void action(struct press_scan *scan, uint32_t id) {
    if (!u32_set_add(&scan->actions, id))
        return;
    const struct plan *plan = scan->plan;
    struct u32_u32_pair_option prop = plan_component_action_prop(plan, id);
    if (!prop.some) {
        PUSH(&scan->pending, plan_action(plan, id)->body);
        return;
    }
    EACH (frame, plan->component_use_frames) {
        if (plan->component_uses.at[frame->use_id].def != prop.value.first
            || prop.value.second >= frame->action_args.len)
            continue;
        const struct component_use_actions_row *passed =
            &plan->component_use_actions.at[frame->action_args.start + prop.value.second];
        arguments(scan, passed->curried);
        action(scan, passed->target);
    }
}

static bool fetched(const struct plan *plan, uint32_t id) {
    EACH (fetch, plan->fetches)
        if (plan->sources.at[fetch->source].name.value == id)
            return true;
    return false;
}

static bool settled(const struct plan *plan, enum opcode op, uint32_t id, struct u32_set moving) {
    switch (op) {
    case OPCODE_LOAD_SLOT:
        return !(plan->router.some && id == plan->router.value)
            && !(plan->locale.some && id == plan->locale.value)
            && !(plan->format.some && id == plan->format.value)
            && !plan_slot(plan, id)->persist && !u32_set_has(moving, id);
    case OPCODE_CALL:
        return calls_pure(id);
    case OPCODE_REFRESH:
        return fetched(plan, plan->resources.at[id].source.value);
    case OPCODE_LOAD_PARAM:
    case OPCODE_LOAD_ITEM:
    case OPCODE_LOAD_INDEX:
    case OPCODE_LOAD_BOUND:
    case OPCODE_STORE_SLOT:
    case OPCODE_SEND_KEY:
    case OPCODE_NUMBER:
    case OPCODE_BOOL:
    case OPCODE_STR:
    case OPCODE_NONE:
    case OPCODE_SOME:
    case OPCODE_UNIT:
    case OPCODE_FIELD:
    case OPCODE_RECORD:
    case OPCODE_LIST:
    case OPCODE_ADD:
    case OPCODE_CONCAT:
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
    case OPCODE_JUMP:
    case OPCODE_JUMP_IF_FALSE:
    case OPCODE_JUMP_IF_NONE:
    case OPCODE_UNWRAP:
    case OPCODE_POP:
    case OPCODE_BIND_LOCAL:
    case OPCODE_DROP_LOCAL:
    case OPCODE_LOAD_LOCAL:
    case OPCODE_RETURN:
    case OPCODE_MAP:
    case OPCODE_FILTER:
    case OPCODE_COUNT_SCALARS:
        return true;
    default:
        return false;
    }
}

static void walk(struct press_scan *scan) {
    const struct plan *plan = scan->plan;
    while (scan->pending.count) {
        struct plan_code code = *POP(&scan->pending);
        if (!code.len || !u64_set_add(&scan->seen, ((uint64_t)code.offset << 32) | code.len))
            continue;
        EACH (step, bytecode_instructions(plan_code(plan, code))) {
            if (!step->ok) {
                scan->changed = true;
                continue;
            }
            uint32_t id = step->value.args.at[0];
            enum opcode op = step->value.op;
            if (op == OPCODE_LOAD_DERIVE) {
                PUSH(&scan->pending, plan_derive(plan, id)->body);
                EACH (use, plan->component_uses) {
                    struct derives_range props = plan->component_defs.at[use->def].props;
                    if (id >= props.start && id - props.start < props.len && id - props.start < use->args.len)
                        PUSH(&scan->pending, plan_arg(plan, use->args.start + id - props.start)->expr);
                }
            } else if (op == OPCODE_CALL_FN)
                PUSH(&scan->pending, plan->functions.at[id].body);
            else if (op == OPCODE_CALL_ACTION_PROP)
                action(scan, id);
            else if (op == OPCODE_COMMAND || op == OPCODE_SEND) {
                if (op == OPCODE_COMMAND || !fetched(plan, step->value.args.at[1])) {
                    scan->commands = true;
                    scan->changed = true;
                }
            } else {
                if (op == OPCODE_STORE_SLOT)
                    u32_set_add(&scan->writes, id);
                if (op == OPCODE_LOAD_SLOT && scan->initializers)
                    PUSH(&scan->pending, plan_slot(plan, id)->init);
                if (!settled(plan, op, id, scan->moving))
                    scan->changed = true;
            }
        }
    }
}

static struct press_scan others(const struct plan *plan, bool edits) {
    struct press_scan scan = {.plan = plan};
    EACH (handler, plan->handlers) {
        if (handler->event == EVENT_KIND_PRESS || handler->event == EVENT_KIND_SUBMIT)
            continue;
        if (edits && (handler->event == EVENT_KIND_INPUT || handler->event == EVENT_KIND_CHANGE))
            continue;
        action(&scan, handler->action);
    }
    EACH (timer, plan->timers)
        action(&scan, timer->action);
    EACH (event, plan->module_events)
        action(&scan, event->action);
    walk(&scan);
    return scan;
}

static bool held(const struct plan *plan, const struct nodes_row *node) {
    while (!node->arm.some && node->parent.some)
        node = &plan->nodes.at[node->parent.value];
    return node->arm.some;
}

void web_cold_candidates(const struct web_projection *context, struct web_early_controls *cold) {
    const struct plan *plan = context->plan;
    struct press_scan around = others(plan, false);
    struct press_scan places = {.plan = plan, .moving = around.writes, .initializers = true};
    EACH (region, plan->regions) {
        PUSH(&places.pending, region->subject);
        PUSH(&places.pending, region->key);
    }
    walk(&places);
    cold->still = !places.changed;
    struct u32_set moving = others(plan, true).writes;
    for (uint32_t site = 0; site < plan->nodes.count; site++) {
        const struct nodes_row *node = &plan->nodes.at[site];
        if (node->node_type == GENERATED_NODE_TYPE_CONTROL && (cold->still || !held(plan, node))
            && (sites_handles(plan, node, EVENT_KIND_INPUT) || sites_handles(plan, node, EVENT_KIND_CHANGE))
            && !sites_file_input(plan, node)) {
            bool multiple = false;
            EACH (binding, sites_node_bindings(plan, node))
                multiple |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_MULTIPLE);
            if (!multiple)
                u32_set_add(&cold->picks, site);
        }
        if (!sites_handles(plan, node, EVENT_KIND_PRESS))
            continue;
        struct slice why = {};
        if (!web_control_button(plan, node))
            why = TEXT("it is not a button element");
        else if (node->handlers.len > 1)
            why = TEXT("it has another event handler");
        else if (around.commands)
            why = TEXT("another action of the app runs a command, which can reach any part of the page");
        else {
            const struct handlers_row *handler = plan_handler(plan, node->handlers.start);
            struct press_scan scan = {.plan = plan, .moving = moving, .initializers = true};
            arguments(&scan, handler->args);
            action(&scan, handler->action);
            walk(&scan);
            if (scan.changed)
                why = TEXT("its action needs more than the state that the page shows");
            else if (!cold->still && held(plan, node))
                why = TEXT("it is in a loop, a condition or a component, and a loop or condition of the app "
                           "needs more than the state that the page shows");
        }
        if (why.length)
            u32_slice_map_put(&cold->waiting, site, why);
        else {
            u32_set_add(&cold->kept, site);
            if (held(plan, node))
                u32_set_add(&cold->held, site);
        }
    }
}

void web_cold_measure(const struct web_page *page, struct slice start, struct slice offline) {
    struct web_early_controls *cold = page->cold;
    if (!cold || cold->admitted || !cold->before_drain || cold->before_drain > page->markup.length)
        return;
    bool visible = false;
    EACH (site, cold->kept)
        visible |= u32_set_has(cold->buttons, *site);
    bool choices = false;
    EACH (site, cold->picks)
        choices |= u32_set_has(cold->choices, *site);
    if (!visible && !choices)
        return;
    const size_t flight = 12500;
    struct slice markup = built(&page->markup);
    if (start.length + markup.length + offline.length + 14 <= flight)
        return;
    struct builder preview = {};
    put(&preview, start);
    put(&preview, markup);
    put(&preview, offline);
    put(&preview, TEXT("</body></html>"));
    size_t bytes;
    cold->large = web_brotli_size(built(&preview), 11, &bytes) && bytes > flight;
    cold->queued = cold->large && visible;
}

void web_cold_report(const struct web_projection *context, const struct source_map *map, struct slice file,
                     struct web_build *build) {
    const struct web_early_controls *cold = context->page.cold;
    struct json *needs = json_get(&build->control_needs, file);
    if (!needs || !cold || cold->admitted || !cold->before_drain || !(cold->kept.count || cold->waiting.count))
        return;
    struct json report = OBJECT({TEXT("kept"), json_bool(cold->queued)});
    struct json_list waiting = {};
    if (cold->queued) {
        EACH (entry, cold->waiting) {
            uint32_t site = entry->key;
            struct json row = OBJECT({TEXT("site"), json_u64(site)}, {TEXT("why"), json_text(entry->value)});
            if (map && map->sites && map->sources && site < map->sites->nodes.count) {
                struct slice_syntax_span_pair_option at = source_map_handler_source(map, site, EVENT_KIND_PRESS);
                struct syntax_span span = at.some ? at.value.second : map->sites->nodes.at[site].span;
                struct json range = web_source_range(map, context->directory, span, span);
                if (range.kind == JSON_OBJECT)
                    json_set(&row, TEXT("source"), json_text(format("{}:{}:{}", json_member(&range, TEXT("file")).string,
                                                                    span.line, json_member(&range, TEXT("column")).whole)));
            }
            PUSH(&waiting, row);
        }
    }
    if (waiting.count)
        json_set(&report, TEXT("waiting"), json_array(waiting));
    json_set(needs, TEXT("early_presses"), report);
}

static struct slice listed_buttons(struct slice_list values, size_t limit) {
    size_t n = values.count;
    if (n > limit)
        values.count = limit;
    struct slice names = slice_join(values, TEXT(", "));
    return n > limit ? format("{} and {} more", names, n - limit) : names;
}

void web_cold_notes(struct builder *out, const struct json *needs) {
    if (needs->kind != JSON_OBJECT)
        return;
    struct slice_slice_list_map rows = {};
    EACH (file, needs->object) {
        struct json *report = json_get(&file->value, TEXT("early_presses"));
        if (!report)
            continue;
        struct slice_list waiting = {};
        const struct json *buttons = json_get(report, TEXT("waiting"));
        if (buttons) {
            EACH (button, buttons->array) {
                struct json source = json_member(button, TEXT("source"));
                struct slice at = source.kind == JSON_STRING ? source.string : TEXT("a button");
                PUSH(&waiting, format("{} ({})", at, json_member(button, TEXT("why")).string));
            }
        }
        struct slice reason = TEXT("a press runs no action before the page's script has run");
        if (json_member(report, TEXT("kept")).boolean) {
            reason = format("the page keeps {} press on a button and runs its action once the script has run, unless "
                            "something was entered in a field, the visit came back from history or the button is "
                            "closed, gone or can stand for something else by then", waiting.count ? TEXT("a") : TEXT("each"));
            if (waiting.count)
                reason = format("{}. These buttons wait for the script: {}", reason, listed_buttons(waiting, 5));
        }
        bool fresh;
        struct slice_list *files = slice_slice_list_map_entry(&rows, reason, &fresh);
        PUSH(files, file->key);
    }
    EACH (row, rows)
        put_format(out, "\nnote: early presses in {}: {}", listed_buttons(row->value, 3), row->key);
}
