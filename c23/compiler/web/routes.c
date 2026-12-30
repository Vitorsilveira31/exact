// web/src/routes.rs and static_pages.rs
#include "routes.h"
#include "publish.h"
#include "route-split.h"
#include "scroll.h"
#include "../location/location.h"
#include "../types/types.h"

static bool parameterized(struct slice pattern) {
    return slice_contains(pattern, TEXT("/:"));
}

// The server also accepts a fully escaped spelling of a literal address.
static struct json escape_redirect(struct slice pattern, struct slice document) {
    struct slice decoded = url_decode_url(pattern, false);
    struct builder escaped = {};
    const char *hex = "0123456789ABCDEF";
    for (uint32_t i = 0; i < decoded.length; i++) {
        uint8_t c = (uint8_t)decoded.at[i];
        if (c == '/') {
            put_byte(&escaped, '/');
        } else {
            put_byte(&escaped, '%');
            put_byte(&escaped, hex[c >> 4]);
            put_byte(&escaped, hex[c & 15]);
        }
    }
    return OBJECT({TEXT("pattern"), json_text(built(&escaped))}, {TEXT("document"), json_text(document)},
                  {TEXT("status"), json_u64(308)}, {TEXT("redirect"), json_text(pattern)});
}

static void redirects(const struct plan *plan, struct json_list *rows) {
    EACH (redirect, plan->redirects) {
        const struct routes_row *target = &plan->routes.at[redirect->to_route];
        struct json row = OBJECT({TEXT("pattern"), json_text(plan_str(plan, redirect->from_pattern))},
                                 {TEXT("redirect"), json_text(plan_str(plan, target->pattern))},
                                 {TEXT("status"), json_u64(redirect->status)});
        struct slice pairs = plan_str(plan, redirect->param_map);
        if (pairs.length)
            json_set(&row, TEXT("param_map"), json_text(pairs));
        PUSH(rows, row);
    }
}

static struct slice example_address(struct slice pattern) {
    struct builder address = {};
    EACH (part, slice_split(slice_from(pattern, 1), TEXT("/"))) {
        put_byte(&address, '/');
        put(&address, slice_starts(*part, TEXT(":")) ? TEXT("__exact_param") : *part);
    }
    return built(&address);
}

bool web_location_input(const struct web_projection *context, struct plan_code code) {
    const struct plan *plan = context->plan;
    bool router = false, location = false;
    EACH (op, bytecode_input_instructions(plan, plan_code(plan, code))) {
        if (!op->ok)
            continue;
        uint32_t id = (uint32_t)op->value.args.at[0];
        router |= op->value.op == OPCODE_LOAD_SLOT && id == plan->router.value;
        location |= op->value.op == OPCODE_FIELD && u32_set_has(context->location_fields, id);
        if (op->value.op == OPCODE_CALL && (id == STDLIB_SEARCH_PARAM || id == STDLIB_FRAGMENT))
            return true;
    }
    return router && location;
}

// A published address omits the browser's query and fragment. Initialize their
// readers after the router, including state derived from an earlier reader.
void web_route_initializers(const struct plan *plan, struct u32_set *hydration) {
    for (uint32_t i = 0; i < plan->slots.count; i++) {
        const struct slots_row *slot = plan_slot(plan, i);
        if (slot->owner.some || i == plan->router.value || !slot->init.len)
            continue;
        EACH (step, bytecode_input_instructions(plan, plan_code(plan, slot->init))) {
            if (!step->ok || step->value.op != OPCODE_LOAD_SLOT)
                continue;
            uint32_t id = (uint32_t)step->value.args.at[0];
            if (id == plan->router.value || u32_set_has(*hydration, id)) {
                u32_set_add(hydration, i);
                break;
            }
        }
    }
}

