// web/src/route_split.rs, resource.rs and route-sheet.js
#include "route-modal.h"
#include "action-body.h"
#include "emit-expr.h"
#include "route-split.h"
#include "routes.h"

static const struct bindings_row *prop(const struct plan *plan, uint32_t site, enum generated_prop_id name) {
    const struct nodes_row *node = &plan->nodes.at[site];
    for (uint32_t i = node->bindings.len; i-- > 0;) {
        const struct bindings_row *b = plan->bindings.at + node->bindings.start + i;
        if (bindings_row_is_prop(*b, name))
            return b;
    }
    return nullptr;
}

bool web_has_route_modal(const struct plan *plan) {
    if (!plan->router.some)
        return false;
    for (uint32_t i = 0; i < plan->nodes.count; ++i)
        if (web_split_pane(plan, i) && prop(plan, i, GENERATED_PROP_ID_NAVIGATION_PRESENTATION))
            return true;
    return false;
}

bool web_declared_sheets(const struct web_projection *context) {
    return context->declared_modals.count != 0;
}

static bool live_sheets(const struct web_projection *context) {
    return web_declared_sheets(context) && context->route_history;
}

static bool declared(const struct web_projection *context, struct slice name) {
    EACH (route, context->declared_modals)
        if (slice_equal(*route, name))
            return true;
    return false;
}

static double form_width(const struct plan *plan, uint32_t route) {
    EACH (size, plan->route_form_widths)
        if (size->route == route)
            return size->width;
    return 0;
}

static bool fitted(const struct plan *plan, uint32_t route) {
    struct slice_list stops = plan_sheet_stops(plan, plan->routes.at + route);
    return stops.count && slice_is(stops.at[0], "fit-content");
}

static bool resizable(const struct web_projection *context) {
    const struct plan *plan = context->plan;
    EACH (route, plan->routes)
        if (declared(context, plan_str(plan, route->name)) && plan_sheet_stops(plan, route).count > 1)
            return true;
    return false;
}

#define MODAL "[navigationpresentation=modal]"

struct slice web_sheet_selector(const struct web_projection *context) {
    const struct plan *plan = context->plan;
    if (!plan->router.some)
        return (struct slice){};
    EACH (binding, plan->bindings)
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_NAVIGATION_DETENT))
            return TEXT(MODAL);
    if (web_declared_sheets(context))
        return web_has_route_modal(plan)
                   ? TEXT(MODAL ":where([data-route-sheet],[data-sheet-width],[navigationdetent])")
                   : TEXT(MODAL);
    return plan->route_form_widths.count ? TEXT(MODAL ":where([data-sheet-width],[navigationdetent])")
                                         : (struct slice){};
}

void web_route_modal_style(struct web_projection *context) {
    struct slice selector = web_sheet_selector(context);
    if (!selector.length)
        return;
    static const char source[] = {
#embed "../../../web/src/route-sheet.css"
    };
    struct slice css = {source, sizeof source}, error = {};
    bool sheets = web_declared_sheets(context);
    if (!web_alternative(&css, TEXT("dialog"), sheets, &error))
        UNREACHABLE("route sheet style template");
    css = slice_replace(css, TEXT(MODAL), selector);
    if (!context->plan->route_form_widths.count)
        css = slice_replace(css, TEXT("var(--sheet-width,35rem)"), TEXT("35rem"));
    struct builder *out = &context->page.look_css;
    put(out, css);
    if (sheets) {
        static const char dialog[] = {
#embed "../../../web/src/route-dialog.css"
        };
        struct slice rules = {dialog, sizeof dialog};
        if (!web_alternative(&rules, TEXT("resize"), resizable(context), &error))
            UNREACHABLE("route dialog style template");
        put(out, rules);
        if (live_sheets(context))
            put(out, TEXT("dialog[open][data-route-sheet]{display:flex;flex-direction:column}"
                          "dialog[data-route-sheet]>[data-route-frame]{position:relative!important;"
                          "inset:auto!important;flex:1 1 auto;min-height:0}"));
    }
    struct slice_set seen = {};
    EACH (size, context->plan->route_form_widths) {
        struct slice width = format("{}", size->width);
        if (slice_set_add(&seen, width))
            put_format(out, "[data-sheet-width=\"{}\"]{{--sheet-width:{}px}}\n", width, width);
    }
}

