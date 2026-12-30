// web/src/route_moves.rs and route-page.js
#include "routes.h"
#include "value-types.h"
#include "regions.h"
#include "publish.h"
#include "route-requests.h"
#include "route-loading.h"
#include "guard-opening.h"
#include "../core-regions/core-regions.h"
#include "route-split.h"
#include "route-modal.h"
#include "route-scroll.h"
#include "route-slide.h"
#include "account.h"
#include "resources.h"
#include "address-payloads.h"
#include "emit-expr.h"
#include "list-window.h"

bool web_embedded_routes(const struct web_projection *context) {
    return context->recording && context->recording->embed && context->plan->router.some;
}

bool web_local_history(const struct web_projection *context) {
    return web_embedded_routes(context) && !slice_is(context->recording->history, "document");
}

bool web_route_dynamic(const struct web_projection *context) {
    if (context->browser_location || context->route_history || context->split || web_embedded_routes(context))
        return true;
    if (!context->shells.count || context->launch.second.kind != PLAN_VALUE_RECORD)
        return false;
    const struct plan_value *nav = context->launch.second.record.at;
    EACH (tab, nav[1].list) {
        const struct plan_value *fields = tab->record.at;
        if (!slice_equal(fields[0].str, nav[0].str) || !fields[1].list.count)
            continue;
        struct plan_value_list stack = fields[1].list;
        const struct plan_value *top = stack.at[stack.count - 1].record.at;
        struct size_option route =
            checked_table_index_named(&context->launch.first.tables->table, top[1].str);
        if (!route.some)
            return false;
        const struct route_route *row = &context->launch.first.tables->table.table.routes.at[route.value];
        return !row->allowed_values.some && slice_contains(row->pattern, TEXT("/:"));
    }
    return false;
}

bool web_dynamic_router(struct web_projection *context, struct builder *out, struct slice *error) {
    if (web_embedded_routes(context) || web_region_deferred_navigation(context)) {
        put(out, TEXT("beginRoutes("));
        TRY(web_emit_value(context->launch.second, out, error));
        put_byte(out, ')');
        return true;
    }
    // A shell has the launch's tab and visit IDs. Bind its captured parameters
    // from the browser before evaluating any expressions over that stack.
    bool moves = context->route_history;
    if (moves)
        put(out, TEXT("beginRoutes("));
    put(out, TEXT("(nav=>{if(location.protocol==='file:')return nav;"
                  "const {routeURL,routeRows,routePathname,paramNames}=codec,"
                  "d=routeURL(location.pathname+location.search+location.hash,true),"
                  "stack=nav[1].find(t=>t[0]===nav[0])[1],top=stack.at(-1);"
                  "if(top[1]!==d.row.name)"));
    // The document may have traversed while its continuation was loading.
    if (context->client_shell || context->plan->route_guards.count || web_regions_data(context))
        put(out, TEXT("return codec.move(nav,'open',d.url+(d.fragment?'#'+d.fragment:''));"));
    else
        put(out, TEXT("throw RangeError('wrong route document');"));
    put(out, TEXT("for(const e of stack){const row=routeRows.find(r=>r.name===e[1]);"
                  "if(e===top){e[2]=d.url;e[5]=d.fragment}"
                  "else if(row.parts.some(x=>x.startsWith(':')))e[2]=routePathname(row,d.params);"
                  "e[4]=paramNames.map(k=>row.parts.includes(':'+k)?d.params[k]:'')}"
                  "if(location.pathname+location.search!==d.url)"
                  "history.replaceState(history.state,'',d.url+location.hash);"
                  "return nav})("));
    if (web_regions_data(context))
        put(out, TEXT("$initialRoute"));
    else
        TRY(web_emit_value(context->launch.second, out, error));
    put_byte(out, ')');
    if (moves)
        put_byte(out, ')');
    return true;
}

bool web_route_store(struct web_projection *context, struct plan_code code, uint32_t start,
                     uint32_t end, uint32_t locals, struct builder *out, struct slice *error) {
    put(out, TEXT("stageRoute(s,w,"));
    TRY(web_emit_range_locals(context, code, start, end, locals, out, error));
    put(out, TEXT(");"));
    return true;
}

void web_external_paths(const struct web_projection *context, struct builder *out) {
    web_markdown_links(context, out);
    if (context->external.exact.count) {
        put(out, slice_replace(json_print(json_texts(context->external.exact)), TEXT("<"), TEXT("\\u003c")));
        put(out, TEXT(".includes(path)||"));
    }
    if (context->external.prefixes.count) {
        put(out, TEXT("!/[\\\\%\\x00-\\x20\\x7f]|\\/\\.\\.?(?:\\/|$)/.test(path)&&"));
        put(out, slice_replace(json_print(json_texts(context->external.prefixes)), TEXT("<"), TEXT("\\u003c")));
        put(out, TEXT(".some(p=>path===p||path.startsWith(p+'/'))||"));
    }
    put(out, TEXT("false"));
}

bool web_href_binding(struct web_projection *context, const struct bindings_row *binding,
                      struct builder *out, struct slice *error) {
    static const char href[] = {
#embed "../../../web/src/route-href.js"
    };
    put(out, TEXT("(raw=>{"));
    if (web_route_dynamic(context)) {
        put(out, TEXT("const routeURL=codec.routeURL;"));
        if (context->external.exact.count || context->external.prefixes.count) {
            put(out, TEXT("const path=raw.split(/[?#]/,1)[0];if(!/\\p{Cc}/u.test(raw)&&("));
            web_external_paths(context, out);
            put(out, TEXT("))return raw;"));
        }
    } else {
        put(out, TEXT("const routeURL=url=>({url});"));
    }
    put(out, (struct slice){href, sizeof href});
    put(out, TEXT("const i=raw.indexOf('#');"
                  "return i<=0||/\\p{Cc}/u.test(raw)?routeHref(raw):routeHref(raw.slice(0,i))+raw.slice(i)})("));
    TRY(web_emit_expr(context, binding->expr, out, error));
    put_byte(out, ')');
    return true;
}

bool web_visits_allowed(const struct plan *plan) {
    return plan->router.some && !web_account_declared(plan) && !web_first_sensitive(plan);
}

bool web_revisit(const struct web_projection *context) {
    if (!context->route_history || web_embedded_routes(context) || context->plan->route_guards.count
        || !web_visits_allowed(context->plan) || web_region_deferred_navigation(context))
        return false;
    return web_route_scroll_active(context) || context->page.visit_rows || web_history_stacks(context->plan);
}

