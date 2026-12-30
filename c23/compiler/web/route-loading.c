// web/src/route_loading.rs. C publishes template elements in the document and
// deferred DOM in modules, so record the site at the point it enters that file.
#include "route-loading.h"
#include "guard-opening.h"
#include "routes.h"
#include "route-split.h"
#include "regions.h"
#include "timers.h"
#include "account.h"
#include "sdui.h"
#include "drawing.h"
#include "route-views.h"

#define ROUTE_TESTS TEXT("Fewer than two conditionals test top(nav).name, and an else does not count")

struct route_sample {
    bool seen;
    struct u32_set nodes, settled;
};

enum guard_proof { UNPROVEN, EXCLUDE_ONLY, SELECT_ARM };

struct route_test {
    struct slice name;
    bool routed;
    enum guard_proof proof;
};

struct web_route_reports {
    struct web_route_page *at;
    uint32_t count, room;
    struct route_sample *samples;
    struct route_test *tests;
    uint32_t root, guards;
    bool stack, tabs, reader, moves, input, has_tests;
};

bool web_route_panel(const struct plan *plan, const struct regions_row *row) {
    while (!row->parent.some && row->arm.some)
        row = plan_region(plan, plan_arm(plan, row->arm.value)->region);
    if (!row->parent.some)
        return false;
    const struct nodes_row *node = &plan->nodes.at[row->parent.value];
    struct slice_option role = sites_literal_text(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE);
    return role.some && slice_is(role.value, "tabpanel");
}

// A fragment, query, or visit number cannot distinguish one named route from another.
// Carry the consumer through derives so aliases of top(nav) behave like the direct call.
struct step {
    enum opcode op;
    uint32_t id;
};

static bool call(struct step step, enum stdlib f) {
    return step.op == OPCODE_CALL && step.id == f;
}

static bool anonymous(const struct step *after) {
    return (after[0].op == OPCODE_FIELD && (after[0].id == 0 || after[0].id == 5))
           || call(after[0], STDLIB_FRAGMENT)
           || (after[0].op == OPCODE_STR && call(after[1], STDLIB_SEARCH_PARAM));
}

enum loop_kind { OTHER_LOOP, TAB_LOOP, STACK_LOOP };

static enum loop_kind direct_loop(const struct plan *plan, const struct regions_row *row) {
    if (row->kind != REGION_KIND_EACH)
        return OTHER_LOOP;
    struct bytecode_instruction_bytecode_decode_error_result_list ops =
        bytecode_instructions(plan_code(plan, row->subject));
    if (ops.count != 3 || !ops.at[0].ok || !ops.at[1].ok)
        return OTHER_LOOP;
    struct bytecode_instruction base = ops.at[0].value, step = ops.at[1].value;
    bool router = base.op == OPCODE_LOAD_SLOT && base.args.at[0] == plan->router.value;
    if (router && step.op == OPCODE_CALL && step.args.at[0] == STDLIB_STACK)
        return STACK_LOOP;
    if (step.op != OPCODE_FIELD || step.args.at[0] != 1)
        return OTHER_LOOP;
    if (router)
        return TAB_LOOP;
    if (base.op == OPCODE_LOAD_ITEM && row->arm.some) {
        const struct regions_row *outer = web_frame_region(plan, row->arm.value, base.args.at[0]);
        if (outer && direct_loop(plan, outer) == TAB_LOOP)
            return STACK_LOOP;
    }
    return OTHER_LOOP;
}

bool web_history_stacks(const struct plan *plan) {
    EACH (row, plan->regions)
        if (direct_loop(plan, row) == STACK_LOOP)
            return true;
    return false;
}