static bool read_text(struct web_projection *context, const struct bindings_row *binding, struct slice *text,
                      struct slice *error) {
    if (!binding)
        return true;
    struct plan_value v;
    TRY(web_evaluate(context, binding->expr, &v, error));
    if (v.kind == PLAN_VALUE_STR)
        *text = v.str;
    return true;
}

static struct slice route_name(struct web_projection *context, struct slice key) {
    const struct plan_value *nav = &context->launch.second;
    if (nav->kind != PLAN_VALUE_RECORD || nav->record.count < 2)
        return (struct slice){};
    EACH (tab, nav->record.at[1].list)
        EACH (visit, tab->record.at[1].list) {
            struct u64_option id = core_route_visit_id(visit);
            if (id.some && slice_equal(format("{}", id.value), key))
                return visit->record.at[1].str;
        }
    return (struct slice){};
}

bool web_route_modal_attributes(struct web_projection *context, uint32_t site, struct builder *out,
                                struct slice *error) {
    const struct plan *plan = context->plan;
    if (!plan->router.some)
        return true;
    if (web_declared_sheets(context)) {
        struct slice back = {};
        TRY(read_text(context, prop(plan, site, GENERATED_PROP_ID_NAVIGATION_BACK), &back, error));
        if (back.length)
            web_attribute(out, TEXT("data-sheet-back"), back);
    }
    if (!web_split_pane(plan, site))
        return true;
    struct slice mode = {};
    TRY(read_text(context, prop(plan, site, GENERATED_PROP_ID_NAVIGATION_PRESENTATION), &mode, error));
    if (!slice_in(mode, "modal", "sheet", "fullscreen"))
        return true;
    put(out, TEXT(" data-route-modal=\"\""));
    if (slice_is(mode, "modal") && plan->route_form_widths.count) {
        const struct bindings_row *binding = prop(plan, site, GENERATED_PROP_ID_NAVIGATION_KEY);
        struct slice key = {};
        TRY(read_text(context, binding, &key, error));
        const struct web_scope *row = web_split_row(context, site);
        if (!row)
            row = web_visit_row(plan, context->scope, binding->expr);
        if (row) {
            struct u64_option id = core_route_visit_id(&row->item);
            if (id.some)
                key = format("{}", id.value);
        }
        struct slice name = route_name(context, key);
        for (uint32_t i = 0; i < plan->routes.count; ++i) {
            if (!slice_equal(plan_str(plan, plan->routes.at[i].name), name))
                continue;
            double width = form_width(plan, i);
            if (width > 0)
                web_attribute(out, TEXT("data-sheet-width"), format("{}", width));
            if (!prop(plan, site, GENERATED_PROP_ID_NAVIGATION_DETENT) && fitted(plan, i))
                web_attribute(out, TEXT("navigationdetent"), TEXT("fit-content"));
            break;
        }
    }
    if (!prop(plan, site, GENERATED_PROP_ID_ACCESSIBILITY_ROLE))
        put(out, TEXT(" role=\"dialog\" aria-modal=\"true\""));
    return true;
}

static bool binding_value(struct web_projection *context, const struct bindings_row *binding, uint32_t index,
                          struct builder *values, struct slice guard, struct slice *error) {
    web_action_depends(context, binding->expr, true);
    put_format(values, "const $mode{}=", index);
    if (guard.length)
        put_format(values, "{}?", guard);
    TRY(web_emit_expr(context, binding->expr, values, error));
    put(values, guard.length ? TEXT(":null;") : TEXT(";"));
    return true;
}

