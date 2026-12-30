// web/src/route_scroll.rs
#include "route-scroll.h"
#include "page-scroll.h"
#include "routes.h"

static bool scrolls(enum generated_overflow axis, enum generated_overflow cross, bool offset) {
    switch (generated_overflow_computed(axis, cross)) {
    case GENERATED_OVERFLOW_CLIP:
    case GENERATED_OVERFLOW_VISIBLE:
        return false;
    case GENERATED_OVERFLOW_HIDDEN:
        return offset;
    case GENERATED_OVERFLOW_AUTO:
    case GENERATED_OVERFLOW_SCROLL:
        return true;
    }
}

bool web_route_scroller(const struct plan *plan, uint32_t site) {
    const struct nodes_row *node = &plan->nodes.at[site];
    if (generated_node_type_scrolls_by_default(node->node_type))
        return true;
    bool left = false, top = false;
    enum generated_overflow x = GENERATED_OVERFLOW_VISIBLE, y = GENERATED_OVERFLOW_VISIBLE;
    EACH (binding, sites_node_bindings(plan, node)) {
        left |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_SCROLL_LEFT);
        top |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_SCROLL_TOP);
        bool horizontal = bindings_row_is_style(*binding, GENERATED_STYLE_ID_OVERFLOW_X);
        if (!horizontal && !bindings_row_is_style(*binding, GENERATED_STYLE_ID_OVERFLOW_Y))
            continue;
        struct slice_option literal = native_tables_literal_string(plan, binding->expr);
        struct generated_overflow_option value = generated_overflow_from_name(literal.value);
        if (!value.some)
            return true;
        if (horizontal)
            x = value.value;
        else
            y = value.value;
    }
    return scrolls(x, y, left) || scrolls(y, x, top);
}

static bool manual(const struct plan *plan, uint32_t site) {
    struct slice_option mode = sites_literal_text(plan, &plan->nodes.at[site], GENERATED_PROP_ID_SCROLL_RESTORATION);
    return slice_is(mode.value, "manual");
}

void web_route_scroll_node(struct web_projection *context, uint32_t site) {
    if (!context->route_history || !context->actions || !web_route_scroller(context->plan, site))
        return;
    struct slice key = manual(context->plan, site) ? TEXT("data-route-manual") : TEXT("data-route-scroll");
    web_attribute(&context->page.markup, key, format("{}", site));
}

bool web_route_scroll_active(const struct web_projection *context) {
    if (!context->route_history)
        return false;
    for (uint32_t i = 0; i < context->plan->nodes.count; i++)
        if (web_route_scroller(context->plan, i) && !manual(context->plan, i))
            return true;
    return false;
}

static bool scroll_peers(const struct plan *plan) {
    bool seen = false;
    for (uint32_t i = 0; i < plan->nodes.count; i++) {
        if (!web_route_scroller(plan, i))
            continue;
        if (seen || manual(plan, i))
            return true;
        seen = true;
        for (struct u32_option arm = plan->nodes.at[i].arm; arm.some;) {
            const struct regions_row *row = plan_region(plan, plan_arm(plan, arm.value)->region);
            if (row->kind == REGION_KIND_EACH && !web_router_row(plan, row))
                return true;
            arm = row->arm;
        }
    }
    return false;
}

// An overlay can leave a document in place and make it inert. Keep its
// position only while the visit that last showed it still owns the page.
static void document_visits(struct builder *out) {
    put(out, TEXT("const routePagesSeen=new Set;let routePagesLeft,routePageVisit;"
                  "function routePages(){return [...r.querySelectorAll('" WEB_DOCUMENT_PAGE "')]"
                  ".filter(n=>n.getClientRects().length)}"
                  "function routePageSeen(stack,page){"
                  "if(page&&!page.closest('[inert]'))routePagesSeen.add(stack.at(-1)[0])}"
                  "function routePageLeave(stack){const pages=routePages();"
                  "routePageSeen(stack,pages[0]);"
                  "routePageVisit=(stack.findLast(([id])=>routePagesSeen.has(id))??stack.at(-2)??stack.at(-1))[0];"
                  "routePagesLeft=new WeakSet(pages)}"));
}

