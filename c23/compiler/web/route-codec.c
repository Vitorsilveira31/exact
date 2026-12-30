// web/src/route_codec.rs
#include "routes.h"
#include "regions.h"
#include "route-requests.h"
#include "route-views.h"
#include "../location/location.h"

// The publisher and the Rust host select branches of the same URL reader.
void web_route_source(struct builder *out, struct slice_set enabled, struct slice rest) {
    struct slice prefix, marker;
    struct bool_list parents = {};
    bool writing = true;
    while (slice_split_once(rest, TEXT("/*"), &prefix, &rest)) {
        if (writing)
            put(out, prefix);
        if (!slice_split_once(rest, TEXT("*/"), &marker, &rest))
            UNREACHABLE("route codec marker");
        struct slice name;
        if (slice_is(marker, "}else{")) {
            writing = parents.at[parents.count - 1] && !writing;
        } else if (slice_strip_suffix(marker, TEXT("{"), &name)) {
            PUSH(&parents, writing);
            writing = writing && slice_set_has(enabled, name);
        } else if (slice_starts(marker, TEXT("}"))) {
            writing = parents.at[--parents.count];
        } else if (writing && slice_is(marker, "query.list")) {
            put(out, slice_set_has(enabled, TEXT("scoped")) ? TEXT("kept") : TEXT("ordered"));
        } else if (writing && slice_is(marker, "fallback.root")) {
            put(out, TEXT("routeRows.find(r=>!r.notfound&&r.parent===null)"));
        } else if (writing && slice_is(marker, "route.ancestor")) {
            static const char ancestor[] = {
#embed "../../../web/src/route-ancestor.js"
            };
            put(out, (struct slice){ancestor, sizeof ancestor});
        } else if (writing) {
            UNREACHABLE("route codec insertion");
        }
    }
    put(out, rest);
}

static struct slice_list parts(struct slice pattern) {
    if (!pattern.length || slice_is(pattern, "/"))
        return (struct slice_list){};
    return slice_split(slice_from(pattern, 1), TEXT("/"));
}

static struct json redirects(const struct plan *plan) {
    struct json_list rows = {};
    EACH (redirect, plan->redirects) {
        struct slice_list from = parts(plan_str(plan, redirect->from_pattern));
        EACH (part, from) {
            struct slice decoded = url_decode_url(*part, false);
            if (!slice_starts(decoded, TEXT(":")))
                *part = decoded;
        }
        struct json_list pairs = {};
        EACH (pair, slice_split(plan_str(plan, redirect->param_map), TEXT(","))) {
            struct slice name, value;
            if (slice_split_once(*pair, TEXT("="), &name, &value))
                PUSH(&pairs, JSON_LIST(json_text(name), json_text(value)));
        }
        struct slice target = plan_str(plan, plan->routes.at[redirect->to_route].name);
        PUSH(&rows, JSON_LIST(json_texts(from), json_text(target), json_array(pairs),
                              json_u64(redirect->status)));
    }
    return json_array(rows);
}

static struct json type_constraint(const struct plan *plan, const struct route_params_row *param) {
    switch (param->kind) {
    case ROUTE_PARAM_KIND_SAFE_UINT: return json_text(TEXT("u"));
    case ROUTE_PARAM_KIND_SAFE_INT: return json_text(TEXT("i"));
    case ROUTE_PARAM_KIND_BOOL: return json_text(TEXT("b"));
    case ROUTE_PARAM_KIND_ENUM: {
        struct slice_list items = {};
        EACH (item, slice_split(plan_str(plan, param->enum_values), TEXT(",")))
            if (item->length)
                PUSH(&items, *item);
        return json_texts(items);
    }
    case ROUTE_PARAM_KIND_TEXT: return json_null();
    }
}

