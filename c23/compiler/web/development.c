// web/src/test_hooks.rs, mutation_stages.rs and plan/observe/src/lib.rs
#include "development.h"
#include "action-body.h"
#include "emit-expr.h"
#include "height-drag.h"
#include "provenance.h"
#include "resources.h"
#include "regions.h"
#include "tx-lazy.h"
#include "../base/outside.h"

// The guard can redirect before the first paint. Ship the dormant view with
// its listeners and install it in the template before looking up its nodes.
bool web_development_view(struct web_projection *context, const struct regions_row *row, uint32_t arm, uint32_t id,
                          bool visible, bool (*emit)(void *, uint32_t, struct slice *), void *data, struct slice *error) {
    bool shared = !context->actions->template && web_shared_guard_views(context);
    if (arm || (visible && !shared) || !web_development(context) || !context->plan->route_guards.count
        || !web_region_guard(context, row, context->scope).length)
        return emit(data, row->arms.start + arm, error);
    struct builder *html = &context->page.markup;
    struct builder *nodes = &context->actions->nodes;
    struct builder parent = *nodes;
    *nodes = (struct builder){};
    size_t start = html->length;
    TRY(emit(data, row->arms.start, error));
    struct slice view = slice_from(built(html), start);
    if (view.length) {
        if (shared)
            put_format(&parent, "if(!q{})", id);
        put_format(&parent, "r{}.innerHTML=", id);
        TRY(web_emit_value(plan_value_str(view), &parent, error));
        put_byte(&parent, ';');
    }
    if (!visible)
        html->length = start;
    put(&parent, built(nodes));
    *nodes = parent;
    return true;
}

static void hash_name(struct sha256 *hash, struct slice name) {
    uint64_t length = name.length;
    char bytes[8];
    for (unsigned i = 0; i < 8; ++i)
        bytes[i] = (char)(length >> (i * 8));
    sha256_add(hash, (struct slice){bytes, sizeof bytes});
    sha256_add(hash, name);
}

static bool hash_shape(const struct plan *plan, struct sha256 *parent, struct u32_slice_map *seen,
                       uint32_t ty, uint32_t depth, struct slice *error) {
    if (depth > 64) {
        *error = TEXT("State schema exceeds 64 levels. Simplify the state type.");
        return false;
    }
    const struct slice *cached = u32_slice_map_get(*seen, ty);
    if (cached) {
        sha256_add(parent, *cached);
        return true;
    }
    const struct types_row *type = plan_type(plan, ty);
    struct sha256 hash = sha256_start();
    char kind[] = {(char)type->kind, type->elem.some};
    sha256_add(&hash, (struct slice){kind, sizeof kind});
    hash_name(&hash, plan_str(plan, type->name));
    if (type->elem.some)
        TRY(hash_shape(plan, &hash, seen, type->elem.value, depth + 1, error));
    char length[4];
    for (unsigned i = 0; i < 4; ++i)
        length[i] = (char)(type->fields.len >> (i * 8));
    sha256_add(&hash, (struct slice){length, sizeof length});
    for (uint32_t i = 0; i < type->fields.len; ++i) {
        const struct fields_row *field = plan_field(plan, type->fields.start + i);
        hash_name(&hash, plan_str(plan, field->name));
        TRY(hash_shape(plan, &hash, seen, field->ty, depth + 1, error));
    }
    struct u8_x32 *digest = BOX(sha256_finish(&hash));
    struct slice bytes = {(const char *)digest->at, sizeof digest->at};
    u32_slice_map_put(seen, ty, bytes);
    sha256_add(parent, bytes);
    return true;
}

static bool quote(struct builder *out, struct slice value, struct slice *error) {
    return web_emit_value(plan_value_str(value), out, error);
}

static bool expose(const struct plan *plan, struct str_id name, uint32_t ty, struct slice expression,
                   struct builder *values, struct slice *error) {
    put_byte(values, '[');
    TRY(quote(values, plan_str(plan, name), error));
    put(values, TEXT("]:()=>(v=>v==null?v:"));
    TRY(web_named_value(plan, ty, TEXT("v"), values, error));
    put_format(values, ")({}),", expression);
    return true;
}

