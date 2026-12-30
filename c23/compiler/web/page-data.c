// web/src/page_data.rs. The next document opens its own sources.
#include "page-data.h"
#include "development.h"
#include "regions.h"
#include "routes.h"
#include "streams.h"
#include "../driver/driver.h"

struct page_stream {
    struct u32_set writes;
    struct plan_code_list bodies;
};

struct page_reads {
    const struct plan *plan;
    struct u32_set hidden, nodes, bound, resources, mutations;
    struct slice_set sources;
    struct plan_code_list pending;
    struct page_stream *streams;
};

static bool route_test(const struct plan *plan, struct plan_code code) {
    bool router = false;
    EACH (step, bytecode_input_instructions(plan, plan_code_at(plan, code))) {
        if (!step->ok)
            return false;
        uint32_t id = step->value.args.at[0];
        switch (step->value.op) {
        case OPCODE_LOAD_SLOT:
            if (id != plan->router.value)
                return false;
            router = true;
            break;
        case OPCODE_CALL:
            if (id != STDLIB_TOP && id != STDLIB_STARTS_WITH && id != STDLIB_ENDS_WITH)
                return false;
            break;
        case OPCODE_FIELD:
            if (id != 1)
                return false;
            break;
        case OPCODE_LOAD_DERIVE:
        case OPCODE_BIND_LOCAL:
        case OPCODE_LOAD_LOCAL:
        case OPCODE_DROP_LOCAL:
        case OPCODE_JUMP:
        case OPCODE_JUMP_IF_FALSE:
        case OPCODE_BOOL:
        case OPCODE_STR:
        case OPCODE_EQ:
        case OPCODE_NE:
        case OPCODE_NOT:
        case OPCODE_RETURN:
            break;
        default:
            return false;
        }
    }
    return router;
}

static bool visible(const struct page_reads *reads, struct u32_option arm) {
    while (arm.some) {
        if (u32_set_has(reads->hidden, arm.value))
            return false;
        arm = plan_region(reads->plan, plan_arm(reads->plan, arm.value)->region)->arm;
    }
    return true;
}

static bool included(const struct page_reads *reads, struct u32_option parent, struct u32_option arm) {
    return visible(reads, arm) && (!parent.some || visible(reads, reads->plan->nodes.at[parent.value].arm));
}

static void select_view(struct page_reads *reads, struct web_projection *context) {
    const struct plan *plan = reads->plan;
    EACH (region, plan->regions) {
        if (region->kind != REGION_KIND_WHEN)
            continue;
        struct slice name = web_region_guard(context, region, nullptr);
        bool shown;
        if (name.length)
            shown = web_route_entry(context, name);
        else {
            struct plan_value value;
            struct slice ignored;
            if (!route_test(plan, region->subject) || !web_evaluate(context, region->subject, &value, &ignored)
                || value.kind != PLAN_VALUE_BOOL)
                continue;
            shown = value.bool_;
        }
        for (uint32_t i = 0; i < region->arms.len; i++)
            if (i != (uint32_t)!shown)
                u32_set_add(&reads->hidden, region->arms.start + i);
    }
    // A definition shared by several uses stays live if one of them is visible.
    struct bool_list bodies = plan_component_bodies(plan);
    for (uint32_t i = 0; i < bodies.count; i++)
        if (bodies.at[i])
            u32_set_add(&reads->hidden, i);
    bool changed;
    do {
        uint32_t before = reads->hidden.count;
        EACH (use, plan->component_uses) {
            if (!included(reads, use->parent, use->arm))
                continue;
            u32_set_remove(&reads->hidden, plan_component_def(plan, use->def)->arm);
            const struct component_use_frames_row *frame = plan_use_frame(plan, use - plan->component_uses.at);
            if (frame && frame->slot_arm.some)
                u32_set_remove(&reads->hidden, frame->slot_arm.value);
        }
        changed = reads->hidden.count != before;
    } while (changed);
}

static void arguments(struct page_reads *reads, struct args_range range) {
    for (uint32_t i = 0; i < range.len; ++i)
        PUSH(&reads->pending, plan_arg(reads->plan, range.start + i)->expr);
}

static void read_bindings(struct page_reads *reads, struct bindings_range range) {
    for (uint32_t i = 0; i < range.len; ++i) {
        uint32_t id = range.start + i;
        u32_set_add(&reads->bound, id);
        PUSH(&reads->pending, reads->plan->bindings.at[id].expr);
    }
}

