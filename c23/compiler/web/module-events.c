// Root package events. LLP 1133.004 and LLP 1133.017.
#include "module-events.h"
#include "modules.h"
#include "routes.h"

bool web_module_wakes(const struct plan *plan) {
    EACH (event, plan->module_events)
        if (slice_is(plan_str(plan, event->raised), "wake"))
            return true;
    return false;
}

// A wake owns only requests its action and continuations started. A queue
// may still hold that work after the originating turn has returned.
static void wake_runtime(const struct plan *plan, struct builder *out) {
    if (plan->resources.count)
        put(out,
            TEXT("function $readWake(row,entry,controller=entry){if(!$wake)return;"
                 "entry.wake=$wake;$wake.reads.set(entry,{row,controller});"
                 "controller.signal.addEventListener('abort',()=>queueMicrotask($checkWakes),{once:true})}"
                 "function $settleWake(entry,fn){const owner=entry.wake;"
                 "if(owner){if(!$wakeLive(owner))return;"
                 "entry.wake=null;owner.reads.delete(entry);queueMicrotask($checkWakes)}"
                 "return $inWake(owner,fn)}"));
    if (plan->modules.count)
        put(out, TEXT("function $wakeCommand(run){if(!$wake)return run();const w=$wake;"
                      "const c=new AbortController();w.commands.add(c);"
                      "return run(c.signal).finally(()=>{w.commands.delete(c);$checkWakes()})}"));
    put(out, TEXT("let $wake=null;const $wakes=new Set;"
                  "function $inWake(w,fn){const previous=$wake;$wake=w;"
                  "try{return fn()}finally{$wake=previous}}"
                  "function $wakeLive(w){if(!w)return true;if(!$wakes.has(w))return false;"
                  "if(performance.now()<w.deadline)return true;w.end('expired');return false}"
                  "function $checkWakes(){for(const w of $wakes){"
                  "if(!$wakeLive(w))continue;"));
    if (plan->mutations.count)
        put(out, TEXT("const own=e=>e.wake===w;"
                      "if(mutations.some(m=>m.active.some(own)||m.waiting?.some(own)||m.completed?.some(own))"
                      ")continue;"));
    if (plan->resources.count)
        put(out, TEXT("for(const [entry,{row,controller}] of "
                      "w.reads)if(row.active!==entry||controller.signal.aborted)"
                      "w.reads.delete(entry);if(w.reads.size)continue;"));
    put(out, TEXT("if(!w.busy&&!w.commands.size)w.end('completed')}}"
                  "function $beginWake(deadline,run){return new Promise(resolve=>{"
                  "const w={deadline,busy:true,reads:new Map,commands:new Set,end(outcome){"
                  "if(!$wakes.delete(w))return;clearTimeout(timer);"
                  "try{if(outcome!=='completed'){for(const c of w.commands)c.abort();"));
    if (plan->resources.count)
        put(out, TEXT("for(const [entry,{row,controller}] of w.reads)if(row.active===entry){"
                      "row.active=null;row.pending=false;if(row.pageLimit)row.pendingMore=false;controller."
                      "abort()}"));
    if (plan->mutations.count)
        put(out, TEXT("if(!$modHidden)$expireWrites(w);"));
    else if (plan->resources.count)
        put(out, TEXT("if(!$modHidden)paint(state);"));
    put(out,
        TEXT("}}finally{w.reads.clear();resolve(outcome)}}};"
             "const timer=setTimeout(()=>w.end('expired'),Math.max(0,deadline-performance.now()));"
             "$wakes.add(w);const accepted=$inWake(w,run);w.busy=false;"
             "if(!accepted)w.end('refused');else queueMicrotask($checkWakes)})}"
             "$moduleLife.signal.addEventListener('abort',()=>{for(const w of $wakes)w.end('refused')});"));
}