static bool named_route(const struct plan *plan, struct plan_code code, struct u32_option arm,
                        const struct step after[3], bool argument, struct slice_set *seen, uint32_t depth) {
    if (!code.len || depth > MAX_SITE_DEPTH)
        return false;
    struct slice key = format("{}:{}:{}:{}:{}:{}:{}:{}:{}:{}", code.offset, code.len, arm.some ? arm.value : NONE,
                              (uint32_t)argument,
                              (uint32_t)after[0].op, after[0].id, (uint32_t)after[1].op, after[1].id,
                              (uint32_t)after[2].op, after[2].id);
    if (!slice_set_add(seen, key))
        return false;
    struct bytecode_instruction_bytecode_decode_error_result_list ops = bytecode_instructions(plan_code(plan, code));
    for (uint32_t i = 0; i < ops.count; ++i) {
        if (!ops.at[i].ok)
            continue;
        enum opcode op = ops.at[i].value.op;
        uint32_t id = ops.at[i].value.args.at[0];
        if (op != OPCODE_LOAD_SLOT && op != OPCODE_LOAD_DERIVE && op != OPCODE_LOAD_ITEM && op != OPCODE_LOAD_BOUND)
            continue;
        struct step next[3];
        uint32_t j = 0;
        for (; j < 3 && i + j + 1 < ops.count; ++j) {
            const struct bytecode_instruction *step = &ops.at[i + j + 1].value;
            if (step->op == OPCODE_RETURN)
                break;
            next[j] = (struct step){step->op, step->args.at[0]};
        }
        for (uint32_t k = j; k < 3; ++k)
            next[k] = after[k - j];
        if (op == OPCODE_LOAD_SLOT && id == plan->router.value) {
            if (!((call(next[0], STDLIB_TOP) && anonymous(next + 1)) || call(next[0], STDLIB_DEPTH)
                  || (call(next[0], STDLIB_STACK) && call(next[1], STDLIB_LENGTH))))
                return true;
        } else if (op == OPCODE_LOAD_SLOT) {
            const struct slots_row *slot = plan_slot(plan, id);
            if (named_route(plan, slot->init, slot->owner, next, argument, seen, depth + 1))
                return true;
        } else if (op == OPCODE_LOAD_DERIVE) {
            struct u32_u32_pair_option prop = plan_component_prop(plan, id);
            bool passed = false;
            if (prop.some) {
                EACH (use, plan->component_uses)
                    if (use->def == prop.value.first && prop.value.second < use->args.len) {
                        passed = true;
                        struct u32_option caller = use->arm;
                        if (!caller.some && use->parent.some)
                            caller = plan->nodes.at[use->parent.value].arm;
                        struct plan_code arg = plan_arg(plan, use->args.start + prop.value.second)->expr;
                        if (named_route(plan, arg, caller, next, true, seen, depth + 1))
                            return true;
                    }
            }
            const struct derives_row *derive = plan_derive(plan, id);
            if (!passed && named_route(plan, derive->body, derive->owner, next, argument, seen, depth + 1))
                return true;
        } else if (arm.some) {
            const struct regions_row *from = web_frame_region(plan, arm.value, id);
            if (!from)
                continue;
            enum loop_kind kind = direct_loop(plan, from);
            if (kind == TAB_LOOP || (kind == STACK_LOOP && !anonymous(next)))
                return true;
            if (!argument || kind != OTHER_LOOP)
                continue;
            bool resource = false;
            EACH (source, bytecode_input_instructions(plan, plan_code(plan, from->subject)))
                resource |= source->ok && source->value.op == OPCODE_LOAD_RESOURCE;
            if (!resource && named_route(plan, from->subject, from->arm, (struct step[3]){}, true, seen, depth + 1))
                return true;
        }
    }
    return false;
}