// A page may filter its rows by query while keeping the same document head for every filter.
bool web_query_independent_heads(const struct web_projection *context) {
    const struct plan *plan = context->plan;
    if (plan->resources.count || plan->mutations.count)
        return false;
    EACH (node, plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_HEAD)
            continue;
        EACH (binding, sites_node_bindings(plan, node))
            if (web_location_input(context, binding->expr))
                return false;
        struct u32_option arm = node->arm;
        while (arm.some) {
            const struct regions_row *region = plan_region(plan, plan_arm(plan, arm.value)->region);
            if (web_location_input(context, region->subject) || web_location_input(context, region->key))
                return false;
            arm = region->arm;
        }
    }
    return true;
}

bool web_view_reads_address(const struct web_projection *context) {
    const struct plan *plan = context->plan;
    if (!plan->router.some)
        return false;
    EACH (slot, plan->slots)
        if (slot->init.len && web_location_input(context, slot->init))
            return true;
    EACH (derive, plan->derives)
        if (web_location_input(context, derive->body))
            return true;
    EACH (binding, plan->bindings)
        if (web_location_input(context, binding->expr))
            return true;
    EACH (region, plan->regions)
        if (web_location_input(context, region->subject) || web_location_input(context, region->key))
            return true;
    return false;
}

static bool browser_location(const struct web_projection *context) {
    const struct plan *plan = context->plan;
    if (plan->query_params.count || web_route_writes(plan) || web_view_reads_address(context))
        return true;
    EACH (param, plan->route_params)
        if (param->is_query)
            return true;
    EACH (action, plan->actions) {
        if (web_location_input(context, action->body))
            return true;
    }
    return false;
}

// A request policy alone cannot select a client router. A page that reads
// no live state and has no navigation must be enumerable at build time.
static bool route_session(const struct web_projection *context) {
    const struct plan *plan = context->plan;
    if (plan->route_guards.count || plan->route_windows.count)
        return true;
    if (context->browser_location || plan->resources.count || plan->mutations.count || plan->timers.count
        || context->split || context->window_mode)
        return true;
    uint32_t roots = 0;
    bool enumerated = false;
    EACH (row, plan->routes) {
        if (row->tab)
            return true;
        roots += !row->parent.some && !row->notfound;
        enumerated |= slice_equal(plan_str(plan, row->pages), STATIC_PAGES);
    }
    // A redirect alone leaves a fixed site addressable by file. The server
    // needs a document table only if navigation also retains another root or frame.
    if (plan->redirects.count) {
        if (roots > 1)
            return true;
        EACH (slot, plan->slots)
            if (slot->owner.some)
                return true;
    }
    if (roots >= 8 && plan->handlers.count && plan->slots.count > 1)
        return true;
    if (!plan->handlers.count || plan->slots.count <= 1)
        return false;
    // Independent root documents can each own a component's local state.
    EACH (slot, plan->slots) {
        if (slot->owner.some)
            return false;
        if (slot->persist)
            enumerated = false;
    }
    return roots <= 1 || enumerated;
}

// A document can settle its own slots once. A URL shell that reuses the
// document across visits needs a session to retire the old visit's state.
static bool visit_state(const struct web_projection *context, struct slice *error) {
    const struct plan *plan = context->plan;
    if (plan->slots.count <= 1 || plan->handlers.count || plan->timers.count
        || plan->resources.count || plan->mutations.count || plan->route_guards.count
        || context->split || plan->surfaces.count || plan->locales.count > 1
        || context->window_mode || web_scroll_offsets(plan))
        return true;
    EACH (binding, plan->bindings)
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_HREF))
            return true;
    *error = TEXT("[web.static-required] Routed state needs visit-owned history and retirement lowering");
    return false;
}