// Rebuild only entries that this publication stamped in the same history.
// Keep visits and their IDs, while ordinary state still starts on this page.
static void reopen_history(struct builder *out) {
    static const char valid[] = {
#embed "../../../web/src/route-valid.js"
    };
    struct slice_set flags = {};
    slice_set_add(&flags, TEXT("tabs"));
    put(out, TEXT("function routeReopen(nav,stamp){const api=globalThis.navigation,entry=api?.currentEntry;"
                  "if(!entry||stamp?.[routeField]!==routeVersion||stamp.entryKey!==entry.key"
                  "||!Number.isFinite(stamp.routeScope)||!Number.isSafeInteger(stamp.at)"
                  "||stamp.at<0||stamp.at>=0xfffffffe)return nav;"
                  "const routeTab=(tabs,key)=>tabs.find(t=>t[0]===key),records=[];"
                  "let high=0;for(const item of api.entries()){try{const s=item.getState();"
                  "if(s?.[routeField]!==routeVersion||s.entryKey!==item.key||s.routeScope!==stamp.routeScope"
                  "||s.at!==stamp.at+item.index-entry.index||s.at<0||s.at>=0xfffffffe)continue;"
                  "const url=new URL(item.url),d=codec.routeURL(url.pathname+url.search,true),"
                  "router=s.router,I=Number.isSafeInteger,Q=new Set;"
                  "if(!("));
    web_route_source(out, flags, (struct slice){valid, sizeof valid});
    put(out, TEXT("))continue;"
                  "const value=[router.tab,router.tabs,router.next];"
                  "if(routeAddress(routeLeaf(value))!==d.url+url.hash)continue;"
                  "const record=records[s.at]={nav:value};if(s.place)routeReadPlace(record,s.place);"
                  "high=Math.max(high,router.next)}catch{}}"
                  "if(!records[stamp.at])return nav;"
                  "for(const i in records)trail[i]=records[i];"
                  "cursor=stamp.at;routeScope=stamp.routeScope;nav=trail[cursor].nav;nav[2]=high;return nav}"
                  "function routeRemember(nav,at){const entry=globalThis.navigation?.currentEntry;if(!entry)return;"
                  "const [tab,tabs,next]=nav,router={tab,tabs,next,stack:routeStack(nav)};"
                  "routeStamp({routeScope,at,router,entryKey:entry.key})}"));
}

// An outlet can close while its visit remains in the router. On reload the
// same visit can get a new ID, so match its tab, address and stack position.
void web_visit_history(const struct web_projection *context, struct u32_list order, struct slice scope,
                       struct builder *out) {
    const struct plan *plan = context->plan;
    put(out, TEXT("const visitChecks={"));
    EACH (slot, order)
        put_format(out, "{}:check{},", *slot, web_check_id(plan, plan_slot(plan, *slot)->ty));
    put_format(out, "}},visitKey='{}',visitNav={},visitSlots=[", scope, plan->router.value);
    EACH (slot, order)
        put_format(out, "{},", *slot);
    put(out, TEXT("];const visitScope=typeof visitOpen?.scope==='string'&&visitOpen.scope.startsWith(visitKey)"
                  "?visitOpen.scope:visitKey+Math.random();"
                  "function visitRows(tabs,run){for(const [tab,stack]of tabs)"
                  "for(let i=0;i<stack.length;i++){const [id,name,url]=stack[i];"
                  "run(id,tab,stack.length-1-i,name,url)}}"
                  "function liveVisits(s){const next=new Map;visitRows(s[visitNav][1],id=>{"
                  "for(const slot of visitSlots){const k=slot+':'+id;"
                  "if($visitValues.has(k))next.set(k,$visitValues.get(k))}});return next}"
                  "function loadVisits(s,stamp){try{"));
    bool guarded = plan->route_guards.count && !web_embedded_routes(context);
    if (guarded)
        put(out, TEXT("if(stamp?.guardVersion!==guardVersion||stamp.authGen!==routeAuthGen"
                      "||stamp.routeScope!==routeScope)return;"));
    put(out, TEXT("if(stamp?.scope!==visitScope||!Array.isArray(stamp.router?.tabs)||!stamp.kept)return;"
                  "const values=new Map($visitValues);"
                  "visitRows(stamp.router.tabs,(id,tab,n,name,url)=>{"
                  "const e=s[visitNav][1].find(row=>row[0]===tab)?.[1].at(-1-n);"
                  "if(!e||e[1]!==name||e[2]!==url)return;"));
    if (guarded)
        put(out, TEXT("if(e[0]!==id)return;"));
    put(out, TEXT("const items=stamp.kept[id];if(!Array.isArray(items)||items.length>visitSlots.length)return;"
                  "for(let i=0;i<items.length;i++){const slot=visitSlots[i],k=slot+':'+e[0];"
                  "if(!Object.hasOwn(items,i)||values.has(k))continue;"
                  "try{values.set(k,visitChecks[slot](items[i]))}catch{}}});$visitValues=values}catch{}}"
                  "function saveVisits(){try{if(typeof pending!=='undefined'&&pending)return;"
                  "const [tab,tabs,next]=state[visitNav],router={tab,tabs,next,stack:tabs.find(t=>t[0]===tab)?.[1]||[]};"
                  "const kept={};visitRows(tabs,id=>{const items=[];"
                  "visitSlots.forEach((slot,i)=>{const k=slot+':'+id;"
                  "if($visitValues.has(k))items[i]=$visitValues.get(k)});"
                  "kept[id]=items});const stamp=visitRecord();"
                  "if(stamp?.scope===visitScope&&JSON.stringify([stamp.router,stamp.kept])==="
                  "JSON.stringify([router,kept]))return;"
                  "const record={...stamp,scope:visitScope,router,kept};delete record.visitState;"));
    if (web_local_history(context))
        put(out, TEXT("routeNavApi.updateCurrentEntry({state:record})"));
    else
        put(out, TEXT("if(globalThis.navigation?.currentEntry)navigation.updateCurrentEntry({state:record});"
                      "else history.replaceState(record,'')"));
    put(out, TEXT("}catch{}}loadVisits(state,visitOpen);"));
}