// A handler may reach the router through several forwarded action props.
bool web_route_moves_without_link(const struct plan *plan) {
    struct u32_set seen = {};
    struct u32_list pending = {};
    EACH (handler, plan->handlers)
        if (handler->event != EVENT_KIND_NAVIGATE)
            PUSH(&pending, handler->action);
    EACH (timer, plan->timers)
        PUSH(&pending, timer->action);
    EACH (event, plan->module_events)
        PUSH(&pending, event->action);
    EACH (tool, plan->tools)
        PUSH(&pending, tool->action);
    EACH (sequence, plan->sequences)
        if (sequence->ended.some)
            PUSH(&pending, sequence->ended.value);
    EACH (mutation, plan->mutations)
        if (mutation->then.some)
            PUSH(&pending, mutation->then.value);
    EACH (failure, plan->mutation_failures)
        PUSH(&pending, failure->action);
    EACH (id, plan_result_actions(plan))
        PUSH(&pending, *id);
    while (pending.count) {
        uint32_t id = *POP(&pending);
        if (!u32_set_add(&seen, id))
            continue;
        struct u32_u32_pair_option prop = plan_component_action_prop(plan, id);
        if (prop.some) {
            EACH (frame, plan->component_use_frames) {
                if (plan_component_use(plan, frame->use_id)->def != prop.value.first
                    || prop.value.second >= frame->action_args.len)
                    continue;
                uint32_t arg = frame->action_args.start + prop.value.second;
                PUSH(&pending, plan_component_use_action(plan, arg)->target);
            }
            continue;
        }
        const struct actions_row *action = plan_action(plan, id);
        for (uint32_t i = 0; i < action->writes.len; ++i)
            if (plan_write(plan, action->writes.start + i)->slot == plan->router.value)
                return true;
        EACH (step, bytecode_input_instructions(plan, plan_code(plan, action->body))) {
            if (!step->ok)
                continue;
            enum opcode op = step->value.op;
            uint32_t arg = step->value.args.at[0];
            if (op == OPCODE_CALL_ACTION_PROP)
                PUSH(&pending, arg);
            if ((op == OPCODE_STORE_SLOT && arg == plan->router.value)
                || (op == OPCODE_CALL && arg >= STDLIB_OPEN && arg <= STDLIB_RESET))
                return true;
        }
    }
    return false;
}

// regions/name_guards.rs. A route can settle a name comparison in either direction.
// A state-dependent test can only exclude an arm, and only if it short-circuits
// before reading the state. Evaluating arbitrary calls on a sample URL proves neither.
static enum guard_proof name_guard(const struct plan *plan, struct plan_code code) {
    bool selects = true, excludes = true, router = false;
    struct plan_code_list pending = {};
    struct u32_set seen = {};
    PUSH(&pending, code);
    while (pending.count) {
        struct plan_code body = *POP(&pending);
        struct bytecode_instruction_bytecode_decode_error_result_list ops =
            bytecode_instructions(plan_code(plan, body));
        for (uint32_t i = 0; i < ops.count; ++i) {
            if (!ops.at[i].ok)
                return UNPROVEN;
            const struct bytecode_instruction *step = &ops.at[i].value;
            uint32_t id = step->args.at[0];
            switch (step->op) {
            case OPCODE_LOAD_SLOT:
                if (id == plan->router.value) {
                    router = true;
                    excludes &= i + 2 < ops.count && ops.at[i + 1].value.op == OPCODE_CALL
                                && ops.at[i + 1].value.args.at[0] == STDLIB_TOP
                                && ops.at[i + 2].value.op == OPCODE_FIELD && ops.at[i + 2].value.args.at[0] == 1;
                } else
                    selects = false;
                break;
            case OPCODE_LOAD_DERIVE: {
                const struct derives_row *derive = plan_derive(plan, id);
                excludes &= !derive->owner.some;
                if (i + 1 < ops.count && ops.at[i + 1].value.op == OPCODE_FIELD
                    && ops.at[i + 1].value.args.at[0] == 1 && web_top_entry(plan, derive->body))
                    router = true;
                else if (u32_set_add(&seen, id))
                    PUSH(&pending, derive->body);
                break;
            }
            case OPCODE_FIELD:
                if (id != 1)
                    return UNPROVEN;
                break;
            case OPCODE_CALL:
                if (id == STDLIB_SLICE)
                    selects = false;
                else if (id != STDLIB_TOP && id != STDLIB_STARTS_WITH && id != STDLIB_ENDS_WITH)
                    return UNPROVEN;
                break;
            case OPCODE_NUMBER:
            case OPCODE_NEG:
                selects = false;
                break;
            case OPCODE_STR:
            case OPCODE_BOOL:
            case OPCODE_EQ:
            case OPCODE_NE:
            case OPCODE_NOT:
            case OPCODE_BIND_LOCAL:
            case OPCODE_LOAD_LOCAL:
            case OPCODE_DROP_LOCAL:
            case OPCODE_JUMP:
            case OPCODE_JUMP_IF_FALSE:
            case OPCODE_RETURN:
                break;
            default:
                return UNPROVEN;
            }
        }
    }
    return !router ? UNPROVEN : selects ? SELECT_ARM : excludes ? EXCLUDE_ONLY : UNPROVEN;
}

