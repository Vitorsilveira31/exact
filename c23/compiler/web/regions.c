// web/src/region_tx.rs and regions/{eligibility,data_split}.rs
#include "../base/command.h"
#include "regions.h"
#include "account.h"
#include "development.h"
#include "emit-expr.h"
#include "head-policy.h"
#include "host-sources.h"
#include "region-wake.h"
#include "route-loading.h"
#include "route-requests.h"
#include "route-scroll.h"
#include "route-split.h"
#include "route-views.h"
#include "routes.h"
#include "sdui.h"
#include "webmcp.h"

struct web_regions {
    bool data, location, handlers, outside, cold, each, waived;
    bool deferred_navigation, capture;
    struct slice name, path, emitting, continuation, version, nav, press;
    struct slice_slice_map templates, visible, documents, boots;
    struct slice_slice_map activations, launches;
    struct slice_u32_map shapes;
};

struct slice web_region_version(const struct web_projection *context) {
    struct web_regions *r = context->regions;
    if (r && r->version.length)
        return r->version;
    struct u8_x32 hash = sha256(text_of_bytes(plan_encode(context->plan)));
    struct slice version = hex_text(hash.at, sizeof hash.at);
    if (r)
        r->version = version;
    return version;
}

bool web_regions_data(const struct web_projection *context) {
    return context->regions && context->regions->data;
}

bool web_region_language(const struct web_projection *context) {
    const struct plan *plan = context->plan;
    return context->regions && context->regions->capture && plan->locales.count > 1
           && (plan->locale.some || plan->format.some || web_clock_language(plan));
}

bool web_region_deferred_navigation(const struct web_projection *context) {
    return context->regions && context->regions->deferred_navigation;
}

struct slice web_region_press(const struct web_projection *context) {
    return context->regions ? context->regions->press : (struct slice){};
}

// An action outside the route arms can run from the cold document. A literal
// address needs the URL codec only when the user follows the first local link.
static bool static_navigation(const struct web_projection *context, const struct web_regions *r) {
    const struct plan *plan = context->plan;
    if (!r->outside || r->waived || r->location || r->each || plan->query_params.count
        || plan->route_params.count || web_route_windows(plan) || web_route_scroll_active(context)
        || !web_region_can_wait(context))
        return false;
    EACH (route, plan->routes)
        if (route->tab || route->notfound || slice_contains(plan_str(plan, route->pattern), TEXT("/:")))
            return false;
    EACH (binding, plan->bindings)
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_HREF)
            && !native_tables_literal_string(plan, binding->expr).some)
            return false;
    return true;
}

bool web_regions_static(const struct web_projection *context) {
    return context->regions && context->regions->cold;
}

struct slice web_region_name(const struct web_projection *context) {
    return context->regions ? context->regions->emitting : (struct slice){};
}

struct slice web_region_enter(struct web_projection *context, struct slice name) {
    struct slice last = web_region_name(context);
    if (context->regions)
        context->regions->emitting = name;
    return last;
}

struct weight {
    size_t rows, bytes;
    struct slice name;
    struct u32_set derives;
};

static void charge(const struct plan *plan, struct weight *w, struct plan_code code) {
    w->bytes += code.len;
    EACH (op, bytecode_instructions(plan_code(plan, code))) {
        if (!op->ok)
            continue;
        uint32_t id = op->value.args.at[0];
        if (op->value.op == OPCODE_STR)
            w->bytes += plan_str(plan, (struct str_id){id}).length;
        if (op->value.op == OPCODE_LOAD_DERIVE && !u32_set_has(w->derives, id)) {
            u32_set_add(&w->derives, id);
            charge(plan, w, plan_derive(plan, id)->body);
        }
    }
}

