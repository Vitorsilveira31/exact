// web/src/view-walk.rs and engine/core-regions/src/template.rs
#include "route-loading.h"
#include "page-data.h"
#include "route-views.h"
#include "regions.h"
#include "emit-expr.h"
#include "projection.h"
#include "provenance.h"
#include "route-requests.h"
#include "select.h"
#include "route-modal.h"
#include "route-split-runtime.h"
#include "route-split.h"
#include "styles-ground.h"
#include "actions.h"
#include "action-body.h"
#include "shapes.h"
#include "keyframes.h"
#include "height-drag.h"
#include "viewport-pointer.h"
#include "value-types.h"
#include "list-window.h"
#include "field-input.h"
#include "world.h"
#include "../core-regions/core-regions.h"

static struct u32_option node_arm(void *raw, uint32_t site) {
    const struct plan *plan = raw;
    return site == plan->nodes.count ? (struct u32_option){} : plan->nodes.at[site].arm;
}

static uint32_t order_of(void *raw, struct schedule_site site) {
    const struct plan *plan = raw;
    switch (site.kind) {
    case SCHEDULE_SITE_BRANCH:
        return plan->regions.at[site.branch].order;
    case SCHEDULE_SITE_USE:
        return plan->component_uses.at[site.use].order;
    case SCHEDULE_SITE_SLOT:
        return plan->component_slots.at[site.slot].order;
    case SCHEDULE_SITE_NODE:
        return plan->nodes.at[site.node].order;
    }
    UNREACHABLE("unknown schedule site");
}

// The document body is a virtual parent so that the same scheduler orders roots and descendants.
static struct core_schedule_place place(uint32_t body, struct u32_option parent, struct u32_option arm,
                                        uint32_t order) {
    if (!parent.some && !arm.some)
        parent = (struct u32_option){true, body};
    return (struct core_schedule_place){arm, parent, order};
}

static bool build_tree(const struct plan *plan, struct topology *out, struct slice *error) {
    uint32_t body = plan->nodes.count;
    struct core_schedule_place_list nodes = {}, branches = {}, uses = {}, slots = {};
    EACH (node, plan->nodes)
        PUSH(&nodes, place(body, node->parent, node->arm, node->order));
    PUSH(&nodes, (struct core_schedule_place){});
    EACH (region, plan->regions)
        PUSH(&branches, place(body, region->parent, region->arm, region->order));
    EACH (use, plan->component_uses)
        PUSH(&uses, place(body, use->parent, use->arm, use->order));
    EACH (slot, plan->component_slots)
        PUSH(&slots, place(body, slot->parent, slot->arm, slot->order));
    struct schedule_interval_u32 span = {.parent = body, .last = UINT32_MAX};
    return topology_from_places(span, plan->arms.count, nodes, node_arm, (void *)plan, branches, uses, slots,
                                plan_component_regions(plan), order_of, (void *)plan, out, error);
}

static bool children(struct web_projection *context, struct schedule_group group, bool run, size_t depth,
                     struct slice *error);

static bool arm(struct web_projection *context, uint32_t id, const struct web_scope *scope, bool run,
                size_t depth, struct slice *error) {
    const struct web_scope *saved = context->scope;
    struct web_scope mounted;
    if (scope && scope->region.some && plan_arm(context->plan, id)->region == scope->region.value) {
        mounted = *scope;
        mounted.mounted_arm = id;
        TRY(web_mount(context, &mounted, error));
        scope = &mounted;
    }
    context->scope = scope;
    struct schedule_group group = {.kind = SCHEDULE_GROUP_ARM, .arm = id};
    bool branch = scope == &mounted;
    struct web_login_user user = {};
    if (branch)
        user = TAKE(&context->page.login_user);
    bool ok = children(context, group, run, depth, error);
    if (branch)
        context->page.login_user = user;
    context->scope = saved;
    return ok;
}

static bool component(struct web_projection *context, uint32_t id, bool run, size_t depth,
                      struct slice *error) {
    const struct plan *plan = context->plan;
    const struct component_uses_row *use = plan_component_use(plan, id);
    const struct component_defs_row *def = plan_component_def(plan, use->def);
    if (context->report && !context->page.hidden && !context->page.covered)
        u32_set_add(&context->report->uses, id);
    struct web_scope instance = {.caller = context->scope, .use_id = id};
    for (uint32_t i = 0; i < use->args.len; i++) {
        struct plan_code expr = plan->args.at[use->args.start + i].expr;
        struct plan_value value;
        TRY(web_evaluate(context, expr, &value, error));
        PUSH(&instance.params, value);
    }
    TRY(web_mount(context, &instance, error));
    return arm(context, def->arm, &instance, run, depth, error);
}

