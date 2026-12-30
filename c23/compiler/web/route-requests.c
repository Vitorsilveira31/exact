// web/src/route_requests.rs. Only launchable reads may disclose an origin before activation.
#include "route-requests.h"
#include "development.h"
#include "account.h"
#include "publish.h"
#include "routes.h"
#include "emit-expr.h"
#include "resources.h"
#include "streams.h"
#include "source-range.h"
#include "host-sources.h"
#include "route-split.h"
#include "modules.h"
#include "gestures.h"
#include "../base/outside.h"

static void reach_code(const struct plan *plan, struct plan_code code, struct plan_code_list *pending,
                       struct route_reads *reads) {
    uint32_t router = plan->router.value, ty = plan_slot(plan, router)->ty;
    bool prior_nav = false, prior_router = false;
    EACH (step, bytecode_instructions(plan_code(plan, code))) {
        if (!step->ok)
            continue;
        enum opcode op = step->value.op;
        uint32_t id = (uint32_t)step->value.args.at[0];
        bool move = op == OPCODE_CALL && id >= STDLIB_OPEN && id <= STDLIB_RESET;
        reads->moves |= move || (op == OPCODE_STORE_SLOT && id == router);
        reads->opens |= move;
        if (prior_nav) {
            reads->tabs |= op == OPCODE_FIELD && id == 1;
            reads->tab |= op == OPCODE_FIELD && id == 0;
            reads->record |= (op == OPCODE_FIELD && id != 0) || op == OPCODE_BIND_LOCAL
                             || op == OPCODE_JUMP || op == OPCODE_SOME || op == OPCODE_LIST
                             || op == OPCODE_RECORD;
        }
        if (op == OPCODE_CALL) {
            reads->back |= id == STDLIB_BACK || id == STDLIB_SELECT || id == STDLIB_RESET;
            reads->stack |= id == STDLIB_STACK || id == STDLIB_PARAMS;
            reads->depth |= id == STDLIB_DEPTH;
            reads->alias_top |= id == STDLIB_TOP && !prior_router;
            reads->location |= id == STDLIB_SEARCH_PARAM || id == STDLIB_FRAGMENT;
        } else if (op == OPCODE_STORE_SLOT || op == OPCODE_LOAD_SLOT) {
            reads->slots |= id != router;
            PUSH(pending, plan_slot(plan, id)->init);
        } else if (op == OPCODE_LOAD_DERIVE) {
            PUSH(pending, plan_derive(plan, id)->body);
        } else if (op == OPCODE_COMMAND) {
            reads->locale |= slice_is(plan_str(plan, (struct str_id){id}), "setLocale");
        }
        prior_router = op == OPCODE_LOAD_SLOT && id == router;
        prior_nav = move || (op == OPCODE_LOAD_SLOT && plan_slot(plan, id)->ty == ty)
                    || (op == OPCODE_LOAD_DERIVE && plan_derive(plan, id)->ty == ty);
    }
}

bool web_arm_shown(const struct plan *plan, struct u32_option arm) {
    while (arm.some) {
        const struct regions_row *region = plan_region(plan, plan_arm(plan, arm.value)->region);
        if (region->kind == REGION_KIND_WHEN) {
            struct bytecode_instruction_bytecode_decode_error_result_list body =
                bytecode_instructions(plan_code(plan, region->subject));
            if (body.count && body.at[0].ok && body.at[0].value.op == OPCODE_BOOL
                && (body.count == 1 || (body.count == 2 && body.at[1].ok
                                         && body.at[1].value.op == OPCODE_RETURN))
                && arm.value != region->arms.start + !body.at[0].value.args.at[0])
                return false;
        }
        arm = region->arm;
    }
    return true;
}

struct route_reads web_route_reached(const struct plan *plan) {
    struct route_reads reads = {};
    struct plan_code_list pending = {};
    EACH (node, plan->nodes) {
        if (!web_arm_shown(plan, node->arm))
            continue;
        EACH (binding, sites_node_bindings(plan, node)) {
            if (binding->kind == BINDING_KIND_PROP && web_inert_prop(binding->id))
                continue;
            PUSH(&pending, binding->expr);
        }
        for (uint32_t i = 0; i < node->handlers.len; i++) {
            const struct handlers_row *handler = plan_handler(plan, node->handlers.start + i);
            PUSH(&pending, plan_action(plan, handler->action)->body);
        }
    }
    EACH (region, plan->regions) {
        if (web_arm_shown(plan, region->arm)) {
            PUSH(&pending, region->subject);
            PUSH(&pending, region->key);
        }
    }
    EACH (arg, plan->args)
        PUSH(&pending, arg->expr);
    EACH (use, plan->component_use_actions)
        PUSH(&pending, plan_action(plan, use->target)->body);
    EACH (mutation, plan->mutations) {
        if (mutation->then.some)
            PUSH(&pending, plan_action(plan, mutation->then.value)->body);
    }
    EACH (write, plan->writes)
        reads.slots |= write->slot != plan->router.value;
    struct u64_set seen = {};
    while (pending.count) {
        struct plan_code code = *POP(&pending);
        if (code.len && u64_set_add(&seen, ((uint64_t)code.offset << 32) | code.len))
            reach_code(plan, code, &pending, &reads);
    }
    reads.stack |= reads.alias_top;
    return reads;
}