// Each mount owns its visits and focus. Only document history may replace
// the host URL. A hash traversal has an address but no stable entry key.
static void embedded_history(const struct web_projection *context, struct builder *out) {
    bool local = web_local_history(context);
    bool hash = slice_is(context->recording->history, "hash");
    bool windows = web_list_windows(context->plan);
    bool scroll = web_route_scroll_active(context);
    put_format(out, "const routerSlot={},routeScope=Math.random(),trail=[];", context->plan->router.value);
    put(out, TEXT("let cursor=0,pending=null;"
                  "const routeStack=n=>n[1].find(t=>t[0]===n[0])[1],routeLeaf=n=>routeStack(n).at(-1),"
                  "routeAddress=e=>e[2]+(e[5]?'#'+e[5]:'');"));
    if (!context->plan->route_guards.count)
        put(out, TEXT("function routeTop(){return routeLeaf(state[routerSlot])}"));
    if (local) {
        put(out, TEXT("const routeRead=()=>routeEmbedAddress()+"));
        put(out, hash ? TEXT("routeHashFull().replace(/^[^#]*/,'');")
                      : TEXT("new URL(routeMemEntries[routeMemIdx].url).hash;"));
        put(out, TEXT("function routePublish(leaf,push,at){"
                      "if(push||routeRead()!==routeAddress(leaf))routeEmbedStamp(leaf[2],push);"
                      "const stamp=push?null:routeNavApi.currentEntry.getState();"
                      "routeNavApi.updateCurrentEntry({state:{...stamp,routeScope,at}})}"));
    } else {
        put(out, TEXT("const routeRead=()=>location.pathname+location.search+location.hash;"
                      "function routePublish(leaf,push,at){"
                      "history[push?'pushState':'replaceState'](push?null:history.state,'',routeAddress(leaf));"
                      "const api=globalThis.navigation;if(api?.currentEntry)"
                      "api.updateCurrentEntry({state:{...api.currentEntry.getState(),routeScope,at}})}"));
    }
    put(out, TEXT("function routeCapture(publish=false,event){const record=trail[cursor];if(!record)return;"
                  "record.scroll=[r.scrollLeft,r.scrollTop];$routeFocus.capture(record,event);"));
    if (scroll)
        put(out, TEXT("$split.capture(record,publish);"));
    if (windows)
        put(out, TEXT("windowCapture(record);"));
    put(out, TEXT("}function routeOpenAt(nav,raw){const d=codec.routeURL(raw,true);"
                  "return codec.move(nav,'open',d.url+(d.fragment?'#'+d.fragment:''))}"
                  "function beginRoutes(nav){const next=routeOpenAt(nav,routeRead());"
                  "state[routerSlot]=next;trail[0]={nav:next};routePublish(routeLeaf(next),false,0);return next}"
                  "function routeInput(raw,following=false){if(routeEmbedAc.signal.aborted)return;"
                  "return turn(s=>{const w=s.slice();w.mode=s.mode;"
                  "stageRoute(s,w,routeOpenAt(s[routerSlot],String(raw||'/')),following);"
                  "if(w.navigate){paint(w);w.navigate()}})}"
                  "function stageRoute(s,w,next,following=false){"
                  "const before=s[routerSlot],op=codec.operation.get(next),"
                  "old=routeLeaf(before),leaf=routeLeaf(next),url=routeAddress(leaf);"
                  "if(!url.startsWith('/')||url.startsWith('//')||url.includes('\\\\'))"
                  "throw RangeError('expected an app address');"
                  "if(leaf===old&&op!=='reset'&&!following)return;"));
    if (web_drops_answers(context))
        put(out, TEXT("if(op==='reset')$dropAnswers();"));
    put(out, TEXT("if(!w.navigate)routeCapture(true);w[routerSlot]=next;"
                  "w.navigate=()=>{delete w.navigate;"));
    if (context->plan->route_guards.count)
        put(out, TEXT("if(w[routerSlot]!==next)return;"));
    if (!hash) {
        put(out, TEXT("if(!following&&op!=='reset'&&before[0]===next[0]&&routeStack(next).length<routeStack(before).length)"
                      "for(let i=cursor-1;i>=0;--i){if(!trail[i])continue;const e=routeLeaf(trail[i].nav);"
                      "if(e[0]===leaf[0]&&routeAddress(e)===url){pending={i,next};try{"));
        put(out, local ? TEXT("routeNavApi.traverseTo(routeNavApi.entries()[i].key);")
                       : TEXT("history.go(i-cursor);"));
        put(out, TEXT("return}catch{pending=null;break}}}"));
    }
    put(out, TEXT("const push=!following&&op!=='replace'&&op!=='reset'&&op!=='back',at="));
    put(out, hash ? TEXT("0;") : TEXT("push?cursor+1:cursor;"));
    put(out, TEXT("try{routePublish(leaf,push,at)}catch(e){paint(s);throw e}"
                  "if(op==='reset')trail.length=0;"
                  "cursor=at;if(push)trail.length=at+1;trail[at]={nav:next};"));
    if (context->plan->route_guards.count)
        put(out, TEXT("w.ackRoute?.();"));
    if (windows)
        put(out, TEXT("if(leaf[0]!==old[0]&&!leaf[5])windowPlace(trail[at]);"));
    if (scroll)
        put(out, TEXT("$split.cancel();$split.stamp();"));
    put(out, TEXT("$routeFocus.move(before,next);if(!leaf[5]&&leaf[0]!==old[0])"));
    put(out, scroll ? TEXT("$split.move(before,next)") : TEXT("r.scrollTo(0,0)"));
    put(out, TEXT("}}"));
    if (hash) {
        put(out, TEXT("routeNavApi.addEventListener('currententrychange',()=>{"
                      "if(routeRead()!==routeAddress(routeTop()))routeInput(routeRead(),true)});"));
        return;
    }
    put(out, TEXT("function routeTraverse(stamp){if(routeEmbedAc.signal.aborted)return;"
                  "const dest=stamp?.routeScope===routeScope&&trail[stamp.at];"
                  "if(!dest||routeAddress(routeLeaf(dest.nav))!==routeRead()){"
                  "pending=null;routeInput(routeRead(),true);return}"
                  "if(stamp.at===cursor&&!pending)return;"
                  "const request=pending;pending=null;"
                  "if(request?.i===stamp.at)dest.nav=request.next;"
                  "else{routeCapture();if(turn(s=>{const next=s.slice(),nav=dest.nav.slice();"
                  "nav[2]=Math.max(nav[2],s[routerSlot][2]);next[routerSlot]=nav;next.mode=s.mode;"));
    if (context->page.kept.count)
        put(out, TEXT("loadVisits(next,visitRecord());"));
    put(out, TEXT("paint(next)})!=='Accepted')return}"
                  "cursor=stamp.at;$routeFocus.restore(dest);"));
    if (scroll)
        put(out, TEXT("$split.restore(dest);"));
    else
        put(out, TEXT("if(dest.scroll)r.scrollTo(...dest.scroll);"));
    if (windows)
        put(out, TEXT("windowPlace(dest);"));
    if (context->page.kept.count)
        put(out, TEXT("saveVisits();"));
    put_byte(out, '}');
    put(out, local ? TEXT("routeNavApi.addEventListener('currententrychange',"
                          "()=>routeTraverse(routeNavApi.currentEntry.getState()));")
                   : TEXT("addEventListener('popstate',()=>routeTraverse(globalThis.navigation?.currentEntry?.getState()),"
                          "{signal:routeEmbedAc.signal});"));
}

