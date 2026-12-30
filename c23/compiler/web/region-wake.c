// web/src/tx_wake.rs and regions/data_split.rs
#include "region-wake.h"
#include "regions.h"
#include "events.h"
#include "inert.h"
#include "routes.h"
#include "route-scroll.h"
#include "persistence.h"
#include "list-window.h"
#include "modules.h"
#include "media.h"

#define RETRY "clearTimeout(t),t=setTimeout(go,w*=3e4>w?2:1);"

bool web_region_can_wait(const struct web_projection *context) {
    const struct plan *plan = context->plan;
    if (plan->timers.count || plan->resources.count || plan->mutations.count || plan->route_guards.count
        || plan->module_events.count || plan->tools.count || plan->sequences.count || context->page.decorations
        || context->page.draws || context->page.commands.locale || context->window_mode || web_media_active(context)
        || web_modules_enabled(context) || web_list_windows(plan) || web_persistence_slots(plan).count
        || web_view_reads_address(context))
        return false;
    EACH (handler, plan->handlers)
        switch (handler->event) {
        case EVENT_KIND_PRESS:
        case EVENT_KIND_INPUT:
        case EVENT_KIND_CHANGE:
        case EVENT_KIND_SUBMIT:
        case EVENT_KIND_NAVIGATE:
        case EVENT_KIND_CLOSE:
            break;
        default:
            return false;
        }
    return true;
}

// Module evaluation has no document.currentScript. The root belongs to the
// document that requested the module, including when the module is cached.
struct slice web_region_module(const struct web_projection *context, struct slice script) {
    const struct slice start = TEXT("(()=>{'use strict';let state=[];");
    const struct slice root = TEXT("const $sessionRoot=document.currentScript.parentElement;");
    if (context->plan->resources.count || context->plan->mutations.count) {
        struct slice tail;
        if (slice_strip_prefix(script, start, &tail) && slice_strip_prefix(tail, root, &tail))
            script = format("{}{}", start, tail);
    }
    return format("export default function($sessionRoot){{{}}}", script);
}

static struct slice closed(const struct web_projection *context, struct slice node, struct slice selector) {
    if (!web_inert_modal(context))
        return format("{}.closest('{}')", node, selector);
    struct slice others = slice_replace(selector, TEXT("[inert],"), TEXT(""));
    others = slice_replace(others, TEXT(",[inert]"), TEXT(""));
    return format("({}.closest('{}')||{})", node, others, web_inert_blocks(context, node));
}

struct mouse_replay {
    bool record, offsets;
};

static struct mouse_replay mouse_replay(const struct plan *plan) {
    struct mouse_replay mouse = {};
    EACH (handler, plan->handlers) {
        if (handler->event != EVENT_KIND_PRESS)
            continue;
        const struct actions_row *action = plan_action(plan, handler->action);
        if (action->params.len != handler->args.len + 1)
            continue;
        uint32_t type = plan->params.at[action->params.start + handler->args.len].ty;
        const struct types_row *param = plan_type(plan, type);
        if (param->kind == TYPE_KIND_RECORD) {
            mouse.record = true;
            mouse.offsets |= param->fields.len > 7;
        }
    }
    return mouse;
}

static void click(struct mouse_replay mouse, struct builder *out) {
    put(out, TEXT("if(e._exactArrow)e._exactArrow();else "));
    if (mouse.offsets)
        put(out, TEXT("n.dispatchEvent(Object.assign(new MouseEvent('click',e),{_point:e._point}));"));
    else if (mouse.record)
        put(out, TEXT("n.dispatchEvent(new MouseEvent('click',e));"));
    else
        put(out, TEXT("n.click();"));
}

static void link_guard(const struct web_projection *context, struct builder *out) {
    put(out, TEXT("function local(e,a){if(e.defaultPrevented||e.button||e.ctrlKey||e.metaKey||e.altKey||e.shiftKey||"
                  "a.matches('[target]:not([target=\"\"],[target=_self i]),[download]'))return false;"
                  "const raw=a.getAttribute('href');if(!raw.startsWith('/')||raw.startsWith('//'))return false;"
                  "const path=raw.split(/[?#]/,1)[0];return !("));
    web_external_paths(context, out);
    put(out, TEXT(")}"));
}