bool web_has_visit(const struct plan *plan) {
    bool outlet = false, frame = false;
    EACH (node, plan->nodes) {
        bool back = false;
        struct plan_code key = {};
        EACH (binding, sites_node_bindings(plan, node)) {
            back |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_NAVIGATION_BACK);
            if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_NAVIGATION_KEY))
                key = binding->expr;
        }
        if (!key.len)
            continue;
        outlet |= back;
        if (node->arm.some && !frame) {
            const struct web_scope *first = nullptr, **tail = &first;
            struct u32_option arm = node->arm;
            while (arm.some) {
                uint32_t id = plan_arm(plan, arm.value)->region;
                const struct regions_row *region = plan_region(plan, id);
                // LOAD_ITEM counts conditions and matches on its way to the
                // visit loop. Keep the same depth as a mounted web_scope.
                struct web_scope *row = NEW(struct web_scope);
                row->region = (struct u32_option){true, id};
                *tail = row;
                tail = &row->caller;
                arm = region->arm;
            }
            frame = web_visit_row(plan, first, key) != nullptr;
        }
        if (frame && outlet)
            return true;
    }
    return false;
}

// An event reader belongs to its document. The type of its messages cannot
// select a navigation session the way a one-shot resource can.
static bool stream_session(const struct web_projection *context) {
    const struct plan *plan = context->plan;
    if (plan->route_guards.count || plan->query_params.count || context->window_mode
        || (web_embedded_routes(context) && plan->routes.count > 1)
        || (plan->handlers.count && (context->split || web_route_windows(plan))))
        return true;
    EACH (handler, plan->handlers)
        if (handler->event == EVENT_KIND_NAVIGATE)
            return true;
    EACH (row, plan->resources)
        if (slice_equal(plan_str(plan, plan_type(plan, row->ty)->name), PLAN_SPLIT_READ))
            return true;
    bool built = true, client = plan->redirects.count != 0;
    uint32_t roots = 0;
    EACH (route, plan->routes) {
        if (slice_contains(plan_str(plan, route->pattern), TEXT(":"))
            && !slice_equal(plan_str(plan, route->pages), STATIC_PAGES))
            return true;
        roots += !route->parent.some && !route->notfound;
        client |= route->tab;
        built &= route->render == RENDER_POLICY_BUILD;
    }
    struct route_reads reads = web_route_reached(plan);
    bool retained = roots > 1 || reads.back;
    EACH (slot, plan->slots)
        retained |= slot->owner.some;
    return (retained && client) || reads.location || (reads.moves && (built || reads.stack || reads.depth))
           || (!retained && !plan->mutations.count && !plan->timers.count && plan->handlers.count && reads.slots)
           || (plan->handlers.count && (reads.stack || reads.tabs) && web_has_visit(plan));
}

bool web_stream_routes(const struct web_projection *context, const struct source_map *map,
                       struct json_list *findings, struct slice *error) {
    if (!context->plan->router.some || !web_has_streams(context) || !stream_session(context))
        return true;
    const struct json *streams = json_get(&context->manifest->json, TEXT("event_streams"));
    EACH (row, context->plan->resources) {
        struct slice name = plan_str(context->plan, row->name);
        if (!json_get(streams, name))
            continue;
        *error = format("The event stream `{}` cannot stay connected while links replace the page", name);
        struct slice fix = TEXT("Publish every route with `render=build`, and remove route parameters, "
                                "queries, guards and `navigate` handlers. Or follow the stream in an app without routes");
        struct json range = json_null();
        if (map && map->sites) {
            EACH (site, map->sites->resources)
                if (slice_equal(site->name, name)) {
                    range = web_source_range(map, context->directory, site->span, site->span);
                    break;
                }
        }
        web_refusal(findings, TEXT("web.static-required"), TEXT("finding"), *error, fix, range, false);
        return false;
    }
    return true;
}