static void collect_view(struct page_reads *reads) {
    const struct plan *plan = reads->plan;
    EACH (node, plan->nodes) {
        if (!included(reads, node->parent, node->arm))
            continue;
        u32_set_add(&reads->nodes, node - plan->nodes.at);
        read_bindings(reads, node->bindings);
        for (uint32_t i = 0; i < node->handlers.len; ++i) {
            const struct handlers_row *handler = plan_handler(plan, node->handlers.start + i);
            PUSH(&reads->pending, plan_action(plan, handler->action)->body);
            arguments(reads, handler->args);
        }
        if (node->surface.some) {
            struct surface_args_range range = plan->surfaces.at[node->surface.value].args;
            for (uint32_t i = 0; i < range.len; ++i)
                PUSH(&reads->pending, plan->surface_args.at[range.start + i].expr);
        }
    }
    EACH (look, plan->looks)
        if (u32_set_has(reads->nodes, look->node))
            read_bindings(reads, look->bindings);
    EACH (region, plan->regions) {
        if (!included(reads, region->parent, region->arm))
            continue;
        PUSH(&reads->pending, region->subject);
        PUSH(&reads->pending, region->key);
    }
    EACH (use, plan->component_uses) {
        if (!included(reads, use->parent, use->arm))
            continue;
        arguments(reads, use->args);
        const struct component_use_frames_row *frame = plan_use_frame(plan, use - plan->component_uses.at);
        if (!frame)
            continue;
        for (uint32_t i = 0; i < frame->action_args.len; i++) {
            const struct component_use_actions_row *action = plan->component_use_actions.at + frame->action_args.start + i;
            PUSH(&reads->pending, plan_action(plan, action->target)->body);
            arguments(reads, action->curried);
        }
    }
    EACH (timer, plan->timers) {
        PUSH(&reads->pending, timer->gate);
        PUSH(&reads->pending, timer->key);
        PUSH(&reads->pending, plan_action(plan, timer->action)->body);
    }
    EACH (delay, plan->timer_delays)
        PUSH(&reads->pending, delay->delay);
    EACH (event, plan->module_events)
        PUSH(&reads->pending, plan_action(plan, event->action)->body);
    EACH (tool, plan->tools) {
        PUSH(&reads->pending, plan_action(plan, tool->action)->body);
        struct u32_option codes[] = {tool->returns, tool->fails, tool->available};
        for (uint32_t i = 0; i < 3; i++)
            if (codes[i].some)
                PUSH(&reads->pending, plan_derive(plan, codes[i].value)->body);
    }
    EACH (seq, plan->sequences)
        if (seq->ended.some)
            PUSH(&reads->pending, plan_action(plan, seq->ended.value)->body);
}

static void read_resource(struct page_reads *reads, uint32_t id) {
    const struct plan *plan = reads->plan;
    while (u32_set_add(&reads->resources, id)) {
        const struct resources_row *row = plan_resource(plan, id);
        slice_set_add(&reads->sources, plan_str(plan, row->source));
        arguments(reads, row->args);
        arguments(reads, row->gate);
        arguments(reads, row->each);
        const struct resource_pages_row *pages = plan_pagination(plan, id);
        if (pages) {
            PUSH(&reads->pending, pages->query_key_expr);
            PUSH(&reads->pending, pages->next_expr);
        }
        if (reads->streams)
            EXTEND(&reads->pending, reads->streams[id].bodies);
        if (!row->placeholder.some)
            return;
        id = row->placeholder.value;
    }
}

static void stream_reads(struct page_reads *reads, struct slice rows) {
    const struct plan *plan = reads->plan;
    if (!rows.length)
        return;
    reads->streams = allocate(plan->resources.count * sizeof *reads->streams);
    EACH (line, slice_lines(rows)) {
        const struct slice *fields = slice_split_whitespace(*line).at;
        for (uint32_t i = 0; i < plan->resources.count; i++) {
            if (!slice_equal(plan_str(plan, plan_resource(plan, i)->name), fields[0]))
                continue;
            bool effect = false;
            struct page_stream *stream = reads->streams + i;
            EACH (row, plan->actions) {
                struct slice name = plan_str(plan, row->name);
                if (!slice_equal(name, fields[1]) && !slice_equal(name, fields[2]) && !slice_equal(name, fields[3]))
                    continue;
                PUSH(&stream->bodies, row->body);
                EACH (step, bytecode_instructions(plan_code_at(plan, row->body))) {
                    if (!step->ok)
                        continue;
                    if (step->value.op == OPCODE_STORE_SLOT)
                        u32_set_add(&stream->writes, step->value.args.at[0]);
                    effect |= step->value.op == OPCODE_COMMAND || step->value.op == OPCODE_SEND;
                }
            }
            if (effect)
                read_resource(reads, i);
        }
    }
}