static bool fill(struct web_projection *context, uint32_t id, bool run, size_t depth, struct slice *error) {
    const struct plan *plan = context->plan;
    uint32_t def = plan->component_slots.at[id].def;
    for (const struct web_scope *scope = context->scope; scope; scope = scope->caller) {
        if (scope->region.some || plan_component_use(plan, scope->use_id)->def != def)
            continue;
        const struct component_use_frames_row *frame = plan_use_frame(plan, scope->use_id);
        // A slot inherits its layout from the callee and its bindings from the caller.
        return !frame || !frame->slot_arm.some
               || arm(context, frame->slot_arm.value, scope->caller, run, depth, error);
    }
    return true;
}

static bool reader_rows(const struct web_projection *context, const struct regions_row *region) {
    if (!context->actions || context->actions->template)
        return false;
    struct schedule_group arm = {.kind = SCHEDULE_GROUP_ARM, .arm = region->arms.start};
    struct packed_site_list sites = topology_children(context->tree, arm);
    if (sites.count != 1)
        return false;
    struct schedule_site site = packed_site_unpack(sites.at[0]);
    if (site.kind != SCHEDULE_SITE_NODE)
        return false;
    const struct nodes_row *node = &context->plan->nodes.at[site.node];
    if (node->node_type != GENERATED_NODE_TYPE_TEXT || node->handlers.len)
        return false;
    struct slice_option markup = sites_literal_text(context->plan, node, GENERATED_PROP_ID_MARKUP);
    return markup.some && slice_is(markup.value, "markdown");
}

// Keep the reader's checked HTML and occurrence keys in one table. A hidden
// template can mount from the table without retaining the resource answer.
static void reader_table(struct web_projection *context, uint32_t region, struct slice rows) {
    struct web_actions *live = context->actions;
    struct builder *out = &live->nodes;
    put_format(out, "{{const rowMarkdown{}=[{}];", region, rows);
    put_format(out, "const r={};", slice_is(live->root, "document") ? TEXT("document.body") : live->root);
    put(out, TEXT("function patch(root,rows){const nodes=new Map;"
                  "for(const n of root.querySelectorAll('[data-k^=m]'))nodes.set(n.dataset.k,n);"
                  "for(const [n,child] of rows.flatMap(([id,children])=>"
                  "children.map(c=>[nodes.get(c.key+':'+id),c]))){"
                  "if(!n)continue;if(child.html!==undefined&&n.innerHTML!==child.html)n.innerHTML=child.html;"
                  "n.removeAttribute('data-k')}}"));
    put_format(out, "patch(r,rowMarkdown{});}}", region);
}

static bool list_rows(struct web_projection *context, const struct regions_row *region,
                      struct web_scope *scope, struct plan_value_list items, bool run, size_t depth,
                      struct slice *error) {
    struct web_window window = web_window_region(context->plan, region);
    struct builder *html = &context->page.markup;
    uint32_t visible = web_window_begin(html, window, items.count);
    struct slice_u32_map occurrences = {};
    struct slice_list markers = {};
    bool reader = visible && !run && !window.active && reader_rows(context, region);
    bool mark = reader || window.active || (context->plan->handlers.count && web_field_rows(context));
    // As in core_regions_region_visit, validate every key before projecting the first row.
    for (uint32_t i = 0; i < items.count; i++) {
        scope->item = items.at[i];
        scope->index = i;
        context->scope = scope;
        struct plan_value key;
        bool ok = web_evaluate(context, region->key, &key, error);
        context->scope = scope->caller;
        if (!ok)
            return false;
        if (!core_regions_key_identity(&key).some) {
            *error = format("Use a text, Boolean or finite numeric key at row {}", i);
            return false;
        }
        if (mark && i < visible) {
            struct builder text = {};
            if (key.kind == PLAN_VALUE_STR)
                value_quote_json(key.str, &text);
            else if (key.kind == PLAN_VALUE_NUMBER && key.number == 0)
                put_byte(&text, '0');
            else
                TRY(web_emit_value(key, &text, error));
            struct slice raw = built(&text);
            const uint32_t *last = slice_u32_map_get(occurrences, raw);
            uint32_t ordinal = last ? *last : 0;
            slice_u32_map_put(&occurrences, raw, ordinal + 1);
            PUSH(&markers, format("{}:{}", raw, ordinal));
        }
    }
    struct web_reader_table table = {};
    if (reader)
        scope->reader_table = &table;
    for (uint32_t i = 0; i < visible; i++) {
        table.capture = false;
        scope->item = items.at[i];
        scope->index = i;
        if (mark)
            scope->row_key = markers.at[i];
        if (window.active)
            web_window_slot(html, window, i, items.count, markers.at[i]);
        TRY(arm(context, region->arms.start, scope, run, depth, error));
        if (window.active)
            put(html, TEXT("</div>"));
    }
    scope->reader_table = nullptr;
    if (table.rows.length)
        reader_table(context, scope->region.value, built(&table.rows));
    if (window.active && visible)
        put(html, TEXT("</div>"));
    return true;
}