// A launch requires both a browser router and a session that consumes its reads.
bool web_route_session(const struct web_projection *context) {
    const struct plan *plan = context->plan;
    if (!plan->router.some)
        return false;
    if (web_development(context))
        return true;
    if (web_has_streams(context))
        return stream_session(context);
    if (plan->route_guards.count || plan->timers.count || context->window_mode || plan_has_dials(plan)
        || (plan->texts.count && plan->locale.some))
        return true;
    EACH (handler, plan->handlers)
        if (handler->event == EVENT_KIND_NAVIGATE)
            return true;
    EACH (mutation, plan->mutations)
        if (plan->slots.at[mutation->slot].owner.some)
            return true;
    bool pattern = false, built = true, static_pages = false;
    uint32_t roots = 0, tabs = 0, destinations = 0;
    EACH (route, plan->routes) {
        tabs += route->tab && !route->notfound;
        destinations += !route->notfound;
        roots += !route->parent.some && !route->notfound;
        built &= route->render == RENDER_POLICY_BUILD;
        static_pages |= slice_equal(plan_str(plan, route->pages), STATIC_PAGES);
        pattern |= slice_contains(plan_str(plan, route->pattern), TEXT(":"))
                   && !slice_equal(plan_str(plan, route->pages), STATIC_PAGES);
    }
    bool client = plan->redirects.count || tabs, collections = plan->resources.count != 0;
    bool platform = false;
    EACH (row, plan->resources) {
        platform |= web_host_source(plan_str(plan, row->source));
        if (slice_equal(plan_str(plan, plan_type(plan, row->ty)->name), PLAN_SPLIT_READ))
            return true;
        const struct fetches_row *fetch =
            plan->lives.count ? plan_fetch_named(plan, plan_str(plan, row->source)) : nullptr;
        if (fetch && plan_is_live(plan, fetch->source))
            return true;
        enum type_kind kind = plan_type(plan, row->ty)->kind;
        client |= row->each.len || kind == TYPE_KIND_RECORD;
        collections &= kind == TYPE_KIND_RECORD || kind == TYPE_KIND_LIST;
    }
    struct route_reads reads = web_route_reached(plan);
    bool handlers = plan->handlers.count != 0;
    bool href = core_plan_binds_property(plan, GENERATED_PROP_ID_HREF);
    bool local_move = reads.moves && built;
    bool keyed = (handlers || (context->declared_modals.count && href)) && (reads.stack || reads.tabs)
                 && (destinations > 1 || (reads.opens && (plan->routes.count > 1
                     || plan->route_params.count || plan->query_params.count))) && web_has_visit(plan);
    if (reads.locale || local_move || keyed || (handlers && (context->split || web_route_windows(plan))))
        return true;
    client |= !plan->resources.count && reads.back;
    bool retained = roots > 1 || tabs > 1 || reads.back;
    bool static_session = handlers && reads.slots && static_pages && !plan->resources.count
                          && !plan->mutations.count;
    EACH (slot, plan->slots) {
        retained |= slot->owner.some;
        static_session &= !slot->owner.some && !slot->persist;
    }
    if (static_session || (!retained && !plan->mutations.count && ((handlers && reads.slots)
                              || (plan->resources.count && plan->query_params.count))))
        return true;
    if (handlers && retained && client && (plan->slots.count > 1 || plan->mutations.count || reads.back))
        return true;
    bool enabled = (retained && client) || pattern || plan->query_params.count || reads.location
                   || (context->browser_location && !web_route_writes(plan));
    if (!enabled)
        return false;
    bool only_router = !plan->resources.count && !plan->mutations.count && !handlers && plan->slots.count == 1;
    if (only_router && (reads.stack || reads.tab || reads.record))
        return true;
    if (href || platform || plan->resource_pages.count || web_scroll_offsets(plan) || reads.alias_top
        || (reads.moves && (reads.stack || reads.depth)) || (reads.stack && reads.depth)
        || (handlers && plan->mutations.count && collections))
        return true;
    if (context->esm || context->worlds || context->drawings || web_modules_enabled(context)
        || web_has_motion(plan))
        return true;
    EACH (node, plan->nodes)
        if (node->node_type == GENERATED_NODE_TYPE_VIDEO)
            return true;
    return false;
}

static bool large_view(const struct plan *plan) {
    uint64_t rows = (uint64_t)plan->nodes.count + plan->regions.count + plan->arms.count;
    EACH (binding, plan->bindings)
        rows += !bindings_row_is_prop(*binding, GENERATED_PROP_ID_HATCH);
    return rows >= 1200;
}

struct web_requests web_requests_prepare(const struct web_projection *context, bool session) {
    const struct plan *plan = context->plan;
    if (!plan->router.some || !plan->resources.count || !plan->fetches.count || context->snapshot
        || web_account_declared(plan) || !session)
        return (struct web_requests){};
    struct web_requests requests = {.first_page = UINT32_MAX};
    bool request = false;
    EACH (route, plan->routes)
        request |= route->render == RENDER_POLICY_REQUEST;
    requests.answers = request && !plan->resource_pages.count && !context->client_shell;
    EACH (row, plan->resources)
        if (web_host_source(plan_str(plan, row->source)))
            return requests;
    struct launch_set_slice set = launch_set_slice_derive(plan);
    requests.rows = set.rows;
    requests.refused = set.refused;
    requests.large = large_view(plan);
    EACH (page, plan->resource_pages)
        requests.first_page = min_u32(requests.first_page, page->resource);
    return requests;
}

static struct u16_set own_params(const struct route_table *table, uint32_t route) {
    struct slice_list names = route_table_param_names(table);
    struct route_table one = {.routes = {.at = &table->routes.at[route], .count = 1}};
    struct slice_list own = route_table_param_names(&one);
    struct u16_set found = {};
    for (uint32_t i = 0; i < names.count; i++)
        if (slice_list_has(own, names.at[i]))
            u16_set_add(&found, (uint16_t)i);
    return found;
}

static bool empty(const struct launch_set_launch *term) {
    return term->kind == LAUNCH_SET_LAUNCH_LITERAL && term->literal.kind == PLAN_VALUE_STR
           && !term->literal.str.length;
}

