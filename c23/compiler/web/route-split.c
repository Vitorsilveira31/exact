// web/src/route_split.rs
#include "route-split.h"
#include "action-body.h"
#include "emit-expr.h"
#include "resources.h"
#include "styles-ground.h"

struct web_cold_pane {
    uint32_t offset, site;
    struct slice visit;
    bool top, inert, modal, host;
    struct u32_option parent;
};
LIST(web_cold_pane_list, struct web_cold_pane);

struct web_pane_field {
    struct web_field *field;
    struct web_field candidate;
};
LIST(web_pane_fields, struct web_pane_field);

struct web_cold_panes {
    struct web_cold_pane_list rows;
    struct slice_set collapsed;
    struct web_pane_fields fallback;
    struct u32_option host;
    bool hosts, selected;
};

static bool property(const struct plan *plan, uint32_t site, enum generated_prop_id id, struct plan_code *expr) {
    const struct nodes_row *node = &plan->nodes.at[site];
    for (uint32_t i = 0; i < node->bindings.len; i++) {
        struct bindings_row binding = plan_binding(plan, node->bindings.start + i);
        if (bindings_row_is_prop(binding, id)) {
            if (expr)
                *expr = binding.expr;
            return true;
        }
    }
    return false;
}

bool web_split_pane(const struct plan *plan, uint32_t site) {
    return property(plan, site, GENERATED_PROP_ID_NAVIGATION_KEY, nullptr)
           && !property(plan, site, GENERATED_PROP_ID_NAVIGATION_BACK, nullptr);
}

static double width(struct slice text) {
    double n;
    return slice_f64(slice_trim(text), &n) && isfinite(n) && n > 0 ? n : 0;
}

static bool pane_request(const struct plan *plan, uint32_t site, struct slice_option *literal) {
    struct plan_code expr;
    if (!property(plan, site, GENERATED_PROP_ID_NAVIGATION_SPLIT, &expr) || !web_split_pane(plan, site))
        return false;
    *literal = native_tables_literal_string(plan, expr);
    return true;
}

double web_split_width(const struct plan *plan, uint32_t site) {
    struct slice_option value;
    return !plan->route_splits.count && pane_request(plan, site, &value) && value.some ? width(value.value) : 0;
}

static bool bound_width(const struct plan *plan, uint32_t site) {
    struct slice_option value;
    return !plan->route_splits.count && pane_request(plan, site, &value) && !value.some;
}

bool web_split_bound(const struct plan *plan) {
    if (!plan->route_splits.count)
        for (uint32_t i = 0; i < plan->nodes.count; i++)
            if (bound_width(plan, i))
                return true;
    return false;
}

bool web_split_asks(const struct plan *plan, uint32_t site) {
    struct slice_option value;
    return plan->route_splits.count && pane_request(plan, site, &value)
           && (!value.some || slice_is(value.value, "collapsed") || width(value.value) > 0);
}

bool web_split_selected(const struct plan *plan) {
    if (!plan->router.some)
        return false;
    if (plan->route_splits.count)
        return true;
    for (uint32_t i = 0; i < plan->nodes.count; i++) {
        struct slice_option value;
        if (pane_request(plan, i, &value) && (!value.some || width(value.value) > 0))
            return true;
    }
    return false;
}

void web_split_prepare(struct web_projection *context) {
    const struct plan *plan = context->plan;
    context->split = web_split_selected(plan);
    if (context->split && !plan->route_splits.count)
        for (uint32_t i = 0; i < plan->nodes.count; i++)
            if (web_split_width(plan, i))
                u32_set_add(&context->unseen_widths, i);
}

bool web_split_check(const struct web_projection *context, struct slice *error) {
    if (!context->unseen_widths.count)
        return true;
    *error = TEXT("[web.static-required] navigationSplit belongs on the stack's root visit pane "
                  "and must appear in a cold document");
    return false;
}

uint32_t web_split_threshold(const struct route_splits_row *split) {
    return split->min_width ? split->min_width : 600;
}

