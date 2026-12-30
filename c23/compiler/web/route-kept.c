// web/src/route_kept.rs and route_scroll.rs
#include "routes.h"
#include "drawing.h"
#include "route-modal.h"
#include "route-split.h"
#include "../driver/fixed-answers.h"
#include <stdlib.h>

struct owner_paths {
    const struct plan *plan;
    struct u32_list *callers;
    uint32_t *arms;
    struct u32_set routes;
    uint32_t depth;
};

static bool operations(const struct plan *plan, struct plan_code code, struct bytecode_instruction *ops,
                       uint32_t count) {
    uint32_t n = 0;
    EACH (op, bytecode_instructions(plan_code(plan, code))) {
        if (!op->ok || n == count)
            return false;
        ops[n++] = op->value;
    }
    return n == count && ops[count - 1].op == OPCODE_RETURN;
}

static bool item_key(const struct plan *plan, const struct regions_row *row) {
    struct bytecode_instruction ops[3];
    return operations(plan, row->key, ops, 3) && ops[0].op == OPCODE_LOAD_ITEM && !ops[0].args.at[0]
           && ops[1].op == OPCODE_FIELD && !ops[1].args.at[0];
}

static bool router(const struct plan *plan, struct bytecode_instruction load) {
    for (uint32_t n = 0; n < plan->derives.count && load.op == OPCODE_LOAD_DERIVE; n++) {
        struct bytecode_instruction ops[2];
        if (!operations(plan, plan_derive(plan, load.args.at[0])->body, ops, 2))
            return false;
        load = ops[0];
    }
    return load.op == OPCODE_LOAD_SLOT && load.args.at[0] == plan->router.value;
}

static const struct regions_row *region(const struct owner_paths *paths, uint32_t i) {
    return plan_region(paths->plan, plan_arm(paths->plan, paths->arms[i])->region);
}

static bool tab_rows(const struct plan *plan, const struct regions_row *row) {
    struct bytecode_instruction ops[3];
    return row->kind == REGION_KIND_EACH && item_key(plan, row)
           && operations(plan, row->subject, ops, 3) && ops[1].op == OPCODE_FIELD
           && ops[1].args.at[0] == 1 && router(plan, ops[0]);
}

static uint32_t caller(const struct plan *plan, const struct component_uses_row *site) {
    struct u32_option arm = site->arm;
    if (!arm.some && site->parent.some)
        arm = plan->nodes.at[site->parent.value].arm;
    return arm.some ? arm.value : UINT32_MAX;
}

// Slot contents read the caller's rows even when another component displays them.
static const struct regions_row *lexical_row(const struct plan *plan, struct u32_option first, uint64_t depth) {
    uint32_t arm = first.some ? first.value : UINT32_MAX;
    for (uint32_t i = 0; arm != UINT32_MAX && i < plan->arms.count; i++) {
        const struct regions_row *row = plan_region(plan, plan_arm(plan, arm)->region);
        if (!row->arm.some) {
            uint32_t outer = UINT32_MAX;
            EACH (frame, plan->component_use_frames) {
                if (frame->slot_arm.some && frame->slot_arm.value == arm) {
                    outer = caller(plan, plan_component_use(plan, frame->use_id));
                    if (outer == UINT32_MAX)
                        return nullptr;
                    break;
                }
            }
            if (outer != UINT32_MAX) {
                arm = outer;
                continue;
            }
        }
        if (!depth)
            return row;
        depth--;
        arm = row->arm.some ? row->arm.value : UINT32_MAX;
    }
    return nullptr;
}

// A tab or visit keyed by its number already has its own scroll record.
bool web_router_row(const struct plan *plan, const struct regions_row *row) {
    struct bytecode_instruction ops[3];
    if (!plan->router.some || row->kind != REGION_KIND_EACH || !item_key(plan, row)
        || !operations(plan, row->subject, ops, 3))
        return false;
    if (ops[1].op == OPCODE_CALL && ops[1].args.at[0] == STDLIB_STACK)
        return router(plan, ops[0]);
    if (ops[1].op != OPCODE_FIELD || ops[1].args.at[0] != 1)
        return false;
    if (ops[0].op != OPCODE_LOAD_ITEM)
        return router(plan, ops[0]);
    const struct regions_row *tabs = lexical_row(plan, row->arm, ops[0].args.at[0]);
    return tabs && tab_rows(plan, tabs);
}