static void changed_sources(const struct plan *plan, struct builder *out) {
    struct json changes = json_object();
    EACH (resource, plan->resources) {
        const struct modules_row *row = web_module_operation(plan, plan_str(plan, resource->source));
        if (!row || !row->live)
            continue;
        struct slice key = format("{}.{}", plan_str(plan, row->extension), plan_str(plan, row->declared));
        struct json ids = json_member(&changes, key);
        if (ids.kind != JSON_ARRAY)
            ids = json_array((struct json_list){});
        PUSH(&ids.array, json_u64((uint32_t)(resource - plan->resources.at)));
        json_set(&changes, key, ids);
    }
    if (!changes.object.count) {
        put(out, TEXT("function $moduleChanged(){}"));
        return;
    }
    struct slice names = slice_replace(json_print(changes), TEXT("<"), TEXT("\\u003c"));
    put_format(out, "const $changedSources={};", names);
    put(out, TEXT("function $moduleChanged(ext,name){"
                  "if(typeof name!=='string')return;"
                  "const key=name.startsWith(ext+'.')?name:ext+'.'+name;"
                  "const ids=$changedSources[key];if(Array.isArray(ids))queueMicrotask(()=>{"
                  "if(!$modHidden)refresh(ids)})}"));
}

void web_module_dispatch(const struct web_projection *page, struct slice events, struct builder *out) {
    const struct plan *plan = page->plan;
    bool wakes = web_module_wakes(plan);
    put(out, TEXT("const $moduleLife=new AbortController();"));
    if (wakes)
        wake_runtime(plan, out);
    changed_sources(plan, out);
    if (events.length) {
        // A provider can emit during a turn. Decode the handler's prefix
        // immediately and deliver queued events after that turn has settled.
        put(out, TEXT("let $moduleDevice=false;"));
        put(out, wakes ? TEXT("function $userTurn(){return !$moduleDevice&&!$wake}")
                       : TEXT("function $userTurn(){return !$moduleDevice}"));
        put(out, TEXT("function $moduleEvent(name,types,hold,run,kind,budget){const pending=[];"
                      "function dispatch(origin,payload,options){"
                      "if(origin!==kind||$modHidden||!Array.isArray(payload))return 'refused';"
                      "const args=$modHost.decode(payload.slice(0,types.length),types,'exact:event:'+name);"
                      "if(!args)return 'refused';function commit(){const old=$moduleDevice;"
                      "$moduleDevice=kind!=='activation';"
                      "try{return !$modHidden&&turn(s=>run(s,args))==='Accepted'}finally{$moduleDevice=old}}"
                      "if(kind==='activation'){if(!commit())return 'refused';"));
        if (plan->router.some && web_route_writes(plan))
            put(out, TEXT("const raw=options?.navigate;"
                          "if(typeof "
                          "raw==='string'&&raw.startsWith('/')&&!raw.startsWith('//')&&!raw.includes('\\\\'))"
                          "turn(s=>{const "
                          "w=s.slice();w.mode=s.mode;stageRoute(s,w,codec.move(s[routerSlot],'go',raw));"
                          "if(w.navigate){paint(w);w.navigate()}});"));
        put(out, TEXT("return 'completed'}"
                      "if(pending.length===hold)pending.shift()('refused');"
                      "const deadline=performance.now()+budget;"
                      "return new Promise(resolve=>{pending.push(resolve);queueMicrotask(()=>{"
                      "if(pending[0]!==resolve)return;pending.shift();"));
        if (wakes)
            put(out, TEXT("if(kind==='wake')return resolve(performance.now()>=deadline?'expired':"
                          "$beginWake(deadline,commit));"));
        put(out, TEXT("resolve(commit()?'completed':'refused')})})}"
                      "return Object.assign((...args)=>dispatch('emit',args),{dispatch})}"));
    }
    put_format(out, "const $moduleEvents={{{}}};", events);
    // Only an input the browser marks trusted can enter the activation path.
    put(out, TEXT("function $moduleContext(ext){const lookup=name=>$moduleEvents[ext+'.'+name];"
                  "return {changed:name=>$moduleChanged(ext,name),"
                  "activation(target,type,name,args=[],options){"
                  "const h=lookup(name);if(!h||$modHidden)return;"
                  "const listener=e=>{if(e.isTrusted&&e.currentTarget===target)"
                  "h.dispatch('activation',args,options)};"
                  "target.addEventListener(type,listener,{signal:$moduleLife.signal});"
                  "return()=>target.removeEventListener(type,listener)},"
                  "wakes:{async raise(name,args=[]){const h=lookup(name);"
                  "return h?h.dispatch('wake',args):'unheard'}}}}"));
}