// The live trail keeps row paths in memory. Sensitive and account pages never copy them to the browser.
static void capture(const struct web_projection *context, struct builder *out, bool retained, bool peers) {
    bool document = web_page_selected(context->plan);
    if (document)
        document_visits(out);
    if (retained)
        put(out, TEXT("const routeScrollMounts=new WeakMap;"
                      "function routeScrollConfirm(visit){const nodes=new WeakSet;"
                      "routeScrollMounts.set(visit,nodes);return nodes}"
                      "function routeScrollReset(before,next){"
                      "if(before[0]!==next[0])return routeScrollMounts.get(routeLeaf(next))}"));
    put(out, TEXT("function routeScrollStamp(record){const api="));
    put(out, web_local_history(context) ? TEXT("routeNavApi") : TEXT("globalThis.navigation"));
    put(out, TEXT(";if(!api?.currentEntry)return;"
                  "try{const state={...api.currentEntry.getState(),routeScope,at:cursor};"));
    if (web_visits_allowed(context->plan))
        put(out, TEXT("if(record?.boxes)state.scroll=record.boxes;else delete state.scroll;"));
    put(out, TEXT("api.updateCurrentEntry({state})}catch{}}"
                  "function routeScrollPath(node){"
                  "const path=[node.dataset.routeScroll];"
                  "for(let n=node;n&&n!==r;n=n.parentElement){"
                  "const {exactRowKey,exactVisit,routeFrame,k}=n.dataset;"));
    if (context->regions)
        put(out, TEXT("if(n.dataset.routePane==='0'){path.push('v@');continue}"));
    put(out, TEXT("if(exactRowKey!==undefined)path.push('r'+exactRowKey);"
                  "if(n.dataset.routeTop!==undefined||n.dataset.routePane!==undefined)"
                  "path.push('v'+(exactVisit??routeFrame));"
                  "if(k!==undefined)path.push('k'+k)}"
                  "return path.reverse()}"
                  "function routeScrollers(skip){"
                  "if(r.inert||r.hidden)return[];"
                  "const blocked=['[hidden]','[inert]:not([data-route-list],[data-route-width])'];"
                  "for(const pane of skip||[]){"
                  "if(!pane.isConnected)continue;"
                  "const key=pane.dataset.exactVisit===undefined?'data-route-frame':'data-exact-visit';"
                  "if(pane.hasAttribute(key))blocked.push('[data-route-top]['+key+'=\"'+CSS.escape(pane.getAttribute(key))+'\"]')}"
                  "const group=':is('+blocked.join(',')+')';"
                  "return r.querySelectorAll('[data-route-scroll]:not('+group+',:scope '+group+' *)')}"
                  "function routeScrollVisible(node){"
                  "const pane=node.closest('[data-route-top=false]');"
                  "return (!pane||routeScrollLists().includes(pane))&&node.getClientRects().length}"
                  "function routeScrollCapture(record,publish){"));
    if (document)
        put(out, TEXT("routePageLeave(routeStack(record.nav));"));
    // A short pane may not yet reach the stored offset. Preserve that target
    // across a departure unless the reader has taken over the scroll.
    put(out, TEXT("if(routeScrollWaiting?.record===record&&record.boxes"));
    if (peers)
        put(out, TEXT("&&!routeScrollWaiting.moved"));
    put(out, TEXT("){record.scroll=record.boxes.window;if(publish)routeScrollStamp(record);return}"));
    if (retained)
        put(out, TEXT("const visit=routeLeaf(record.nav),mounted=routeScrollConfirm(visit);"));
    put(out, TEXT("const nodes=[];for(const n of routeScrollers()){"
                  "if(!routeScrollVisible(n))continue;"));
    if (retained)
        put(out, TEXT("const pane=n.closest('[data-route-pane],[data-route-top]');"
                      "if(pane&&String(visit[0])===(pane.dataset.exactVisit??pane.dataset.routeFrame))mounted.add(n);"));
    put(out, TEXT("nodes.push([routeScrollPath(n),n.scrollLeft,n.scrollTop,null])}"
                  "record.boxes={visit:routeLeaf(record.nav)[0],window:record.scroll,nodes};"
                  "if(publish)routeScrollStamp(record)}"));
}