static bool test_session(struct web_projection *context, struct builder *runtime,
                         struct builder *settle, struct slice *error) {
    const struct plan *plan = context->plan;
    struct builder values = {}, sent = {}, operations = {}, fetches = {};
    for (uint32_t i = 0; i < plan->slots.count; ++i) {
        const struct slots_row *slot = plan_slot(plan, i);
        if (!slot->owner.some)
            TRY(expose(plan, slot->name, slot->ty, format("state[{}]", i), &values, error));
    }
    // Settle derives inside paint. A test read cannot run user expressions.
    put(runtime, TEXT("let $held=[];"));
    put(settle, TEXT("const $settled=[];"));
    for (uint32_t i = 0; i < plan->derives.count; ++i) {
        const struct derives_row *row = plan_derive(plan, i);
        if (row->owner.some || row->unsettled || bytecode_page_derive(plan, i).some)
            continue;
        put_format(settle, "$settled[{}]=", i);
        TRY(web_emit_expr(context, row->body, settle, error));
        put_byte(settle, ';');
        TRY(expose(plan, row->name, row->ty, format("$held[{}]", i), &values, error));
    }
    for (uint32_t i = 0; i < plan->resources.count; ++i) {
        const struct resources_row *row = plan_resource(plan, i);
        TRY(expose(plan, row->name, row->ty, format("resources[{}]?.value", i), &values, error));
    }
    struct slice_set sends = {};
    EACH (action, plan->actions) {
        EACH (step, bytecode_instructions(plan_code(plan, action->body))) {
            if (!step->ok || step->value.op != OPCODE_SEND)
                continue;
            struct str_id name = {(uint32_t)step->value.args.at[1]};
            slice_set_add(&sends, plan_str(plan, name));
        }
    }
    EACH (source, sends) {
        put_byte(&sent, '[');
        TRY(quote(&sent, *source, error));
        put(&sent, TEXT("]:[0,[]],"));
    }
    EACH (module, plan->modules) {
        struct slice ext = plan_str(plan, module->extension), package = plan_str(plan, module->package);
        if (slice_starts(package, TEXT("local/")))
            ext = package;
        TRY(quote(&operations, format("{} {}", ext, plan_str(plan, module->declared)), error));
        put_byte(&operations, ':');
        TRY(quote(&operations, plan_str(plan, plan_source(plan, module->source)->name), error));
        put_byte(&operations, ',');
    }
    EACH (fetch, plan->fetches) {
        TRY(quote(&fetches, plan_str(plan, plan_source(plan, fetch->source)->name), error));
        put_byte(&fetches, ',');
    }
    static const char hooks[] = {
#embed "../../../web/src/test-hooks.js"
    };
    struct slice script = {hooks, sizeof hooks};
    // C commits all sends in commitSends. Its source object already carries the name.
    struct slice before, after;
    if (!slice_split_once(script, TEXT("  if (typeof prepareSend === 'function')"), &before, &after)
        || !slice_split_once(after, TEXT("  globalThis.__exactTest ="), nullptr, &after)) {
        *error = TEXT("Missing send adapter in the test runtime");
        return false;
    }
    const struct slice adapter =
        TEXT("  $noteSend = (name,args) => sending.push([name,args,++serial]);\n"
             "  if(typeof writeReply==='function'){const take=writeReply;writeReply=(entry,reply)=>{"
             "const saved=landing;landing=$testEntries.get(entry.controller.signal)?.capability.ticket??0;"
             "try{return take(entry,reply)}finally{landing=saved}}}\n"
             "  globalThis.__exactTest =");
    script = format("{}{}{}", before, adapter, after);
    script = slice_replace(script, TEXT("resources.map(row => row.active)"),
                           TEXT("resources.map(({active:a})=>$testEntries.get((a?.controller??a)?.signal)?.read)"));
    script = slice_replace(script, TEXT("const persisted = typeof PERSIST_SLOTS === 'undefined' ? [] : PERSIST_SLOTS;"),
                           TEXT("const persisted = typeof $persistence === 'undefined' ? [] : $persistence.rows;"));
    script = slice_replace(script, TEXT("if (typeof platformFirst === 'function') platformFirst();"),
                           TEXT("if (typeof $sample === 'function') $sample();"));
    script = slice_replace(script, TEXT("/*operations*/"), built(&operations));
    script = slice_replace(script, TEXT("/*fetches*/"), built(&fetches));
    script = slice_replace(script, TEXT("/*sent*/"), built(&sent));
    script = slice_replace(script, TEXT("/*values*/"), built(&values));
    put(runtime, TEXT("let $noteSend;"));
    put(runtime, script);
    put_byte(runtime, '\n');
    return true;
}