struct branch_view {
    struct web_projection *context;
    struct web_scope *scope;
    bool run;
    size_t depth;
    struct plan_value_list items;
};

static bool emit_frame(void *data, uint32_t id, struct slice *error) {
    const struct branch_view *view = data;
    return arm(view->context, id, view->scope, view->run, view->depth, error);
}

static bool emit_rows(void *data, struct slice *error) {
    const struct branch_view *view = data;
    const struct regions_row *region = plan_region(view->context->plan, view->scope->region.value);
    return list_rows(view->context, region, view->scope, view->items, view->run, view->depth, error);
}

static bool changes(struct web_projection *context, const struct regions_row *region,
                    const struct web_scope *scope) {
    if (!context->actions)
        return false;
    if (web_action_depends(context, region->subject, false))
        return true;
    if (region->kind != REGION_KIND_EACH)
        return false;
    // A key reads the new item at depth zero. In a visit, the enclosing
    // stack can change while the keyed rows of a baked document stay fixed.
    context->scope = scope;
    bool changing = web_action_depends(context, region->key, false);
    context->scope = scope->caller;
    return changing || web_window_region(context->plan, region).active;
}

static bool branch(struct web_projection *context, uint32_t id, bool run, size_t depth, struct slice *error) {
    const struct regions_row *region = &context->plan->regions.at[id];
    struct plan_value subject;
    TRY(web_evaluate(context, region->subject, &subject, error));
    struct web_scope scope = {
        .caller = context->scope, .region = {true, id}, .item = {.kind = PLAN_VALUE_UNIT}};
    struct branch_view view = {context, &scope, run, depth, {}};
    if (web_pointer_region(context, id)) {
        for (uint32_t i = 0; i < region->arms.len; i++)
            TRY(emit_frame(&view, region->arms.start + i, error));
        return true;
    }
    if (region->kind == REGION_KIND_WHEN && subject.kind == PLAN_VALUE_BOOL)
        return web_live_when(context, &scope, subject.bool_, emit_frame, &view, error);
    if (region->kind == REGION_KIND_MATCH && subject.kind == PLAN_VALUE_OPTION) {
        if (subject.option)
            scope.item = *subject.option;
        else if (changes(context, region, &scope))
            TRY(web_sample_item(context, region, &scope.item, error));
        return web_live_when(context, &scope, subject.option != nullptr, emit_frame, &view, error);
    }
    if (region->kind == REGION_KIND_EACH && subject.kind == PLAN_VALUE_LIST && region->arms.len == 1) {
        const struct web_scope *visit = web_outlet_visit(context, &scope);
        if (visit)
            subject.list = LIST_OF(struct plan_value_list, visit->item);
        view.items = subject.list;
        if (!changes(context, region, &scope)) {
            if (!context->actions && web_inactive_tab(context, &scope))
                return true;
            return emit_rows(&view, error);
        }
        if (subject.list.count)
            scope.item = subject.list.at[0];
        else
            TRY(web_sample_item(context, region, &scope.item, error));
        return web_live_rows(context, &scope, subject.list.count, emit_frame, &view, emit_rows, error);
    }
    *error = format("Invalid static subject for region {}", id);
    return false;
}