bool web_split_property(struct web_projection *context, uint32_t site, enum generated_prop_id id,
                        struct slice value, struct builder *out) {
    if (id == GENERATED_PROP_ID_NAVIGATION_HISTORY)
        return slice_is(value, "back forward");
    if (slice_is(value, "none"))
        return true;
    const struct plan *plan = context->plan;
    if (!context->split)
        return false;
    struct slice_option literal = sites_literal_text(plan, &plan->nodes.at[site], id);
    if (literal.some && slice_is(literal.value, "placeholder")) {
        web_attribute(out, TEXT("data-route-split-empty"), TEXT(""));
        return true;
    }
    return web_split_width(plan, site) > 0 || bound_width(plan, site) || web_split_asks(plan, site);
}

// A component used directly in the visit loop shares its caller's visit.
// A wrapper between the component and the loop owns that pane instead.
const struct web_scope *web_split_row(const struct web_projection *context, uint32_t site) {
    const struct plan *plan = context->plan;
    if (!plan->route_splits.count || plan->nodes.at[site].parent.some)
        return nullptr;
    bool pane = web_split_pane(plan, site);
    for (const struct web_scope *scope = context->scope; scope; scope = scope->caller) {
        if (!scope->region.some) {
            if (plan_component_use(plan, scope->use_id)->parent.some)
                return nullptr;
            pane = true;
            continue;
        }
        const struct regions_row *region = plan_region(plan, scope->region.value);
        if (region->kind == REGION_KIND_EACH)
            return pane && web_stack_region(plan, scope) ? scope : nullptr;
        if (region->parent.some)
            return nullptr;
    }
    return nullptr;
}

static bool compact_snapshot(const struct web_projection *context, uint32_t index) {
    const struct plan *plan = context->plan;
    EACH (resource, plan->resources) {
        const struct types_row *shape = plan_type(plan, resource->ty);
        if (!shape->fields.len || !slice_equal(plan_str(plan, shape->name), PLAN_SPLIT_READ))
            continue;
        uint32_t split;
        const struct fields_row *field = plan_field(plan, shape->fields.start);
        if (!slice_u32(plan_str(plan, field->name), &split) || index != split)
            continue;
        uint32_t id = (uint32_t)(resource - plan->resources.at);
        struct plan_value initial;
        const struct plan_value *answer = u32_plan_value_map_get(context->answers, id);
        if (!answer && web_resource_initial(plan, id, &initial))
            answer = &initial;
        if (answer && answer->kind == PLAN_VALUE_RECORD && answer->record.count
            && answer->record.at[0].kind == PLAN_VALUE_BOOL && answer->record.at[0].bool_)
            return true;
    }
    return false;
}

static const struct route_splits_row *spec(const struct web_projection *context, uint32_t route) {
    const struct plan *plan = context->plan;
    for (uint32_t i = 0; i < plan->route_splits.count; i++)
        if (plan->route_splits.at[i].route == route && !compact_snapshot(context, i))
            return &plan->route_splits.at[i];
    return nullptr;
}

static bool descendant(const struct plan *plan, uint32_t route, uint32_t ancestor) {
    for (struct u32_option parent = plan->routes.at[route].parent; parent.some;
         parent = plan->routes.at[parent.value].parent)
        if (parent.value == ancestor)
            return true;
    return false;
}