static void prepare(struct web_projection *context) {
    const struct plan *plan = context->plan;
    struct web_route_reports *reports = allocate(sizeof *reports);
    context->reports = reports;
    reports->samples = allocate(plan->routes.count * sizeof *reports->samples);
    reports->tests = allocate(plan->regions.count * sizeof *reports->tests);
    for (uint32_t i = 0; i < plan->routes.count; ++i)
        if (plan->routes.at[i].tab) {
            reports->root = i;
            break;
        }
    EACH (binding, plan->bindings)
        reports->input |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_HREF);
    EACH (handler, plan->handlers)
        reports->input |= handler->event == EVENT_KIND_NAVIGATE;
    reports->moves = web_route_moves_without_link(plan);
    struct web_scope *scopes = allocate((MAX_SITE_DEPTH + 1) * sizeof *scopes);
    struct slice_set names = {};
    for (uint32_t i = 0; i < plan->regions.count; ++i) {
        struct route_test *test = &reports->tests[i];
        const struct regions_row *region = plan_region(plan, i);
        uint32_t depth = 0;
        scopes[0].region = (struct u32_option){true, i};
        for (struct u32_option arm = region->arm; arm.some && depth < MAX_SITE_DEPTH;) {
            uint32_t parent = plan_arm(plan, arm.value)->region;
            scopes[depth].caller = &scopes[depth + 1];
            scopes[++depth].region = (struct u32_option){true, parent};
            arm = plan_region(plan, parent)->arm;
        }
        scopes[depth].caller = nullptr;
        enum loop_kind loop = direct_loop(plan, region);
        if (loop != OTHER_LOOP) {
            if (loop == STACK_LOOP) {
                reports->stack = true;
                EACH (op, bytecode_instructions(plan_code(plan, region->subject)))
                    if (op->ok && op->value.op == OPCODE_LOAD_ITEM)
                        reports->tabs |= !web_route_panel(plan, region);
            }
            continue;
        }
        test->name = web_region_guard(context, region, scopes[0].caller);
        if (test->name.length) {
            slice_set_add(&names, test->name);
            reports->has_tests = true;
            continue;
        }
        struct slice_set seen = {};
        test->routed = named_route(plan, region->subject, region->arm, (struct step[3]){}, false, &seen, 0);
        if (test->routed && region->kind == REGION_KIND_WHEN)
            test->proof = name_guard(plan, region->subject);
        reports->has_tests |= test->proof != UNPROVEN;
    }
    reports->guards = names.count;
}

enum { UNKNOWN = UINT32_MAX, CLOSED = UINT32_MAX - 1 };

static bool includes(const struct plan *plan, const uint32_t *selection, const bool *unreached,
                     struct u32_option arm, struct u32_option parent, bool settled) {
    while (arm.some || parent.some) {
        if (!arm.some) {
            const struct nodes_row *node = &plan->nodes.at[parent.value];
            arm = node->arm;
            parent = node->parent;
            continue;
        }
        uint32_t region = plan_arm(plan, arm.value)->region;
        if ((unreached && unreached[arm.value]) || (selection[region] == CLOSED && settled)
            || (selection[region] < CLOSED && selection[region] != arm.value))
            return false;
        arm = plan_region(plan, region)->arm;
        parent = plan_region(plan, region)->parent;
    }
    return true;
}

// A component body can be shared by calls in different arms. Reach it from
// the caller's selected arm, then follow the calls and slot fills it contains.
static bool *unreached_arms(const struct plan *plan, const uint32_t *selection, bool settled) {
    if (!plan->component_defs.count)
        return nullptr;
    bool *unreached = allocate(plan->arms.count * sizeof *unreached);
    EACH (def, plan->component_defs)
        unreached[def->arm] = true;
    EACH (frame, plan->component_use_frames)
        if (frame->slot_arm.some)
            unreached[frame->slot_arm.value] = true;
    bool changed;
    do {
        changed = false;
        EACH (use, plan->component_uses) {
            if (!includes(plan, selection, unreached, use->arm, use->parent, settled))
                continue;
            uint32_t body = plan_component_def(plan, use->def)->arm;
            changed |= unreached[body];
            unreached[body] = false;
            const struct component_use_frames_row *frame = plan_use_frame(plan, use - plan->component_uses.at);
            if (!frame || !frame->slot_arm.some || !unreached[frame->slot_arm.value])
                continue;
            if (settled) {
                bool visible = false;
                EACH (slot, plan->component_slots)
                    if (slot->def == use->def)
                        visible |= includes(plan, selection, unreached, slot->arm, slot->parent, true);
                if (!visible)
                    continue;
            }
            unreached[frame->slot_arm.value] = false;
            changed = true;
        }
    } while (changed);
    return unreached;
}