static bool worthwhile(const struct web_projection *context, struct web_regions *regions) {
    const struct plan *plan = context->plan;
    if (plan->regions.count < 2)
        return false;
    struct weight *weights = allocate(plan->regions.count * sizeof *weights);
    struct slice_set guarded = {};
    for (uint32_t i = 0; i < plan->regions.count; ++i) {
        const struct regions_row *region = plan_region(plan, i);
        regions->each |= region->kind == REGION_KIND_EACH;
        struct slice name = web_region_guard(context, region, nullptr);
        if (name.length) {
            if (region->arm.some) {
                uint32_t parent = plan_arm(plan, region->arm.value)->region;
                if (plan_region(plan, parent)->kind != REGION_KIND_EACH)
                    return false;
            }
            weights[i].name = name;
            slice_set_add(&guarded, name);
        }
        regions->location |= web_location_input(context, region->subject)
                             || web_location_input(context, region->key);
    }
    if (guarded.count < 2)
        return false;
    EACH (node, plan->nodes) {
        bool inside = false;
        struct u32_option arm = node->arm;
        while (arm.some) {
            uint32_t id = plan_arm(plan, arm.value)->region;
            arm = plan_region(plan, id)->arm;
            struct weight *w = &weights[id];
            if (!w->name.length)
                continue;
            inside = true;
            w->rows += 1 + node->bindings.len + node->handlers.len;
            EACH (binding, sites_node_bindings(plan, node))
                charge(plan, w, binding->expr);
        }
        for (uint32_t i = 0; i < node->handlers.len; ++i) {
            if (plan_handler(plan, node->handlers.start + i)->event == EVENT_KIND_NAVIGATE)
                continue;
            regions->handlers = true;
            regions->outside |= !inside;
        }
    }
    EACH (row, plan->regions) {
        struct u32_option arm = row->arm;
        while (arm.some) {
            uint32_t id = plan_arm(plan, arm.value)->region;
            arm = plan_region(plan, id)->arm;
            if (weights[id].name.length) {
                charge(plan, &weights[id], row->subject);
                charge(plan, &weights[id], row->key);
            }
        }
    }
    size_t rows = 0, largest = 0;
    for (uint32_t i = 0; i < plan->regions.count; ++i) {
        if (weights[i].bytes >= 1200)
            return true;
        rows += weights[i].rows;
        if (weights[i].rows > largest)
            largest = weights[i].rows;
    }
    if (rows - largest >= 80)
        return true;
    // A required view may waive only the weight test, and only after the
    // publisher has ruled out the data splitter (LLP 1177.022.000 D4).
    if (context->separate.count) {
        EACH (handler, plan->handlers)
            if (handler->event == EVENT_KIND_HEIGHTRELEASE)
                return false;
        EACH (s, plan->strings)
            if (slice_contains(*s, TEXT("/*tx.region.boot*/")) || slice_contains(*s, TEXT("/*tx.region.val*/"))
                || slice_contains(*s, TEXT("/*tx.cold.nav*/")))
                return false;
        regions->waived = true;
    }
    return false;
}

// A request page with literal scalar state can defer its session even if the
// route arms are small. The press loader cannot replay other input or commands.
static bool scalar_request(const struct web_projection *context) {
    const struct plan *plan = context->plan;
    if (!web_region_can_wait(context))
        return false;
    EACH (slot, plan->slots) {
        if (slot->persist || slot->owner.some)
            return false;
        if (slot == plan_slot(plan, plan->router.value))
            continue;
        enum type_kind kind = plan_type(plan, slot->ty)->kind;
        if ((kind != TYPE_KIND_NUMBER && kind != TYPE_KIND_BOOL && kind != TYPE_KIND_STRING)
            || !unsettled_is_literal(plan, plan_code(plan, slot->init)))
            return false;
    }
    EACH (handler, plan->handlers)
        if (handler->event != EVENT_KIND_NAVIGATE && handler->event != EVENT_KIND_PRESS)
            return false;
    EACH (action, plan->actions)
        EACH (step, bytecode_input_instructions(plan, plan_code(plan, action->body)))
            if (!step->ok || step->value.op == OPCODE_COMMAND)
                return false;
    return true;
}