// Only the first visible route in each column may open a column to its right.
// A second visit in the same column covers the earlier one, even at the same URL.
static bool columns(struct web_projection *context, struct plan_value_list stack, struct slice visit,
                    bool top, struct builder *out) {
    const struct plan *plan = context->plan;
    uint32_t column = 0, selected = UINT32_MAX, owner = UINT32_MAX, previous = UINT32_MAX;
    const struct route_splits_row *above = nullptr, *list = nullptr;
    EACH (entry, stack) {
        struct slice name = entry->record.at[1].str;
        struct size_option index = checked_table_index_named(&context->launch.first.tables->table, name);
        struct slice key = format("{}", core_route_visit_id(entry).value);
        const struct route_splits_row *current = nullptr;
        if (index.some) {
            uint32_t route = (uint32_t)index.value;
            if (column < 2 && above && previous == owner && descendant(plan, route, previous)) {
                column++;
                owner = UINT32_MAX;
            }
            if (!slice_set_has(context->page.panes->collapsed, key)) {
                if (owner == UINT32_MAX)
                    owner = route;
                current = spec(context, route);
            }
            previous = route;
            above = current;
        }
        if (slice_equal(key, visit)) {
            selected = column;
            list = current;
        } else if (selected == column)
            list = nullptr;
    }
    if (selected == UINT32_MAX)
        return false;
    if (list) {
        web_attribute(out, TEXT("data-route-list"), format("{}", list->width));
        web_attribute(out, TEXT("data-route-min"), format("{}", web_split_threshold(list)));
    }
    web_attribute(out, TEXT("data-route-col"), format("{}", selected));
    if (list && !top && !selected && column >= 2)
        web_attribute(out, TEXT("data-route-split-fold-hide"), TEXT(""));
    return list != nullptr;
}

// web/src/resource_heading.rs. Placeholders do not select a panel. A box
// containing ordinary content as well as visits is not itself a panel.
static bool only_visits(const struct web_projection *context, struct schedule_group group,
                        const struct web_scope *scope, uint32_t depth, bool *found) {
    if (depth > MAX_SITE_DEPTH)
        return false;
    const struct plan *plan = context->plan;
    EACH (child, topology_children(context->tree, group)) {
        struct schedule_site site = packed_site_unpack(*child);
        if (site.kind == SCHEDULE_SITE_NODE) {
            const struct nodes_row *node = &plan->nodes.at[site.node];
            if (slice_is(sites_literal_text(plan, node, GENERATED_PROP_ID_NAVIGATION_SPLIT).value, "placeholder"))
                continue;
            if (!property(plan, site.node, GENERATED_PROP_ID_NAVIGATION_KEY, nullptr))
                return false;
            *found = true;
        } else if (site.kind == SCHEDULE_SITE_BRANCH) {
            const struct regions_row *branch = plan_region(plan, site.branch);
            struct web_scope frame = {.caller = scope, .region = {true, site.branch}};
            for (uint32_t i = 0; i < branch->arms.len; i++) {
                struct schedule_group arm = {.kind = SCHEDULE_GROUP_ARM, .arm = branch->arms.start + i};
                if (!only_visits(context, arm, &frame, depth + 1, found))
                    return false;
            }
        } else if (site.kind == SCHEDULE_SITE_USE && plan->route_splits.count) {
            const struct web_scope *row = scope;
            while (row && row->region.some && plan_region(plan, row->region.value)->kind != REGION_KIND_EACH)
                row = row->caller;
            if (plan_component_use(plan, site.use)->parent.some || !row || !web_stack_region(plan, row))
                return false;
            *found = true;
        }
    }
    return true;
}

void web_split_host(struct web_projection *context, uint32_t site, bool inert) {
    const struct plan *plan = context->plan;
    const struct nodes_row *node = &plan->nodes.at[site];
    if (node->handlers.len || property(plan, site, GENERATED_PROP_ID_NAVIGATION_KEY, nullptr))
        return;
    for (uint32_t i = 0; i < node->bindings.len; i++) {
        struct bindings_row binding = plan_binding(plan, node->bindings.start + i);
        if (bindings_row_is_prop(binding, GENERATED_PROP_ID_INERT) && !binding.written)
            return;
    }
    bool found = false;
    struct schedule_group group = {.kind = SCHEDULE_GROUP_NODE, .node = site};
    if (!only_visits(context, group, context->scope, 0, &found) || !found)
        return;
    if (!context->page.panes)
        context->page.panes = NEW(struct web_cold_panes);
    struct web_cold_panes *panes = context->page.panes;
    panes->hosts = true;
    web_track_page(context, site);
    if (context->actions)
        put(&context->page.markup, context->split ? TEXT(" data-route-split-host") : TEXT(" data-route-tab"));
    if (context->page.hidden)
        return;
    uint32_t index = panes->rows.count;
    PUSH(&panes->rows, {.offset = context->page.markup.length, .site = site, .inert = inert,
                        .host = true, .parent = panes->host});
    panes->host = (struct u32_option){true, index};
}