static void sample(struct web_projection *context, uint32_t route) {
    const struct plan *plan = context->plan;
    struct web_route_reports *reports = context->reports;
    struct route_sample *sample = &reports->samples[route];
    if (sample->seen)
        return;
    sample->seen = true;
    if (!reports->has_tests)
        return;
    struct slice name = plan_str(plan, plan->routes.at[route].name);
    uint32_t *selection = allocate(plan->regions.count * sizeof *selection);
    for (uint32_t i = 0; i < plan->regions.count; ++i) {
        const struct route_test *test = &reports->tests[i];
        const struct regions_row *region = plan_region(plan, i);
        selection[i] = test->routed ? CLOSED : UNKNOWN;
        if (test->name.length) {
            selection[i] = region->arms.start + !slice_equal(test->name, name);
        } else if (test->proof != UNPROVEN) {
            struct web_reads reads = {};
            struct plan_value value;
            struct slice error = {};
            if (web_evaluate_tracking(context, region->subject, &value, &reads, &error)
                && !reads.replies && value.kind == PLAN_VALUE_BOOL && reads.slots.count == 1
                && u32_set_has(reads.slots, plan->router.value)
                && (test->proof == SELECT_ARM || !value.bool_))
                selection[i] = region->arms.start + !value.bool_;
        }
    }
    const bool *unreached = unreached_arms(plan, selection, false);
    const bool *unsettled = unreached_arms(plan, selection, true);
    for (uint32_t i = 0; i < plan->nodes.count; ++i) {
        const struct nodes_row *node = plan->nodes.at + i;
        bool own = false;
        for (struct u32_option arm = node->arm; arm.some;) {
            uint32_t id = plan_arm(plan, arm.value)->region;
            const struct regions_row *row = plan_region(plan, id);
            own |= arm.value == row->arms.start && slice_equal(reports->tests[id].name, name);
            arm = row->arm;
        }
        if (own || includes(plan, selection, unreached, node->arm, node->parent, false))
            u32_set_add(&sample->nodes, i);
        if (includes(plan, selection, unsettled, node->arm, node->parent, true))
            u32_set_add(&sample->settled, i);
    }
}

void web_route_report_begin(struct web_projection *context, struct slice url, struct slice file) {
    const struct plan *plan = context->plan;
    if (!plan->router.some || !plan->routes.count)
        return;
    if (!context->reports)
        prepare(context);
    context->report = nullptr;
    for (uint32_t i = 0; i < plan->routes.count; ++i) {
        if (!web_route_entry(context, plan_str(plan, plan->routes.at[i].name)))
            continue;
        PUSH(context->reports, {.file = file, .url = url, .route = i});
        context->report = &context->reports->at[context->reports->count - 1];
        break;
    }
}

void web_route_report_node(struct web_projection *context, uint32_t site) {
    struct web_route_page *page = context->report;
    u32_set_add(&page->emitted, site);
    if (!context->page.hidden && !context->page.covered) {
        u32_set_add(&page->sites, site);
        struct u32_option arm = context->plan->nodes.at[site].arm;
        if (arm.some)
            u32_set_add(&page->arms, arm.value);
    }
}

void web_route_report_end(struct web_projection *context, struct slice app_head) {
    struct web_route_page *page = context->report;
    if (!page)
        return;
    context->reports->reader |= context->page.live_readers.count != 0;
    page->activation = !context->page.static_routes;
    // A cold outlet's sole popstate listener and the offline worker are not page activation.
    size_t reload = web_reload_document(context);
    page->fixed = slice_count(built(&context->page.markup), TEXT("<script")) > reload
                  || slice_contains(app_head, TEXT("<script")) || context->page.activation.length
                  || web_regions_document(context, page->file);
    if (page->fixed)
        page->reason = web_static_reason(context, page);
    if (!context->client_shell)
        sample(context, page->route);
    context->report = nullptr;
}