// Only the current route's path parameters are nonempty. The table supplies "" for the others.
static void on_route(struct launch_set_launch *term, struct u16_set own) {
    switch (term->kind) {
    case LAUNCH_SET_LAUNCH_EQ: {
        struct launch_set_launch *a = term->eq.left, *b = term->eq.right;
        on_route(a, own);
        on_route(b, own);
        if ((a->kind == LAUNCH_SET_LAUNCH_PARAM && empty(b))
            || (b->kind == LAUNCH_SET_LAUNCH_PARAM && empty(a)))
            *term = (struct launch_set_launch){.kind = LAUNCH_SET_LAUNCH_LITERAL,
                                               .literal = {.kind = PLAN_VALUE_BOOL, .bool_ = false}};
        break;
    }
    case LAUNCH_SET_LAUNCH_PARAM:
        if (!u16_set_has(own, term->param))
            *term = (struct launch_set_launch){.kind = LAUNCH_SET_LAUNCH_LITERAL,
                                               .literal = plan_value_str(TEXT(""))};
        break;
    case LAUNCH_SET_LAUNCH_NOT:
        on_route(term->not, own);
        break;
    case LAUNCH_SET_LAUNCH_IF:
        on_route(term->if_.condition, own);
        on_route(term->if_.yes, own);
        on_route(term->if_.no, own);
        break;
    default:
        break;
    }
}

struct assumption {
    const struct launch_set_launch *condition;
    bool way;
    const struct assumption *parent;
};

static struct plan_value_option boolean(bool value) {
    return (struct plan_value_option){true, {.kind = PLAN_VALUE_BOOL, .bool_ = value}};
}

// A URL-dependent branch decides a gate only when both possible paths give the same answer.
static struct plan_value_option at(const struct launch_set_launch *term, struct slice name,
                                   const struct assumption *held) {
    for (const struct assumption *one = held; one; one = one->parent)
        if (launch_set_launch_equal(one->condition, term))
            return boolean(one->way);
    switch (term->kind) {
    case LAUNCH_SET_LAUNCH_LITERAL:
        return (struct plan_value_option){true, term->literal};
    case LAUNCH_SET_LAUNCH_ROUTE_NAME:
        return (struct plan_value_option){true, plan_value_str(name)};
    case LAUNCH_SET_LAUNCH_EQ: {
        struct plan_value_option a = at(term->eq.left, name, held);
        if (a.some) {
            struct plan_value_option b = at(term->eq.right, name, held);
            if (b.some)
                return boolean(plan_value_equal(&a.value, &b.value));
        }
        break;
    }
    case LAUNCH_SET_LAUNCH_NOT: {
        struct plan_value_option a = at(term->not, name, held);
        if (a.some && a.value.kind == PLAN_VALUE_BOOL)
            return boolean(!a.value.bool_);
        break;
    }
    case LAUNCH_SET_LAUNCH_IF: {
        struct plan_value_option c = at(term->if_.condition, name, held);
        if (c.some && c.value.kind == PLAN_VALUE_BOOL)
            return at(c.value.bool_ ? term->if_.yes : term->if_.no, name, held);
        struct assumption path = {term->if_.condition, true, held};
        while (path.condition->kind == LAUNCH_SET_LAUNCH_NOT) {
            path.way = !path.way;
            path.condition = path.condition->not;
        }
        struct plan_value_option a = at(term->if_.yes, name, &path);
        path.way = !path.way;
        struct plan_value_option b = at(term->if_.no, name, &path);
        if (a.some && b.some && plan_value_equal(&a.value, &b.value))
            return a;
        break;
    }
    default:
        break;
    }
    return (struct plan_value_option){};
}

static bool supported(const struct plan *plan, const struct fetches_row *fetch) {
    EACH (header, plan_fetch_parts(plan, fetch->headers))
        if (slice_contains(header->second, TEXT("{")))
            return false;
    if (!slice_in(plan_str(plan, fetch->body), "", "json", "graphql"))
        return false;
    struct source_params_range params = plan->sources.at[fetch->source].params;
    for (uint32_t i = 0; i < params.len; i++) {
        uint32_t type = plan->source_params.at[params.start + i].ty;
        switch (plan_type(plan, type)->kind) {
        case TYPE_KIND_STRING:
        case TYPE_KIND_NUMBER:
        case TYPE_KIND_BOOL:
        case TYPE_KIND_RECORD:
        case TYPE_KIND_OPTION:
            break;
        default:
            return false;
        }
    }
    return true;
}

static uint32_t entry_route(const struct plan *plan, struct slice name, bool large) {
    EACH (row, plan->routes) {
        if (!row->notfound && slice_equal(plan_str(plan, row->name), name)
            && (row->render == RENDER_POLICY_REQUEST || row->render == RENDER_POLICY_CLIENT
                || (row->render == RENDER_POLICY_BUILD && large)))
            return (uint32_t)(row - plan->routes.at);
    }
    return UINT32_MAX;
}