// A new document has no live trail. The entry owns its last departure,
// scoped to one publication. Only the live trail keeps private row keys.
static void region_history(const struct web_projection *context, struct builder *out) {
    put_format(out, "const routeVersion='{}',routeField='{}';", web_region_version(context),
               context->page.kept.count ? "publication" : "scope");
    put(out, TEXT("let routeArrival;"
                  "function routeSaved(){try{return globalThis.navigation?.currentEntry?.getState()}catch{}}"
                  "function routeStamp(more,saved=routeSaved()){try{const api=globalThis.navigation;if(!api?.currentEntry)return;"
                  "const stamp={...saved};if(stamp[routeField]!==routeVersion){"
                  "for(const k of ['left','at','scroll','place','routeScope','router','kept','entryKey'])delete stamp[k]}"
                  "api.updateCurrentEntry({state:{...stamp,[routeField]:routeVersion,...more}})}catch{}}"
                  "function routeLeave(r){const saved=routeSaved();"
                  "if(saved?.[routeField]!=null&&saved[routeField]!==routeVersion)return;"
                  "const {focus,boxes,scroll}=r;"
                  "const place={focus,scroll,boxes,key:globalThis.navigation?.currentEntry?.key};"));
    if (!web_visits_allowed(context->plan))
        put(out, TEXT("if(!focus?.includes('@pane')||focus.some(k=>k!=='@pane'&&JSON.parse(k)[3]!=null))place.focus=[];"
                      "if(boxes)place.boxes={...boxes,nodes:boxes.nodes.filter(([path])=>"
                      "!path.some(k=>k.startsWith('r')))};"));
    put(out, TEXT("r.left=place;routeStamp({place},saved)}"
                  "function routeResume(){const dest=routeArrival;routeArrival=null;if(!dest)return;"
                  "if(document.activeElement===document.body)$routeFocus.restore(dest);"));
    if (web_route_scroll_active(context))
        put(out, TEXT("if(!document.body._scrollClaim)$split.restore(dest);delete document.body._scrollClaim;"));
    else
        put(out, TEXT("if(dest.scroll)scrollTo(...dest.scroll);"));
    put(out, TEXT("}function routeBegin(r,stamp){const api=globalThis.navigation,entry=api?.currentEntry;"
                  "if(!entry)return;const next=api.entries()[entry.index+1]?.getState();"
                  "const own=stamp?.[routeField]===routeVersion;"
                  "const place=own&&(stamp.place||(next?.[routeField]===routeVersion&&"
                  "next.left?.key===entry.key&&next.left));"
                  "if(place||stamp?.[routeField]&&!own)routeArrival=r;"
                  "if(place)routeReadPlace(r,place);routeStamp({},stamp)}"
                  "function routeReadPlace(r,place){r.focus=place.focus;"
                  "if(Array.isArray(place.scroll)&&place.scroll.length===2&&place.scroll.every(Number.isFinite))"
                  "r.scroll=place.scroll;"
                  "const rows=place.boxes?.nodes;"
                  "if(Array.isArray(rows)&&rows.every(row=>Array.isArray(row)&&Array.isArray(row[0])&&"
                  "row[0].every(k=>typeof k==='string')&&Number.isFinite(row[1])&&Number.isFinite(row[2])))"
                  "r.boxes={window:r.scroll,nodes:rows}}"));
}