static bool host_inspector(struct web_projection *context, struct builder *out, struct slice *error) {
    static const char edit[] = {
#embed "../../../web/src/host-edit.js"
    };
    static const char methods[] = {
#embed "../../../web/src/host-dev.js"
    };
    static const char trace[] = {
#embed "../../../web/src/host-dev-style.js"
    };
    static const char mount[] = {
#embed "../../../web/src/host-dev-mount.js"
    };
    struct slice members, style = {trace, sizeof trace}, mounted = {mount, sizeof mount};
    if (!slice_split_once((struct slice){methods, sizeof methods}, TEXT("function hostProperty("), nullptr, &members)) {
        *error = TEXT("Missing inspector style declaration");
        return false;
    }
    bool session_selection = context->recording && context->recording->session_selection;
    bool components = context->plan->component_uses.count > 0;
    TRY(web_alternative(&style, TEXT("mounted-caller"), components && session_selection, error));
    TRY(web_alternative(&style, TEXT("selection"), false, error));
    TRY(web_alternative(&style, TEXT("token-links"), false, error));
    TRY(web_alternative(&mounted, TEXT("slot-frames"), true, error));
    TRY(web_alternative(&mounted, TEXT("component-frames"), context->plan->component_uses.count > 0, error));
    put(out, TEXT("{const r=hostRoot;let hidden=false,hostSites="));
    web_style_names(context);
    TRY(web_host_sites(context, out, error));
    put(out, TEXT(";const hostStyles={},hostStyleSchema={"));
    EACH (id, GENERATED_STYLE_ID_ALL) {
        struct slice name = generated_style_id_name(*id);
        TRY(quote(out, name, error));
        put(out, TEXT(":[null,"));
        if (web_host_site_css(*id))
            put(out, TEXT("null"));
        else if (!context->css_names[*id].length
                 || slice_equal(context->css_names[*id], slice_replace(name, TEXT("_"), TEXT("-"))))
            put(out, TEXT("true"));
        else
            TRY(quote(out, context->css_names[*id], error));
        put(out, generated_style_id_inherited(*id) ? TEXT(",true],") : TEXT("],"));
    }
    put(out, TEXT("};addEventListener('pagehide',e=>{if(!e.persisted)hidden=true});"));
    put(out, (struct slice){edit, sizeof edit});
    put(out, TEXT("for(const node of r.querySelectorAll('[data-site]')){"
                  "const site=node.dataset.site;hostStyles[site]=node.getAttribute('style')||'';"
                  "node._hostStyleOwner=hostStyleOwner;node._hostStyleRevision=hostStyleRevision;"
                  "node._hostStyleSuffix=''}"
                  "function hostTexts(node,out=[]){if(!node||node.hidden||node.inert)return out;"
                  "if(node.localName==='input'||node.localName==='textarea'||node.localName==='select')out.push(String(node.value));"
                  "else if(node.hasAttribute&&node.hasAttribute('value'))out.push(String(node.getAttribute('value')));"
                  "for(const child of node.childNodes)if(child.nodeType===3)out.push(child.data);"
                  "else if(child.nodeType===1)hostTexts(child,out);return out}"
                  "function hostProperty("));
    members = slice_replace(members, TEXT("hostTexts(hostFind(hostReadRows(),id))"), TEXT("hostTexts(r.sessionHost.node(id))"));
    put(out, members);
    put(out, TEXT("const entry=hostSites[n.dataset.site],selection=undefined;"));
    put(out, style);
    put(out, TEXT("mounted:(sites,elements=[...r.querySelectorAll('[data-site]')])=>elements."));
    put(out, mounted);
    return true;
}