static bool launch_js(const struct launch_set_launch *term, struct builder *out, struct slice *error) {
    switch (term->kind) {
    case LAUNCH_SET_LAUNCH_LITERAL:
        return web_emit_value(term->literal, out, error);
    case LAUNCH_SET_LAUNCH_ROUTE_NAME:
        put(out, TEXT("routeTop()[1]"));
        break;
    case LAUNCH_SET_LAUNCH_PARAM:
        put_format(out, "routeTop()[4][{}]", term->param);
        break;
    case LAUNCH_SET_LAUNCH_QUERY:
        put(out, TEXT("((u,k)=>new URLSearchParams(u.split('#',1)[0].replace(/^[^?]*/,'')).get(k)"
                      "?" "?'')(routeTop()[2],"));
        TRY(web_emit_value(plan_value_str(term->query), out, error));
        put_byte(out, ')');
        break;
    case LAUNCH_SET_LAUNCH_EQ:
        put_byte(out, '(');
        TRY(launch_js(term->eq.left, out, error));
        put(out, TEXT("==="));
        TRY(launch_js(term->eq.right, out, error));
        put_byte(out, ')');
        break;
    case LAUNCH_SET_LAUNCH_NOT:
        if (term->not->kind == LAUNCH_SET_LAUNCH_EQ) {
            put_byte(out, '(');
            TRY(launch_js(term->not->eq.left, out, error));
            put(out, TEXT("!=="));
            TRY(launch_js(term->not->eq.right, out, error));
            put_byte(out, ')');
            break;
        }
        put(out, TEXT("(!"));
        TRY(launch_js(term->not, out, error));
        put_byte(out, ')');
        break;
    case LAUNCH_SET_LAUNCH_IF:
        put_byte(out, '(');
        TRY(launch_js(term->if_.condition, out, error));
        put_byte(out, '?');
        TRY(launch_js(term->if_.yes, out, error));
        put_byte(out, ':');
        TRY(launch_js(term->if_.no, out, error));
        put_byte(out, ')');
        break;
    case LAUNCH_SET_LAUNCH_RECORD:
        put_byte(out, '[');
        EACH (field, term->record) {
            if (field != term->record.at)
                put_byte(out, ',');
            TRY(launch_js(&field->second, out, error));
        }
        put_byte(out, ']');
        break;
    case LAUNCH_SET_LAUNCH_OPT_SOME:
        return launch_js(term->opt_some, out, error);
    }
    return true;
}

static bool launch_argument(const struct launch_set_launch *term, enum type_kind kind,
                            struct builder *out, struct slice *error) {
    bool literal = term->kind == LAUNCH_SET_LAUNCH_LITERAL;
    bool number = kind == TYPE_KIND_NUMBER && !(literal && term->literal.kind == PLAN_VALUE_NUMBER);
    bool truth = kind == TYPE_KIND_BOOL && !(literal && term->literal.kind == PLAN_VALUE_BOOL)
                 && term->kind != LAUNCH_SET_LAUNCH_EQ && term->kind != LAUNCH_SET_LAUNCH_NOT;
    if (number || truth)
        put(out, number ? TEXT("Number(") : TEXT("("));
    TRY(launch_js(term, out, error));
    if (number || truth)
        put(out, number ? TEXT(")") : TEXT(")==='true'"));
    return true;
}

struct launch_calls {
    struct builder calls, formatters;
    bool compares, reads_route;
};

static bool launch_script(struct web_projection *context, struct web_request_head *launch,
                          const struct launch_calls *rows, struct slice name, bool answers,
                          struct slice *error) {
    static const char template[] = {
#embed "../../../web/src/route-request-launch.js"
    };
    struct slice boot = {template, sizeof template};
    const struct slice_u32_pair markers[] = {
        {TEXT("/*work{*/"), 8}, {TEXT("/*}work*/"), 8},
        {TEXT("/*args{*/"), 2}, {TEXT("/*}args*/"), 2},
        {TEXT("/*settle{*/"), 1}, {TEXT("/*}settle*/"), 1},
        {TEXT("/*sent{*/"), 2}, {TEXT("/*}sent*/"), 2},
        {TEXT("/*rest{*/"), 1}, {TEXT("/*}rest*/"), 1},
        {TEXT("/*}else{*/"), 14}
    };
    for (size_t i = 0; i < sizeof markers / sizeof markers[0]; i++) {
        if (slice_count(boot, markers[i].first) != markers[i].second) {
            *error = format("Restore the launch alternatives: {}", markers[i].first);
            return false;
        }
    }
    bool development = web_development(context);
    TRY(web_alternative(&boot, TEXT("work"), development, error));
    TRY(web_alternative(&boot, TEXT("sent"), answers, error));
    TRY(web_alternative(&boot, TEXT("rest"), answers, error));
    TRY(web_alternative(&boot, TEXT("settle"), launch->startup, error));
    TRY(web_alternative(&boot, TEXT("args"), rows->compares, error));
    if (answers)
        boot = slice_replace(boot, TEXT("/*plan*/"), format("\"{}\"", launch->digest));
    boot = slice_replace(boot, TEXT("/*decode*/"), TEXT("codec,$encode,$jsonNumber,$headers,"
                                                       "$served:typeof $served==='function'?$served:null,"));
    boot = slice_replace(boot, TEXT("urlEncode,"), TEXT(""));
    struct builder out = {};
    put(&out, TEXT("(()=>{"));
    // The shared URL codec calls into the active session before each navigation.
    if (context->route_history)
        put(&out, TEXT("function routeCapture(){codec.capture()}"));
    web_route_codec(context, &out);
    put(&out, TEXT("const {routeRows,paramNames,routeURL,routePathname}=codec;"));
    web_request_formatters(context->plan, &out);
    put(&out, TEXT("function fetchRequest(request,controller,forced,referrer){"));
    if (plan_has_timeouts(context->plan)) {
        put(&out, TEXT("if(request.timeout){const at=Date.now()+request.timeout,"
                       "end=()=>controller.abort(new DOMException('the request took too long','TimeoutError'));"));
        put(&out, development ? TEXT("(globalThis.exactDeadline??setTimeout)") : TEXT("setTimeout"));
        put(&out, TEXT("(()=>Date.now()-at>100?setTimeout(end,1000):end(),request.timeout);}"));
    }
    put(&out, TEXT("const options={method:request.method,headers:request.headers,body:request.body||undefined,"
                   "signal:controller.signal,redirect:'error',credentials:'omit',referrer};"
                   "if(request.method==='GET')options.cache=forced?'reload':'default';"));
    if (launch->startup) {
        struct slice response = {};
        TRY(web_request_response(context->plan, &response, error));
        put(&out, TEXT("return fetch(request.url,options)"));
        put(&out, response);
    } else {
        put(&out, TEXT("const reply=fetch(request.url,options);reply.catch(()=>{});return reply;"));
    }
    put(&out, TEXT("}const formatters={"));
    put(&out, built(&rows->formatters));
    put(&out, TEXT("},requestArgs=Symbol();"));
    put(&out, boot);
    put(&out, TEXT("if(entry?.row.name!=="));
    TRY(web_emit_value(plan_value_str(name), &out, error));
    if (development)
        put(&out, TEXT("||globalThis.exactSessionCold"));
    put(&out, TEXT("||!launchEntry||launchEntry.getState()?.router)return;"));
    if (rows->reads_route) {
        put(&out, TEXT("const top=[,"));
        TRY(web_emit_value(plan_value_str(name), &out, error));
        put(&out, TEXT(",entry.url,,paramNames.map(n=>entry.params[n])],routeTop=()=>top;"));
    }
    put(&out, TEXT("try{for(const send of ["));
    put(&out, built(&rows->calls));
    put(&out, TEXT("])send?.();}catch{"));
    if (development)
        put(&out, TEXT("work.caught++"));
    put(&out, TEXT("}})();"));
    struct slice js = built(&out);
    if (slice_contains(slice_ascii_lower(js), TEXT("</script"))) {
        *error = TEXT("Unsafe inline script terminator");
        return false;
    }
    launch->script = format("<script data-exact-route-requests>{}</script>", js);
    return true;
}