// Browser entries point into the live trail. Saved request inputs travel
// separately and are omitted on account pages and pages with sensitive fields.
void web_route_history(const struct web_projection *context, struct builder *out) {
    if (web_embedded_routes(context)) {
        embedded_history(context, out);
        return;
    }
    bool slide = web_slide_enabled(context);
    bool windows = web_list_windows(context->plan);
    bool scroll = web_route_scroll_active(context);
    bool reopen = web_revisit(context);
    bool history = context->regions || reopen;
    bool remember = !reopen && web_launched(context) && web_visits_allowed(context->plan) && !context->page.kept.count;
    struct slice restore = scroll ? TEXT("$split.restore(dest);") : TEXT("if(dest.scroll)scrollTo(...dest.scroll);");
    put_format(out, "const routerSlot={},trail=[];let routeScope=performance.timeOrigin;", context->plan->router.value);
    if (context->plan->route_guards.count)
        put(out, TEXT("const guardOpening=globalThis.navigation?.currentEntry?.getState();"));
    put(out, TEXT("let cursor=0,pending=null;"
                  "const routeStack=n=>n[1].find(t=>t[0]===n[0])[1],routeLeaf=n=>routeStack(n).at(-1),"
                  "routeAddress=e=>e[2]+(e[5]?'#'+e[5]:'');"));
    if (history)
        region_history(context, out);
    if (reopen)
        reopen_history(out);
    // A reload lets the session ask again when the opening entry already owns a router.
    if (remember)
        put(out, TEXT("function routeRemember(nav){const api=globalThis.navigation;if(!api?.currentEntry)return;"
                      "const [tab,tabs,next]=nav,router={tab,tabs,next,stack:routeStack(nav)};"
                      "api.updateCurrentEntry({state:{...api.currentEntry.getState(),router}})}"));
    if (slide) {
        web_slide_runtime(context, out);
        put(out, TEXT("let slideTarget;"));
    }
    put(out, TEXT("function routeCapture(publish=false,event){"));
    if (slide)
        put(out, TEXT("if(slideUpdate?.arrival)return;"));
    put(out, TEXT("const r=trail[cursor];if(!r)return;r.scroll=[scrollX,scrollY];$routeFocus.capture(r,event);"));
    if (scroll)
        put(out, history ? TEXT("$split.capture(r,false);") : TEXT("$split.capture(r,publish);"));
    if (windows)
        put(out, TEXT("if(r)windowCapture(r);"));
    if (history)
        put(out, TEXT("if(publish)routeLeave(r);"));
    put(out, TEXT("}function beginRoutes(nav){history.scrollRestoration='manual';"));
    if (history)
        put(out, TEXT("const stamp=routeSaved();"));
    if (reopen)
        put(out, TEXT("nav=routeReopen(nav,stamp);"));
    put(out, TEXT("trail[cursor]={nav};history.replaceState({...history.state,routeScope,at:cursor},'');"));
    if (history)
        put(out, TEXT("routeBegin(trail[cursor],stamp);"));
    if (reopen)
        put(out, TEXT("if(stamp?.[routeField]==null||stamp[routeField]===routeVersion)routeRemember(nav,cursor);"));
    if (remember)
        put(out, TEXT("routeRemember(nav);"));
    put(out, TEXT("return nav}function stageRoute(s,w,next){"
                  "const before=s[routerSlot],op=codec.operation.get(next),"
                  "old=routeLeaf(before),leaf=routeLeaf(next),url=routeAddress(leaf);"
                  "if(!url.startsWith('/')||url.startsWith('//')||url.includes('\\\\'))"
                  "throw RangeError('expected an app address');"
                  "if(leaf===old&&op!=='reset')return;"));
    if (web_drops_answers(context))
        put(out, TEXT("if(op==='reset')$dropAnswers();"));
    put(out, TEXT("if(!w.navigate)routeCapture(true);"));
    if (context->page.scroll.focus || context->page.scroll.select_text)
        put(out, TEXT("document.body._claim=false;"));
    put(out, TEXT("w[routerSlot]=next;"
                  "w.navigate=()=>{delete w.navigate;"));
    if (slide)
        put(out, TEXT("if(leaf[0]!==old[0]&&slideAnimation?.types.size)slideCancel();"));
    if (context->plan->route_guards.count)
        put(out, TEXT("if(w[routerSlot]!==next)return;"));
    // A link between documents creates an entry even when the destination
    // already belongs to the route stack. Only Back consumes the prior entry.
    put(out, context->regions
             ? TEXT("if(op==='back'&&before[0]===next[0]&&routeStack(next).length<routeStack(before).length){")
             : TEXT("if(before[0]===next[0]&&routeStack(next).length<routeStack(before).length&&op!=='reset'){"));
    // A browser can evict the oldest entries before this page reopens.
    if (reopen)
        put(out, TEXT("const first=Math.max(0,cursor-(globalThis.navigation?.currentEntry?.index??cursor));"
                      "for(let i=cursor-1;i>=first;i--){"));
    else
        put(out, TEXT("for(let i=cursor-1;i>=0;i--){"));
    put(out, TEXT("if(!trail[i])continue;const e=routeLeaf(trail[i].nav);"
                  "if(e[0]===leaf[0]&&routeAddress(e)===url){"));
    put(out, context->plan->route_guards.count ? TEXT("const request=pending={i,next,ack:w.ackRoute};")
                                              : TEXT("const request=pending={i,next};"));
    put(out, TEXT("try{const api=globalThis.navigation,entry=api?.entries()[api.currentEntry.index+i-cursor];"
                  "if(entry?.sameDocument){const result=api.traverseTo(entry.key);"
                  "result.committed.catch(()=>{if(pending===request)pending=null});"
                  "result.finished.catch(()=>{})}else history.go(i-cursor);"
                  "return}catch{pending=null;break}}}}"
                  "const replace=op==='replace'||op==='reset'||op==='back',at=replace?cursor:cursor+1;"
                  "try{history[replace?'replaceState':'pushState']({routeScope,at},'',url)}"
                  "catch(e){paint(s);throw e}"));
    if (history)
        put(out, TEXT("routeStamp({left:trail[cursor]?.left});"));
    if (reopen)
        put(out, TEXT("routeRemember(next,at);"));
    if (remember)
        put(out, TEXT("routeRemember(next);"));
    put(out, TEXT("if(op==='reset')trail.length=0;"
                  "cursor=at;if(!replace)trail.length=at+1;trail[at]={nav:next};"));
    if (context->plan->route_guards.count)
        put(out, TEXT("w.ackRoute?.();"));
    if (windows)
        put(out, TEXT("if(leaf[0]!==old[0]&&!leaf[5])windowPlace(trail[at]);"));
    if (scroll)
        put(out, context->regions ? TEXT("$split.cancel();") : TEXT("$split.cancel();$split.stamp();"));
    put(out, TEXT("$routeFocus.move(before,next);if(!leaf[5]&&leaf[0]!==old[0])"));
    put(out, scroll ? TEXT("$split.move(before,next)") : TEXT("scrollTo(0,0)"));
    put(out, TEXT("}}function routeTraverse(stamp){"));
    if (context->plan->route_guards.count)
        put(out, TEXT("stamp=guardArrival(stamp);"));
    if (slide)
        put(out, TEXT("if(stamp?.routeScope===routeScope&&stamp.at===(slideUpdate?.arrival?slideTarget:cursor)&&!pending)return;"));
    else
        put(out, TEXT("if(stamp?.routeScope===routeScope&&stamp.at===cursor&&!pending)return;"));
    put(out, TEXT("if(stamp?.routeScope!==routeScope){if("));
    if (context->regions)
        put(out, TEXT("stamp?.routeScope!=null||"));
    put(out, TEXT("routeLeaf(state[routerSlot])[2]!==location.pathname+location.search)location.reload();return}"
                  "const dest=trail[stamp.at];if(!dest){location.reload();return}"
                  "if(pending?.i===stamp.at){dest.nav=pending.next;"));
    if (context->plan->route_guards.count)
        put(out, TEXT("pending.ack?.();"));
    put(out, TEXT("pending=null;cursor=stamp.at;"));
    put(out, TEXT("$routeFocus.restore(dest);"));
    put(out, restore);
    if (windows)
        put(out, TEXT("windowPlace(dest);"));
    if (context->page.kept.count)
        put(out, TEXT("saveVisits();"));
    put(out, TEXT("return}pending=null;if(!globalThis.navigation)routeCapture();"));
    if (slide)
        put(out, TEXT("slideTarget=stamp.at;return routeSlide(()=>{"));
    if (context->regions && !web_regions_data(context))
        put(out, TEXT("dest.nav=codec.move(state[routerSlot],'open',location.pathname+location.search+location.hash);"));
    put(out, TEXT("if(turn(s=>{const next=s.slice(),nav=dest.nav.slice();"
                  "nav[2]=Math.max(nav[2],s[routerSlot][2]);"
                  "next[routerSlot]=nav;next.mode=s.mode;"));
    if (context->page.kept.count)
        put(out, TEXT("loadVisits(next,visitRecord());"));
    // Loading a deferred region retries the turn. Leave the old cursor and
    // focus in place until its template actually mounts.
    put(out, context->page.deferred_views
             ? TEXT("paint(next);cursor=stamp.at;")
             : TEXT("paint(next)})==='Accepted'){cursor=stamp.at;"));
    put(out, TEXT("$routeFocus.restore(dest);"));
    put(out, restore);
    if (windows)
        put(out, TEXT("windowPlace(dest);"));
    put(out, context->page.deferred_views ? TEXT("})!=='Accepted')location.reload()")
                                           : TEXT("}else location.reload()"));
    if (slide)
        put(out, TEXT("},true)"));
    put_byte(out, '}');
    if (scroll || windows || context->regions) {
        put(out, TEXT("addEventListener('pagehide',()=>{if(history.state?.routeScope===routeScope&&!pending)"
                      "routeCapture(true)});"));
    }
    put(out, TEXT("addEventListener('pageshow',({persisted})=>{if(!persisted)return;pending=null;"));
    if (scroll || windows || context->regions) {
        put(out, TEXT("const dest=trail[cursor];if(!dest||history.state?.routeScope!==routeScope"
                      "||history.state.at!==cursor)return;"));
        if (context->regions)
            put(out, TEXT("$routeFocus.restore(dest);"));
        if (scroll)
            put(out, TEXT("if(dest.boxes)$split.restore(dest);"));
        if (windows)
            put(out, TEXT("windowPlace(dest);"));
    }
    put(out, TEXT("});addEventListener('popstate',event=>routeTraverse(event.state));"
                  "globalThis.navigation?.addEventListener('navigate',e=>{"
                  "if(!pending&&e.navigationType==='traverse'&&e.destination.sameDocument)routeCapture(true,e)});"
                  "globalThis.navigation?.addEventListener('currententrychange',e=>{"
                  "if(e.navigationType!=='traverse')return;const stamp=navigation.currentEntry.getState();"
                  "if(stamp?.routeScope===routeScope)routeTraverse(stamp)});"));
    bool authored = false;
    EACH (handler, context->plan->handlers)
        authored |= handler->event == EVENT_KIND_NAVIGATE;
    if (!authored && !core_plan_binds_property(context->plan, GENERATED_PROP_ID_HREF))
        return;
    put(out, TEXT("function routeInput(raw,owner){"));
    if (web_region_deferred_navigation(context))
        put(out, TEXT("if(!codec){const n=++navSequence;loadNav().then(()=>{"
                      "if(n===navSequence&&(!owner||owner.isConnected))routeInput(raw,owner)"
                      "},e=>{if(n===navSequence)console.error(e)});return}"));
    if (authored)
        put(out, TEXT("if(owner){if(owner._retired)return;"
                      "try{const d=codec.routeURL(raw);raw=d.url+(d.fragment?'#'+d.fragment:'')}catch{}"
                      "owner.dispatchEvent(new CustomEvent('exact-navigate',{detail:raw,cancelable:true}));return}"));
    put(out, TEXT("turn(s=>{const w=s.slice();w.mode=s.mode;stageRoute(s,w,codec.move(s[routerSlot],'go',raw));"
                  "if(w.navigate){paint(w);w.navigate()}})}"));
    // Preserve the browser's own downloads, modified clicks and links out of the app.
    put(out, TEXT("document.addEventListener('click',event=>{"
                  "if(event.defaultPrevented||event.button||event.ctrlKey||event.metaKey||event.altKey||event.shiftKey)return;"
                  "const a=event.target.closest?.('a[href]');"
                  "if(!a||!a.isConnected||a.hasAttribute('download'))return;"
                  "const raw=a.getAttribute('href');if(!raw.startsWith('/')||raw.startsWith('//'))return;"
                  "const path=raw.split(/[?#]/,1)[0];if("));
    web_external_paths(context, out);
    put(out, TEXT(")return;"));
    if (web_route_windows(context->plan))
        put(out, TEXT("const m=a.dataset.routeWindow;if(m){event.preventDefault();"
                      "routeOpenWindow(raw,m==='reuse'?true:m==='new'?false:undefined)();return}"));
    if (plan_fetch_named(context->plan, TEXT("exactSignOut")))
        put(out, TEXT("if(a.exactSignOut)return;"));
    put(out, TEXT("if(a.target&&a.target.toLowerCase()!=='_self')return;event.preventDefault();routeInput(raw"));
    if (authored)
        put(out, TEXT(",a.closest('[data-route-navigate]')??document.body.querySelector('[data-route-navigate]')"));
    put(out, TEXT(")});"));
}

