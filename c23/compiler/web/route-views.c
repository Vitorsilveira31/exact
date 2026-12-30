// web/src/regions/data_arms.rs and the transactional route templates.
#include "route-views.h"
#include "action-body.h"
#include "regions.h"
#include "route-loading.h"
#include "routes.h"
#include "route-split.h"
#include "../base/command.h"

struct web_data_views {
    struct slice_json_map groups;
};

// Only a tab panel may wait for selection. A plain stack list can display every tab.
const struct web_scope *web_data_tab(const struct web_projection *context, const struct web_scope *row) {
    if (!web_regions_data(context) || context->client_shell || !row || !row->region.some)
        return nullptr;
    const struct plan *plan = context->plan;
    // A guard can admit a closed tab without selecting it. The outlet must
    // mount its newly admitted view and start that view's reads on this turn.
    EACH (guard, plan->route_guards)
        if (plan->routes.at[guard->route].tab)
            return nullptr;
    const struct regions_row *each = plan_region(plan, row->region.value);
    if (!web_route_panel(plan, each) || !web_stack_region(plan, row))
        return nullptr;
    EACH (op, bytecode_instructions(plan_code(plan, each->subject))) {
        if (!op->ok || op->value.op != OPCODE_LOAD_ITEM)
            continue;
        const struct web_scope *tab = row->caller;
        for (uint32_t i = 0; tab && i < op->value.args.at[0]; ++i)
            tab = tab->caller;
        return tab;
    }
    return nullptr;
}

bool web_inactive_tab(const struct web_projection *context, const struct web_scope *row) {
    const struct web_scope *tab = web_data_tab(context, row);
    return tab && tab->item.kind == PLAN_VALUE_RECORD && tab->item.record.count
           && tab->item.record.at[0].kind == PLAN_VALUE_STR && context->launch.second.kind == PLAN_VALUE_RECORD
           && !slice_equal(tab->item.record.at[0].str, context->launch.second.record.at[0].str);
}

struct slice web_view_route(const struct web_projection *context, const struct regions_row *row) {
    if (!web_regions_data(context))
        return web_route_guard(context, row);
    if (context->client_shell && !web_shell_views(context))
        return (struct slice){};
    struct slice name = web_region_guard(context, row, context->scope);
    if (!name.length || !context->actions || !context->actions->template)
        return name;
    // A visit template is cloned once per row. Keep every visit needed for its initial paint.
    if (context->launch.second.kind == PLAN_VALUE_RECORD) {
        const struct plan_value *nav = context->launch.second.record.at;
        const struct web_scope *scope = context->scope;
        while (scope && !web_stack_region(context->plan, scope))
            scope = scope->caller;
        bool panel = web_data_tab(context, scope) != nullptr;
        EACH (tab, nav[1].list) {
            if (panel && !slice_equal(tab->record.at[0].str, nav[0].str))
                continue;
            EACH (visit, tab->record.at[1].list)
                if (slice_equal(name, visit->record.at[1].str) && !web_route_entry(context, name))
                    return (struct slice){};
        }
    }
    return name;
}

bool web_data_has_views(const struct web_projection *context, struct slice name) {
    if (!context->route_views)
        return false;
    struct slice_json_map groups = context->route_views->groups;
    return name.length ? slice_json_map_has(groups, name) : groups.count != 0;
}

bool web_shell_views(const struct web_projection *context) {
    return context->client_shell && web_regions_data(context) && !context->plan->route_guards.count;
}

void web_data_exports(const struct web_projection *context, struct slice name, struct builder *module) {
    if (!web_data_has_views(context, name))
        return;
    const struct json *views = slice_json_map_get(context->route_views->groups, name);
    put(module, TEXT("export const views="));
    json_put(module, *views);
    put_byte(module, ';');
}

// Store runs of plain labels as their already-escaped text. Other elements
// need the full fragment, including the keys used to attach listeners.
static struct json labels(struct slice markup) {
    struct slice rest = markup;
    struct json_list lines = {};
    while (rest.length) {
        struct slice line;
        if (!slice_strip_prefix(rest, TEXT("<div>"), &rest)
            || !slice_split_once(rest, TEXT("</div>"), &line, &rest) || slice_contains(line, TEXT("<")))
            return json_text(markup);
        PUSH(&lines, json_text(line));
    }
    return json_array(lines);
}

static void capture(struct web_projection *context, struct slice name, struct slice key, struct slice markup) {
    if (!context->route_views)
        context->route_views = allocate(sizeof *context->route_views);
    bool inserted;
    struct json *views = slice_json_map_entry(&context->route_views->groups, name, &inserted);
    if (inserted)
        *views = json_object();
    json_set(views, key, web_region_language(context) ? labels(markup) : json_text(markup));
}