void web_regions_prepare(struct web_projection *context, struct slice_slice_pair_list pages,
                         bool wrote_notfound) {
    const struct plan *plan = context->plan;
    bool shell = context->client_shell;
    if (!plan->router.some || plan->routes.count < 2 || (!shell && pages.count < 2)
        || context->split || context->snapshot || context->drawings || context->worlds
        || web_account_declared(plan) || plan_has_dials(plan)
        || context->window_mode || web_sdui_used(plan) || web_development(context) || web_tools_enabled(context))
        return;
    if (context->manifest) {
        const struct json *reader = json_get(&context->manifest->json, TEXT("web_live_markdown"));
        if (reader && reader->kind == JSON_BOOL && reader->boolean)
            return;
    }
    struct web_regions regions = {};
    uint32_t routes = 0;
    bool request = false, enumerated = false, fallback = false;
    EACH (route, plan->routes) {
        routes += !route->notfound;
        fallback |= route->notfound;
        enumerated |= slice_equal(plan_str(plan, route->pages), STATIC_PAGES);
        request |= route->render == RENDER_POLICY_REQUEST;
    }
    bool tx = context->route_history && !plan->route_guards.count && !plan->redirects.count
              && !web_route_moves_without_link(plan);
    bool navigate = core_plan_binds_property(plan, GENERATED_PROP_ID_HREF);
    EACH (handler, plan->handlers)
        navigate |= handler->event == EVENT_KIND_NAVIGATE;
    EACH (slot, plan->slots)
        tx &= !slot->owner.some;
    bool local = (shell || !plan->resources.count) && (routes >= 8 || (enumerated && plan->slots.count > 1));
    bool data = plan->mutations.count || (!request && (local || web_route_addressed(plan)));
    if (request && tx && navigate && web_history_stacks(plan))
        data = true;
    bool shares = shell ? routes >= 2 && context->route_history
                        : routes >= 2 || enumerated || (fallback && !wrote_notfound);
    bool weighted = tx && navigate && !shell && worthwhile(context, &regions);
    if (weighted || (regions.waived && !(data && shares))) {
        EACH (binding, plan->bindings)
            regions.location |= web_location_input(context, binding->expr);
        regions.outside |= plan->timers.count || plan->resources.count || plan->mutations.count;
        if (static_navigation(context, &regions)) {
            regions.data = request;
            regions.deferred_navigation = !request;
            regions.capture = request;
            EACH (handler, plan->handlers)
                if (handler->event != EVENT_KIND_NAVIGATE && handler->event != EVENT_KIND_PRESS)
                    regions.capture = false;
        }
        context->regions = BOX(regions);
    } else if (data && shares) {
        regions.data = true;
        context->regions = BOX(regions);
    } else if (request && tx && navigate && !shell && scalar_request(context)) {
        regions.data = true;
        regions.capture = true;
        context->regions = BOX(regions);
    }
}

bool web_regions_document(const struct web_projection *context, struct slice file) {
    return context->regions && slice_slice_map_has(context->regions->documents, file);
}

// An unlisted query has the same initial markup as its concrete page. Both
// need an activation and a policy when the publisher links the regions.
void web_region_query_shell(struct web_projection *context, struct slice page, struct slice shell) {
    struct web_regions *r = context->regions;
    if (!r)
        return;
    struct slice_slice_map *tables[] = {&r->documents, &r->activations, &r->launches, &r->boots};
    for (size_t i = 0; i < sizeof tables / sizeof tables[0]; ++i) {
        const struct slice *value = slice_slice_map_get(*tables[i], page);
        if (value)
            slice_slice_map_put(tables[i], shell, *value);
    }
}

void web_regions_launch(struct web_projection *context, struct slice path) {
    struct web_regions *r = context->regions;
    if (!r)
        return;
    const struct plan *plan = context->plan;
    r->path = path;
    r->name = (struct slice){};
    r->cold = false;
    EACH (route, plan->routes) {
        struct slice name = plan_str(plan, route->name);
        if (!web_route_entry(context, name))
            continue;
        r->name = name;
        bool prerender = route->render == RENDER_POLICY_BUILD && plan_str(plan, route->pages).length;
        r->cold = !r->data && !r->location && !r->outside
                  && (route->notfound || (prerender && !r->handlers));
        break;
    }
}

static struct slice script_file(struct web_projection *context, struct slice source) {
    struct u8_x32 hash = sha256(source);
    struct slice digest = {(const char *)hash.at, sizeof hash.at};
    struct slice path = format("regions/{}.js", base64_text(digest, BASE64_WEB_BARE));
    slice_slice_map_put(&context->assets.files, path, source);
    return path;
}