void web_route_host_visit(struct web_projection *context, bool top) {
    struct web_cold_panes *panes = context->page.panes;
    if (!panes || context->page.hidden || !top)
        return;
    panes->selected = true;
    if (panes->host.some)
        panes->rows.at[panes->host.value].top = true;
}

void web_split_host_end(struct web_projection *context, uint32_t site) {
    struct web_cold_panes *panes = context->page.panes;
    if (!panes || !panes->host.some || context->page.hidden)
        return;
    const struct web_cold_pane *host = &panes->rows.at[panes->host.value];
    if (host->site == site)
        panes->host = host->parent;
}

void web_split_refresh_hosts(const struct web_projection *context, struct builder *out) {
    if (!context->page.panes || !context->page.panes->hosts)
        return;
    if (context->split)
        put(out, TEXT("for(const host of document.querySelectorAll('[data-route-split-host]')){"
                      "const top=!!host.querySelector(':scope>[data-route-top=true]');"
                      "host.dataset.routeTop=top;host.inert=!top||!!host._exactInert}"));
    else if (context->page.visit_rows)
        // A deferred stack can have no visits yet. Its empty panel must not intercept the active tab.
        put(out, TEXT("for(const host of document.querySelectorAll('[data-route-tab]')){"
                      "const top=!!host.querySelector(':scope>[data-route-pane=\"0\"]'),"
                      "inert=!top||!!host._exactInert;"
                      "host.dataset.routePane=top?'0':'';"
                      "if(host.inert!==inert){host.inert=inert;routeSettleInput(host)}}"));
}

// The head walk hides a covered sibling only after finding the selected
// visit. A not-found branch may render ordinary content without a visit.
void web_split_head(struct web_projection *context, struct web_field *field, struct web_field candidate) {
    struct web_cold_panes *panes = context->page.panes;
    if (panes && !panes->selected)
        PUSH(&panes->fallback, {field, candidate});
}

// A sibling that comes later can cover an earlier list with a modal or
// collapse its own column. Wait until every pane has supplied its request.
void web_split_attributes(struct web_projection *context, uint32_t site, struct slice visit, bool top,
                          bool inert, struct slice request, bool modal, struct builder *out) {
    web_track_page(context, site);
    if (context->page.hidden)
        return;
    if (!context->page.panes)
        context->page.panes = NEW(struct web_cold_panes);
    struct web_cold_panes *panes = context->page.panes;
    if (slice_is(request, "collapsed"))
        slice_set_add(&panes->collapsed, visit);
    web_route_host_visit(context, top);
    PUSH(&panes->rows, {.offset = out->length, .site = site, .visit = visit, .top = top,
                        .inert = inert, .modal = modal});
}

static bool modal_above_root(struct web_cold_pane_list panes, struct plan_value_list stack) {
    EACH (pane, panes) {
        if (!pane->modal)
            continue;
        for (uint32_t i = 1; i < stack.count; i++)
            if (slice_equal(pane->visit, format("{}", core_route_visit_id(&stack.at[i]).value)))
                return true;
    }
    return false;
}

static bool root_visit(const struct plan_value *nav, struct slice visit) {
    if (nav->kind != PLAN_VALUE_RECORD || nav->record.count < 2)
        return false;
    EACH (tab, nav->record.at[1].list) {
        struct plan_value_list stack = tab->record.at[1].list;
        if (stack.count && slice_equal(visit, format("{}", core_route_visit_id(stack.at).value)))
            return true;
    }
    return false;
}

