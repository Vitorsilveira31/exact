// web/src/routes.rs and route_scroll.rs
#include "routes.h"
#include "route-scroll.h"
#include "route-split.h"
#include "resources.h"

static struct slice covered(const struct web_projection *context) {
    if (context->plan->route_splits.count)
        return TEXT(",[data-route-top=false]:not([data-route-list]),"
                    "[data-route-top=false]:not([data-route-list]) *");
    if (web_split_bound(context->plan))
        return TEXT(",[data-route-top=false]:not([data-route-width]),"
                    "[data-route-top=false]:not([data-route-width]) *");
    return context->split ? TEXT(",[data-route-top=false],[data-route-top=false] *") : TEXT("");
}

// A retained template can clone the same live key in several rows. Keep the
// row key and visit with each step of the path, and never store a field value.
static void paths(struct builder *out, bool split, bool claims, bool regions) {
    put(out, TEXT("const r=document.body,historyEntry=()=>trail[cursor],routeTop=()=>routeLeaf(state[routerSlot]),"
                  "routeVisible=n=>n&&!n.disabled&&!n.closest('[inert],[hidden],[aria-hidden=true]')"
                  "&&n.checkVisibility({visibilityProperty:true});"
                  "function focusKey(n){const {k,exactRowKey,routeFrame,exactVisit}=n.dataset;"));
    // The same address can be opened again with fresh visit IDs.
    if (regions)
        put(out, TEXT("if(n.dataset.routePane==='0')return '@pane';"
                      "if(routeFrame!==undefined&&!exactRowKey)return JSON.stringify([n.localName,n.id,k]);"));
    put(out, TEXT("let index;if(!k&&!n.id&&!exactRowKey&&!routeFrame&&!exactVisit){"
                  "index=0;for(let p=n.previousElementSibling;p;p=p.previousElementSibling)index++}"
                  "return JSON.stringify([n.localName,n.id,k,exactRowKey,exactVisit??routeFrame,index])}"
                  "function routePath(n){const path=[];for(;n&&n!==r;n=n.parentElement)path.unshift(focusKey(n));"
                  "return n===r&&path.length?path:null}"
                  "function routeNode(path){if(!Array.isArray(path)||!path.length)return;let n=r;for(const key of path){"
                  "n=n.firstElementChild;while(n&&focusKey(n)!==key)n=n.nextElementSibling;if(!n)return}return n}"
                  "function routeHeading(within){return Array.from(r.querySelectorAll("
                  "within+' :is(h1,h2,h3,h4,h5,h6,[role=heading])"));
    if (split)
        put(out, TEXT(":not([data-route-top=false] *)"));
    put(out, TEXT("')).find(routeVisible)}"
                  "function routeRestore(record){"));
    if (claims)
        put(out, TEXT("const held=r._claim&&document.activeElement;r._claim=false;"
                      "if(held&&held!==r&&r.contains(held)&&routeVisible(held))return;"));
    // A tab outlet can sit below a shared heading in the outer frame.
    put(out, TEXT("let n=routeNode(record.focus);if(!routeVisible(n)){"
                  "n=routeHeading('[data-route-pane=\"0\"]')||routeHeading('[data-route-frame]')||routeHeading('');"
                  "if(n)n.setAttribute('tabindex','-1')}n?.focus({preventScroll:true})}"));
}

static void opener(struct builder *out, bool local) {
    static const char session[] = {
#embed "../../../web/src/route-session.js"
    };
    struct slice body;
    if (!slice_split_once((struct slice){session, sizeof session}, TEXT("/*shell-travel{*/"), nullptr, &body)
        || !slice_split_once(body, TEXT("const routeOpened="), &body, nullptr))
        UNREACHABLE("route opener declaration");
    put(out, slice_replace(body, TEXT("historyEntry().index"),
                           local ? TEXT("routeNavApi.currentEntry.index")
                                 : TEXT("globalThis.navigation?.currentEntry?.index")));
}