void web_region_navigation(struct web_projection *context, struct builder *out) {
    static const char verified[] = {
#embed "../../../web/src/region-verified.js"
    };
    struct web_regions *r = context->regions;
    if (!r->nav.length) {
        struct builder source = {};
        put(&source, TEXT("export default function(routeCapture){"));
        web_route_codec(context, &source);
        put(&source, TEXT("return codec}"));
        r->nav = script_file(context, built(&source));
    }
    struct u8_x32 hash = sha256(*slice_slice_map_get(context->assets.files, r->nav));
    struct slice digest = {(const char *)hash.at, sizeof hash.at};
    put_format(out, "const regionNavPath={};", json_print(json_text(r->nav)));
    put(out, TEXT("let codec,navLoad,navSequence=0;const loadNav=(()=>{"));
    put(out, (struct slice){verified, sizeof verified});
    put(out, TEXT("return ()=>navLoad?" "?=verifiedRegion(regionNavPath,"));
    put(out, json_print(json_text(format("sha256-{}", base64_text(digest, BASE64_STANDARD)))));
    put(out, TEXT(").then(m=>codec=m.default(routeCapture)).catch(error=>{navLoad=null;throw error})})();"
                  "if(location.search)history.replaceState(history.state,'',location.pathname+location.hash);"));
}

void web_region_template(struct web_projection *context, struct slice name, struct slice path) {
    struct web_regions *r = context->regions;
    if (r && !slice_slice_map_has(r->templates, name))
        slice_slice_map_put(&r->templates, name, path);
}

void web_region_visible(struct web_projection *context, struct slice name, size_t start) {
    struct web_regions *r = context->regions;
    if (!r || !name.length || slice_slice_map_has(r->visible, name))
        return;
    slice_slice_map_put(&r->visible, name, slice_from(built(&context->page.markup), start));
}

bool web_region_activation(struct web_projection *context, struct slice script, bool *linked, struct slice *error) {
    struct web_regions *r = context->regions;
    if (!r)
        return true;
    if (r->data) {
        struct builder initial = {};
        TRY(web_emit_value(context->launch.second, &initial, error));
        slice_slice_map_put(&r->activations, r->path, script);
        slice_slice_map_put(&r->launches, r->path, built(&initial));
        *linked = true;
    } else if (!r->deferred_navigation && !r->waived && !r->location && !r->each && web_region_can_wait(context)) {
        if (!r->handlers || (r->outside && script.length >= 16000)) {
            struct slice source = web_region_module(context, script);
            struct slice file = script_file(context, source);
            slice_slice_map_put(&r->boots, r->path, file);
            struct u8_x32 hash = sha256(source);
            struct slice digest = {(const char *)hash.at, sizeof hash.at};
            web_region_wake(context, file, format("sha256-{}", base64_text(digest, BASE64_STANDARD)), true);
            *linked = true;
        } else if (script.length >= 24000 && !slice_contains(slice_ascii_lower(script), TEXT("</script"))) {
            web_region_lazy(context, script);
            *linked = true;
        }
    }
    slice_slice_map_put(&r->documents, r->path, r->name);
    return true;
}

static struct json url(struct slice path) {
    return json_text(format("/{}", path));
}

// Group by emitted program so parameter documents that differ only in their initial
// stack load the same module. A route can also have different cold shapes.
static struct slice data_template(struct web_projection *context, struct slice name) {
    struct web_regions *r = context->regions;
    struct builder module = {};
    web_data_exports(context, name, &module);
    if (web_shell_views(context))
        return script_file(context, module.length ? built(&module) : TEXT("export const views={};"));
    struct slice_u32_map bodies = {};
    EACH (doc, r->documents) {
        if (!slice_equal(doc->value, name))
            continue;
        struct slice body = *slice_slice_map_get(r->activations, doc->key);
        bool fresh;
        uint32_t *shape = slice_u32_map_entry(&bodies, body, &fresh);
        if (fresh)
            *shape = bodies.count - 1;
        slice_u32_map_put(&r->shapes, doc->key, *shape);
    }
    if (!bodies.count)
        return module.length ? script_file(context, built(&module)) : (struct slice){};
    put(&module, TEXT("export default function($initialRoute,shape,$routeView){"));
    EACH (body, bodies) {
        if (bodies.count > 1)
            put_format(&module, "if(shape==={}){{", body->value);
        put(&module, body->key);
        if (bodies.count > 1)
            put_byte(&module, '}');
    }
    put_byte(&module, '}');
    return script_file(context, built(&module));
}