// Keep the original spelling of reserved parameters until the router arrives.
// Replacing an unchanged address would also clear the entry's navigation state.
static void open_address(const struct plan *plan, struct builder *out) {
    if (plan->query_params.count)
        return;
    uint32_t tabs = 0;
    EACH (route, plan->routes)
        tabs += route->tab && !route->notfound;
    if (tabs >= 2)
        put(out, TEXT("(q=>q!==location.search&&history.replaceState(history.state,'',location.pathname+q+location.hash))"
                      "(location.search.slice(1).split('&').filter(p=>/^_(context$|outlet\\.)/.test("
                      "[...new URLSearchParams(p).keys()][0])).map((p,i)=>(i?'&':'?')+p).join(''));"));
    else
        put(out, TEXT("if(location.search)history.replaceState(history.state,'',location.pathname+location.hash);"));
}

// In the inline case the listener can attach before the original click reaches
// its target. Dispatching a second click would also run native commands twice.
static void lazy(const struct web_projection *context, struct slice script, bool shared, struct builder *out) {
    put(out, TEXT("(()=>{const s=document.currentScript,r=s.parentElement,iu=location.pathname+location.search;"
                  "s.remove();function _boot(_s,initUrl){"));
    put(out, script);
    put(out, TEXT("}let aw=0;const dirty=new Map(),ac=new AbortController(),nv=globalThis.navigation,"
                  "sig={capture:1,signal:ac.signal},on=(t,e,f)=>t.addEventListener(e,f,sig),"
                  "stop=e=>{e.preventDefault();e.stopPropagation()},inp='input,textarea,select',"
                  "btn='button,[role=button],[role=tab],[role=checkbox],[role=switch],[role=radio],[data-exact-press],summary[data-exact-open]',"
                  "ev=(n,t)=>n.dispatchEvent(new Event(t,{bubbles:1,cancelable:1}));"
                  "function wake(){if(aw)return;aw=1;ac.abort();"
                  "const vs=[...dirty].map(([n,k])=>{const p=n.type==='checkbox'||n.type==='radio'?'checked':'value';"
                  "return[n,k,p,n[p]]});dirty.clear();_boot(1,iu);"
                  "for(const[n,k,p,v]of vs){if(!r.contains(n))continue;if(n[p]!==v)n[p]=v;"
                  "if(n.model!==v)for(const[t,e]of k)e.eventPhase||ev(n,t)}}"));
    link_guard(context, out);
    put(out, TEXT("on(r,'pointerdown',e=>{const a=e.target.closest?.('a[href]');"
                  "if(a?local(e,a):e.target.closest?.(btn+','+inp+',label'))wake()});"
                  "on(r,'focusin',e=>{if(e.target.matches?.(inp))wake()});"
                  "on(r,'keydown',e=>{if(/^(Arrow|Enter$| $)/.test(e.key))wake()});"
                  "const mk=e=>{const n=e.target;if(n.matches?.(inp)){"
                  "(dirty.get(n)??dirty.set(n,new Map()).get(n)).set(e.type,e);wake()}};"
                  "on(r,'input',mk);on(r,'change',mk);on(r,'click',e=>{const a=e.target.closest?.('a[href]');"
                  "if(a){if(local(e,a))wake();return}const n=e.target.closest?.(btn);if(!n||"));
    put(out, closed(context, TEXT("n"), TEXT("a,[inert],:disabled:not(fieldset)")));
    put(out, TEXT(")return;if(n.localName==='input')return mk(e);wake();if(!r.contains(n)||"));
    put(out, closed(context, TEXT("n"), TEXT("[inert],:disabled:not(fieldset)")));
    put(out, TEXT(")stop(e)});on(r,'submit',e=>{const n=e.target;if(!n)return;stop(e);wake();"
                  "if(r.contains(n))ev(n,'submit')});"
                  "on(self,'popstate',()=>iu===location.pathname+location.search?wake():location.reload());"));
    if (shared) {
        struct mouse_replay mouse = mouse_replay(context->plan);
        put(out, TEXT("r._eac.abort();const q=r._eq;delete r._eq;delete r._eac;"
                      "for(const [n,k]of r._ed)dirty.set(n,k);delete r._ed;"
                      "if(q.length||dirty.size)wake();for(const [k,n,e]of q){if(!r.contains(n)||"));
        put(out, closed(context, TEXT("n"), TEXT("[inert],:disabled:not(fieldset)")));
        put(out, TEXT(")continue;if(k)ev(n,'submit');else "));
        click(mouse, out);
        put_byte(out, '}');
    }
    put(out, TEXT("if(history.state?.routeScope!=null||(nv?nv.currentEntry?.getState():history.state)?.router)wake();"
                  "})();"));
}

void web_region_lazy(struct web_projection *context, struct slice script) {
    put(&context->page.markup, TEXT("<script>"));
    lazy(context, script, false, &context->page.markup);
    put(&context->page.markup, TEXT("</script>"));
}