// A row nested below a visit, or repeated outside the router's own tabs,
// can have several distinct instances with the same visit number.
static uint32_t stack_depth(const struct owner_paths *paths, uint32_t start, uint32_t count) {
    const struct plan *plan = paths->plan;
    const struct regions_row *stack = region(paths, start);
    struct bytecode_instruction ops[3];
    if (!item_key(plan, stack) || !operations(plan, stack->subject, ops, 3))
        return 0;
    uint32_t tabs = UINT32_MAX;
    if (ops[1].op == OPCODE_FIELD && ops[1].args.at[0] == 1 && ops[0].op == OPCODE_LOAD_ITEM
        && ops[0].args.at[0] < count - start - 1) {
        tabs = start + 1 + ops[0].args.at[0];
        if (!tab_rows(plan, region(paths, tabs)))
            return 0;
    } else if (ops[1].op != OPCODE_CALL || ops[1].args.at[0] != STDLIB_STACK || !router(plan, ops[0])) {
        return 0;
    }
    for (uint32_t i = start + 1; i < count; i++)
        if (i != tabs && region(paths, i)->kind == REGION_KIND_EACH)
            return 0;
    return tabs == UINT32_MAX ? 1 : 2;
}

static bool path_routes(struct owner_paths *paths, uint32_t count) {
    const struct plan *plan = paths->plan;
    uint32_t stack = 0;
    while (stack < count && region(paths, stack)->kind != REGION_KIND_EACH)
        stack++;
    if (stack == count)
        return false;
    uint32_t depth = stack_depth(paths, stack, count);
    if (!depth || (paths->depth && paths->depth != depth))
        return false;
    paths->depth = depth;
    bool *excluded = allocate(sizeof(bool) * plan->routes.count);
    for (uint32_t i = 0; i < stack; i++) {
        const struct regions_row *row = region(paths, i);
        struct bytecode_instruction ops[5];
        if (row->kind != REGION_KIND_WHEN || !operations(plan, row->subject, ops, 5)
            || (ops[3].op != OPCODE_EQ && ops[3].op != OPCODE_NE))
            continue;
        uint32_t item = ops[0].op == OPCODE_STR, name = item ? 0 : 2;
        if (ops[item].op != OPCODE_LOAD_ITEM || ops[item].args.at[0] != stack - i - 1
            || ops[item + 1].op != OPCODE_FIELD || ops[item + 1].args.at[0] != 1 || ops[name].op != OPCODE_STR)
            continue;
        bool equal = (paths->arms[i] == row->arms.start) == (ops[3].op == OPCODE_EQ);
        struct slice expected = plan_str(plan, (struct str_id){ops[name].args.at[0]});
        for (uint32_t k = 0; k < plan->routes.count; k++)
            excluded[k] |= slice_equal(expected, plan_str(plan, plan->routes.at[k].name)) != equal;
    }
    for (uint32_t k = 0; k < plan->routes.count; k++)
        if (!excluded[k] && !u32_set_add(&paths->routes, k))
            return false;
    return true;
}

static bool trace(struct owner_paths *paths, uint32_t arm, uint32_t count, uint32_t calls) {
    while (arm != UINT32_MAX) {
        if (count == paths->plan->arms.count || calls > MAX_CALL_DEPTH)
            return false;
        paths->arms[count++] = arm;
        struct u32_list uses = paths->callers[arm];
        if (uses.count) {
            EACH (parent, uses)
                if (!trace(paths, *parent, count, calls + 1))
                    return false;
            return true;
        }
        struct u32_option parent = region(paths, count - 1)->arm;
        arm = parent.some ? parent.value : UINT32_MAX;
    }
    return path_routes(paths, count);
}