static struct slice shell_launch(struct web_projection *context, struct slice path, struct slice paths) {
    const struct web_regions *r = context->regions;
    struct slice initial = *slice_slice_map_get(r->launches, path);
    struct builder setup = {};
    put_format(&setup, "<script>{{const regionContinuation={};const regionPaths={};",
               json_print(json_text(r->continuation)), slice_replace(paths, TEXT("<"), TEXT("\\u003c")));
    if (web_launched(context))
        put(&setup, TEXT("const codec=document.body.exactLaunchScript.exactLaunch.codec;"));
    else {
        put(&setup, TEXT("function routeCapture(){codec.capture?.()}"));
        web_route_codec(context, &setup);
    }
    put(&setup, TEXT("const opening=()=>{const d=codec.routeURL(location.protocol==='file:'?'/':"
                     "location.pathname+location.search,true),names=new Set([d.row.name]);"));
    bool stack = false;
    for (uint32_t i = 0; i < context->plan->regions.count; ++i) {
        const struct web_scope row = {.region = {true, i}};
        stack |= web_stack_region(context->plan, &row);
    }
    if (stack) {
        put(&setup, TEXT("const rows=codec.routeRows;for(let p=d.row.notfound?"
                         "rows.find(x=>!x.notfound&&x.parent===null):rows[d.row.parent];p;p=rows[p.parent]){"));
        if (context->reserve_literals)
            put(&setup, TEXT("if(p.parts.some(k=>k.startsWith(':')))try{codec.routePathname(p,d.params)}catch{continue}"));
        put(&setup, TEXT("names.add(p.name)}"));
    }
    put(&setup, TEXT("return [...names]};"));
    struct slice start = format("Promise.resolve().then(()=>Promise.all([import(regionContinuation),"
                                "...opening().map(n=>import(regionPaths[n]))])).then(([m,...pages])=>"
                                "()=>m.default({},codec,regionPaths,pages))", initial);
    struct slice launch = web_region_capture(context, start), rest;
    if (!slice_strip_prefix(launch, TEXT("<script>{"), &rest))
        UNREACHABLE("region capture script");
    put(&setup, rest);
    return built(&setup);
}

static struct slice data_launch(struct web_projection *context, struct slice path, struct slice name,
                                struct slice paths) {
    if (web_shell_views(context))
        return shell_launch(context, path, paths);
    const struct web_regions *r = context->regions;
    uint32_t index = *slice_u32_map_get(r->shapes, path);
    struct slice initial = *slice_slice_map_get(r->launches, path);
    // Start both requests while parsing the document. The continuation's import
    // then reuses the module already loaded for the initial route.
    struct slice page = *slice_slice_map_get(r->templates, name);
    if (r->capture) {
        struct slice start = format("press().then(m=>m.default({},{},{},{}))",
                                    json_print(json_text(page)), json_print(json_text(name)), initial, index);
        return web_region_capture(context, start);
    }
    struct slice start = format("Promise.all([import({}),import({})]).then(([m])=>m.default({},{},{}))",
                                json_print(json_text(r->continuation)), json_print(json_text(page)),
                                json_print(json_text(name)), initial, index);
    struct slice script = web_region_capture(context, start);
    if (context->client_shell) {
        struct slice tail;
        if (slice_strip_prefix(script, TEXT("<script>{"), &tail))
            script = format("<script>{{const regionContinuation={};const regionPaths={};{}",
                            json_print(json_text(r->continuation)), paths, tail);
    }
    return script;
}