bool web_route_focus(const struct web_projection *context, struct builder *out, struct slice *error) {
    const struct plan *plan = context->plan;
    bool autofocus = false, overlay = false, tabs = false, anchors = false, shell = false;
    if (context->client_shell && !plan->route_guards.count)
        EACH (handler, plan->handlers)
            shell |= handler->event == EVENT_KIND_NAVIGATE;
    EACH (binding, plan->bindings) {
        autofocus |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_AUTOFOCUS);
        anchors |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_ID);
        overlay |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_POPOVER)
                   || (bindings_row_is_prop(*binding, GENERATED_PROP_ID_SEMANTIC_TAG)
                       && slice_is(native_tables_literal_string(plan, binding->expr).value, "dialog"))
                   || (bindings_row_is_prop(*binding, GENERATED_PROP_ID_ACCESSIBILITY_ROLE)
                       && slice_is(native_tables_literal_string(plan, binding->expr).value, "menu"));
    }
    EACH (route, plan->routes)
        tabs |= route->tab;
    static const char template[] = {
#embed "../../../web/src/route-focus.js"
    };
    struct slice script = {template, sizeof template};
    TRY(web_alternative(&script, TEXT("native-pop"), false, error));
    TRY(web_alternative(&script, TEXT("embed"), web_embedded_routes(context), error));
    TRY(web_alternative(&script, TEXT("arrival-autofocus"), context->client_shell && autofocus, error));
    TRY(web_alternative(&script, TEXT("scroll-task"), false, error));
    TRY(web_alternative(&script, TEXT("route-scroll"), web_route_scroll_active(context), error));
    TRY(web_alternative(&script, TEXT("stack-hash"), anchors, error));
    TRY(web_alternative(&script, TEXT("shell-travel"), shell, error));
    if (shell) {
        script = slice_replace(script, TEXT("const key=target.dataset?.k;"),
                               TEXT("const key=target.closest('[data-exact-row-key]')?JSON.stringify(routePath(target)):null;"));
        script = slice_replace(script, TEXT("node?.dataset.k===saved.key"),
                               TEXT("node&&JSON.stringify(routePath(node))===saved.key"));
    }
    script = slice_replace(script, TEXT("/*arrival.cover*/"), covered(context));
    script = slice_replace(script, TEXT("/*arrival.overlay*/"),
                           overlay ? TEXT("||Array.from(r.querySelectorAll('dialog[open],:popover-open,"
                                          "[role=menu]:not([popover])')).some(routeVisible)") : TEXT(""));
    struct slice pane = context->split
        ? TEXT("r.querySelector(`[data-exact-visit=\"${visit[0]}\"],[data-route-top=true][data-route-frame=\"${visit[0]}\"]`)")
        : TEXT("r.querySelector(`[data-route-pane=\"0\"][data-route-frame=\"${visit[0]}\"]`)");
    script = slice_replace(script, TEXT("/*arrival.pane*/"),
                           format("{}||r.querySelector(':scope>:not(template,script,style)')", pane));
    script = slice_replace(script, TEXT("routeScrollCancel()"), TEXT("$split.cancel()"));
    if (web_embedded_routes(context)) {
        script = slice_replace(script, TEXT("r.getRootNode().getElementById("), TEXT("__byId("));
        script = slice_replace(script, TEXT("requestAnimationFrame(()=>{"),
                               TEXT("requestAnimationFrame(()=>{if(routeEmbedAc.signal.aborted)return;"));
    }
    put(out, TEXT("const $routeFocus=(()=>{"));
    paths(out, context->split, context->page.scroll.focus || context->page.scroll.select_text,
          context->regions != nullptr);
    if (shell)
        opener(out, web_local_history(context));
    put(out, script);
    if (anchors)
        put(out, TEXT("let initial=true;"));
    put(out, TEXT("return{capture(record,event){record.focus=routePath("));
    put(out, shell ? TEXT("routeOpener(document.activeElement,event)") : TEXT("document.activeElement"));
    put(out, TEXT(")},restore(record){"));
    if (shell)
        put(out, TEXT("routeKeepControl(true);"));
    if (anchors)
        put(out, TEXT("routeJump(true,null);"));
    put(out, TEXT("routeRestore(record)},move(before,next){"
                  "const old=routeLeaf(before),top=routeLeaf(next),changed=old[0]!==top[0],"
                  "longer=routeStack(next).length>=routeStack(before).length,tabs=next[0]!==before[0];"
                  "if(changed&&"));
    put(out, tabs ? TEXT("!tabs&&longer") : TEXT("(tabs||longer)"));
    put(out, TEXT(")routeArrive(top);"));
    if (shell)
        put(out, TEXT("routeKeepControl(changed||old[5]!==top[5]);"));
    if (anchors)
        put(out, TEXT("routeJump(changed||old[5]!==top[5],longer&&top[5]);"));
    put(out, TEXT("},after(){"));
    if (shell)
        put(out, TEXT("routeKeepControl(false);"));
    if (anchors) {
        put(out, TEXT("routeJump(initial,initial&&"));
        if (context->regions && web_route_scroll_active(context))
            put(out, TEXT("!r._scrollClaim&&"));
        put(out, TEXT("routeTop()[5]);initial=false"));
    }
    put(out, TEXT("}}})();"));
    return true;
}