bool web_split_finish(struct web_projection *context, struct slice *error) {
    if (!context->page.panes || (!context->split && !context->page.visit_rows))
        return true;
    const struct plan *plan = context->plan;
    struct web_cold_pane_list panes = context->page.panes->rows;
    if (!context->page.panes->selected) {
        EACH (fallback, context->page.panes->fallback)
            if (fallback->field->depth <= fallback->candidate.depth)
                *fallback->field = fallback->candidate;
    }
    struct plan_value_list_option stack = core_route_routes_current_stack(&context->launch.second);
    bool modal = stack.some && modal_above_root(panes, stack.value);
    struct slice markup = built(&context->page.markup);
    struct builder out = {};
    uint32_t at = 0;
    EACH (pane, panes) {
        put(&out, slice_range(markup, at, pane->offset));
        at = pane->offset;
        if (pane->host) {
            if (context->split)
                web_attribute(&out, TEXT("data-route-top"), pane->top ? TEXT("true") : TEXT("false"));
            else
                put(&out, pane->top ? TEXT(" data-route-pane=\"0\"") : TEXT(" data-route-pane"));
            if (!pane->top && !pane->inert)
                put(&out, TEXT(" inert"));
            continue;
        }
        if (plan->route_splits.count)
            web_attribute(&out, TEXT("data-exact-visit"), pane->visit);
        web_attribute(&out, TEXT("data-route-top"), pane->top ? TEXT("true") : TEXT("false"));
        bool shown = false;
        if (plan->route_splits.count && stack.some)
            shown = columns(context, stack.value, pane->visit, pane->top, &out);
        double fixed = web_split_width(plan, pane->site);
        if (fixed) {
            if (!root_visit(&context->launch.second, pane->visit)) {
                *error = TEXT("[web.static-required] navigationSplit belongs on the stack's root visit pane");
                return false;
            }
            u32_set_remove(&context->unseen_widths, pane->site);
            if (stack.some && stack.value.count
                && slice_equal(pane->visit, format("{}", core_route_visit_id(stack.value.at).value))) {
                web_attribute(&out, TEXT("data-route-list"), format("{}", fixed));
                shown = true;
            }
        }
        if (!pane->top && (!shown || modal) && !pane->inert)
            put(&out, TEXT(" inert"));
    }
    put(&out, slice_from(markup, at));
    context->page.markup = out;
    return true;
}

bool web_split_binding(struct web_projection *context, uint32_t site, uint32_t value,
                       struct builder *values, struct builder *updates, struct slice guard, struct slice *error) {
    const struct plan *plan = context->plan;
    bool asks = web_split_asks(plan, site), bound = bound_width(plan, site);
    if (asks || bound) {
        struct plan_code expr;
        if (!property(plan, site, GENERATED_PROP_ID_NAVIGATION_SPLIT, &expr))
            return false;
        web_action_depends(context, expr, true);
        put_format(values, "const split{}=", value);
        if (guard.length)
            put_format(values, "{}?", guard);
        TRY(web_emit_expr(context, expr, values, error));
        put(values, guard.length ? TEXT(":null;") : TEXT(";"));
    }
    put(updates, TEXT("pane.dataset.routeTop=top;"));
    if (plan->route_splits.count) {
        put(updates, TEXT("pane.dataset.exactVisit=visit;"));
        if (asks)
            put_format(updates, "pane._exactAsk=split{};", value);
    } else {
        double fixed = web_split_width(plan, site);
        if (fixed)
            put_format(updates, "if(String(stack[0][0])===v{})pane.dataset.routeList='{}';"
                                "else delete pane.dataset.routeList;", value, fixed);
        else if (bound)
            put_format(updates, "const width=$split.width(split{});if(width)pane.dataset.routeWidth=width;"
                                "else delete pane.dataset.routeWidth;", value);
        put(updates, TEXT("pane.inert=(!top&&!pane.dataset.routeList&&!pane.dataset.routeWidth)||!!pane._exactInert;"));
    }
    return true;
}
