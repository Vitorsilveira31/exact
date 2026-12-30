// web/src/route_codec.rs and route-guards.js (LLP 1212.001)
#include "routes.h"
#include "emit-expr.h"
#include "guard-opening.h"
#include "resources.h"
#include "host-sources.h"
#include "development.h"
#include "regions.h"
#include "route-modal.h"

static bool takes_next(const struct plan *plan, uint32_t target) {
    EACH (param, plan->route_params)
        if (param->route == target && param->is_query && slice_is(plan_str(plan, param->name), "next"))
            return true;
    EACH (param, plan->query_params)
        if (slice_is(plan_str(plan, param->name), "next"))
            return true;
    return false;
}

static void quoted(struct builder *out, struct slice text) {
    put(out, slice_replace(json_print(json_text(text)), TEXT("<"), TEXT("\\u003c")));
}

static bool rules(struct web_projection *context, struct builder *out, struct slice_set *flags,
                  struct u32_set *resources, struct slice *error) {
    const struct plan *plan = context->plan;
    uint32_t roots = 0;
    bool guarded_root = false;
    put(out, TEXT("const rules=["));
    for (uint32_t i = 0; i < plan->routes.count; ++i) {
        const struct routes_row *row = &plan->routes.at[i];
        bool root = row->tab || (!roots && !row->notfound && !row->parent.some);
        roots += root;
        if (row->tab)
            slice_set_add(flags, TEXT("tabs"));
        bool started = false;
        EACH (g, plan->route_guards) {
            if (g->route != i)
                continue;
            guarded_root |= root;
            if (!started) {
                put_byte(out, '[');
                quoted(out, plan_str(plan, row->name));
                put(out, TEXT(",["));
                started = true;
            }
            put(out, TEXT("[()=>{s[routerSlot]=[nav.tab,nav.tabs,nav.next];return ("));
            TRY(web_emit_expr(context, g->predicate, out, error));
            put(out, TEXT(")===true},"));
            const struct routes_row *target = &plan->routes.at[g->redirect_to];
            quoted(out, plan_str(plan, target->pattern));
            bool next = takes_next(plan, g->redirect_to);
            if (next)
                slice_set_add(flags, TEXT("next"));
            put(out, next ? TEXT(",1,[") : TEXT(",0,["));
            EACH (id, plan_route_guard_resources(plan, g)) {
                put_format(out, "{},", *id);
                u32_set_add(resources, *id);
            }
            put_byte(out, ']');
            while (!target->tab && target->parent.some)
                target = &plan->routes.at[target->parent.value];
            if (target->tab) {
                put_byte(out, ',');
                quoted(out, plan_str(plan, target->name));
            }
            put(out, TEXT("],"));
        }
        if (started)
            put(out, TEXT("]],"));
    }
    if (roots > 1 && guarded_root)
        slice_set_add(flags, TEXT("refusals"));
    put(out, TEXT("];"));
    return true;
}

// A reset invalidates old window messages. A receiving page rechecks its own
// predicates and keeps its current visits when they are still admitted.
static void generations(const struct web_projection *context, struct builder *out, bool asks, bool calls,
                        bool resets) {
    static const char session[] = {
#embed "../../../web/src/route-session.js"
    };
    struct slice auth, head, tail;
    if (!slice_split_once((struct slice){session, sizeof session}, TEXT("/*auth-fence{*/const routeAfKey="),
                          nullptr, &auth)
        || !slice_split_once(auth, TEXT("/*}guards*//*}else{*//*}auth-fence*/"), &auth, nullptr)
        || !slice_split_once(auth, TEXT("if(!published||routeFenceBusy)return;"), &head, &tail)
        || !slice_split_once(tail, TEXT("function routeFencePoll(){"), nullptr, &tail))
        UNREACHABLE("route session fence");
    struct builder source = {};
    put(&source, TEXT("const routeAfKey="));
    put(&source, head);
    put(&source, TEXT("if(routeFenceBusy)return;routeFenceBusy=true;"
                      "try{turn(s=>{const w=s.slice();w.mode=s.mode;"));
    if (web_drops_answers(context))
        put(&source, TEXT("$dropAnswers();"));
    put(&source, TEXT("if(cleared||!guardRoutes(s).admitted()){"
                      "let safe='/';try{safe=codec.routeURL(url,true).url}catch{}"
                      "stageRoute(s,w,codec.move(s[routerSlot],'reset',safe))}"
                      "paint(w);w.navigate?.()})}finally{routeFenceBusy=false}}function routeFencePoll(){"));
    put(&source, tail);
    put(&source, TEXT("/*}guards*/"));
    struct slice_set flags = {};
    slice_set_add(&flags, TEXT("guards"));
    if (resets)
        slice_set_add(&flags, TEXT("local-fence"));
    if (asks)
        slice_set_add(&flags, TEXT("asks"));
    if (calls)
        slice_set_add(&flags, TEXT("fence-calls"));
    put(out, TEXT("function routeTop(){return routeLeaf(state[routerSlot])}"));
    struct builder runtime = {};
    web_route_source(&runtime, flags,
                     slice_replace(built(&source), TEXT("/*app.key*/"), web_route_app_key(context)));
    struct slice code = built(&runtime);
    if (asks) {
        code = slice_replace(code, TEXT("if(published&&!routeFenceBusy)return turn(()=>{});"),
                             TEXT("if(!routeFenceBusy)return turn(()=>paint(state));"));
        code = slice_replace(code, TEXT("routeSettled=new Set();routeAsk="), TEXT("routeAsk="));
    }
    if (calls)
        code = slice_replace(code, TEXT("...m.waiting"), TEXT("...(m.waiting||[])"));
    put(out, code);
}