bool web_literal_documents(struct web_projection *context, struct slice_slice_pair_list *out,
                           struct slice *error) {
    const struct plan *plan = context->plan;
    const struct json *host = json_get(&context->manifest->json, TEXT("web_host"));
    if (host && (host->kind != JSON_STRING || !slice_in(host->string, "exact-path", "patterns"))) {
        *error = TEXT("Set web_host to patterns or exact-path");
        return false;
    }
    bool exact_paths = host && slice_is(host->string, "exact-path");
    if (!plan->routes.count) {
        PUSH(out, {TEXT("/"), TEXT("index.html")});
        return true;
    }
    if (!plan->router.some) {
        *error = TEXT("Declare a router for these routes");
        return false;
    }
    TRY(core_route_routes_new(plan, &context->launch.first, error));
    web_split_prepare(context);
    EACH (type, plan->types) {
        if (!slice_is(plan_str(plan, type->name), "Entry"))
            continue;
        for (uint32_t i = 0; i < type->fields.len; i++) {
            const struct fields_row *field = plan_field(plan, type->fields.start + i);
            if (slice_in(plan_str(plan, field->name), "url", "fragment"))
                u32_set_add(&context->location_fields, i);
        }
    }
    context->browser_location = browser_location(context);
    if (context->recording && context->recording->embed) {
        context->browser_location = true;
        return visit_state(context, error);
    }
    const struct route_table *table = &context->launch.first.tables->table.table;
    bool routed = route_session(context);
    uint32_t deepest = 0;
    EACH (route, table->routes) {
        TRY(web_document_path(route->pattern, error));
        deepest = max_u32(deepest, 1 + slice_count(route->pattern, TEXT("/")));
        routed |= parameterized(route->pattern) && !route->allowed_values.some;
    }
    if (routed)
        TRY(visit_state(context, error));
    if (context->client_shell) {
        bool root = false, client = true;
        EACH (route, plan->routes) {
            root |= slice_is(plan_str(plan, route->pattern), "/");
            client &= route->render == RENDER_POLICY_CLIENT;
        }
        if (exact_paths || !routed || !root || !client) {
            *error = TEXT("[web.static-required] Cannot publish a single client shell");
            return false;
        }
        context->browser_location = true;
        slice_set_add(&context->shells, TEXT("index.html"));
        PUSH(out, {TEXT("/"), TEXT("index.html")});
    }
    struct json_list rows = {};
    for (uint32_t i = 0; i < plan->routes.count; i++) {
        const struct routes_row *route = &plan->routes.at[i];
        const struct route_route *entry = &table->routes.at[i];
        struct slice pattern = entry->pattern, pages = plan_str(plan, route->pages);
        if (route->render == RENDER_POLICY_BUILD && slice_equal(pages, STATIC_PAGES)) {
            uint32_t start = out->count;
            TRY(web_static_pages(entry, out, error));
            for (uint32_t j = start; routed && j < out->count; j++)
                PUSH(&rows, OBJECT({TEXT("url"), json_text(out->at[j].first)},
                                   {TEXT("document"), json_text(out->at[j].second)}));
            continue;
        }
        if (pages.length) {
            *error = format("Enumerate static pages in the contract for route {}", entry->name);
            return false;
        }
        if (!routed && route->render != RENDER_POLICY_BUILD) {
            *error = route->notfound ? TEXT("The notfound route needs build-time rendering")
                                     : format("Route {} needs request-time route enumeration", pattern);
            return false;
        }
        if (context->client_shell) {
            struct json row = OBJECT({TEXT("document"), json_text(TEXT("index.html"))});
            if (route->notfound) {
                json_set(&row, TEXT("notfound"), json_bool(true));
                json_set(&row, TEXT("status"), json_u64(404));
            } else {
                json_set(&row, TEXT("pattern"), json_text(pattern));
            }
            PUSH(&rows, row);
            continue;
        }
        if (route->notfound) {
            PUSH(out, {slice_repeat(TEXT("/__exact_notfound"), deepest + 1), TEXT("404.html")});
            continue;
        }
        bool capture = parameterized(pattern);
        if (capture && exact_paths) {
            *error = format("Route {} needs a host that reads routes.json", pattern);
            return false;
        }
        struct slice file;
        if (capture) {
            file = format("routes/{}.html", i);
            slice_set_add(&context->shells, file);
        } else {
            file = slice_is(pattern, "/") ? TEXT("index.html")
                                          : format("{}/index.html", slice_trim_of(pattern, TEXT("/")));
            if (routed && !slice_is(pattern, "/"))
                PUSH(&rows, escape_redirect(pattern, file));
        }
        PUSH(out, {capture ? example_address(pattern) : pattern, file});
        if (routed)
            PUSH(&rows, OBJECT({TEXT("pattern"), json_text(pattern)}, {TEXT("document"), json_text(file)}));
    }
    struct slice_set names = {};
    EACH (page, *out) {
        TRY(web_document_path(page->first, error));
        if (!slice_set_add(&names, route_pages_folded(page->second))) {
            *error = format("Choose distinct route paths for {}", page->second);
            return false;
        }
    }
    redirects(plan, &rows);
    if (routed || rows.count) {
        if (slice_slice_map_has(context->assets.files, TEXT("routes.json"))) {
            *error = TEXT("Publication paths overlap at routes.json");
            return false;
        }
        slice_slice_map_put(&context->assets.files, TEXT("routes.json"), json_print(json_array(rows)));
    }
    return true;
}