static bool children(struct web_projection *context, struct schedule_group group, bool run, size_t depth,
                     struct slice *error) {
    if (depth > MAX_SITE_DEPTH) {
        *error = TEXT("Static page exceeds the plan nesting limit");
        return false;
    }
    EACH (entry, topology_children(context->tree, group)) {
        struct schedule_site site = packed_site_unpack(*entry);
        switch (site.kind) {
        case SCHEDULE_SITE_BRANCH:
            TRY(branch(context, site.branch, run, depth + 1, error));
            break;
        case SCHEDULE_SITE_USE:
            TRY(component(context, site.use, run, depth + 1, error));
            break;
        case SCHEDULE_SITE_SLOT:
            TRY(fill(context, site.slot, run, depth + 1, error));
            break;
        case SCHEDULE_SITE_NODE: {
            struct slice tag;
            struct web_selection saved = context->selection;
            bool covered = context->page.covered;
            uint32_t before = context->page.markup.length;
            struct web_actions *live = context->actions;
            uint32_t node = live ? live->node_count : 0;
            TRY(web_open_node(context, site.node, run, &tag, error));
            if (context->report && context->page.markup.length != before)
                web_route_report_node(context, site.node);
            if (context->provenance && !context->page.hidden)
                TRY(web_provenance_node(context, site.node, context->page.markup.length != before, error));
            if (!tag.length) {
                if (context->report && !context->page.hidden && !context->page.covered
                    && context->page.markup.length != before)
                    PUSH(&context->report->visible, site.node);
                context->selection = saved;
                context->page.covered = covered;
                break;
            }
            bool text = context->plan->nodes.at[site.node].node_type == GENERATED_NODE_TYPE_TEXT;
            struct schedule_group nested = {.kind = SCHEDULE_GROUP_NODE, .node = site.node};
            uint32_t start = context->page.markup.length;
            // Each cloned pane must first replace the template's values with its
            // own. Later updates keep a covered visit at its last visible paint.
            bool visit = live && live->node_count > node && !context->split && context->plan->router.some
                         && web_split_pane(context->plan, site.node);
            if (visit)
                put_format(&live->updates, "if(!n{}._visitPainted||n{}.dataset.routePane!==''){{", node, node);
            context->depth++;
            TRY(children(context, nested, text, depth + 1, error));
            context->depth--;
            if (visit)
                put_format(&live->updates, "n{}._visitPainted=true}}", node);
            web_split_host_end(context, site.node);
            if (context->report && !context->page.hidden && !context->page.covered)
                PUSH(&context->report->visible, site.node);
            if (slice_is(tag, "select"))
                web_select_close(context, site.node, start);
            context->selection = saved;
            context->page.covered = covered;
            put_format(&context->page.markup, "</{}>", tag);
            if (!context->depth && context->page.ground_script.length)
                put(&context->page.markup, TAKE(&context->page.ground_script));
            web_grouped_end(context, site.node);
            break;
        }
        }
    }
    return true;
}

static bool project_page(struct web_projection *context, struct web_requests *requests, struct slice *error);

bool web_project(struct web_projection *context, struct web_requests *requests, struct slice *error) {
    const struct plan *plan = context->plan;
    if (plan->activity_slots.count) {
        *error = TEXT("Use the full web publisher for activity slots");
        return false;
    }
    if (!context->tree) {
        TRY(web_worlds_prepare(context, error));
        context->tree = allocate(sizeof(*context->tree));
        TRY(build_tree(plan, context->tree, error));
        web_shapes_prepare(context);
    }
    const struct manifest *manifest = context->manifest;
    TRY(web_page_data(context, error));
    bool ok = project_page(context, requests, error);
    context->plan = plan;
    context->manifest = manifest;
    return ok;
}

static bool project_page(struct web_projection *context, struct web_requests *requests, struct slice *error) {
    web_pointer_prepare(context);
    TRY(web_request_document(context, requests, error));
    TRY(web_actions_begin(context, error));
    TRY(web_height_prepare(context, error));
    TRY(children(context, context->tree->root, false, 0, error));
    // Both capture beforetoggle. Pick the popover's fallback anchor before an exit remembers it.
    TRY(web_anchor_runtime(context, error));
    TRY(web_keyframes(context, error));
    web_ground_routes(context);
    web_route_modal_style(context);
    TRY(web_split_finish(context, error));
    web_split_style(context);
    return web_actions_finish(context, error);
}