// active.rs:959-1001. A visit key may be passed through a component property.
bool web_stack_region(const struct plan *plan, const struct web_scope *row) {
    if (!row->region.some)
        return false;
    const struct regions_row *region = plan_region(plan, row->region.value);
    if (region->kind != REGION_KIND_EACH)
        return false;
    const struct web_scope *tab = nullptr;
    EACH (op, bytecode_input_instructions(plan, plan_code(plan, region->subject))) {
        if (!op->ok)
            continue;
        if (op->value.op == OPCODE_CALL && op->value.args.at[0] == STDLIB_STACK)
            return true;
        if (op->value.op == OPCODE_LOAD_ITEM) {
            tab = row->caller;
            for (uint32_t i = 0; tab && i < op->value.args.at[0]; i++)
                tab = tab->caller;
        }
        if (op->value.op == OPCODE_FIELD && op->value.args.at[0] == 1 && tab && tab->region.some) {
            struct plan_code source = plan_region(plan, tab->region.value)->subject;
            EACH (load, bytecode_input_instructions(plan, plan_code(plan, source)))
                if (load->ok && load->value.op == OPCODE_LOAD_SLOT
                    && load->value.args.at[0] == plan->router.value)
                    return true;
        }
    }
    return false;
}

bool web_top_entry(const struct plan *plan, struct plan_code code) {
    struct bytecode_instruction_bytecode_decode_error_result_list ops = bytecode_instructions(plan_code(plan, code));
    return plan->router.some && ops.count == 3 && ops.at[0].ok && ops.at[1].ok && ops.at[2].ok
           && ops.at[0].value.op == OPCODE_LOAD_SLOT && ops.at[0].value.args.at[0] == plan->router.value
           && ops.at[1].value.op == OPCODE_CALL && ops.at[1].value.args.at[0] == STDLIB_TOP
           && ops.at[2].value.op == OPCODE_RETURN;
}

// Only an equality on the router's top entry or on a visit in its stack identifies a view.
struct slice web_region_guard(const struct web_projection *context, const struct regions_row *region,
                              const struct web_scope *scope) {
    const struct plan *plan = context->plan;
    if (!plan->router.some || region->kind != REGION_KIND_WHEN)
        return (struct slice){};
    struct bytecode_instruction ops[6];
    uint32_t n = 0;
    EACH (op, bytecode_instructions(plan_code(plan, region->subject))) {
        if (!op->ok || n == 6)
            return (struct slice){};
        ops[n++] = op->value;
    }
    if (n < 5 || ops[n - 1].op != OPCODE_RETURN || ops[n - 2].op != OPCODE_EQ
        || ops[n - 3].op != OPCODE_STR || ops[n - 4].op != OPCODE_FIELD || ops[n - 4].args.at[0] != 1)
        return (struct slice){};
    uint32_t id = ops[0].args.at[0];
    bool selected = false;
    if (n == 6)
        selected = ops[0].op == OPCODE_LOAD_SLOT && id == plan->router.value
                   && ops[1].op == OPCODE_CALL && ops[1].args.at[0] == STDLIB_TOP;
    else if (ops[0].op == OPCODE_LOAD_ITEM) {
        for (uint32_t i = 0; scope && i < id; i++)
            scope = scope->caller;
        selected = scope && web_stack_region(plan, scope);
    } else if (ops[0].op == OPCODE_LOAD_DERIVE && !plan_derive(plan, id)->owner.some)
        selected = web_top_entry(plan, plan_derive(plan, id)->body);
    return selected ? plan_str(plan, (struct str_id){ops[n - 3].args.at[0]}) : (struct slice){};
}

struct slice web_route_guard(const struct web_projection *context, const struct regions_row *region) {
    if (!context->regions || web_regions_data(context))
        return (struct slice){};
    // A link changes the top visit. A stack row can still show an earlier visit,
    // so only the data splitter may move that row into a route module.
    return web_region_guard(context, region, nullptr);
}

bool web_route_entry(const struct web_projection *context, struct slice name) {
    if (context->launch.second.kind != PLAN_VALUE_RECORD)
        return false;
    const struct plan_value *nav = context->launch.second.record.at;
    EACH (tab, nav[1].list) {
        const struct plan_value *fields = tab->record.at;
        if (!slice_equal(fields[0].str, nav[0].str) || !fields[1].list.count)
            continue;
        struct plan_value_list stack = fields[1].list;
        return slice_equal(stack.at[stack.count - 1].record.at[1].str, name);
    }
    return false;
}