// Keep the handlers in their lexical scope. A module supplies the dormant DOM only
// when navigation selects it. The row retains its bindings when it moves in the stack.
bool web_deferred_view(struct web_projection *context, uint32_t id, uint32_t arm, struct slice name, bool visible,
                       bool (*emit)(void *, uint32_t, struct slice *), void *data, struct slice *error) {
    struct web_actions *live = context->actions;
    struct builder *dest[] = {&context->page.markup, &live->nodes, &live->bodies,
                              &live->listeners, &live->values, &live->updates};
    struct builder saved[6];
    for (uint32_t i = 0; i < 6; ++i) {
        saved[i] = *dest[i];
        *dest[i] = (struct builder){};
    }
    bool separate = web_regions_data(context);
    struct u32_set emitted = {};
    if (context->report)
        SWAP(&context->report->emitted, &emitted);
    struct slice previous = web_region_enter(context, name);
    struct slice root = live->root;
    if (visible)
        live->root = format("$root{}", id);
    bool ok = emit(data, arm, error);
    live->root = root;
    web_region_enter(context, previous);
    if (context->report)
        SWAP(&context->report->emitted, &emitted);
    struct slice part[6];
    for (uint32_t i = 0; i < 6; ++i) {
        part[i] = built(dest[i]);
        *dest[i] = saved[i];
    }
    if (!ok)
        return false;
    size_t bytes = 0;
    for (uint32_t i = 0; i < 6; ++i)
        bytes += part[i].length;
    bool required = slice_list_has(context->separate, name);
    // A pending language table can update the document while a link waits
    // for its target. Load the target through the same route transaction.
    bool inline_view = bytes < 1024 && !web_data_has_views(context, name) && !web_region_language(context);
    if (separate && !required && (!part[0].length || inline_view)) {
        if (visible)
            put_format(&live->nodes, "const $root{}={};", id, root);
        for (uint32_t i = 0; i < 6; ++i)
            put(dest[i], part[i]);
        if (context->report)
            EACH (site, emitted)
                u32_set_add(&context->report->emitted, *site);
        return true;
    }
    if (!part[0].length) {
        *error = format("Route {:?} has no view to load separately", name);
        return false;
    }
    context->page.deferred_views = true;
    live->child_handlers |= part[3].length != 0;
    if (separate) {
        struct u8_x32 hash = sha256(part[0]);
        struct slice key = hex_text(hash.at, sizeof hash.at);
        capture(context, name, key, part[0]);
        put_format(&live->nodes, "let view{};function load{}(){{const html=$view({},'{}');",
                   id, id, json_print(json_text(name)), key);
        if (visible) {
            // The shell carries the root markup for a direct visit. After the
            // first swap its branch lives in the template instead.
            put(&context->page.markup, part[0]);
            put_format(&live->nodes, "const $root{}=q{}?{}:r{}.content;if(!q{})", id, id, root, id, id);
        }
        put_format(&live->nodes, "r{}.innerHTML=html;", id);
    } else {
        struct slice source = format("export default function mount(t){{t.innerHTML={}}}",
                                     json_print(json_text(part[0])));
        struct u8_x32 hash = sha256(source);
        struct slice digest = {(const char *)hash.at, sizeof hash.at};
        struct slice file = format("regions/{}.js", base64_text(digest, BASE64_WEB_BARE));
        struct slice integrity = format("sha256-{}", base64_text(digest, BASE64_STANDARD));
        slice_slice_map_put(&context->assets.files, file, source);
        web_region_template(context, name, file);
        put_format(&live->nodes, "let view{};function load{}(){{$view('{}','{}')(r{});", id, id, file,
                   integrity, id);
    }
    put(&live->nodes, part[1]);
    put(&live->nodes, part[2]);
    put(&live->nodes, part[3]);
    put_format(&live->nodes, "return (s,b{})=>{{", id);
    put(&live->nodes, part[4]);
    put(&live->nodes, TEXT("return()=>{"));
    put(&live->nodes, part[5]);
    put(&live->nodes, TEXT("}}}"));
    put_format(&live->values, "if(b{}&&!view{})view{}=load{}();", id, id, id, id);
    put_format(&live->values, "const patch{}=view{}?.(s,b{});", id, id, id);
    put_format(&live->updates, "patch{}?.();", id);
    return true;
}

void web_view_runtime(const struct web_projection *context, struct builder *script) {
    if (!context->page.deferred_views)
        return;
    if (web_regions_data(context)) {
        put(script, web_shell_views(context) ? TEXT("const $views=$openingViews,") : TEXT("const $views=new Map,"));
        put(script, TEXT("$pendingViews=new Map;let $visit=0;"
                         "function $view(name,key){if($views.has(key))return $views.get(key);"
                         "if(!$pendingViews.has(key))$pendingViews.set(key,$routeView(name,key)"
                         ".then(text=>{if(typeof text!=='string')throw Error('Missing route view');"
                         "$views.set(key,text)}).finally(()=>$pendingViews.delete(key)));"
                         "throw {view:$views,ready:$pendingViews.get(key)}}"));
    } else {
        static const char verified[] = {
#embed "../../../web/src/region-verified.js"
        };
        put(script, (struct slice){verified, sizeof verified});
        put(script, TEXT("const $views=new Map,$pendingViews=new Map;let $visit=0;"
                          "function $view(file,integrity){const mount=$views.get(file);if(mount)return mount;"
                          "if(!$pendingViews.has(file))$pendingViews.set(file,verifiedRegion(file,integrity)"
                          ".then(m=>$views.set(file,m.default)).finally(()=>$pendingViews.delete(file)));"
                          "throw {view:$views,ready:$pendingViews.get(file)}}"));
    }
}