static void callers(struct owner_paths *paths) {
    const struct plan *plan = paths->plan;
    paths->callers = allocate(sizeof(*paths->callers) * plan->arms.count);
    paths->arms = allocate(sizeof(*paths->arms) * plan->arms.count);
    EACH (site, plan->component_uses)
        PUSH(&paths->callers[plan_component_def(plan, site->def)->arm], caller(plan, site));
    bool *seen = allocate(sizeof(bool) * plan->component_defs.count);
    bool *repeated = allocate(sizeof(bool) * plan->component_defs.count);
    const struct component_uses_row **fill = allocate(sizeof(*fill) * plan->arms.count);
    EACH (frame, plan->component_use_frames)
        if (frame->slot_arm.some)
            fill[frame->slot_arm.value] = plan_component_use(plan, frame->use_id);
    struct u32_list *forward = allocate(sizeof(*forward) * plan->component_defs.count);
    struct u32_list pending = {};
    EACH (slot, plan->component_slots) {
        repeated[slot->def] |= seen[slot->def];
        seen[slot->def] = true;
        uint32_t arm = slot->arm.some ? slot->arm.value : UINT32_MAX;
        for (uint32_t n = 0; arm != UINT32_MAX && n < plan->arms.count; n++) {
            const struct regions_row *row = plan_region(plan, plan_arm(plan, arm)->region);
            if (row->kind == REGION_KIND_EACH) {
                repeated[slot->def] = true;
                break;
            }
            if (fill[arm]) {
                PUSH(&forward[fill[arm]->def], slot->def);
                arm = caller(plan, fill[arm]);
            } else {
                arm = row->arm.some ? row->arm.value : UINT32_MAX;
            }
        }
        if (repeated[slot->def])
            PUSH(&pending, slot->def);
    }
    while (pending.count) {
        uint32_t id = pending.at[--pending.count];
        EACH (parent, forward[id])
            if (!repeated[*parent]) {
                repeated[*parent] = true;
                PUSH(&pending, *parent);
            }
    }
    for (uint32_t i = 0; i < plan->arms.count; i++)
        if (fill[i])
            PUSH(&paths->callers[i], repeated[fill[i]->def] ? UINT32_MAX : caller(plan, fill[i]));
}

void web_route_modal_notes(const struct web_projection *context, struct json_list *findings) {
    if (!web_declared_sheets(context))
        return;
    const struct plan *plan = context->plan;
    struct owner_paths paths = {.plan = plan};
    for (uint32_t site = 0; site < plan->nodes.count; ++site) {
        const struct nodes_row *node = plan->nodes.at + site;
        if (!node->arm.some || !web_split_pane(plan, site))
            continue;
        struct slice_option mode = sites_literal_text(plan, node, GENERATED_PROP_ID_NAVIGATION_PRESENTATION);
        struct slice_option stops = sites_literal_text(plan, node, GENERATED_PROP_ID_NAVIGATION_DETENT);
        bool modal = mode.some && slice_is(mode.value, "modal");
        if (!modal && !stops.some)
            continue;
        if (!paths.arms)
            callers(&paths);
        paths.routes = (struct u32_set){};
        paths.depth = 0;
        if (!trace(&paths, node->arm.value, 0, 0) || paths.routes.count != 1)
            continue;
        const struct routes_row *route = plan->routes.at + paths.routes.at[0];
        struct slice name = plan_str(plan, route->name);
        bool declared = false;
        EACH (item, context->declared_modals)
            declared |= slice_equal(*item, name);
        if (!declared)
            continue;
        bool same = stops.some && slice_list_equal(slice_split_ascii_whitespace(stops.value),
                                                  plan_sheet_stops(plan, route));
        if (!modal && !same)
            continue;
        struct slice remove = modal && same ? TEXT("`navigationPresentation` and `navigationDetent`")
                             : modal        ? TEXT("`navigationPresentation`")
                                            : TEXT("`navigationDetent`");
        struct slice message = format("The `{}` route already declares this sheet. Remove {} from its outer element.",
                                      name, remove);
        web_warning(findings, TEXT("web.repeated-sheet"), message, TEXT("docs/site/pages/navigation.md#sheets"),
                    web_node_range(context, site));
    }
}

struct local_key {
    struct slice_list routes;
    struct slice name;
    struct shape_key shape;
    uint32_t slot;
};