// Ignore notifications from the split's own style updates. Pending detail rows must still
// be placed if the list closes before the browser delivers the next frame.
static void pending_scroll(struct builder *out, bool embed, bool commands, bool peers) {
    put(out, TEXT("let routeScrollEpoch=0,routeScrollWaiting;"
                  "const routeScrollObserver=new MutationObserver(retryScroll);"
                  "function routeScrollCancel(){"));
    if (commands)
        put(out, TEXT("r._kept=null;"));
    put(out, TEXT("routeScrollWaiting=null;routeScrollEpoch++;routeScrollObserver.disconnect()}"
                  "function retryScroll(){const work=routeScrollWaiting;"
                  "if(work&&work.record===trail[cursor]&&!work.queued)routeScrollFrame(work)}"
                  "function routeScrollFinishList(pane){routeScrollWaiting?.skip.add(pane)}"
                  "function routeScrollResize(publish){const earlier=routeScrollObserver.takeRecords();"
                  "try{publish()}finally{routeScrollObserver.takeRecords();if(earlier.length)retryScroll()}}"
                  "for(const type of ['wheel','touchmove','pointerdown','keydown'])"));
    if (embed)
        put(out, TEXT("r."));
    put(out, TEXT("addEventListener(type,"));
    if (peers) {
        // The gesture owns the box and every ancestor it can scroll through.
        // A sibling still waiting for its content keeps its saved position.
        put(out, TEXT("e=>{const work=routeScrollWaiting,"
                      "pane=e.target.closest?.('[data-route-scroll],[data-route-manual]');"
                      "if(work&&pane){const moved=work.moved||=new WeakSet;"
                      "if(moved.has(pane))return;"
                      "for(const node of e.composedPath())moved.add(node);return retryScroll()}"
                      "if(!pane?.hasAttribute('data-route-manual'))routeScrollCancel()}"));
    } else {
        put(out, TEXT("routeScrollCancel"));
    }
    put(out, TEXT(",{capture:true,passive:true});"
                  "r.addEventListener('load',retryScroll,true);"
                  "function routeScrollFrame(work){"
                  "work.queued=true;requestAnimationFrame(()=>{work.queued=false;"));
    if (commands)
        put(out, TEXT("if(r._kept===work.kept)r._kept=null;"));
    put(out, TEXT("if(work.epoch!==routeScrollEpoch||work.record!==trail[cursor]||!r.isConnected)return;"
                  "routeScrollObserver.disconnect();"
                  "if(!routeScrollPlace(work)){routeScrollWaiting=null;return}"
                  "routeScrollWaiting=work;"
                  "routeScrollObserver.observe(r,{subtree:true,childList:true,attributes:true,characterData:true});"));
    if (!embed)
        put(out, TEXT("routeScrollObserver.observe(document.head,{childList:true})"));
    put(out, TEXT("})}"));
    if (embed)
        put(out, TEXT("routeEmbedAc.signal.addEventListener('abort',routeScrollCancel,{once:true});"));
}

static void route_placement(struct builder *out, bool retained, bool embed, bool commands, bool document,
                            bool peers) {
    struct slice selection = retained ? TEXT(",selection") : TEXT("");
    put_format(out, "function routeScrollPlace({{saved,skip{}{}{}{}}}){{", selection,
               commands ? TEXT(",kept") : TEXT(""), document ? TEXT(",left,owner,record") : TEXT(""),
               peers ? TEXT(",moved") : TEXT(""));
    put(out, TEXT("let waiting=false;const rows=new Map;"
                  "for(const row of saved?.nodes||[])rows.set(JSON.stringify(row[0]),row);"
                  "function place(n,x,y){"));
    if (peers)
        put(out, TEXT("if(moved?.has(n))return;"));
    put(out, TEXT("const port="));
    put(out, embed ? TEXT("n;") : TEXT("n===window?document.scrollingElement:n;"));
    put(out, TEXT("if(!port)return;"));
    if (commands)
        put(out, TEXT("const [left,top]=kept?.get(port)||[];"
                      "if(!x&&left)x=port.scrollLeft;if(!y&&top)y=port.scrollTop;"));
    put(out, TEXT("if(port.scrollLeft!==x||port.scrollTop!==y)n.scrollTo({left:x,top:y,behavior:'instant'});"
                  "if(saved&&(port.scrollLeft!==x||port.scrollTop!==y))waiting=true}"
                  "for(const node of routeScrollers(skip)){"));
    if (retained)
        put(out, TEXT("if(selection?.has(node))continue;"));
    put(out, TEXT("const key=saved&&JSON.stringify(routeScrollPath(node)),entry=rows.get(key);"
                  "if(!routeScrollVisible(node))continue;"
                  "if(entry){rows.delete(key);place(node,entry[1],entry[2])}"
                  "else if(!node.hasAttribute('data-exact-list'))"
                  "place(node,saved?0:node._offsets?.scrollLeft??0,saved?0:node._offsets?.scrollTop??0)}"
                  "if(rows.size){const covered=new Set;"
                  "for(const pane of r.querySelectorAll('[data-route-top]'))"
                  "if(skip.has(pane)||pane.dataset.routeTop==='false'&&!routeScrollLists().includes(pane))"
                  "covered.add('v'+(pane.dataset.exactVisit??pane.dataset.routeFrame));"
                  "for(const [path,x,y]of rows.values())"
                  "if((x||y)&&!path.some(key=>covered.has(key)))waiting=true}"));
    if (document) {
        put(out, TEXT("dispatchEvent(new Event('exact-page'));"
                      "const page=routePages()[0],stack=routeStack(record.nav),"
                      "still=left?.has(page)&&page.closest('[inert]')&&stack.some(([id])=>id===owner);"
                      "if(saved)place(window,...(saved.window??[0,0]));"
                      "else if(saved===null&&!still)place(window,page?._offsets?.scrollLeft??0,"
                      "page?._offsets?.scrollTop??0);routePageSeen(stack,page);"));
    } else {
        put(out, embed ? TEXT("place(r,") : TEXT("place(window,"));
        put(out, TEXT("...(saved?.window??[0,0]));"));
    }
    put(out, TEXT("return waiting}"));
    put_format(out, "function routeScrollStart(saved,skip,now{}){{routeScrollCancel();"
                    "const work={{epoch:routeScrollEpoch,record:trail[cursor],saved,skip{}}};",
               selection, selection);
    if (document)
        put(out, TEXT("work.left=routePagesLeft;work.owner=routePageVisit;routePagesLeft=null;"));
    put(out, TEXT("if(now)routeScrollPlace(work);"));
    if (commands) {
        put(out, TEXT("if(!saved)work.kept=r._kept=Object.assign(new Map(),{nodes:()=>["));
        put(out, embed ? TEXT("r") : TEXT("document.scrollingElement??r"));
        put(out, TEXT(",...routeScrollers(skip)]});"));
    }
    put(out, TEXT("routeScrollFrame(work)}"));
}