static bool gate_open(const struct launch_set_launch *gate, struct slice name, struct u16_set own,
                      bool known) {
    struct launch_set_launch term = launch_set_launch_clone(gate);
    if (known)
        on_route(&term, own);
    struct plan_value_option value = at(&term, name, nullptr);
    return !value.some || value.value.kind != PLAN_VALUE_BOOL || value.value.bool_;
}

static bool initial_read(const struct web_projection *context, const struct web_requests *requests,
                         struct slice name) {
    struct u16_set own = {};
    bool known = false;
    EACH (row, context->plan->routes) {
        if (!row->notfound && slice_equal(plan_str(context->plan, row->name), name)) {
            known = true;
            own = own_params(&context->launch.first.tables->table.table, (uint32_t)(row - context->plan->routes.at));
            break;
        }
    }
    EACH (row, requests->refused)
        if (!row->third.some || gate_open(&row->third.value, name, own, known))
            return true;
    EACH (row, requests->rows)
        if (gate_open(&row->gate, name, own, known))
            return true;
    return false;
}

bool web_request_document(struct web_projection *context, struct web_requests *requests,
                          struct slice *error) {
    context->early = nullptr;
    if (requests->answers && !requests->digest.length) {
        struct slice bytes;
        TRY(web_release_plan(context, &bytes, error));
        struct builder encoded = {};
        put(&encoded, TEXT("exact-web-kept-v1\0"));
        put(&encoded, bytes);
        struct u8_x32 hash = sha256(built(&encoded));
        requests->digest = hex_text(hash.at, 6);
    }
    if (!requests->rows.count && !requests->digest.length && !requests->large)
        return true;
    const struct plan *plan = context->plan;
    const struct plan_value *top = core_route_routes_top_entry(&context->launch.first, &context->launch.second);
    if (!top || top->kind != PLAN_VALUE_RECORD) {
        *error = TEXT("The early request needs a route entry");
        return false;
    }
    if (top->record.count < 2 || top->record.at[1].kind != PLAN_VALUE_STR) {
        *error = TEXT("The early request needs a route name");
        return false;
    }
    struct slice name = top->record.at[1].str;
    bool read = (requests->large || requests->answers) && initial_read(context, requests, name);
    struct web_request_head launch = {
        .digest = requests->digest,
        .startup = !web_development(context) && requests->large && read,
        .dormant = !read && requests->answers
                   && requests->rows.count + requests->refused.count == plan->resources.count,
    };
    if (launch.startup || launch.digest.length)
        context->early = BOX(launch);
    if (!requests->rows.count)
        return true;
    uint32_t route = entry_route(plan, name, requests->large);
    if (route == UINT32_MAX)
        return true;
    struct u32_set allowed = {};
    bool guarded = false, early = false;
    EACH (guard, plan->route_guards) {
        if (guard->route != route)
            continue;
        guarded = true;
        EACH (id, plan_route_guard_resources(plan, guard))
            u32_set_add(&allowed, *id);
    }
    struct u16_set own = own_params(&context->launch.first.tables->table.table, route);
    struct slice_set origins = {};
    struct launch_calls rows = {};
    launch.constant = true;
    EACH (row, requests->rows) {
        launch.constant &= row->gate.kind == LAUNCH_SET_LAUNCH_LITERAL;
        EACH (arg, row->args)
            launch.constant &= arg->second.kind == LAUNCH_SET_LAUNCH_LITERAL;
        struct launch_set_launch gate = launch_set_launch_clone(&row->gate);
        on_route(&gate, own);
        struct plan_value_option decision = at(&gate, name, nullptr);
        if (decision.some && decision.value.kind == PLAN_VALUE_BOOL && !decision.value.bool_)
            continue;
        uint32_t index = 0;
        while (index < plan->resources.count
               && !slice_equal(plan_str(plan, plan->resources.at[index].name), row->resource))
            index++;
        if (index == plan->resources.count) {
            *error = TEXT("A launch row names a resource");
            return false;
        }
        if (index >= requests->first_page || (guarded && !u32_set_has(allowed, index)))
            continue;
        const struct fetches_row *fetch = plan_fetch_named(plan, row->source);
        if (!fetch) {
            *error = TEXT("A launch row names a declared source");
            return false;
        }
        if (!supported(plan, fetch))
            return true;
        if (origins.count < 2 && (slice_starts(row->origin, TEXT("https://"))
                                  || slice_starts(row->origin, TEXT("http://"))))
            slice_set_add(&origins, row->origin);
        uint32_t source = (uint32_t)(fetch - plan->fetches.at);
        if (u32_set_add(&launch.formatters, source)) {
            put_format(&rows.formatters, "{}:", source);
            TRY(web_request(plan, fetch, &rows.formatters, error));
            put_byte(&rows.formatters, ',');
        }
        bool selected = !plan->resources.at[index].placeholder.some;
        bool conditional = !decision.some || decision.value.kind != PLAN_VALUE_BOOL;
        if (conditional) {
            rows.reads_route = true;
            put_byte(&rows.calls, '(');
            TRY(launch_js(&gate, &rows.calls, error));
            put(&rows.calls, TEXT(")?"));
        }
        if (selected)
            put_format(&rows.calls, "start({},{},[", index, source);
        else if (web_development(context))
            put_format(&rows.calls, "void (work.prepared++,formatters[{}]([", source);
        else
            put_format(&rows.calls, "void formatters[{}]([", source);
        struct source_params_range params = plan->sources.at[fetch->source].params;
        for (uint32_t i = 0; i < row->args.count; i++) {
            const struct launch_set_launch *arg = &row->args.at[i].second;
            rows.reads_route |= arg->kind != LAUNCH_SET_LAUNCH_LITERAL;
            enum type_kind kind = TYPE_KIND_STRING;
            if (i < params.len)
                kind = plan_type(plan, plan->source_params.at[params.start + i].ty)->kind;
            if (i)
                put_byte(&rows.calls, ',');
            TRY(launch_argument(arg, kind, &rows.calls, error));
        }
        put(&rows.calls, !selected && web_development(context) ? TEXT("]))") : TEXT("])"));
        put(&rows.calls, conditional ? TEXT(":null,") : TEXT(","));
        rows.compares |= selected && row->args.count;
        early |= selected;
    }
    if (early) {
        struct builder out = {};
        EACH (origin, origins) {
            put(&out, TEXT("<link rel=\"preconnect\""));
            web_attribute(&out, TEXT("href"), *origin);
            put(&out, TEXT(" crossorigin>"));
        }
        launch.preconnect = built(&out);
        bool answers = launch.digest.length && plan->routes.at[route].render == RENDER_POLICY_REQUEST;
        TRY(launch_script(context, &launch, &rows, name, answers, error));
        context->early = BOX(launch);
    }
    return true;
}