// Only the router is portable. A new document rechecks the guards with new
// state, even when a visit survives a reload.
static void guard_history(const struct web_projection *context, struct builder *out, bool tabs, bool resets) {
    static const char valid[] = {
#embed "../../../web/src/route-valid.js"
    };
    put_format(out, "const guardVersion='{}';", web_region_version(context));
    if (tabs)
        put(out, TEXT("let guardRestored=false;"));
    if (tabs && (!web_development(context) || resets)) {
        struct slice_set flags = {};
        slice_set_add(&flags, TEXT("tabs"));
        put(out, TEXT("if(guardOpening?.guardVersion===guardVersion&&guardOpening.authGen===routeAuthGen"
                      "&&Number.isFinite(guardOpening.routeScope)&&Number.isSafeInteger(guardOpening.at)"
                      "&&guardOpening.at>=0&&guardOpening.at<4294967295){"
                      "try{const router=guardOpening.router,d=codec.routeURL(location.pathname+location.search,true),"
                      "routeTab=(tabs,n)=>tabs.find(t=>t[0]===n),I=Number.isSafeInteger,Q=new Set;"
                      "if("));
        web_route_source(out, flags, (struct slice){valid, sizeof valid});
        put(out, TEXT("){const saved=[router.tab,router.tabs,router.next];"
                      "if(routeAddress(routeLeaf(saved))===d.url+location.hash){"
                      "const {routeScope:scope,at}=guardOpening;"
                      "history.replaceState({...history.state,routeScope:scope,at},'');"
                      "const start=trail[cursor];trail.length=0;routeScope=scope;cursor=at;"
                      "guardRestored=true;trail[cursor]=start;start.nav=state[routerSlot]=saved}}}catch{}}"));
    }
    put(out, TEXT("function guardStamp(value,reset){const at=history.state?.at??cursor;"
                  "if(reset)trail.length=0;"
                  "if(!trail[at])trail[at]={};trail[at].nav=value;"
                  "const api=globalThis.navigation;if(!api?.currentEntry)return;"
                  "const [tab,tabs,next]=value,router={tab,tabs,next,stack:routeStack(value)};"
                  "const old=reset?null:api.currentEntry.getState();"
                  "if(old?.router&&old.guardVersion===guardVersion&&old.authGen===routeAuthGen"
                  "&&old.routeScope===routeScope&&old.at===at&&old.router.next===next"
                  "&&JSON.stringify(old.router)===JSON.stringify(router))return;"
                  "api.updateCurrentEntry({state:{...old,guardVersion,authGen:routeAuthGen,routeScope,at,router}})}"
                  "function guardArrival(stamp){const raw=location.pathname+location.search+location.hash,"
                  "nav=state[routerSlot],leaf=routeLeaf(nav);"
                  "if(!stamp&&leaf[2]===location.pathname+location.search&&routeAddress(leaf)!==raw){"
                  "stamp={routeScope,at:cursor+1};history.replaceState(stamp,'');"
                  "trail.length=stamp.at;trail.push({nav:codec.move(nav,'go',raw)})}"
                  "if(stamp?.routeScope===routeScope&&!trail[stamp.at])"
                  "trail[stamp.at]={nav:codec.move(nav,'open',raw)};return stamp}"));
}

