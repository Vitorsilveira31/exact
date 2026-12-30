// web/src/route_requests.rs and regions/eligibility.rs
#include "guard-opening.h"
#include "regions.h"
#include "routes.h"
#include "route-requests.h"
#include "route-loading.h"
#include "markdown.h"
#include "editor.h"
#include "development.h"
#include "tx-lazy.h"

// The opening stack includes the pages below this one and the root of each tab.
// A guard on any one of them can redirect the first paint.
static bool guarded(const struct web_projection *context) {
    const struct plan *plan = context->plan;
    if (!plan->route_guards.count || context->launch.second.kind != PLAN_VALUE_RECORD)
        return false;
    const struct plan_value *nav = context->launch.second.record.at;
    EACH (guard, plan->route_guards) {
        struct slice name = plan_str(plan, plan->routes.at[guard->route].name);
        EACH (tab, nav[1].list)
            EACH (visit, tab->record.at[1].list)
                if (slice_equal(name, visit->record.at[1].str))
                    return true;
    }
    return false;
}

// An inline script hides the document only when scripts actually run. Its layout
// stays available to autofocus and scroll restoration. A failed boot must reveal
// the published page even if it never reaches its first commit.
void web_guard_head(const struct web_projection *context, struct builder *out) {
    if (!guarded(context))
        return;
    put(out, TEXT("<script>"));
    if (web_sent_answers(context))
        EACH (route, context->plan->routes)
            if (route->render == RENDER_POLICY_REQUEST && web_route_entry(context, plan_str(context->plan, route->name)))
                put(out, TEXT("if(document.currentScript.dataset.exactAt!==location.pathname+location.search)"));
    put(out, TEXT("{const s=document.documentElement.style;s.opacity=0;addEventListener('load',async()=>{"
                  "let start;try{do{start=document.body.exactStart;await start}while(start!==document.body.exactStart)}"
                  "finally{setTimeout(()=>{if(!document.body.exactHeld)s.opacity=''})}})}</script>"));
}

// A guard may name a different route from the one that supplied the document.
// Its first paint runs outside turn(), so it has to wait for its own missing
// views. A failed transfer opens the admitted URL as a document.
void web_initial_paint(const struct web_projection *context, struct builder *resources, struct builder *out) {
    bool asks = guarded(context);
    // A component that keeps a browser reading must see the sampled value at
    // mount. A second unguarded paint could race a view requested by the first.
    struct slice start;
    if ((asks || web_shared_guard_views(context)) && resources->length
        && slice_strip_suffix(built(resources), TEXT("paint(state);"), &start)) {
        put(out, start);
        *resources = (struct builder){};
    }
    if (!asks || !context->page.deferred_views || !web_regions_data(context)) {
        put(out, TEXT("paint(state);"));
        return;
    }
    put(out, TEXT("function openGuard(){try{paint(state)}catch(e){if(e?.view!==$views)throw e;"
                  "const before=state[routerSlot],ticket=++$visit,current=()=>ticket===$visit&&state[routerSlot]===before;"
                  "document.body.exactStart=e.ready.then(()=>{if(current())openGuard()},()=>{"
                  "if(!current())return;const admitted=guardRoutes(state).check(state);"
                  "location.replace(routeAddress(routeLeaf(admitted[routerSlot])))})}}openGuard();"));
}

bool web_guard_parameter(const struct plan *plan, struct plan_code code) {
    bool params = false;
    EACH (op, bytecode_input_instructions(plan, plan_code(plan, code))) {
        if (!op->ok)
            return false;
        uint32_t id = op->value.args.at[0];
        switch (op->value.op) {
        case OPCODE_LOAD_SLOT:
            if (id != plan->router.value)
                return false;
            break;
        case OPCODE_CALL:
            if (id != STDLIB_TOP)
                return false;
            break;
        case OPCODE_FIELD:
            params |= id == 4;
            break;
        case OPCODE_LOAD_DERIVE:
        case OPCODE_RETURN:
            break;
        default:
            return false;
        }
    }
    return params;
}