// The cold listener can fetch the destination while the user holds a link.
// Keep the route order and encoded segment boundaries of the main router.
static struct slice press_module(struct web_projection *context) {
    const struct web_regions *r = context->regions;
    const struct plan *plan = context->plan;
    struct json_list rows = {};
    struct json missing = json_null();
    EACH (route, plan->routes) {
        const struct slice *file = slice_slice_map_get(r->templates, plan_str(plan, route->name));
        if (!file)
            continue;
        if (route->notfound) {
            missing = json_text(*file);
            continue;
        }
        struct json_list parts = {};
        EACH (part, slice_split(plan_str(plan, route->pattern), TEXT("/")))
            PUSH(&parts, slice_starts(*part, TEXT(":")) ? json_null() : json_text(*part));
        PUSH(&rows, JSON_LIST(json_array(parts), json_text(*file)));
    }
    struct builder out = {};
    // The static host reads the continuation from the first statement alone.
    put_format(&out, "const regionContinuation={};const rows={},missing={};",
               json_print(json_text(r->continuation)), json_print(json_array(rows)), json_print(missing));
    put(&out, TEXT("export default async function(page,name,initial,shape){"
                   "const [m]=await Promise.all([import(regionContinuation),import(page)]);"
                   "return m.default(name,initial,shape)}"
                   "export function request(path){let parts;try{parts=path.split('/').map(decodeURIComponent)}"
                   "catch{return}const file=rows.find(([p])=>p.length===parts.length&&"
                   "p.every((s,i)=>s===null||s===parts[i]))?.[1]||missing;"
                   "if(file)return import(file)}"
                   "export function listen(r,local,open){"
                   "function warm(e){if(!e.isTrusted||!e.isPrimary&&e.type==='pointerdown'||"
                   "e.type==='keydown'&&e.key!=='Enter'||navigator.connection?.saveData)return;"
                   "const a=e.target.closest?.('a[href]');"
                   "if(!a||a.origin!==location.origin||!local(e,a)||a.closest('[inert],[hidden]')||"
                   "!a.checkVisibility())return;request(a.pathname)?.catch(()=>{})}"
                   "function door(e){if(!r.isConnected||!e.canIntercept||e.hashChange"
                   "||e.downloadRequest!==null||e.navigationType==='reload')return;"
                   "if(e.navigationType==='traverse'){if(e.destination.sameDocument)open();return}"
                   "const a=e.sourceElement?.closest('a[href]');"
                   "if(!a||!r.contains(a)||!e.cancelable||a.origin!==location.origin"
                   "||a.href!==e.destination.url||!local(e,a))return;"
                   "e.preventDefault();open(a)}"
                   "const events=m=>{navigation[m]('navigate',door);r[m]('keydown',warm);r[m]('pointerdown',warm)};"
                   "events('addEventListener');return ()=>events('removeEventListener')}"));
    return built(&out);
}

static void integrity(const struct web_projection *context, struct json *map, struct slice path, bool single) {
    const struct slice *file = slice_slice_map_get(context->assets.files, path);
    struct u8_x32 hash = sha256(*file);
    struct slice digest = {(const char *)hash.at, sizeof hash.at};
    struct slice value = base64_text(digest, single ? BASE64_STANDARD : BASE64_WEB_BARE);
    json_set(map, format("/{}", path), json_text(format("sha256-{}", value)));
}