static bool opens(const struct plan *plan, const struct web_route_reports *reports,
                  uint32_t route, uint32_t at) {
    if (reports->tabs && plan->routes.at[route].tab)
        return true;
    for (uint32_t i = 0; i < plan->routes.count; ++i) {
        if (route == at)
            return true;
        const struct routes_row *row = &plan->routes.at[at];
        if (row->tab || at == reports->root)
            break;
        if (row->notfound || (reports->stack && !row->parent.some))
            at = reports->root;
        else if (row->parent.some)
            at = row->parent.value;
        else
            break;
    }
    return false;
}

static struct json kept(struct slice kind) {
    return OBJECT({TEXT("kind"), json_text(kind)});
}

static struct json retained(const struct web_projection *context, uint32_t route, struct slice_u32_map *sites) {
    const struct plan *plan = context->plan;
    const struct web_route_reports *reports = context->reports;
    const struct route_sample *sample = &reports->samples[route];
    struct u32_set own = {}, unsettled = {};
    EACH (node, sample->nodes) {
        bool shared = false, settled = false;
        for (uint32_t i = 0; i < plan->routes.count && !settled; ++i) {
            if (route == i)
                continue;
            shared |= u32_set_has(reports->samples[i].nodes, *node);
            settled |= u32_set_has(reports->samples[i].settled, *node);
        }
        if (!shared)
            u32_set_add(&own, *node);
        else if (!settled)
            u32_set_add(&unsettled, *node);
    }
    if (!own.count)
        return kept(unsettled.count ? TEXT("untraced") : TEXT("no_view"));
    bool others = false, untraced = false;
    EACH (page, *reports) {
        if (opens(plan, reports, route, page->route))
            continue;
        others = true;
        if (!page->activation || !page->fixed)
            continue;
        EACH (node, own)
            if (u32_set_has(page->emitted, *node)) {
                slice_u32_map_put(sites, plan_str(plan, plan->routes.at[route].name), *node);
                struct json value = kept(TEXT("carried"));
                json_set(&value, TEXT("document"), json_text(page->file));
                return value;
            }
        EACH (node, unsettled)
            untraced |= u32_set_has(page->emitted, *node);
    }
    if (!others)
        return kept(TEXT("always_open"));
    return untraced ? kept(TEXT("untraced")) : (struct json){};
}

// An inline session with no way to change the open route never needs the other arm.
// A universal shell and a loop over visits can each paint more than one route.
bool web_route_fixed(const struct web_projection *context, const struct regions_row *region) {
    const struct plan *plan = context->plan;
    if (web_markdown_fixed(context, region))
        return true;
    if (plan->route_guards.count && region->kind == REGION_KIND_WHEN
        && name_guard(plan, region->subject) == SELECT_ARM && web_guard_documents(context))
        return true;
    if (!web_regions_data(context) || context->client_shell || context->separate.count
        || !web_region_guard(context, region, nullptr).length)
        return false;
    if (context->route_history && core_plan_binds_property(plan, GENERATED_PROP_ID_HREF))
        return false;
    return !web_route_writes(plan);
}

bool web_route_addressed(const struct plan *plan) {
    EACH (row, plan->resources) {
        struct args_range ranges[] = {row->args, row->gate, row->each};
        for (size_t i = 0; i < 3; i++)
            for (uint32_t j = 0; j < ranges[i].len; j++) {
                struct plan_code code = plan_arg(plan, ranges[i].start + j)->expr;
                EACH (op, bytecode_input_instructions(plan, plan_code(plan, code)))
                    if (op->ok && op->value.op == OPCODE_LOAD_SLOT && op->value.args.at[0] == plan->router.value)
                        return true;
            }
    }
    return false;
}

static void rule(struct slice_list *rules, bool active, struct slice text) {
    if (active)
        PUSH(rules, text);
}