bool web_route_modal_binding(struct web_projection *context, uint32_t site,
                             const struct bindings_row *binding, uint32_t node, uint32_t value,
                             struct builder *values, struct builder *updates, struct slice guard,
                             struct slice *error) {
    const struct plan *plan = context->plan;
    bool sheets = live_sheets(context);
    const struct bindings_row *back = prop(plan, site, GENERATED_PROP_ID_NAVIGATION_BACK);
    if (back) {
        if (sheets) {
            TRY(binding_value(context, back, value, values, guard, error));
            if (guard.length)
                put_format(updates, "if({})", guard);
            put_format(updates, "n{}.dataset.sheetBack=$mode{};", node, value);
        }
        return true;
    }
    const struct bindings_row *mode = prop(plan, site, GENERATED_PROP_ID_NAVIGATION_PRESENTATION);
    if ((!mode && !sheets) || !web_split_pane(plan, site))
        return true;
    const struct web_scope *row = web_split_row(context, site);
    if (!row)
        row = web_visit_row(plan, context->scope, binding->expr);
    struct slice key = format("v{}", value);
    if (plan->route_splits.count && row && row->item_js.length)
        key = format("String({}[0])", row->item_js);
    if (guard.length)
        put_format(updates, "if({}){{", guard);
    if (mode) {
        TRY(binding_value(context, mode, value, values, guard, error));
        bool role = prop(plan, site, GENERATED_PROP_ID_ACCESSIBILITY_ROLE) != nullptr;
        bool infer = !prop(plan, site, GENERATED_PROP_ID_NAVIGATION_DETENT);
        put_format(updates, "$routeModal(n{},{},$mode{},{},{}", node, key, value, role, infer);
        if (plan->route_form_widths.count)
            put_format(updates, ",s[{}]", plan->router.value);
        put(updates, TEXT(");"));
    }
    struct slice_option literal = mode ? bindings_row_direct_text(*mode, plan) : (struct slice_option){};
    if (sheets && (row || context->depth) && (!mode || (literal.some && slice_is(literal.value, "modal"))))
        put_format(updates, "$sheetPanes.push([n{},{}]);", node, key);
    if (guard.length)
        put_byte(updates, '}');
    return true;
}

static struct slice inline_specs(struct json object) {
    return slice_replace(json_print(object), TEXT("<"), TEXT("\\u003c"));
}

static void modal_runtime(const struct web_projection *context, struct builder *out) {
    const struct plan *plan = context->plan;
    if (plan->route_form_widths.count) {
        struct json forms = json_object();
        for (uint32_t i = 0; i < plan->routes.count; ++i) {
            double width = form_width(plan, i);
            bool fit = fitted(plan, i);
            if (width > 0 || fit)
                json_set(&forms, format("${}", plan_str(plan, plan->routes.at[i].name)),
                         JSON_LIST(json_f64(width), json_bool(fit)));
        }
        put_format(out, "const $routeForms={};", inline_specs(forms));
    }
    put(out,
        TEXT("function $routeModal(node,key,mode,role,infer,nav){"
             "const shown=mode==='modal'||mode==='sheet'||mode==='fullscreen';"
             "if(shown)node.dataset.routeModal=key;else delete node.dataset.routeModal;"
             "if(!role){if(shown){node.setAttribute('role','dialog');node.setAttribute('aria-modal','true')}"
             "else{node.removeAttribute('role');node.removeAttribute('aria-modal')}}"));
    if (plan->route_form_widths.count)
        put(out,
            TEXT("const visit=$sheetVisit(nav,key),form=mode==='modal'&&visit&&$routeForms['$'+visit[1]];"
                 "if(form?.[0])node.dataset.sheetWidth=form[0];else delete node.dataset.sheetWidth;"
                 "if(infer){if(form?.[1])node.setAttribute('navigationdetent','fit-content');"
                 "else node.removeAttribute('navigationdetent')}"));
    put_byte(out, '}');
    if (context->route_history)
        put(out, TEXT("addEventListener('keydown',e=>{"
                      "if(e.key!=='Escape'||e.defaultPrevented||e._keyModal||"
                      "document.querySelector('dialog:modal,:popover-open'))return;"
                      "if(document.querySelector('[data-route-modal]:not([inert])')){"
                      "e.preventDefault();$routeModalBack()}});"));
}