enum indexed { OTHER, RESOURCE, MUTATION };

static enum indexed indexed_table(enum opcode op) {
    struct generated_operand_list args = opcode_operands(op);
    if (args.count && args.at[0].kind == GENERATED_OPERAND_IDX) {
        if (slice_is(args.at[0].idx, "resources"))
            return RESOURCE;
        if (slice_is(args.at[0].idx, "mutations"))
            return MUTATION;
    }
    return OTHER;
}

static void follow_reads(struct page_reads *reads) {
    const struct plan *plan = reads->plan;
    struct u64_set seen = {};
    while (reads->pending.count) {
        struct plan_code code = *POP(&reads->pending);
        if (!code.len || !u64_set_add(&seen, ((uint64_t)code.offset << 32) | code.len))
            continue;
        EACH (step, bytecode_input_instructions(plan, plan_code_at(plan, code))) {
            if (!step->ok)
                continue;
            enum opcode op = step->value.op;
            uint32_t id = step->value.args.at[0];
            enum indexed table = indexed_table(op);
            if (table == RESOURCE)
                read_resource(reads, id);
            if (table == MUTATION && u32_set_add(&reads->mutations, id)) {
                const struct mutations_row *row = plan_mutation(plan, id);
                if (row->then.some)
                    PUSH(&reads->pending, plan_action(plan, row->then.value)->body);
                EACH (failure, plan->mutation_failures)
                    if (failure->mutation == id)
                        PUSH(&reads->pending, plan_action(plan, failure->action)->body);
            }
            if (op == OPCODE_LOAD_SLOT) {
                PUSH(&reads->pending, plan_slot(plan, id)->init);
                if (reads->streams)
                    for (uint32_t i = 0; i < plan->resources.count; i++)
                        if (u32_set_has(reads->streams[i].writes, id))
                            read_resource(reads, i);
            } else if (op == OPCODE_SEND) {
                struct slice name = plan_str(plan, (struct str_id){step->value.args.at[1]});
                slice_set_add(&reads->sources, name);
                const struct fetches_row *fetch = plan_fetch_named(plan, name);
                if (fetch && slice_is(plan_str(plan, fetch->method), "socket"))
                    for (uint32_t i = 0; i < plan->resources.count; i++)
                        if (plan_resource(plan, i)->source.value == fetch->url.value)
                            read_resource(reads, i);
            }
        }
    }
}

struct remap {
    const struct plan *source;
    struct plan *page;
    struct plan_code unused;
    uint32_t *resources, *mutations;
    struct u64_set done, removed;
};

static void renumber(void *raw, struct plan_code *code) {
    struct remap *map = raw;
    if (!code->len || code->offset == map->unused.offset)
        return;
    uint64_t key = ((uint64_t)code->offset << 32) | code->len;
    if (u64_set_has(map->removed, key)) {
        *code = map->unused;
        return;
    }
    if (!u64_set_add(&map->done, key))
        return;
    EACH (step, bytecode_instructions(plan_code_at(map->source, *code))) {
        if (!step->ok)
            continue;
        enum indexed table = indexed_table(step->value.op);
        if (table == OTHER)
            continue;
        uint32_t *ids = table == RESOURCE ? map->resources : map->mutations;
        uint32_t id = ids[step->value.args.at[0]];
        if (id == UINT32_MAX) {
            u64_set_add(&map->removed, key);
            *code = map->unused;
            return;
        }
        uint8_t *at = map->page->code.at + code->offset + step->value.pc + 1;
        for (uint32_t i = 0; i < 4; i++)
            at[i] = (uint8_t)(id >> (i * 8));
    }
}

static uint32_t *number(struct u32_set kept, uint32_t count) {
    uint32_t *ids = allocate(count * sizeof *ids);
    uint32_t next = 0;
    for (uint32_t i = 0; i < count; ++i)
        ids[i] = u32_set_has(kept, i) ? next++ : UINT32_MAX;
    return ids;
}