static struct json route_row(const struct plan *plan, uint32_t index, uint32_t root, struct slice_set *flags,
                             const struct slice_list tabs) {
    const struct routes_row *r = &plan->routes.at[index];
    struct slice pattern = plan_str(plan, r->pattern);
    struct slice_list segments = parts(pattern);
    struct json parent = json_null();
    if (!r->tab && index != root && !r->notfound)
        parent = json_u64(r->parent.some ? r->parent.value : root);
    struct json row = OBJECT({TEXT("name"), json_text(plan_str(plan, r->name))},
                             {TEXT("parts"), json_texts(segments)},
                             {TEXT("parent"), parent},
                             {TEXT("tab"), json_bool(r->tab)});
    switch (r->presentation) {
    case ROUTE_PRESENTATION_PUSH: break;
    case ROUTE_PRESENTATION_SHEET: json_set(&row, TEXT("presentation"), json_text(TEXT("sheet"))); break;
    case ROUTE_PRESENTATION_FULL_SCREEN: json_set(&row, TEXT("presentation"), json_text(TEXT("fullscreen"))); break;
    case ROUTE_PRESENTATION_MODAL_ON_COMPACT:
        json_set(&row, TEXT("presentation"), json_text(TEXT("modalOnCompact")));
        break;
    }
    if (plan->route_splits.count && r->parent.some) {
        struct json_list ancestors = {};
        for (struct u32_option at = r->parent; at.some; at = plan->routes.at[at.value].parent)
            PUSH(&ancestors, json_u64(at.value));
        json_set(&row, TEXT("anc"), json_array(ancestors));
    }
    if (r->notfound) {
        slice_set_add(flags, TEXT("fallback"));
        json_set(&row, TEXT("notfound"), json_bool(true));
    } else if (!r->tab && tabs.count >= 2) {
        slice_set_add(flags, TEXT("contexts"));
        json_set(&row, TEXT("contexts"), json_texts(tabs));
        struct json tab = json_null();
        for (struct u32_option parent = r->parent; parent.some;) {
            const struct routes_row *ancestor = &plan->routes.at[parent.value];
            if (ancestor->tab) {
                tab = json_text(plan_str(plan, ancestor->name));
                break;
            }
            parent = ancestor->parent;
        }
        json_set(&row, TEXT("defaultContext"), tab);
    }
    if (slice_contains(pattern, TEXT("%"))) {
        struct json_list literals = {};
        EACH (part, segments)
            PUSH(&literals, slice_starts(*part, TEXT(":")) ? json_null()
                                                           : json_text(url_decode_url(*part, false)));
        slice_set_add(flags, TEXT("escaped"));
        json_set(&row, TEXT("literals"), json_array(literals));
    }
    struct slice canonical = url_canonical(pattern);
    if (!r->notfound && !slice_equal(canonical, pattern)) {
        slice_set_add(flags, TEXT("spelling"));
        json_set(&row, TEXT("spell"), json_texts(parts(canonical)));
    }
    struct slice_list_option pages = plan_route_static_pages(plan, r);
    if (pages.some) {
        slice_set_add(flags, TEXT("static-pages"));
        json_set(&row, TEXT("pages"), json_texts(pages.value));
    }
    struct json types = json_object();
    struct json_list identity = {};
    struct slice_list required = {}, queries = {};
    EACH (q, plan->query_params)
        PUSH(&queries, plan_str(plan, q->name));
    EACH (param, plan->route_params) {
        if (param->route != index)
            continue;
        struct slice name = plan_str(plan, param->name);
        if (param->is_query) {
            PUSH(&queries, name);
            if (param->required)
                PUSH(&required, name);
            if (param->identity)
                PUSH(&identity, JSON_LIST(json_text(name), json_text(plan_str(plan, param->default_value))));
        }
        if (param->kind != ROUTE_PARAM_KIND_TEXT)
            json_set(&types, name, type_constraint(plan, param));
    }
    if (types.object.count) {
        slice_set_add(flags, TEXT("typed"));
        json_set(&row, TEXT("types"), types);
    }
    if (required.count)
        json_set(&row, TEXT("req"), json_texts(required));
    if (identity.count) {
        slice_set_add(flags, TEXT("id-queries"));
        json_set(&row, TEXT("idQ"), json_array(identity));
    }
    if (slice_set_has(*flags, TEXT("scoped")))
        json_set(&row, TEXT("queries"), json_texts(queries));
    return row;
}