// A static Markdown page needs its own rendered document for each parameter.
// The other pages keep their handlers and follow guard redirects by address.
bool web_guard_documents(const struct web_projection *context) {
    const struct plan *plan = context->plan;
    if (!plan->route_guards.count || context->client_shell || web_embedded_routes(context))
        return false;
    bool pages = false, reader = false;
    EACH (route, plan->routes)
        pages |= route->render == RENDER_POLICY_BUILD && plan_str(plan, route->pages).length;
    struct slice error = {};
    if (!pages || !web_reader_option(context, &reader, &error) || reader || web_route_moves_without_link(plan))
        return false;
    EACH (handler, plan->handlers)
        if (handler->event == EVENT_KIND_NAVIGATE)
            return false;
    EACH (node, plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_TEXT || !node->arm.some)
            continue;
        struct slice_option markup = sites_literal_text(plan, node, GENERATED_PROP_ID_MARKUP);
        if (!markup.some || !slice_is(markup.value, "markdown"))
            continue;
        EACH (binding, sites_node_bindings(plan, node))
            if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_TEXT) && web_guard_parameter(plan, binding->expr))
                return true;
    }
    return false;
}

// A build-time data lookup in a match supplies the selected article only in
// its own document. Links between the other routes can keep their session.
struct web_markdown_documents {
    struct slice_set names;
    struct slice paths;
};

static bool static_candidate(const struct web_projection *context) {
    const struct plan *plan = context->plan;
    return !plan->resources.count && !plan->mutations.count && !plan->timers.count && !plan->component_uses.count
           && !context->window_mode && !context->split && !plan->query_params.count && !plan->route_windows.count
           && !web_development(context)
           && (!context->browser_location || (plan->route_guards.count && !web_view_reads_address(context)));
}

// A scalar session can serve the entry document without a script if all of
// its controls belong to another named route.
static bool controls_hidden(const struct web_projection *context, struct slice route) {
    const struct plan *plan = context->plan;
    EACH (node, plan->nodes) {
        if (!node->handlers.len && !web_editor_site(plan, node))
            continue;
        bool hidden = false;
        for (struct u32_option arm = node->arm; arm.some;) {
            const struct regions_row *region = plan_region(plan, plan_arm(plan, arm.value)->region);
            struct slice name = web_region_guard(context, region, nullptr);
            if (name.length && (arm.value == region->arms.start) != slice_equal(route, name)) {
                hidden = true;
                break;
            }
            arm = region->arm;
        }
        if (!hidden)
            return false;
    }
    return true;
}

bool web_markdown_static(const struct web_projection *context) {
    const struct web_markdown_documents *docs = context->markdown_documents;
    if (!docs || !static_candidate(context) || guarded(context))
        return false;
    const struct plan *plan = context->plan;
    EACH (entry, plan->routes) {
        struct slice name = plan_str(plan, entry->name);
        if (web_route_entry(context, name))
            return entry->render == RENDER_POLICY_BUILD && controls_hidden(context, name);
    }
    return false;
}

bool web_reload_document(const struct web_projection *context) {
    if (!context->route_history)
        return false;
    if (context->page.cold_outlet.some)
        return true;
    // A guard can replace the current route with a document that has no script.
    if (!context->markdown_documents || !context->page.static_routes)
        return false;
    EACH (guard, context->plan->route_guards)
        if (web_route_entry(context, plan_str(context->plan, context->plan->routes.at[guard->redirect_to].name)))
            return true;
    return false;
}