// Each page has its own stack and caches over the same checked route declarations.
bool web_launch(struct web_projection *context, struct slice url, struct slice *error) {
    if (!context->plan->router.some)
        return true;
    struct route_tables *tables = context->launch.first.tables;
    if (!tables) {
        *error = TEXT("Declare routes for the router");
        return false;
    }
    context->launch.first = core_route_routes_sharing(tables);
    struct router_route_refusal_option_pair launch = checked_table_launch(&tables->table, url, false);
    if (launch.second.some) {
        *error = format("Cannot open route {}: {}", url, launch.second.value.message);
        return false;
    }
    context->launch.second = core_route_routes_value(&context->launch.first, &launch.first);
    return true;
}

static bool slash(char c) {
    return c == '/' || c == '\\';
}

static bool has_scheme(struct slice base) {
    for (uint32_t i = 0; i < base.length; i++) {
        if (base.at[i] == ':')
            return i > 0;
        if (slash(base.at[i]) || base.at[i] == '?')
            return false;
    }
    return false;
}

bool web_href(struct web_projection *context, struct slice raw, struct slice *out, struct slice *error) {
    struct url_refusal reason;
    if (!url_admit_url_scheme(raw, URL_SINK_HREF, (struct slice_list){}, &reason)) {
        *error = format("Unsupported link {}", raw);
        return false;
    }
    uint32_t split = 0;
    while (split < raw.length && raw.at[split] != '#')
        split++;
    struct slice base = slice_trim_of(slice_to(raw, split), TEXT(" "));
    if (base.length >= 2 && slash(base.at[0]) && slash(base.at[1])) {
        *error = TEXT("Use a link with an explicit scheme or a local path");
        return false;
    }
    if (guards_external_link(&context->external, raw)) {
        *out = raw;
        return true;
    }
    if (base.length && !has_scheme(base)) {
        if (context->plan->router.some && slash(base.at[0])) {
            struct slice path, query;
            if (slice_split_once(base, TEXT("?"), &path, &query))
                base = format("{}?{}", slice_replace(path, TEXT("\\"), TEXT("/")), query);
            else
                base = slice_replace(base, TEXT("\\"), TEXT("/"));
            TRY(core_route_routes_canonical_url(&context->launch.first, base, &base, error));
        } else {
            base = url_canonical(base);
        }
        if (slice_starts(base, TEXT("/"))
            && (!context->plan->router.some || !slice_set_has(context->paths, base))) {
            struct route_tables *tables = context->launch.first.tables;
            if (!tables || !checked_table_matches_pattern_index(&tables->table, base).some) {
                *error = format("Unreachable link {}", raw);
                return false;
            }
            if (context->cold_heads)
                slice_set_add(&context->cold_targets, base);
        }
    }
    *out = split < raw.length ? format("{}{}", base, slice_from(raw, split)) : base;
    return true;
}