// The inspector can replay a reply by ticket. The page's development API instead
// requires the exact capability it received, even when another copy has the same fields.
static void host_exact(struct builder *out) {
    put(out, TEXT("function hostDeliver(cap,reply){"
                  "const status=hostBook.get(cap);"
                  "const verdict=cap?.session!==hostSession?'WrongSession':!status?'UnknownCapability':"
                  "hostGone?'OwnerGone':status==='Pending'?hostApply(cap.ticket,reply):status;"
                  "hostDeliveries.push({ticket:cap?.ticket,kind:reply.kind||'Response',verdict});return verdict}"
                  "function hostReply(ticket,reply){const cap=hostCaps.find(c=>c.ticket===ticket);"
                  "return cap?hostDeliver(cap,reply):'UnknownCapability'}"
                  "function hostLand(){hostVerdict='Accepted';if(typeof writeLand==='function')writeLand();"
                  "return hostVerdict}"
                  "hostRoot.exact={deliver:hostDeliver,capabilities:hostCaps,work:hostWork,cancelled:hostCancelled,"
                  "deliveries:hostDeliveries,status:i=>hostBook.get(hostCaps[i]),land:hostLand,"
                  "wait:()=>hostVerdict='Dropped',get verdict(){return hostVerdict},"
                  "get deferLanding(){return hostDefer},set deferLanding(value){hostDefer=value;"
                  "if(!value&&typeof writeLand==='function')queueMicrotask(()=>{if(!hostDefer)writeLand()})}};"
                  "addEventListener('pagehide',event=>{if(!event.persisted)hostGone=true},true);"));
}