static int compare_local(const void *a, const void *b) {
    const struct local_key *left = a, *right = b;
    int order = slice_list_compare(left->routes, right->routes);
    if (!order)
        order = slice_compare(left->name, right->name);
    return order ? order : u8_x32_compare(&left->shape.digest, &right->shape.digest);
}

// The history namespace depends on the router and the local declarations.
// Adding an unrelated root slot must not invalidate the saved drafts.
static struct slice scope_key(const struct plan *plan, struct json_list layout) {
    uint32_t root = 0;
    for (uint32_t i = 0; i < plan->routes.count; i++)
        if (plan->routes.at[i].tab) {
            root = i;
            break;
        }
    struct json_list routes = {}, query = {};
    for (uint32_t i = 0; i < plan->routes.count; i++) {
        const struct routes_row *row = &plan->routes.at[i];
        struct json parent = json_null();
        if (!row->tab && i != root && !row->notfound)
            parent = json_u64(row->parent.some ? row->parent.value : root);
        PUSH(&routes, JSON_LIST(json_text(plan_str(plan, row->name)), json_text(plan_str(plan, row->pattern)),
                                parent, json_bool(row->tab), json_bool(row->notfound)));
    }
    EACH (param, plan->query_params)
        PUSH(&query, json_text(plan_str(plan, param->name)));
    struct json record = JSON_LIST(json_array(routes), json_array(query), json_bool(true), json_null(),
                                   json_array(layout));
    struct u8_x32 hash = sha256(json_print(record));
    return hex_text(hash.at, 8);
}

// Only a single unambiguous declaration can restore a value for a route.
bool web_kept_slots(const struct plan *plan, struct u32_list *order, struct slice *scope, struct slice *error) {
    if (!plan->router.some || !plan->arms.count)
        return true;
    struct u32_set transient = {};
    for (uint32_t i = 0; i < plan->mutations.count; i++) {
        struct u32_x2_option status = plan_mutation_status(plan, i);
        if (status.some) {
            u32_set_add(&transient, plan_mutation(plan, i)->slot);
            u32_set_add(&transient, status.value.at[0]);
            u32_set_add(&transient, status.value.at[1]);
        }
    }
    struct owner_paths paths = {.plan = plan};
    struct local_key *keys = nullptr;
    struct shape_key *types = nullptr;
    struct slice_list *owners = nullptr;
    uint32_t count = 0;
    for (uint32_t i = 0; i < plan->slots.count; i++) {
        const struct slots_row *slot = plan_slot(plan, i);
        if (!slot->owner.some || u32_set_has(transient, i))
            continue;
        if (!paths.arms) {
            callers(&paths);
            owners = allocate(sizeof(*owners) * plan->arms.count);
            keys = allocate(sizeof(*keys) * plan->slots.count);
            types = allocate(sizeof(*types) * plan->types.count);
        }
        uint32_t arm = slot->owner.value;
        if (!owners[arm].count) {
            paths.routes = (struct u32_set){};
            paths.depth = 0;
            struct slice_set names = {};
            if (trace(&paths, arm, 0, 0))
                EACH (route, paths.routes)
                    slice_set_add(&names, plan_str(plan, plan->routes.at[*route].name));
            owners[arm] = (struct slice_list){names.at, names.count ? names.count : UINT32_MAX, names.room};
        }
        if (owners[arm].count == UINT32_MAX)
            continue;
        struct slice name = plan_str(plan, slot->name), base;
        if (slice_split_once(name, TEXT("#"), &base, nullptr))
            name = base;
        TRY(web_shape_key(plan, types, slot->ty, true, error));
        keys[count++] = (struct local_key){owners[arm], name, types[slot->ty], i};
    }
    if (!count)
        return true;
    qsort(keys, count, sizeof(*keys), compare_local);
    struct json_list layout = {};
    for (uint32_t i = 0; i < count; i++) {
        const struct local_key *key = &keys[i];
        if ((i && !compare_local(key, key - 1)) || (i + 1 < count && !compare_local(key, key + 1)))
            continue;
        PUSH(order, key->slot);
        PUSH(&layout, JSON_LIST(json_texts(key->routes), json_text(key->name), key->shape.array));
    }
    if (layout.count)
        *scope = scope_key(plan, layout);
    return true;
}