static const struct web_scope *visit_row(const struct plan *plan, const struct web_scope *scope,
                                         struct plan_code key, uint32_t depth) {
    if (!plan->router.some || depth > MAX_CALL_DEPTH)
        return nullptr;
    EACH (load, bytecode_instructions(plan_code(plan, key))) {
        if (!load->ok)
            continue;
        uint32_t id = (uint32_t)load->value.args.at[0];
        if (load->value.op == OPCODE_LOAD_ITEM) {
            const struct web_scope *row = scope;
            for (uint32_t i = 0; row && i < id; i++)
                row = row->caller;
            if (row && web_stack_region(plan, row))
                return row;
        } else if (load->value.op == OPCODE_LOAD_DERIVE) {
            struct u32_u32_pair_option prop = plan_component_prop(plan, id);
            if (!prop.some)
                return visit_row(plan, scope, plan_derive(plan, id)->body, depth + 1);
            for (const struct web_scope *frame = scope; frame; frame = frame->caller) {
                if (frame->region.some)
                    continue;
                const struct component_uses_row *use = plan_component_use(plan, frame->use_id);
                if (use->def == prop.value.first && prop.value.second < use->args.len)
                    return visit_row(plan, frame->caller, plan_arg(plan, use->args.start + prop.value.second)->expr,
                                     depth + 1);
            }
        }
    }
    return nullptr;
}

// A build route can be served as a native page even when another route has
// requests. Only inspect the visible snapshot. Unknown inputs need a session.
static bool cold_read(const struct plan *plan, struct plan_code code) {
    EACH (step, bytecode_input_instructions(plan, plan_code(plan, code))) {
        if (!step->ok)
            return false;
        enum opcode op = step->value.op;
        uint32_t id = (uint32_t)step->value.args.at[0];
        if (op <= OPCODE_SOME || (op >= OPCODE_ADD && op <= OPCODE_UNWRAP)
            || op == OPCODE_LOAD_DERIVE || op == OPCODE_RETURN
            || (op == OPCODE_LOAD_SLOT && id == plan->router.value)
            || (op == OPCODE_CALL && id == STDLIB_TOP)
            || (op == OPCODE_FIELD && id <= 1))
            continue;
        return false;
    }
    return true;
}

static bool cold_navigate(const struct plan *plan, const struct handlers_row *handler) {
    if (handler->event != EVENT_KIND_NAVIGATE || handler->args.len)
        return false;
    struct plan_code code = plan_action(plan, handler->action)->body;
    struct bytecode_instruction_bytecode_decode_error_result_list ops =
        bytecode_instructions(plan_code(plan, code));
    EACH (step, ops)
        if (!step->ok)
            return false;
    return (ops.count == 5 || (ops.count == 6 && ops.at[4].value.op == OPCODE_UNIT))
           && ops.at[0].value.op == OPCODE_LOAD_SLOT && ops.at[0].value.args.at[0] == plan->router.value
           && ops.at[1].value.op == OPCODE_LOAD_PARAM && !ops.at[1].value.args.at[0]
           && ops.at[2].value.op == OPCODE_CALL && ops.at[2].value.args.at[0] == STDLIB_GO
           && ops.at[3].value.op == OPCODE_STORE_SLOT && ops.at[3].value.args.at[0] == plan->router.value
           && ops.at[ops.count - 1].value.op == OPCODE_RETURN;
}

static bool cold_group(struct web_projection *context, struct schedule_group group, size_t depth) {
    if (depth > MAX_SITE_DEPTH)
        return false;
    const struct plan *plan = context->plan;
    EACH (entry, topology_children(context->tree, group)) {
        struct schedule_site site = packed_site_unpack(*entry);
        if (site.kind == SCHEDULE_SITE_BRANCH) {
            const struct regions_row *region = plan_region(plan, site.branch);
            struct plan_value condition;
            struct slice error = {};
            if (region->kind != REGION_KIND_WHEN || !cold_read(plan, region->subject)
                || !web_evaluate(context, region->subject, &condition, &error)
                || condition.kind != PLAN_VALUE_BOOL)
                return false;
            if (condition.bool_ || region->arms.len > 1) {
                struct schedule_group arm = {.kind = SCHEDULE_GROUP_ARM,
                                             .arm = region->arms.start + !condition.bool_};
                if (!cold_group(context, arm, depth + 1))
                    return false;
            }
        } else if (site.kind == SCHEDULE_SITE_NODE) {
            const struct nodes_row *node = &plan->nodes.at[site.node];
            EACH (binding, sites_node_bindings(plan, node)) {
                if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_NAVIGATION_KEY)) {
                    if (sites_literal_text(plan, node, GENERATED_PROP_ID_NAVIGATION_KEY).some)
                        return false;
                    continue;
                }
                if (!cold_read(plan, binding->expr))
                    return false;
            }
            for (uint32_t i = 0; i < node->handlers.len; ++i)
                if (!cold_navigate(plan, plan_handler(plan, node->handlers.start + i)))
                    return false;
            struct schedule_group child = {.kind = SCHEDULE_GROUP_NODE, .node = site.node};
            if (!cold_group(context, child, depth + 1))
                return false;
        } else {
            return false;
        }
    }
    return true;
}

// A literal outlet can use document links when every handler is in an
// unselected arm. Keep the live router whenever an arm needs a row scope.
struct slice_option web_cold_outlet(struct web_projection *context) {
    const struct plan *plan = context->plan;
    if (web_regions_static(context))
        return (struct slice_option){.some = true};
    struct slice_option absent = {};
    if (context->early && context->early->dormant && !plan->mutations.count && !plan->timers.count
        && !plan->route_guards.count && !context->window_mode
        && !context->split && !context->esm && plan->locales.count <= 1) {
        EACH (route, plan->routes)
            if (!route->notfound && route->render == RENDER_POLICY_BUILD
                && !slice_contains(plan_str(plan, route->pattern), TEXT(":"))
                && web_route_entry(context, plan_str(plan, route->name))
                && cold_group(context, context->tree->root, 0))
                return (struct slice_option){.some = true};
    }
    if (!plan->router.some || plan->slots.count != 1 || plan->resources.count || plan->mutations.count
        || plan->timers.count || plan->route_guards.count || plan->component_uses.count
        || plan->query_params.count || plan->route_params.count || context->client_shell
        || context->window_mode || context->split)
        return absent;
    // A navigate handler alone cannot fire on a document without a link.
    // Keep the session on request routes and on views that display a reader.
    if (web_regions_data(context) && !context->separate.count && !plan->route_windows.count
        && !core_plan_binds_property(plan, GENERATED_PROP_ID_HREF) && plan->locales.count <= 1
        && !web_view_reads_address(context)) {
        EACH (route, plan->routes)
            if (route->render == RENDER_POLICY_BUILD && web_route_entry(context, plan_str(plan, route->name))
                && cold_group(context, context->tree->root, 0))
                return (struct slice_option){.some = true};
    }
    EACH (route, plan->routes)
        if (route->render != RENDER_POLICY_BUILD)
            return absent;
    struct slice_option root = {};
    EACH (node, plan->nodes) {
        if (!node->parent.some && !node->arm.some) {
            if (root.some)
                return absent;
            root = sites_literal_text(plan, node, GENERATED_PROP_ID_NAVIGATION_KEY);
            if (!root.some)
                return absent;
        }
        if (!node->handlers.len)
            continue;
        if (!node->arm.some)
            return absent;
        uint32_t arm = node->arm.value;
        const struct regions_row *region = plan_region(plan, plan_arm(plan, arm)->region);
        struct plan_value condition;
        struct slice error = {};
        if (region->arm.some || region->kind != REGION_KIND_WHEN
            || !web_evaluate(context, region->subject, &condition, &error)
            || condition.kind != PLAN_VALUE_BOOL || arm == region->arms.start + !condition.bool_)
            return absent;
    }
    return root;
}