static bool host_session(struct web_projection *context, struct builder *out, struct slice *error) {
    static const char start[] = {
#embed "../../../web/src/host-dev-start.js"
    };
    static const char end[] = {
#embed "../../../web/src/host-dev-end.js"
    };
    struct slice opening, state;
    if (!slice_split_once((struct slice){start, sizeof start}, TEXT("const hostCommit="), &opening, nullptr)
        || !slice_split_once((struct slice){end, sizeof end}, TEXT("  open:hostOpen,"), &state, nullptr)) {
        *error = TEXT("Missing the development session template");
        return false;
    }
    put(out, slice_replace(opening, TEXT("const revision=++hostApplied;"),
                           TEXT("const revision=++hostApplied;hostStamp=revision;")));
    put(out, context->recording->embed ? TEXT("const hostRoot=r;") : TEXT("const hostRoot=document.body;"));
    // A capability stays attached to its AbortController across asynchronous calls.
    put(out, TEXT("const $testEntries=new WeakMap,hostPending=new Map,hostCancelled=[],hostWork=[],hostDeliveries=[];"
                  "const hostSession=Math.random(),hostBook=new WeakMap,hostCaps=[];"
                  "let hostDefer=false,hostGone=false,hostTicket=0,hostVerdict='Accepted',hostStarted=!globalThis.exactSessionCold;"
                  "function hostRequest(controller,row,req,send,forced=false){"
                  "const ticket=++hostTicket,signal=controller.signal;"
                  "const mutation=send?mutations.indexOf(row):undefined;"
                  "const target=send?hostTargets[1][row.base??mutation]:hostTargets[0][resources.indexOf(row.family??row)];"
                  "const live=()=>!signal.aborted&&(send?row.active.includes(send):"
                  "row.active===controller||row.active?.controller===controller);"
                  "const capability=Object.freeze({session:hostSession,generation:1,ticket,owner:0,kind:'OneShot'});"
                  "hostBook.set(capability,'Pending');hostCaps.push(capability);"
                  "$testEntries.set(signal,{mutation,capability,read:send?undefined:ticket,live});"
                  "hostPending.set(ticket,{ticket,target,live,capability,req,row,controller,send,forced});"
                  "if(req.url)hostWork.push({ticket,method:req.method,url:req.url,headers:req.headers,body:req.body,forced});"
                  "signal.addEventListener('abort',()=>{if(hostPending.delete(ticket)){"
                  "hostBook.set(capability,hostGone?'OwnerGone':'Cancelled');hostCancelled.push(ticket)}},{once:true})}"
                  "function hostDone(controller,manual=false){const trace=$testEntries.get(controller.signal);"
                  "if(!trace)return;const {capability,kind='Response'}=trace,{ticket}=capability;"
                  "if(!hostPending.delete(ticket))return;hostBook.set(capability,'Consumed');"
                  "if(!manual)queueMicrotask(()=>hostDeliveries.push({ticket,kind,verdict:hostVerdict}))}"
                  "function hostRequests(){const active=[];for(const [ticket,r] of hostPending){"
                  "if(!r.live())hostPending.delete(ticket);else active.push(r)}return active}"
                  "function hostApply(ticket,reply){const entry=hostPending.get(ticket);"
                  "if(!entry?.live()||!entry.req.url)return 'UnknownCapability';"
                  "const {send,req,controller,row}=entry;"
                  "const answer=$httpReply(reply,send?send.source.decode:row.decode,send?send.source.name:row.source,req.url);"
                  "hostDone(controller,true);"
                  "if(send)writeReply(send,answer);"
                  "else if(row.pageLimit){const page=row.active;"
                  "if(turn(s=>{$rememberRead(row);pageAnswer(row,page,answer);paint(s)})==='CommitRefused')"
                  "failedTurn(f=>pageAnswer(row,page,{failure:f}))}"
                  "else $answer(row,controller,answer);"
                  "controller.abort();return hostVerdict}"
                  "const hostTurn=turn;turn=(...args)=>hostVerdict=hostTurn(...args);"));
    host_exact(out);
    if (context->route_history) {
        put(out, TEXT("const hostURL=()=>routeLeaf(state[routerSlot])[2];"
                      "function hostMove(op,raw){return turn(s=>{const w=s.slice();w.mode=s.mode;"
                      "stageRoute(s,w,codec.move(s[routerSlot],op,raw));if(w.navigate){paint(w);w.navigate()}})}"
                      "function hostOpen(raw){let url;try{url=codec.routeURL(raw,true).url}catch(error){return {Err:error}}"
                      "if(hostMove(hostStarted?'go':'open',url)==='CommitRefused')throw turn.error;"
                      "if(!hostStarted)hostStart();return {Ok:url}}"
                      "const hostVisits=()=>state[routerSlot][1].flatMap(t=>t[1].map(e=>[e[0],e[2]]));"
                      "let hostPrevious=hostVisits();"
                      "const hostEntry={url:hostURL(),status:codec.routeRows.find(t=>t.name===routeLeaf(state[routerSlot])[1])"
                      "?.notfound?404:200};"
                      "{const r=hostRoot;r.routeCheck={entry:hostEntry,move:hostMove,reply:hostReply,"
                      "frame(){const visits=hostVisits(),ids=new Set(visits.map(v=>v[0])),"
                      "removed=hostPrevious.map(v=>v[0]).filter(id=>!ids.has(id));hostPrevious=visits;"
                      "return {entry:hostEntry,url:hostURL(),visits,visit:routeLeaf(state[routerSlot])[0],removed,"
                      "requests:hostWork.slice(),cancelled:[...new Set(hostCancelled)].sort((a,b)=>a-b),"
                      "deliveries:hostDeliveries.map(({ticket,verdict})=>({ticket,verdict}))"));
        for (uint32_t i = 0; i < context->plan->resources.count; ++i)
            if (plan_type(context->plan, plan_resource(context->plan, i)->ty)->kind == TYPE_KIND_RECORD) {
                put_format(out, ",detail:resources[{}].value", i);
                break;
            }
        put(out, TEXT("}},async wait(ticket){for(let n=0;n<1000&&hostPending.has(ticket);n++)"
                      "await new Promise(resolve=>setTimeout(resolve,1))}};"
                      "r.routeCheck.open=raw=>{const result=hostOpen(raw);if(result.Err)throw result.Err;return hostVerdict}}"));
    } else {
        put(out, TEXT("const hostURL=()=>'/';function hostOpen(raw){"
                      "if(raw!=='/')return {Err:{reason:'UnknownRoute',detail:raw,fix:'This app declares no routes; open /'}};"
                      "if(!hostStarted)hostStart();return {Ok:'/'}}"));
    }
    TRY(host_inspector(context, out, error));
    put(out, slice_replace(state, TEXT("const held=read()"), TEXT("const held=state")));
    put(out, TEXT("open:hostOpen,frame(){const active=hostRequests();return {"
                  "at:{applied:hostApplied,presented:hostPresented},url:hostURL(),verdict:hostVerdict,input:hostInput,"
                  "requests:active.filter(e=>e.req.url).map(({target,ticket,req,forced})=>"
                  "({target,ticket,method:req.method,url:req.url,body:req.body,headers:req.headers,forced})),"
                  "capabilities:hostCaps,cancelled:hostCancelled.slice()}},"
                  "cancelled:()=>hostCancelled.splice(0),refusal:()=>turn.error,reply:hostReply,"
                  "calling:()=>hostRequests().filter(e=>e.req.share||e.req.module&&(e.send||e.row.pending||e.row.pendingMore))"
                  ".map(e=>e.capability)};"));
    if (context->recording && context->recording->session_selection) {
        static const char selection_js[] = {
#embed "../../../web/src/host-dev-selection.js"
        };
        static const char ranges_js[] = {
#embed "../../../web/src/host-edit-ranges.js"
        };
        put(out, (struct slice){selection_js, sizeof selection_js});
        struct slice shifts = {ranges_js, sizeof ranges_js};
        TRY(web_alternative(&shifts, TEXT("mounted-caller"),
                            context->plan->component_uses.count > 0, error));
        put(out, shifts);
    }
    put(out, TEXT("}"));
    if (!context->recording->embed && !context->recording->has_fragment)
        put(out, TEXT("document.currentScript?.remove();"));
    return true;
}