// Row offsets used by the renderer, source ranges and route reports stay stable.
// Only resource and mutation indices are local to this document.
static struct plan *selected_plan(const struct page_reads *reads) {
    const struct plan *plan = reads->plan;
    struct plan *page = BOX(plan_clone(plan));
    struct remap map = {.source = plan, .page = page, .unused = {plan->code.count, 3},
                        .resources = number(reads->resources, plan->resources.count),
                        .mutations = number(reads->mutations, plan->mutations.count)};
    PUSH(&page->code, OPCODE_BOOL);
    PUSH(&page->code, 0);
    PUSH(&page->code, OPCODE_RETURN);
    EACH (node, page->nodes) {
        if (u32_set_has(reads->nodes, node - page->nodes.at))
            continue;
        node->node_type = GENERATED_NODE_TYPE_VIEW;
        node->bindings.len = 0;
        node->handlers.len = 0;
        node->surface.some = false;
    }
    EACH (look, page->looks)
        if (!u32_set_has(reads->nodes, look->node))
            look->bindings.len = 0;
    EACH (binding, page->bindings)
        if (!u32_set_has(reads->bound, binding - page->bindings.at))
            *binding = (struct bindings_row){.kind = BINDING_KIND_PROP,
                                              .id = GENERATED_PROP_ID_TEST_ID, .expr = map.unused};
    plan_each_code_mut(page, renumber, &map);
    uint32_t kept = 0;
    for (uint32_t i = 0; i < page->resources.count; ++i) {
        if (map.resources[i] == UINT32_MAX)
            continue;
        struct resources_row row = page->resources.at[i];
        if (row.placeholder.some)
            row.placeholder.value = map.resources[row.placeholder.value];
        page->resources.at[kept++] = row;
    }
    page->resources.count = kept;
    kept = 0;
    uint32_t refreshes = 0;
    for (uint32_t i = 0; i < page->mutations.count; ++i) {
        if (map.mutations[i] == UINT32_MAX)
            continue;
        struct mutations_row row = page->mutations.at[i];
        uint32_t start = refreshes;
        for (uint32_t j = 0; j < row.refreshes.len; ++j) {
            struct mutation_refreshes_row refresh = plan->mutation_refreshes.at[row.refreshes.start + j];
            refresh.resource = map.resources[refresh.resource];
            if (refresh.resource != UINT32_MAX)
                page->mutation_refreshes.at[refreshes++] = refresh;
        }
        row.refreshes = (struct mutation_refreshes_range){start, refreshes - start};
        page->mutations.at[kept++] = row;
    }
    page->mutations.count = kept;
    page->mutation_refreshes.count = refreshes;

#define REMAP_PAGE_ROWS(table, field, ids) do { \
        kept = 0; \
        EACH (row, page->table) { \
            row->field = map.ids[row->field]; \
            if (row->field != UINT32_MAX) \
                page->table.at[kept++] = *row; \
        } \
        page->table.count = kept; \
    } while (0)
    REMAP_PAGE_ROWS(resource_pages, resource, resources);
    REMAP_PAGE_ROWS(visit_inputs, resource, resources);
    REMAP_PAGE_ROWS(send_keys, mutation, mutations);
    REMAP_PAGE_ROWS(mutation_failures, mutation, mutations);
#undef REMAP_PAGE_ROWS
#define KEEP_PAGE_SOURCES(table) do { \
        kept = 0; \
        EACH (row, page->table) { \
            struct slice name = plan_str(plan, plan_source(plan, row->source)->name); \
            if (slice_set_has(reads->sources, name)) \
                page->table.at[kept++] = *row; \
        } \
        page->table.count = kept; \
    } while (0)
    KEEP_PAGE_SOURCES(fetches);
    KEEP_PAGE_SOURCES(lives);
    KEEP_PAGE_SOURCES(timeouts);
    KEEP_PAGE_SOURCES(refusals);
#undef KEEP_PAGE_SOURCES
    return page;
}

static const struct manifest *selected_streams_manifest(const struct web_projection *context) {
    struct manifest copy = *context->manifest;
    copy.json = json_object();
    EACH (member, context->manifest->json.object) {
        if (!slice_is(member->key, "event_streams")) {
            json_set(&copy.json, member->key, member->value);
            continue;
        }
        struct json streams = json_object();
        EACH (row, context->plan->resources) {
            struct slice name = plan_str(context->plan, row->name);
            const struct json *spec = json_get(&member->value, name);
            if (spec)
                json_set(&streams, name, *spec);
        }
        if (streams.object.count)
            json_set(&copy.json, member->key, streams);
    }
    return BOX(copy);
}

bool web_page_data(struct web_projection *context, struct slice *error) {
    const struct plan *plan = context->plan;
    if (!plan->router.some || context->route_history || context->snapshot || web_development(context)
        || web_route_dynamic(context) || (!plan->resources.count && !plan->mutations.count))
        return true;
    struct page_reads reads = {.plan = plan};
    select_view(&reads, context);
    collect_view(&reads);
    struct u32_set targets = {};
    struct slice streams;
    TRY(web_stream_targets(context, &targets, &streams, error));
    stream_reads(&reads, streams);
    follow_reads(&reads);
    context->plan = selected_plan(&reads);
    if (streams.length)
        context->manifest = selected_streams_manifest(context);
    return true;
}