struct slice web_region_shared(const struct web_projection *context, struct slice script) {
    struct builder out = {};
    lazy(context, script, true, &out);
    return built(&out);
}

struct slice web_region_queue(const struct web_projection *context, struct slice initial) {
    struct builder out = {};
    put(&out, TEXT("<script>(()=>{const s=document.currentScript,r=s.parentElement;s.remove();"
                   "const q=r._eq=[],dirty=r._ed=new Map(),ac=r._eac=new AbortController(),"
                   "sig={capture:1,signal:ac.signal};r.addEventListener('click',e=>{"
                   "const t=e.target?.closest?.('button,[role=button],[role=tab],[role=checkbox],"
                   "[role=switch],[role=radio],[data-exact-press],summary[data-exact-open]');if(!t||"));
    put(&out, closed(context, TEXT("t"), TEXT("a,[inert],:disabled:not(fieldset)")));
    put(&out, TEXT(")return;e.preventDefault();e.stopPropagation();"));
    put(&out, web_hold_point(mouse_replay(context->plan).offsets));
    put(&out, TEXT("q.push([0,t,e])},sig);r.addEventListener('submit',e=>{if(!e.target)return;"
                   "e.preventDefault();e.stopPropagation();q.push([1,e.target,e])},sig);"
                   "const mk=e=>{const n=e.target;if(n.matches?.('input,textarea,select'))"
                   "(dirty.get(n)??dirty.set(n,new Map()).get(n)).set(e.type,e)};"
                   "r.addEventListener('input',mk,sig);r.addEventListener('change',mk,sig);"));
    if (initial.length)
        put_format(&out, "r._ir={};", initial);
    put(&out, TEXT("})();</script>"));
    return built(&out);
}

// A session asleep until the first action keeps the latest draft for each
// edited control. The first link runs through the live router once it attaches.
void web_region_wake(struct web_projection *context, struct slice boot_path, struct slice integrity, bool asleep) {
    static const char verified[] = {
#embed "../../../web/src/region-verified.js"
    };
    struct builder *out = &context->page.markup;
    struct mouse_replay mouse = mouse_replay(context->plan);
    put(out, TEXT("<script>(()=>{const s=document.currentScript,r=s.parentElement;s.remove();"));
    open_address(context->plan, out);
    put(out, (struct slice){verified, sizeof verified});
    link_guard(context, out);
    put(out, TEXT("let mp,aw=0,t,w=250;const dirty=new Map(),q=[],ac=new AbortController(),"
                  "sig={capture:1,signal:ac.signal},on=(t,e,f)=>t.addEventListener(e,f,sig),"
                  "inp='input,textarea,select',btn='button,[role=button],[role=tab],[data-exact-press],summary[data-exact-open]',"
                  "hold=(e,k,n)=>{e.preventDefault();e.stopPropagation();q.push([k,n,e]);go()},"
                  "ev=(n,t)=>n.dispatchEvent(new Event(t,{bubbles:1,cancelable:1})),"
                  "load=()=>mp||=verifiedRegion("));
    put(out, json_print(json_text(boot_path)));
    put_byte(out, ',');
    put(out, json_print(json_text(integrity)));
    put(out, TEXT(").then(m=>m.default).catch(e=>{mp=null;throw e}),"
                  "go=e=>{if(aw)return;w=e?250:w;load().then(fn=>{if(aw)return;aw=1;ac.abort();clearTimeout(t);"
                  "const vs=[...dirty].map(([n,k])=>{const p=n.type==='checkbox'||n.type==='radio'?'checked':'value';"
                  "return[n,k,p,n[p]]});dirty.clear();fn(r);"
                  "for(const[n,k,p,v]of vs){if(!r.contains(n))continue;if(n[p]!==v)n[p]=v;"
                  "if(n.model!==v)for(const[t,e]of k)e.eventPhase||ev(n,t)}"
                  "for(const[k,n,e]of q.splice(0)){if(!r.contains(n)||"));
    put(out, closed(context, TEXT("n"), TEXT("[inert],:disabled:not(fieldset)")));
    put(out, TEXT(")continue;if(k)ev(n,'submit');else "));
    click(mouse, out);
    put(out, TEXT("}},()=>{if(!aw){q.length=0;" RETRY "on(self,'online',go)}})};"
                  "on(r,'pointerdown',e=>{const a=e.target.closest?.('a[href]');"
                  "if(a?!local(e,a):!e.target.closest?.(btn+','+inp))return;load().catch(()=>{})});"
                  "on(r,'focusin',e=>{if(e.target.matches?.(inp))load().catch(()=>{})});"
                  "const mk=e=>{const n=e.target;if(n.matches?.(inp)){"
                  "(dirty.get(n)??dirty.set(n,new Map()).get(n)).set(e.type,e);go()}};"
                  "on(r,'input',mk);on(r,'change',mk);"
                  "on(r,'click',e=>{const a=e.target.closest?.('a[href]');"
                  "if(a){if(local(e,a))hold(e,0,a);return}const n=e.target.closest?.(btn);if(!n||"));
    put(out, closed(context, TEXT("n"), TEXT("a,[inert],:disabled:not(fieldset)")));
    put(out, TEXT(")return;"));
    put(out, web_hold_point(mouse.offsets));
    put(out, TEXT("hold(e,0,n)});on(r,'submit',e=>{if(e.target)hold(e,1,e.target)});"
                  "on(self,'popstate',()=>location.reload());"));
    if (web_route_scroll_active(context)) {
        // A reader can scroll the published page while its router is in flight.
        put(out, TEXT("const nv=globalThis.navigation;"
                      "if(nv)on(nv,'navigate',e=>{if(e.navigationType==='traverse')go()});"
                      "for(const type of ['wheel','touchmove','pointerdown','keydown'])"
                      "on(r,type,e=>{if(!e.target.closest?.('[data-route-manual]'))r._scrollClaim=true});"
                      "if(location.hash||nv?.currentEntry?.getState()?.place)go();"));
    }
    if (!asleep)
        put(out, TEXT("go();"));
    put(out, TEXT("})();</script>"));
}