bool web_regions_publish(struct web_projection *context, struct slice *error) {
    struct web_regions *r = context->regions;
    if (!r || !r->documents.count)
        return true;
    const struct plan *plan = context->plan;
    struct json paths = json_object();
    EACH (route, plan->routes) {
        struct slice name = plan_str(plan, route->name);
        if (r->data) {
            struct slice file = data_template(context, name);
            if (!file.length)
                continue;
            json_set(&paths, name, json_text(file));
            web_region_template(context, name, file);
        } else if (!slice_slice_map_has(r->templates, name)) {
            const struct slice *markup = slice_slice_map_get(r->visible, name);
            struct slice raw = markup ? *markup : (struct slice){};
            struct slice source = format("export default function mount(t){{t.innerHTML={}}}", json_print(json_text(raw)));
            web_region_template(context, name, script_file(context, source));
        }
    }
    if (context->client_shell && r->templates.count) {
        const struct slice *home = slice_slice_map_get(r->templates, r->name);
        if (home) {
            struct slice entry = *home;
            EACH (route, plan->routes) {
                struct slice name = plan_str(plan, route->name);
                if (slice_slice_map_has(r->templates, name))
                    continue;
                web_region_template(context, name, entry);
                json_set(&paths, name, json_text(entry));
            }
        }
    }
    struct slice manifest = json_print(paths);
    if (web_shell_views(context)) {
        struct slice body = *slice_slice_map_get(r->activations, r->path);
        struct slice source = format("export default function($initialRoute,$shellCodec,regionPaths,pages){{"
                                     "const $openingViews=new Map(pages.flatMap(m=>Object.entries(m.views))),"
                                     "$routeView=(name,key)=>import(regionPaths[name]).then(m=>m.views[key]);{}}}", body);
        r->continuation = script_file(context, source);
    } else if (r->data) {
        struct slice extra = {};
        if (web_data_has_views(context, (struct slice){}))
            extra = web_region_language(context)
                        ? TEXT(",(name,key)=>import(regionPaths[name]).then(m=>{const v=m.views[key];"
                               "return Array.isArray(v)?'<div>'+v.join('</div><div>')+'</div>':v})")
                        : TEXT(",(name,key)=>import(regionPaths[name]).then(m=>m.views[key])");
        struct slice source = format("const regionPaths={};export default async function(name,initial,shape){{"
                                     "const page=await import(regionPaths[name]);return ()=>page.default(initial,shape{})}}",
                                     manifest, extra);
        r->continuation = script_file(context, source);
    }
    if (r->capture)
        r->press = script_file(context, press_module(context));
    struct json imports = OBJECT({TEXT("regions/"), json_text(TEXT("/regions/"))});
    struct json all = json_object();
    if (r->data)
        integrity(context, &all, r->continuation, false);
    if (r->capture)
        integrity(context, &all, r->press, false);
    if (r->nav.length)
        integrity(context, &all, r->nav, true);
    EACH (module, r->templates)
        integrity(context, &all, module->value, !r->data);
    EACH (doc, r->documents) {
        struct slice *html = slice_slice_map_get(context->assets.files, doc->key);
        uint32_t start = html ? slice_find(*html, TEXT("<title>"), 0) : NONE;
        uint32_t end = html ? slice_find(*html, TEXT("</body>"), 0) : NONE;
        if (start == NONE || end == NONE || end <= start) {
            *error = format("Missing the document for route {}", doc->value);
            return false;
        }
        struct json hashes = all;
        const struct slice *boot = slice_slice_map_get(r->boots, doc->key);
        if (boot) {
            hashes = json_object();
            integrity(context, &hashes, *boot, true);
        }
        struct slice map = json_print(OBJECT({TEXT("imports"), imports}, {TEXT("integrity"), hashes}));
        struct slice launch = r->data ? data_launch(context, doc->key, doc->value, manifest) : (struct slice){};
        *html = format("{}<script type=\"importmap\">{}</script>{}{}{}", slice_to(*html, start), map,
                       slice_range(*html, start, end), launch, slice_from(*html, end));
    }
    return true;
}

bool web_regions_finish(struct web_projection *context, struct web_build *build, struct slice *error) {
    struct web_regions *r = context->regions;
    if (!r || !r->documents.count)
        return true;
    const struct plan *plan = context->plan;
    struct json entries = json_object(), patterns = json_object(), templates = json_object(), policies = json_object();
    EACH (route, plan->routes) {
        struct slice name = plan_str(plan, route->name);
        json_set(&patterns, name, json_text(plan_str(plan, route->pattern)));
        const struct slice *path = slice_slice_map_get(r->templates, name);
        if (path)
            json_set(&templates, name, url(*path));
    }
    EACH (doc, r->documents) {
        const struct json *file = json_get(&templates, doc->value);
        if (!file)
            continue;
        struct json row = OBJECT({TEXT("route"), json_text(doc->value)}, {TEXT("template"), *file});
        if (r->data)
            json_set(&row, TEXT("press"), json_bool(r->capture));
        else
            json_set(&row, TEXT("single_session"), json_bool(true));
        const struct slice *boot = slice_slice_map_get(r->boots, doc->key);
        if (boot)
            json_set(&row, TEXT("boot"), url(*boot));
        json_set(&entries, doc->key, row);
        TRY(web_region_policy(context, doc->key, &policies, !r->data, error));
    }
    struct json info = OBJECT({TEXT("entries"), entries}, {TEXT("patterns"), patterns},
                              {TEXT("templates"), templates}, {TEXT("policies"), policies});
    if (r->data) {
        if (!r->capture)
            json_set(&info, TEXT("data"), json_bool(true));
        json_set(&info, TEXT("continuation"), url(r->continuation));
        json_set(&info, TEXT("press"), r->capture ? url(r->press) : json_null());
        json_set(&info, TEXT("shared_url"), json_null());
        if (context->client_shell)
            json_set(&info, TEXT("client_shell"), json_bool(true));
    } else
        json_set(&info, TEXT("single_session"), json_bool(true));
    build->regions = info;
    return true;
}