void web_route_scroll_runtime(const struct web_projection *context, struct builder *out) {
    bool declared = context->plan->route_splits.count != 0;
    uint32_t tabs = 0;
    EACH (route, context->plan->routes)
        tabs += route->tab && !route->notfound;
    // Only nodes still mounted for the same visit keep their position on tab selection.
    bool retained = tabs > 1 && context->page.visit_rows;
    bool peers = scroll_peers(context->plan);
    struct slice selection = retained ? TEXT(",routeScrollReset(before,next)") : TEXT("");
    if (!context->split)
        put(out, TEXT("const routeScrollLists=()=>[];"));
    else if (declared)
        put(out, TEXT("let routeScrollPrevious=[];const routeScrollLists=()=>routeSplitPanes;"));
    else
        put(out, TEXT("const routeScrollLists=()=>routeSplitShown&&routeSplitPane?[routeSplitPane]:[];"));
    capture(context, out, retained, peers);
    pending_scroll(out, web_embedded_routes(context), context->page.scroll.pending, peers);
    route_placement(out, retained, web_embedded_routes(context), context->page.scroll.pending,
                    web_page_selected(context->plan), peers);
    if (!context->split) {
        put_format(out, "function routeScrollRestore(dest){{routeScrollStart(dest.boxes,new Set,false)}}"
                        "function routeScrollMove(before,next){{routeScrollStart(null,new Set,true{})}}",
                   selection);
        return;
    }
    put(out, TEXT("function routeScrollRetained(){return new Set("));
    put(out, declared ? TEXT("routeSplitPanes.filter(n=>routeScrollPrevious.includes(n))")
                      : TEXT("routeSplitRetained?[routeSplitRetained]:[]"));
    put(out, TEXT(")}"
                  "function routeScrollRestore(dest){routeScrollStart(dest.boxes,routeScrollRetained(),false)}"
                  "function routeScrollMove(before,next){"
                  "const old=routeStack(before),now=routeStack(next),"
                  "shorter=now.length<old.length&&before[0]===next[0]&&old[0][0]===now[0][0]&&old[0][2]===now[0][2];"
                  "const skip=new Set(routeScrollLists().filter(n=>n.dataset.routeTop==='false'));"
                  "if(shorter&&"));
    put(out, declared ? TEXT("routeSplitShown") : TEXT("matchMedia(routeSplitMedia.media).matches"));
    put_format(out, ")for(const pane of routeScrollRetained())skip.add(pane);"
                    "routeScrollStart(null,skip,!shorter||!skip.size{})}}", selection);
}