bool web_route_guards(struct web_projection *context, struct builder *out, struct slice *error) {
    const struct plan *plan = context->plan;
    if (!plan->route_guards.count)
        return true;
    struct slice_set flags = {};
    struct u32_set resources = {};
    slice_set_add(&flags, TEXT("expanded"));
    struct builder rows = {};
    TRY(rules(context, &rows, &flags, &resources, error));
    bool tabs = slice_set_has(flags, TEXT("refusals"));
    struct u32_set sources = {};
    EACH (id, resources)
        if (!web_host_source(plan_str(plan, plan_resource(plan, *id)->source)))
            u32_set_add(&sources, *id);
    bool resets = false;
    EACH (action, plan->actions) {
        EACH (op, bytecode_instructions(plan_code(plan, action->body))) {
            if (op->ok && op->value.op == OPCODE_CALL && op->value.args.at[0] == STDLIB_RESET)
                resets = true;
        }
    }
    bool calls = resets && sources.count && plan->mutations.count;
    if (sources.count) {
        put(out, TEXT("let routeAsk;const guardSources=new Map(["));
        EACH (id, sources) {
            struct plan_value initial;
            put_format(out, "[{},", *id);
            if (web_resource_initial(plan, *id, &initial))
                TRY(web_emit_value(initial, out, error));
            else
                put(out, TEXT("undefined"));
            put(out, TEXT("],"));
        }
        put(out, TEXT("]);function routeFetch(ask){routeAsk=null;const ids=[];"
                      "for(const i of guardSources.keys()){const r=resources[i];"
                      "r.fenced=true;r.waits=ask==='later';if(!r.waits)ids.push(i)}"
                      "if(ids.length)refresh(ids)}"));
    }
    // Every guarded page accepts invalidations. Only a local reset publishes one.
    generations(context, out, sources.count, calls, resets);
    bool embedded = web_embedded_routes(context);
    if (!embedded)
        guard_history(context, out, tabs, resets);
    if (tabs)
        put(out, TEXT("let cleanTabs;"));
    if (tabs && resets)
        put(out, TEXT("let refusedTabs=false;"));
    put(out, TEXT("function guardRoutes(input){const s=input.slice(),before=s[routerSlot],"
                  "{routeShape,routeMove,routeRows,routeURL,urlEncode}=codec;"
                  "let nav=routeShape({tab:before[0],tabs:before[1],next:before[2]});"));
    put(out, built(&rows));
    static const char template[] = {
#embed "../../../web/src/route-guards.js"
    };
    struct slice source =
        slice_replace((struct slice){template, sizeof template}, TEXT("/*guard.rows*/"), TEXT("...rules"));
    struct u32_option hold = plan_route_hold_slot(plan);
    source =
        slice_replace(source, TEXT("/*hold.slot*/"), hold.some ? format("s[{}]=v;", hold.value) : TEXT(""));
    if (resources.count) {
        slice_set_add(&flags, TEXT("settles"));
        source = slice_replace(source, TEXT("var routeSettled=new Set(),routeAsk;"),
                               TEXT("var routeSettled=new Set();"));
    }
    if (tabs) {
        source = slice_replace(source, TEXT("historyEntry().getState()==null"),
                               embedded ? TEXT("!cleanTabs") : TEXT("!guardRestored"));
        source = slice_replace(source, TEXT("navigation.entries()"),
                               web_local_history(context) ? TEXT("routeNavApi.entries()")
                                                          : TEXT("(window.navigation?.entries()||[])"));
        source = slice_replace(source, TEXT("e.getState()?.scope"),
                               embedded ? TEXT("e.getState()?.routeScope") : TEXT("e.getState()?.guardVersion"));
        source = slice_replace(source, TEXT("routeClean=routeCleanOpen()"),
                               TEXT("routeClean=cleanTabs||routeCleanOpen()"));
        if (!embedded)
            source = slice_replace(source, TEXT("saved?.[0]===routeScope"),
                                   TEXT("saved?.[0]===guardOpening?.routeScope"));
        source = slice_replace(source, TEXT("const from=nav.next;nav=routeMove('reset'"),
                              web_drops_answers(context)
                                  ? TEXT("lost=true;$dropAnswers();const from=nav.next;nav=routeMove('reset'")
                                  : TEXT("lost=true;const from=nav.next;nav=routeMove('reset'"));
        if (resets) {
            // A refusal at the reset address leaves the visit intact. Only
            // its first commit tells other windows that access has changed.
            put(out, TEXT("let refusedHere=false;"));
            source = slice_replace(source, TEXT("routeAtReset(adm)){"), TEXT("routeAtReset(adm)){refusedHere=true;"));
            source = slice_replace(source,
                                   TEXT("routeCleans(/*signals{*/routeFenceNext?published?.next:/*}else{*//*}signals*/undefined)"),
                                   TEXT("routeCleans(explicit?state[routerSlot][2]:undefined)"));
        }
    }
    if (context->route_history && web_declared_sheets(context)) {
        slice_set_add(&flags, TEXT("sheets"));
        // The guard has already moved its private router. The published router is still in state.
        source = slice_replace(source, TEXT("routeTop()[0]<published?.next"),
                               TEXT("nav.stack.at(-1)[0]<state[routerSlot]?.[2]"));
    }
    put(out, TEXT("let lost=false;const explicit=codec.operation.get(before)==='reset';"));
    web_route_source(out, flags, source);
    if (sources.count) {
        put(out, TEXT("const reset=explicit&&!routeFenceBusy;"
                      "let ask=routeAsk;"));
        if (calls)
            put(out, TEXT("const running=routeRuns(),left=routeCalls.filter(c=>running.includes(c)),"
                          "ended=!reset&&left.length<routeCalls.length;"
                          "if(reset)ask=running.length?'later':'now';else if(ended)ask='now';"));
        else
            put(out, TEXT("if(reset)ask='now';"));
        put(out, TEXT("if(!ask&&routeWaiting&&routeTop()[0]!==nav.stack.at(-1)[0]"
                      "&&nav.stack.some(e=>routeGuards.has(e[1])))ask='now';"
                      "if(!ask)for(const [id,initial]of guardSources){const r=resources[id];"
                      "if(!r.waits&&r.enabled&&!r.pending){if(r.fenced&&r.failed&&initial!==undefined){"
                      "r.value=initial;r.answered=null}r.fenced=false;routeSettled.add(id)}}"));
    }
    EACH (id, resources) {
        if (u32_set_has(sources, *id))
            continue;
        put(out, TEXT("if("));
        put(out, web_resource_current(plan, *id));
        put_format(out, ")routeSettled.add({});", *id);
    }
    put(out, TEXT("return {"));
    put(out, TEXT("admitted:()=>nav.tabs.every(t=>t[1].every(e=>{"
                  "const a=routeAdmit(routeURL(routeAddress(e),true));return !a.redirected&&!a.held})),"));
    put(out, TEXT("check(candidate){routeGuardEnforce();"
                  "const changed=nav.tabs!==before[1]||nav.tab!==before[0]||nav.next!==before[2];"
                  "if(candidate===state)candidate=Object.assign(candidate.slice(),candidate);"
                  "if(changed){const actual=candidate[routerSlot]=[nav.tab,nav.tabs,nav.next];"
                  "if(candidate.navigate){codec.operation.set(actual,codec.operation.get(before));"
                  "stageRoute(state,candidate,actual)}}"));
    if (web_guard_documents(context))
        put(out, TEXT("if(changed&&routeLeaf(candidate[routerSlot])[2]!==location.pathname+location.search){"
                      "location.replace(routeAddress(routeLeaf(candidate[routerSlot])));return input}"));
    if (hold.some && resources.count)
        put_format(out, "candidate[{}]=s[{}];", hold.value, hold.value);
    put(out, TEXT("return candidate},commit(){const actual=state[routerSlot];if(actual!==before&&!input.navigate){"));
    if (embedded)
        put(out, TEXT("const at=cursor;routePublish(routeLeaf(actual),false,at);"));
    else
        put(out, TEXT("const at=history.state?.at??cursor;"
                      "history.replaceState(history.state,'',routeAddress(routeLeaf(actual)));"));
    put(out, TEXT("if(trail[at])trail[at].nav=actual}"));
    if (!embedded && !hold.some && resources.count) {
        put(&context->page.look_css, TEXT("html[data-exact-held]{visibility:hidden}"));
        put(out, TEXT("document.body.exactHeld=routeHolding;"
                      "document.documentElement.toggleAttribute('data-exact-held',routeHolding);"
                      "document.documentElement.style.opacity=routeHolding?'0':'';"));
    } else if (!embedded)
        put(out, TEXT("document.documentElement.style.opacity='';"));
    put(out, TEXT("const publish=()=>{delete input.ackRoute;"
                  "codec.operation.delete(before);codec.operation.delete(actual);"));
    if (tabs)
        put(out, TEXT("cleanTabs=routeClean;routeCleanStore();"));
    if (resets && tabs)
        put(out, TEXT("const signal=explicit||lost||refusedHere&&!refusedTabs;refusedTabs=refusedHere;"
                      "if(!routeFenceBusy&&signal){routeFenceBump();routeFenceCommit()}"));
    else if (resets)
        put(out, TEXT("if(!routeFenceBusy&&explicit){routeFenceBump();routeFenceCommit()}"));
    if (!embedded)
        put(out, TEXT("guardStamp(actual,lost||explicit);"));
    if (resets && sources.count) {
        put(out, TEXT("if(reset){if(input.refresh)for(const i of guardSources.keys())input.refresh.delete(i);"
                      "routeFetch(ask)}"));
    }
    if (sources.count) {
        put(out, resets ? TEXT("else{") : TEXT("{"));
        if (calls)
            put(out, TEXT("if(ended){routeCalls=left;routeFenceEnd()}"));
        put(out, TEXT("if(ask)routeFetch(ask)}"));
    }
    put(out, TEXT("};if(input.navigate)input.ackRoute=publish;else publish()}}}"));
    return true;
}