void web_attach_launch(const struct web_projection *context, struct builder *out) {
    if (!web_launched(context))
        return;
    put(out, TEXT("const $launchScript=document.body.exactLaunchScript;"
                  "delete document.body.exactLaunchScript;let $launch=$launchScript.exactLaunch;"
                  "$launchScript.remove();const {$encode,$jsonNumber,$headers,$served,"
                  "fetchRequest:$fetchRequest,formatters:$formatters}=$launch;"));
    if (web_development(context))
        put(out, TEXT("document.body.routeRequestWork=$launch.work;"));
    if (!web_startup(context))
        put(out, TEXT("$launch.attach();queueMicrotask(()=>{$launch.retire();$launch=null});"));
}

void web_launch_take(const struct web_projection *context, struct builder *out) {
    if (!web_launched(context))
        return;
    if (web_startup(context))
        put(out, TEXT("$launch?.attach();"));
    put(out, TEXT("if($launch&&!req.module){req[$launch.requestArgs]=args;"));
    put_format(out, "const nav=state[{}],", context->plan->router.value);
    put(out, TEXT("url=nav[1].find(t=>t[0]===nav[0])[1].at(-1)[2],"
                  "held=$launch.take(resources.indexOf(row.family||row),req,forced,url);"
                  "if(held){entry=row.active=held.controller;req.early=held.reply}}"));
}

// web/src/request_answers.rs. A gate can open another request after a delivered value.
// Keep those jobs local until the last wave, then let the session ask for any missing URL.
struct failure_reader {
    const struct plan *plan;
    bool found;
};

static void failure_read(void *opaque, struct plan_code code) {
    struct failure_reader *read = opaque;
    if (read->found)
        return;
    EACH (step, bytecode_instructions(plan_code(read->plan, code)))
        if (step->ok && step->value.op == OPCODE_FAILURE_RESOURCE)
            read->found = true;
}