static struct slice inputs(const struct plan *plan) {
    bool input = false, select = false, area = false;
    EACH (node, plan->nodes) {
        if (node->node_type == GENERATED_NODE_TYPE_TEXT_INPUT) {
            if (slice_is(sites_literal_text(plan, node, GENERATED_PROP_ID_SEMANTIC_TAG).value, "textarea"))
                area = true;
            else
                input = true;
        } else if (node->node_type == GENERATED_NODE_TYPE_CONTROL) {
            struct slice type = sites_literal_text(plan, node, GENERATED_PROP_ID_TYPE).value;
            select |= slice_is(type, "select");
            input |= !slice_in(type, "button", "select", "progress");
        }
    }
    struct slice_list selectors = {};
    if (input)
        PUSH(&selectors, TEXT("input:not([type=file])"));
    if (select)
        PUSH(&selectors, TEXT("select"));
    if (area)
        PUSH(&selectors, TEXT("textarea"));
    if (!selectors.count)
        return TEXT("[]");
    return format("[...r.querySelectorAll('{}')].map(n=>[n,n.value,n.checked])", slice_join(selectors, TEXT(",")));
}

// The browser rolls a checkbox back after the cancelled click. Its saved
// draft must also precede the toggle, since replay performs the click again.
struct slice web_region_capture(const struct web_projection *context, struct slice start) {
    struct builder out = {};
    struct mouse_replay mouse = mouse_replay(context->plan);
    struct slice press = web_region_press(context);
    put(&out, TEXT("<script>"));
    if (press.length)
        put_format(&out, "const regionPress={};", json_print(json_text(press)));
    put(&out, TEXT("{const s=document.currentScript,r=s.parentNode;let w=250,t,o;"));
    if (press.length) {
        link_guard(context, &out);
        put(&out, TEXT("let detach,pending;const press=()=>import(regionPress),address=location.pathname+location.search,"
                       "moved=()=>address!==location.pathname+location.search,"
                       "back=()=>{if(!pending&&moved())location.reload()};addEventListener('popstate',back);"));
        // Navigation commits before a route module arrives. If a fragment
        // supersedes the transfer, it belongs to the document still on screen.
        put(&out, TEXT("function visit(e){if(e.hashChange){const saved=pending;if(saved)"
                       "navigation.addEventListener('navigatesuccess',()=>{"
                       "if(e.signal.aborted||pending!==saved)return;pending=null;"
                       "history.replaceState(history.state,'',address+new URL(e.destination.url).hash);"
                       "if(saved.state!==undefined)navigation.updateCurrentEntry({state:saved.state})"
                       "},{once:true,signal:e.signal});return}"
                       "if(!e.canIntercept||e.sourceElement||e.downloadRequest!==null||"
                       "e.navigationType==='reload'||e.navigationType==='traverse'||e.destination.sameDocument)return;"
                       "const url=new URL(e.destination.url),path=url.pathname;if(url.origin!==location.origin||"));
        web_external_paths(context, &out);
        put(&out, TEXT(")return;const saved=pending={state:pending?.state??navigation.currentEntry.getState()};"
                       "e.intercept({focusReset:'manual',scroll:'manual',async handler(){"
                       "try{const m=await press();e.signal.throwIfAborted();const page=m.request(path);"
                       "if(!page)return location.reload();await page;e.signal.throwIfAborted();await d()}"
                       "catch(error){if(!e.signal.aborted&&pending===saved)location.reload();throw error}}})}"
                       "globalThis.navigation?.addEventListener('navigate',visit);"));
    }
    put(&out, TEXT("const go=e=>{w=e?250:w;d()},d="));
    if (press.length) {
        put(&out, TEXT("function regionCapture(e){if(e){const anchor=e.target.closest?.('a[href]');"
                       "if(anchor&&(!local(e,anchor)||detach&&!anchor.hash))return;if("));
        put(&out, closed(context, TEXT("e.target"), TEXT("[inert],:disabled:not(fieldset)")));
    } else {
        put(&out, TEXT("e=>{if(e){if("));
        put(&out, closed(context, TEXT("e.target"), TEXT("a[href],[inert],:disabled:not(fieldset)")));
    }
    put(&out, TEXT(")return;e.preventDefault();e.stopPropagation();const t=e.target,"
                   "a=t.click?t.matches('img')&&t:t.closest('svg[data-k]'),"
                   "n=a&&a.closest('button,[role]:not([role=img])')||a||t;"));
    put(&out, web_hold_point(mouse.offsets));
    put(&out, TEXT("d.held.push([n,d.values(),e])}return "));
    if (context->plan->route_guards.count)
        put(&out, TEXT("document.body.exactStart="));
    put(&out, TEXT("o||=("));
    put(&out, slice_replace(start, TEXT("<"), TEXT("\\u003c")));
    // Activation schedules preview messages in a microtask. Replay held presses
    // in the same turn so a press can retire the frame before delivery.
    put(&out, TEXT(").then(activate=>{"));
    if (press.length)
        put(&out, TEXT("detach?.();removeEventListener('popstate',back);"
                       "globalThis.navigation?.removeEventListener('navigate',visit);"
                       "if(!pending&&moved())return location.reload();"));
    put(&out, TEXT("const held=d.held,now=d.values();"
                   "r.removeEventListener('click',d,true);d.held=null;s.remove();clearTimeout(t);"
                   "activate();"
                   "const put=(values,was)=>{for(const[i,[n,value,checked]]of values.entries()){"
                   "if(!n.isConnected||n.value===value&&n.checked===checked||was?.[i]?.[1]===value&&was[i][2]===checked)"
                   "continue;if(n.type==='checkbox'||n.type==='radio')n.checked=checked;else n.value=value;"
                   "for(const type of ['input','change'])n.dispatchEvent(new Event(type,{bubbles:true}))}};"
                   "let last;for(const[n,values,e]of held){"
                   "if(n.type==='checkbox')for(const v of values)if(v[0]===n)v[2]=!v[2];"
                   "put(values,last);last=values;if(!n.isConnected||!r.contains(n)||"));
    put(&out, closed(context, TEXT("n"), TEXT(":disabled:not(fieldset),[inert]")));
    put(&out, TEXT(")continue;"));
    click(mouse, &out);
    put(&out, TEXT("}if(last)put(now,last)},e=>{d.held=[];console.error(e);if(s.isConnected){o=null;"
                   RETRY "for(const type of ['online','keydown','pointerdown','input'])"
                   "addEventListener(type,go,{once:true})}})};d.values=()=>"));
    put(&out, inputs(context->plan));
    put(&out, TEXT(";d.held=[];r.addEventListener('click',d,1);"));
    // A translated document needs the reader's language before the first
    // interaction. Use the same activation promise when a press arrives early.
    if (press.length && !web_region_language(context))
        // Install the shared navigation listener after parsing. The current page and
        // continuation load together only when the user opens a link or acts.
        put(&out, TEXT("if(globalThis.navigation&&globalThis.NavigateEvent&&'sourceElement'in NavigateEvent.prototype)"
                       "addEventListener('DOMContentLoaded',()=>setTimeout(()=>{"
                       "if(s.isConnected)press().then(m=>{if(s.isConnected)"
                       "detach=m.listen(r,local,a=>{if(a)d.held.push([a,d.values(),{bubbles:true,cancelable:true}]);"
                       "d()})},()=>{})}));"));
    else
        put(&out, TEXT("d()"));
    put(&out, TEXT("}</script>"));
    return built(&out);
}