bool web_development_session(struct web_projection *context, struct builder *runtime,
                             struct builder *settle, struct slice *error) {
    if (!web_development(context))
        return true;
    const struct plan *plan = context->plan;
    struct sha256 hash = sha256_start();
    sha256_add(&hash, TEXT("exact3/state-schema/v1\0"));
    struct u32_slice_map seen = {};
    put(runtime, TEXT("const hostSlots=["));
    for (uint32_t i = 0; i < plan->slots.count; ++i) {
        const struct slots_row *slot = plan_slot(plan, i);
        if (!slot->owner.some) {
            struct slice name = plan_str(plan, slot->name);
            hash_name(&hash, name);
            TRY(hash_shape(plan, &hash, &seen, slot->ty, 0, error));
            if (u32_set_has(context->actions->slots, i))
                TRY(quote(runtime, name, error));
        }
        put_byte(runtime, ',');
    }
    put(runtime, TEXT("],hostTargets=[["));
    EACH (row, plan->resources) {
        TRY(quote(runtime, plan_str(plan, row->name), error));
        put_byte(runtime, ',');
    }
    put(runtime, TEXT("],["));
    EACH (row, plan->mutations) {
        TRY(quote(runtime, plan_str(plan, row->name), error));
        put_byte(runtime, ',');
    }
    struct u8_x32 digest = sha256_finish(&hash);
    put_format(runtime, "]],hostStateSchema='{}';", hex_text(digest.at, sizeof digest.at));
    if (!plan->resources.count && !plan->mutations.count)
        put(runtime, TEXT("const resources=[];"));
    if (web_test_hooks(context))
        TRY(test_session(context, runtime, settle, error));
    return host_session(context, runtime, error);
}