void web_request_answers(const struct web_projection *page, bool keyed, struct builder *out) {
    static const char template[] = {
#embed "../../../web/src/request-answers.js"
    };
    const struct plan *plan = page->plan;
    struct failure_reader read = {plan, false};
    plan_each_code(plan, failure_read, &read);
    put(out, TEXT("let $arriving;"
                  "function $pendingAnswers(jobs){for(const [row,job]of jobs){"
                  "if(!job){$arriving.delete(row);continue}let request;"
                  "try{request=row.request(job[0])}catch{}"
                  "const resource=resources.indexOf(row.family||row);"
                  "$arriving.set(row,{request,resource})}}"));
    struct slice source = {template, sizeof template};
    source = slice_replace(source, TEXT("/*plan*/"), format("sent?.exactPlan!==\"{}\"", page->early->digest));
    source = slice_replace(source, TEXT("routeTop()[2]"),
                           format("(n=>n[1].find(t=>t[0]===n[0])[1].at(-1)[2])(state[{}])", plan->router.value));
    source = slice_replace(source, TEXT("const answers=JSON.parse(arrived.textContent);"),
                           TEXT("let answers;try{answers=JSON.parse(arrived.textContent)}catch{return}"
                                "if(!answers||!Number.isSafeInteger(+sent.exactWaves)||+sent.exactWaves<0)return;"
                                "$arriving=new Map();"));
    source = slice_replace(source, TEXT("/*gates*/"), TEXT("$gates();"));
    source = slice_replace(source, TEXT("for(const row of resources){"), TEXT("for(const row of $arriving.keys()){"));
    source = slice_replace(source, TEXT("entry=row.active,id=row.family?" "?entry?.resource,reply=entry&&"),
                           TEXT("entry=$arriving.get(row),id=entry.resource,reply=entry.request?.url&&"));
    source = slice_replace(source, TEXT("decodeReply(entry,reply)"),
                           TEXT("$httpReply(reply,row.decode,row.source,entry.request.url)"));
    source = slice_replace(source, TEXT("/*failure*/"), read.found
        ? TEXT("if(reply.code&&answer.failure){answer.failure[0]=reply.code;answer.failure[2]=reply.reason;}")
        : TEXT(""));
    source = slice_replace(source, TEXT("/*guards*/"), keyed
        ? TEXT("if(!answer.failure)row.answered=row.key;$arriving.delete(row);if(row.family)$collect(row.family);")
        : TEXT("if(!answer.failure)row.answered=row.key;$arriving.delete(row);"));
    source = slice_replace(source, TEXT("/*settled*/"), keyed
        ? TEXT("for(const row of $arriving.keys()){row.enabled=undefined;row.pending=false;"
               "if(row.family)$collect(row.family)}$arriving=null;")
        : TEXT("for(const row of $arriving.keys()){row.enabled=undefined;row.pending=false}$arriving=null;"));
    put(out, source);
}

// The first browser task adopts the controls. A second task releases requests that
// still belong to an enabled row after that first paint and its input handlers.
void web_startup_begin(const struct web_projection *page, struct builder *out) {
    if (!web_startup(page))
        return;
    put(out, TEXT("let $cold;function startupBoundary(activate){"
                  "if(document.hidden||document.prerendering)return;"
                  "let resume=activate,timer=setTimeout(open),held,adoption;"
                  "const listener=new AbortController(),options={signal:listener.signal,capture:true};"));
    if (page->page.fields)
        put(out, TEXT("const back=activate&&performance.getEntriesByType('navigation')[0]?.type==='back_forward'"
                      "&&performance.now()+250;let ready;"
                      "if(back&&document.readyState!=='complete'){"
                      "const parsed=()=>setTimeout(()=>setTimeout(()=>{ready=true;open()}));"
                      "if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',parsed,"
                      "{once:true,signal:listener.signal});else parsed()}"));
    put(out, TEXT("function open(event){if(timer===null||document.hidden||event?.isTrusted===false)return;"));
    if (page->page.fields)
        put(out, TEXT("if(back&&!ready&&document.readyState!=='complete'&&performance.now()<back){"
                      "clearTimeout(timer);timer=setTimeout(open,back-performance.now());return}"));
    put(out, TEXT("if(activate&&adoption?.aborted===false&&!event?.persisted&&!held){"
                  "held=true;clearTimeout(timer);timer=setTimeout(open,250);return}"
                  "clearTimeout(timer);timer=null;listener.abort();resume()}"
                  "if(activate){globalThis.navigation?.addEventListener('navigate',e=>{adoption=e.signal},options);"
                  "for(const kind of ['pointerdown','keydown','click','submit'])addEventListener(kind,open,options)}"
                  "addEventListener('visibilitychange',open,options);addEventListener('pageshow',open,options);"
                  "return activate||new Promise(done=>resume=done)}"
                  "function activate(){try{$cold=startupBoundary();"));
}

void web_startup_end(const struct web_projection *page, struct builder *out) {
    if (!web_startup(page))
        return;
    put(out, TEXT("}finally{$cold=null;"));
    if (web_launched(page))
        put(out, TEXT("$launch.retire();$launch=null;"));
    put(out, TEXT("}}if(!startupBoundary(activate))activate();"));
}