static struct slice_list blockers(const struct web_projection *context) {
    const struct plan *plan = context->plan;
    const struct web_route_reports *r = context->reports;
    struct slice_list shared = {}, links = {}, data = {};
    struct slice panes = TEXT("The routes draw in split panes");
    struct slice reader = TEXT("The page has a live Markdown reader");
    struct slice window = TEXT("The app changes the window's mode");
    struct slice dial = TEXT("The app changes a dial of its design");
    struct slice tools = TEXT("The page offers tools to the browser's assistant");
    bool shell = context->client_shell;
    bool request = false, pages = false, owned = false;
    uint32_t count = 0;
    EACH (route, plan->routes) {
        count += !route->notfound;
        request |= route->render == RENDER_POLICY_REQUEST;
        pages |= slice_equal(plan_str(plan, route->pages), STATIC_PAGES);
    }
    EACH (slot, plan->slots)
        owned |= slot->owner.some;
    rule(&shared, web_account_declared(plan), TEXT("Cookie sign-in needs every request on the page's first script"));
    rule(&shared, web_sdui_used(plan), TEXT("The app has server-driven views"));
    rule(&shared, context->snapshot != nullptr, TEXT("The build publishes web.snapshots"));
    if (shell) {
        rule(&shared, count < 2, TEXT("The app has one route"));
        rule(&shared, !context->route_history, TEXT("No action or link moves between the routes"));
        rule(&shared, context->split, panes);
    }
    rule(&links, r->reader, reader);
    rule(&links, context->split, panes);
    rule(&links, context->drawings || context->worlds,
         TEXT("The app has a drawing, world, motion, media or module surface"));
    rule(&links, context->window_mode, window);
    rule(&links, plan_has_dials(plan), dial);
    rule(&links, plan->tools.count, tools);
    rule(&links, plan->route_guards.count, TEXT("The routes table has guards"));
    rule(&links, plan->redirects.count, TEXT("The routes table has redirects"));
    rule(&links, owned, TEXT("A route keeps state of its own"));
    rule(&links, !r->input || !context->route_history, TEXT("No link or navigate handler moves between the routes"));
    rule(&links, r->guards < 2, ROUTE_TESTS);
    rule(&links, r->moves, TEXT("An action other than a link changes the route"));
    rule(&links, !links.count, TEXT("The routes' views are too small to repay the loader"));
    bool share = (shell || !plan->resources.count) && (count >= 8 || pages);
    bool worthwhile = plan->mutations.count || (!request && (share || web_route_addressed(plan)));
    rule(&data, !worthwhile,
         request ? TEXT("A route has render=request")
         : !plan->resources.count ? TEXT("The app has only local state and fewer than eight routes")
         : shell ? TEXT("No resource's request reads the route, and the app has fewer than eight routes")
                 : TEXT("No resource's request reads the route"));
    rule(&data, !shell && context->window_mode, window);
    rule(&data, !shell && plan_has_dials(plan), dial);
    rule(&data, context->page.height_drags != nullptr, TEXT("A height drag must answer its first pointer move"));
    rule(&data, plan->tools.count, tools);
    rule(&data, !shell && r->reader, reader);
    rule(&data, !shell && context->split, panes);
    rule(&data, context->drawings || context->worlds, TEXT("The app has a drawing or a world"));
    struct slice_list selected = shell || data.count < links.count ? data : links;
    EACH (item, selected)
        PUSH(&shared, *item);
    rule(&shared, shell && !shared.count,
         TEXT("No conditional on top(nav).name alone holds a view of at least 1,024 bytes of script"));
    return shared;
}