bool web_markdown_documents(struct web_projection *context, struct slice *error) {
    const struct plan *plan = context->plan;
    if (!context->route_history || !context->launch.first.tables || context->client_shell
        || !core_plan_binds_property(plan, GENERATED_PROP_ID_MARKUP) || web_route_moves_without_link(plan))
        return true;
    EACH (handler, plan->handlers)
        if (handler->event == EVENT_KIND_NAVIGATE)
            return true;
    struct web_markdown_documents docs = {};
    const struct checked_table *table = &context->launch.first.tables->table;
    EACH (node, plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_TEXT || !node->arm.some)
            continue;
        struct slice_option markup = sites_literal_text(plan, node, GENERATED_PROP_ID_MARKUP);
        if (!markup.some || !slice_is(markup.value, "markdown"))
            continue;
        bool bound = false;
        EACH (binding, sites_node_bindings(plan, node)) {
            if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_TEXT))
                continue;
            bound = web_guard_parameter(plan, binding->expr);
            EACH (step, bytecode_input_instructions(plan, plan_code(plan, binding->expr)))
                bound |= step->ok && step->value.op == OPCODE_LOAD_BOUND;
        }
        if (!bound)
            continue;
        for (struct u32_option arm = node->arm; arm.some;) {
            const struct regions_row *region = plan_region(plan, plan_arm(plan, arm.value)->region);
            if (arm.value == region->arms.start) {
                struct slice name = web_region_guard(context, region, nullptr);
                struct size_option route = checked_table_index_named(table, name);
                if (route.some && table->table.routes.at[route.value].allowed_values.some)
                    slice_set_add(&docs.names, name);
            }
            arm = region->arm;
        }
    }
    if (!docs.names.count)
        return true;
    if (!plan->route_guards.count && static_candidate(context))
        EACH (route, plan->routes) {
            struct slice name = plan_str(plan, route->name);
            if (!route->notfound && route->render == RENDER_POLICY_BUILD
                && !slice_contains(plan_str(plan, route->pattern), TEXT("/:")) && controls_hidden(context, name))
                slice_set_add(&docs.names, name);
        }
    struct slice_list paths = {};
    EACH (route, table->table.routes) {
        if (!slice_set_has(docs.names, route->name))
            continue;
        if (!route->allowed_values.some) {
            PUSH(&paths, route->pattern);
            continue;
        }
        struct slice_slice_pair_list pages = {};
        TRY(web_static_pages(route, &pages, error));
        EACH (page, pages)
            PUSH(&paths, page->first);
    }
    docs.paths = slice_replace(json_print(json_texts(paths)), TEXT("<"), TEXT("\\u003c"));
    context->markdown_documents = BOX(docs);
    return true;
}

bool web_markdown_fixed(const struct web_projection *context, const struct regions_row *region) {
    const struct plan *plan = context->plan;
    if (!context->markdown_documents)
        return false;
    struct slice_set names = context->markdown_documents->names;
    if (region->kind == REGION_KIND_WHEN)
        return slice_set_has(names, web_region_guard(context, region, nullptr));
    if (region->kind != REGION_KIND_MATCH)
        return false;
    EACH (step, bytecode_input_instructions(plan, plan_code(plan, region->subject))) {
        if (!step->ok)
            return false;
        enum opcode op = step->value.op;
        if ((op == OPCODE_LOAD_SLOT && step->value.args.at[0] != plan->router.value)
            || op == OPCODE_LOAD_RESOURCE || op == OPCODE_LOAD_BOUND || op == OPCODE_LOAD_ITEM
            || op == OPCODE_LOAD_INDEX)
            return false;
    }
    for (struct u32_option arm = region->arm; arm.some;) {
        const struct regions_row *parent = plan_region(plan, plan_arm(plan, arm.value)->region);
        if (arm.value == parent->arms.start && slice_set_has(names, web_region_guard(context, parent, nullptr)))
            return true;
        arm = parent->arm;
    }
    return false;
}

void web_markdown_links(const struct web_projection *context, struct builder *out) {
    if (!context->markdown_documents)
        return;
    EACH (route, context->markdown_documents->names)
        if (web_route_entry(context, *route)) {
            put(out, TEXT("true||"));
            return;
        }
    put(out, context->markdown_documents->paths);
    put(out, TEXT(".includes(path)||"));
}