static bool sheet_runtime(const struct web_projection *context, struct builder *out, struct slice *error) {
    const struct plan *plan = context->plan;
    struct json specs = json_object();
    for (uint32_t i = 0; i < plan->routes.count; ++i) {
        const struct routes_row *route = plan->routes.at + i;
        struct slice name = plan_str(plan, route->name);
        if (!declared(context, name))
            continue;
        double width = form_width(plan, i);
        json_set(
            &specs, format("${}", name),
            JSON_LIST(json_texts(plan_sheet_stops(plan, route)), width > 0 ? json_f64(width) : json_null()));
    }
    static const char source[] = {
#embed "../../../web/src/route-sheet.js"
    };
    struct slice script = {source, sizeof source};
    bool resize = resizable(context);
    bool claims = context->page.scroll.focus || context->page.scroll.select_text;
    TRY(web_alternative(&script, TEXT("focus-claim"), claims, error));
    // A field inside a closed dialog cannot become active until showModal.
    if (claims)
        script = slice_replace(script, TEXT("r._claim&&r.getRootNode().activeElement"),
                               TEXT("document.body._claim"));
    TRY(web_alternative(&script, TEXT("resize"), resize, error));
    TRY(web_alternative(&script, TEXT("submit"), false, error));
    script = slice_replace_first(script, TEXT("routeSheet(visit,row)"), TEXT("routeSheet(visit,row,nav)"));
    script = slice_replace_first(script, TEXT("[nav.stack,...(nav.tabs||[]).map(tab=>tab[1])]"),
                                 TEXT("nav[1].map(tab=>tab[1])"));
    script = slice_replace_first(script, TEXT("turn(()=>{nav=routeMove('back',nav);});"),
                                 TEXT("$routeModalBack();"));
    put_format(out, "const routeSheets={};", inline_specs(specs));
    put(out, script);
    // Template markers can stand between visits. Identify the page directly
    // under the open dialog by visit, independently of sibling order.
    put(out, TEXT("const $sheetPanes=[];"
                  "function $mountRouteSheets(nav){"
                  "if(!nav)return;const stack=nav[1].find(t=>t[0]===nav[0])[1];"
                  "const panes=$sheetPanes.splice(0),top=stack.at(-1);let presenter,shown=false;"
                  "for(const [pane,key]of panes){"
                  "if(!pane.isConnected)continue;"
                  "const visit=$sheetVisit(nav,key),row=routeSheet(visit,{attrs:{},children:[]},nav);"
                  "if(visit&&visit===top){shown=true;if(row.sheet)presenter=String(stack.at(-2)[0])}"
                  "let dialog=pane._routeSheet;"
                  "if(dialog&&(!row.sheet||dialog.dataset.routeSheet!==String(visit[0]))){"
                  "if(dialog.open)dialog.close();dialog.replaceWith(pane);dialog=pane._routeSheet=null}"
                  "if(!row.sheet)continue;"
                  "if(!dialog){dialog=pane._routeSheet=document.createElement('dialog');"
                  "pane.replaceWith(dialog);dialog.append(pane);"
                  "for(const [k,v]of Object.entries(row.attrs))dialog.setAttribute(k,v);"));
    if (resize)
        put(out, TEXT("if(row.sheet.length>1){const button=document.createElement('button');"
                      "for(const [k,v]of Object.entries(row.children[0].attrs))button.setAttribute(k,v);"
                      "dialog.prepend(button)}"));
    put(out, TEXT("}dialog.inert=pane.inert;"));
    if (context->split)
        put(out, TEXT("if(pane.dataset.routeTop!==undefined)dialog.dataset.routeTop=pane.dataset.routeTop;"));
    put(out, TEXT("delete pane.dataset.routeModal;"
                  "if(pane.getAttribute('role')==='dialog'){pane.removeAttribute('role');"
                  "pane.removeAttribute('aria-modal')}"
                  "for(const name of ['aria-label','aria-labelledby'])"
                  "if(pane.hasAttribute(name))dialog.setAttribute(name,pane.getAttribute(name));"
                  "if(pane.hasAttribute('aria-labelledby'))row.attrs['aria-labelledby']=pane.getAttribute('"
                  "aria-labelledby');"
                  "routeSheetMount(dialog,row)}"
                  "for(const [pane,key]of panes)pane.toggleAttribute('data-exact-presenter',key===presenter);"
                  "if(shown)sheetShown.add(top[0])}"));
    return true;
}

bool web_route_modal_runtime(struct web_projection *context, struct builder *out, struct slice *error) {
    const struct plan *plan = context->plan;
    bool modal = web_has_route_modal(plan), sheets = live_sheets(context);
    if (!modal && !sheets)
        return true;
    if (context->route_history)
        put(out,
            TEXT(
                "function $routeModalBack(){turn(s=>{const w=s.slice();w.mode=s.mode;"
                "stageRoute(s,w,codec.move(s[routerSlot],'back'));if(w.navigate){paint(w);w.navigate()}})}"));
    if (sheets || plan->route_form_widths.count)
        put(out, TEXT("function $sheetVisit(nav,key){for(const [,stack]of nav[1])"
                      "for(const entry of stack)if(String(entry[0])===key)return entry}"));
    if (modal)
        modal_runtime(context, out);
    if (sheets)
        TRY(sheet_runtime(context, out, error));
    return true;
}

void web_route_modal_commit(struct web_projection *context, struct builder *out) {
    if (live_sheets(context))
        put_format(out, "$mountRouteSheets(s[{}]);", context->plan->router.value);
}