static bool require_routes(const struct web_projection *context, struct web_build *build,
                           struct slice_list separate, struct slice_u32_map sites, struct slice *error) {
    EACH (name, context->separate) {
        if (slice_list_has(separate, *name))
            continue;
        struct json retained = json_member(&build->route_loading, TEXT("not_separate"));
        struct json kept = json_member(&retained, *name);
        struct slice kind = json_member(&kept, TEXT("kind")).string;
        struct slice fix = format("Remove {:?} from web_routes.separate", *name);
        struct builder why = {};
        put_format(&why, "Route {:?} does not load separately. ", *name);
        if (slice_is(kind, "no_view")) {
            put(&why, TEXT("No part of the view is drawn for this route alone."));
            fix = format("Draw its view in its own `if top(nav).name == {:?}`", *name);
        } else if (slice_is(kind, "always_open")) {
            put(&why, TEXT("Every page opens it, as a parent or as the root of a tab."));
        } else if (slice_is(kind, "untraced")) {
            put(&why, TEXT("Another page holds a view the build cannot tie to a route."));
            fix = format("Test the route alone, `if top(nav).name == {:?}`, and nest any other condition inside it",
                         *name);
        } else if (slice_is(kind, "carried")) {
            struct slice document = json_member(&kept, TEXT("document")).string;
            put_format(&why, "{} carries its view.", document);
            struct json rules = json_member(&build->route_loading, TEXT("blocked_by"));
            bool tests = rules.kind != JSON_ARRAY;
            if (!tests)
                EACH (rule, rules.array) {
                    tests |= slice_equal(rule->string, ROUTE_TESTS);
                    put_format(&why, " {}.", rule->string);
                }
            fix = tests ? format("Draw its whole view in one `if top(nav).name == {:?}`, not in an else", *name)
                        : format("Remove what blocks the split, or remove {:?} from web_routes.separate", *name);
        } else {
            put(&why, TEXT("The build publishes no page for it."));
        }
        const uint32_t *site = slice_u32_map_get(sites, *name);
        struct json range = site ? web_node_range(context, *site) : json_null();
        *error = built(&why);
        web_refusal(&build->findings, TEXT("web.route-not-separate"), TEXT("finding"), *error, fix, range, false);
        return false;
    }
    return true;
}

bool web_route_reports_finish(struct web_projection *context, bool wrote_notfound, struct web_build *build,
                              struct slice *error) {
    if (!context->reports)
        return true;
    const struct plan *plan = context->plan;
    uint32_t authored = 0;
    EACH (route, plan->routes)
        authored += !(route->notfound && wrote_notfound);
    EACH (page, *context->reports) {
        const struct slice *html = slice_slice_map_get(context->assets.files, page->file);
        if (page->reason.kind && html && slice_contains(*html, TEXT("<script")))
            json_set(&build->static_route_reasons, page->file, page->reason);
    }
    struct slice_list separate = {};
    struct slice_u32_map sites = {};
    if (authored < 2)
        return require_routes(context, build, separate, sites, error);
    struct json not_separate = {};
    bool carried = false;
    if (context->client_shell) {
        EACH (route, plan->routes) {
            struct slice name = plan_str(plan, route->name);
            if (!(route->notfound && wrote_notfound) && web_data_has_views(context, name))
                PUSH(&separate, name);
        }
    } else {
        for (uint32_t i = 0; i < plan->routes.count; i++) {
            const struct routes_row *route = plan->routes.at + i;
            if ((route->notfound && wrote_notfound) || !context->reports->samples[i].seen)
                continue;
            struct slice name = plan_str(plan, route->name);
            struct json why = retained(context, i, &sites);
            if (why.kind) {
                json_set(&not_separate, name, why);
                carried |= slice_is(json_member(&why, TEXT("kind")).string, "carried");
            } else
                PUSH(&separate, name);
        }
    }
    build->route_loading = OBJECT({TEXT("separate"), json_texts(separate)});
    if (not_separate.kind)
        json_set(&build->route_loading, TEXT("not_separate"), not_separate);
    if ((carried || context->client_shell) && !build->regions.kind) {
        struct slice_list rules = blockers(context);
        if (rules.count)
            json_set(&build->route_loading, TEXT("blocked_by"), json_texts(rules));
    }
    return require_routes(context, build, separate, sites, error);
}

void web_route_report_text(struct builder *out, const struct json *loading) {
    const struct json *kept = json_get(loading, TEXT("not_separate"));
    if (!kept)
        return;
    bool any = false;
    EACH (row, kept->object)
        if (slice_is(json_member(&row->value, TEXT("kind")).string, "carried")) {
            put(out, any ? TEXT(", ") : TEXT("\nOther pages carry the views of: "));
            put(out, row->key);
            any = true;
        }
    if (any)
        put(out, TEXT(". See route_loading in --json"));
}