void web_route_codec(struct web_projection *context, struct builder *out) {
    const struct plan *plan = context->plan;
    bool history = context->route_history;
    bool moves = history || context->client_shell;
    struct route_tables *tables = context->launch.first.tables;
    struct slice_list tabs = {}, queries = {};
    struct slice_set flags = {};
    if (context->preserve_query_order)
        slice_set_add(&flags, TEXT("keep-order"));
    if (context->numbered_queries.count)
        slice_set_add(&flags, TEXT("numbered"));
    EACH (q, plan->query_params)
        PUSH(&queries, plan_str(plan, q->name));
    struct u32_set required = {};
    EACH (p, plan->route_params) {
        if (!p->is_query)
            continue;
        slice_set_add(&flags, TEXT("scoped"));
        struct slice name = plan_str(plan, p->name);
        if (!slice_list_has(queries, name))
            PUSH(&queries, name);
        if (p->required)
            u32_set_add(&required, p->route);
    }
    EACH (r, plan->routes)
        if (r->tab && !r->notfound && !slice_contains(plan_str(plan, r->pattern), TEXT("/:"))
            && !u32_set_has(required, (uint32_t)(r - plan->routes.at)))
            PUSH(&tabs, plan_str(plan, r->name));
    uint32_t root = 0;
    for (uint32_t i = 0; i < plan->routes.count; i++)
        if (plan->routes.at[i].tab) {
            root = i;
            break;
        }
    struct json_list rows = {};
    for (uint32_t i = 0; i < plan->routes.count; i++)
        PUSH(&rows, route_row(plan, i, root, &flags, tabs));
    if (tables->names.count) {
        slice_set_add(&flags, TEXT("path-params"));
        if (context->reserve_literals)
            slice_set_add(&flags, TEXT("reserved"));
        if (slice_set_has(flags, TEXT("typed")))
            slice_set_add(&flags, TEXT("literal-first"));
    }
    if (queries.count)
        slice_set_add(&flags, TEXT("queries"));
    else if (!slice_set_has(flags, TEXT("typed")))
        slice_set_add(&flags, TEXT("names-only"));
    if (queries.count || slice_set_has(flags, TEXT("contexts")))
        slice_set_add(&flags, TEXT("suffixed"));
    if (plan->redirects.count)
        slice_set_add(&flags, TEXT("redirects"));

    struct json data = OBJECT({TEXT("routeRows"), json_array(rows)},
                              {TEXT("paramNames"), json_texts(tables->names)},
                              {TEXT("queryNames"), json_texts(queries)},
                              {TEXT("routeRedirects"), redirects(plan)});
    struct slice encoded = slice_replace(json_print(data), TEXT("<"), TEXT("\\u003c"));
    static const char input[] = {
#embed "../../../web/src/route-url-input.js"
    };
    static const char encoder[] = {
#embed "../../../web/src/route-url-encode.js"
    };
    put(out, TEXT("const codec=(()=>{const {routeRows,paramNames,queryNames,routeRedirects}="));
    put(out, encoded);
    put_byte(out, ';');
    put(out, (struct slice){input, sizeof input});
    put(out, (struct slice){encoder, sizeof encoder});
    static const char codec[] = {
#embed "../../../web/src/route-codec.js"
    };
    struct slice reader = {codec, sizeof codec};
    if (context->numbered_queries.count)
        reader = slice_replace(reader, TEXT("/*numbered.names*/"), json_print(json_texts(context->numbered_queries)));
    web_route_source(out, flags, reader);
    if (moves) {
        static const char session[] = {
#embed "../../../web/src/route-session.js"
        };
        // The first part is the pure router. The document owns its paint and history commit.
        struct slice source;
        if (!slice_split_once((struct slice){session, sizeof session}, TEXT("/*development{*/let routeEntry;"),
                              &source, nullptr))
            UNREACHABLE("route session declaration");
        EACH (key, TEXTS(TEXT("tabs"), TEXT("other-tabs"), TEXT("visit-params"), TEXT("mint-id"),
                         TEXT("replace"), TEXT("back"), TEXT("reset"), TEXT("select"), TEXT("empty-stack")))
            slice_set_add(&flags, *key);
        if (tables->names.count)
            slice_set_add(&flags, TEXT("ancestor"));
        if (web_embedded_routes(context))
            slice_set_add(&flags, TEXT("stack-hash"));
        if (plan->route_guards.count)
            slice_set_add(&flags, TEXT("guard-reset"));
        if (slice_set_has(flags, TEXT("contexts")))
            slice_set_add(&flags, TEXT("tab-contexts"));
        if (!history)
            source = slice_replace(source, TEXT("routeCapture();"), TEXT(""));
        web_route_source(out, flags, source);
        put(out, TEXT("const operation=new WeakMap();function move(nav,op,raw){"
                      "const next=routeMove(op,routeShape({tab:nav[0],tabs:nav[1],next:nav[2]}),raw);"
                      "const value=[next.tab,next.tabs,next.next];operation.set(value,op);return value}"
                      "return {routeRows,paramNames,routeURL,routePathname,move,operation"));
        if (plan->route_guards.count)
            put(out, TEXT(",routeShape,routeMove,urlEncode"));
        if (web_route_windows(plan))
            put(out, plan->route_guards.count ? TEXT(",urlDecode") : TEXT(",urlDecode,urlEncode"));
        put(out, TEXT("}})();"));
    } else {
        put(out, TEXT("return {routeRows,paramNames,routeURL,routePathname}})();"));
    }
}

bool web_route_writes(const struct plan *plan) {
    if (!plan->router.some)
        return false;
    if (plan->route_guards.count || web_route_windows(plan))
        return true;
    EACH (event, plan->module_events)
        if (slice_is(plan_str(plan, event->raised), "activation"))
            return true;
    EACH (handler, plan->handlers)
        if (handler->event == EVENT_KIND_NAVIGATE)
            return true;
    EACH (action, plan->actions) {
        EACH (step, bytecode_instructions(plan_code(plan, action->body))) {
            if (!step->ok)
                continue;
            uint32_t id = (uint32_t)step->value.args.at[0];
            if (step->value.op == OPCODE_STORE_SLOT && id == plan->router.value)
                return true;
            if (step->value.op == OPCODE_CALL && id >= STDLIB_OPEN && id <= STDLIB_RESET)
                return true;
        }
    }
    return false;
}

bool web_route_helpers(struct web_projection *context, struct builder *out, struct slice *error) {
    if (!context->launch.first.tables) {
        *error = TEXT("Declare routes before opening a page");
        return false;
    }
    bool moves = context->route_history;
    if (web_region_deferred_navigation(context)) {
        web_region_navigation(context, out);
    } else if (web_shell_views(context)) {
        put(out, TEXT("const codec=$shellCodec;codec.capture=routeCapture;"));
    } else if (web_launched(context)) {
        put(out, TEXT("const codec=$launch.codec;"));
        if (moves)
            put(out, TEXT("codec.capture=routeCapture;"));
    } else {
        web_route_codec(context, out);
    }
    if (moves) {
        web_route_history(context, out);
        TRY(web_route_focus(context, out, error));
    }
    return true;
}