// A static document links back to the previous page. Only a live router
// needs to keep a covered frame mounted for the next transition.
bool web_static_covered(struct web_projection *context, const struct nodes_row *node) {
    const struct plan *plan = context->plan;
    if (context->page.cold_outlet.some) {
        struct slice_option key = sites_literal_text(plan, node, GENERATED_PROP_ID_NAVIGATION_KEY);
        return key.some && !slice_equal(key.value, context->page.cold_outlet.value);
    }
    if (!context->page.static_routes || !context->scope || !plan->router.some || context->split)
        return false;
    for (uint32_t i = 0; i < node->bindings.len; ++i) {
        struct bindings_row field = plan_binding(plan, node->bindings.start + i);
        if (field.kind != BINDING_KIND_PROP || field.id != GENERATED_PROP_ID_NAVIGATION_KEY)
            continue;
        const struct web_scope *row = visit_row(plan, context->scope, field.expr, 0);
        if (!row)
            continue;
        struct u64_option id = core_route_visit_id(&row->item);
        struct u64_option current = core_route_routes_top_visit(&context->launch.first, &context->launch.second);
        return id.some && current.some && id.value != current.value;
    }
    return false;
}

const struct web_scope *web_visit_row(const struct plan *plan, const struct web_scope *scope,
                                       struct plan_code key) {
    return visit_row(plan, scope, key, 0);
}

// A navigationKey on the enclosing visit already picks the entry to render.
// Expanding its outlet over the whole stack would mount each visit once per pane.
const struct web_scope *web_outlet_visit(const struct web_projection *context, const struct web_scope *row) {
    const struct plan *plan = context->plan;
    if (!plan->router.some || !row->caller || !web_stack_region(plan, row))
        return nullptr;
    const struct regions_row *list = plan_region(plan, row->region.value);
    if (!list->parent.some || !web_split_pane(plan, list->parent.value))
        return nullptr;
    const struct nodes_row *parent = plan->nodes.at + list->parent.value;
    EACH (binding, sites_node_bindings(plan, parent)) {
        if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_NAVIGATION_KEY))
            continue;
        const struct web_scope *owner = web_visit_row(plan, row->caller, binding->expr);
        if (!owner)
            return nullptr;
        const struct regions_row *outer = plan_region(plan, owner->region.value);
        if (!u8_list_equal(plan_code(plan, outer->subject), plan_code(plan, list->subject)))
            return nullptr;
        EACH (arm, plan->regions) {
            if (arm->arm.some && arm->arm.value == list->arms.start && web_region_guard(context, arm, row).length)
                return owner;
        }
    }
    return nullptr;
}

void web_route_key(struct web_projection *context, uint32_t site, struct plan_code code, struct slice key,
                   bool inert, struct slice request, bool modal, struct builder *out) {
    const struct plan *plan = context->plan;
    const struct web_scope *row = web_split_row(context, site);
    if (!row)
        row = web_visit_row(plan, context->scope, code);
    context->page.visit_rows |= row != nullptr;
    bool split = context->split;
    if (context->page.static_routes && !split)
        return;
    web_attribute(out, TEXT("data-route-frame"), key);
    if (!row && !(split && context->depth && web_split_pane(plan, site)))
        return;
    struct u64_option current = core_route_routes_top_visit(&context->launch.first, &context->launch.second);
    struct slice visit = row ? format("{}", core_route_visit_id(&row->item).value) : key;
    bool top = current.some && slice_equal(visit, format("{}", current.value));
    context->page.covered |= !top;
    if (split)
        web_split_attributes(context, site, visit, top, inert, request, modal, out);
    else {
        web_route_host_visit(context, top);
        put(out, top ? TEXT(" data-route-pane=\"0\"") : TEXT(" data-route-pane"));
        if (!top && !inert)
            put(out, TEXT(" inert"));
    }
}

bool web_route_key_binding(struct web_projection *context, uint32_t site, const struct bindings_row *binding,
                           uint32_t node, uint32_t value, struct builder *values, struct builder *updates,
                           struct slice guard, struct slice *error) {
    const struct plan *plan = context->plan;
    put_format(values, "const v{}=", value);
    if (guard.length)
        put_format(values, "{}?", guard);
    TRY(web_emit_expr(context, binding->expr, values, error));
    put(values, guard.length ? TEXT(":null;") : TEXT(";"));
    if (guard.length)
        put_format(updates, "if({}){{", guard);
    put_format(updates, "n{}.dataset.routeFrame=v{};", node, value);
    const struct web_scope *row = web_split_row(context, site);
    if (!row)
        row = web_visit_row(plan, context->scope, binding->expr);
    bool split = context->split;
    if ((row && row->item_js.length) || (split && context->depth && web_split_pane(plan, site))) {
        struct slice visit = row && row->item_js.length ? format("{}[0]", row->item_js) : format("v{}", value);
        put_format(updates, "{{const nav=s[{}],stack=nav[1].find(t=>t[0]===nav[0])[1],"
                            "visit={},top=String(stack.at(-1)[0])===String(visit),pane=n{};",
                   plan->router.value, visit, node);
        if (split)
            TRY(web_split_binding(context, site, value, values, updates, guard, error));
        else {
            context->page.visit_rows = true;
            if (context->regions)
                put(updates, TEXT("pane.dataset.k=(pane._siteKey||=pane.dataset.k)+'['+visit+']';"));
            put(updates, TEXT("const inert=!top||!!pane._exactInert,changed=pane.inert!==inert||"
                              "(pane.dataset.routePane==='')===top;"
                              "pane.dataset.routePane=top?'0':'';"
                              "if(changed){pane.inert=inert;routeSettleInput(pane)}"));
        }
        put_byte(updates, '}');
    }
    if (guard.length)
        put_byte(updates, '}');
    return web_route_modal_binding(context, site, binding, node, value, values, updates, guard, error);
}
