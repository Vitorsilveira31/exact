// web/src/route_window.rs (LLP 1212.001)
#include "routes.h"

bool web_route_windows(const struct plan *plan) {
    if (!plan->router.some)
        return false;
    EACH (node, plan->nodes) {
        struct slice_option target = sites_literal_text(plan, node, GENERATED_PROP_ID_TARGET);
        if (target.some && slice_in(target.value, "_exact_auto", "_exact_reuse", "_exact_new"))
            return true;
    }
    EACH (action, plan->actions) {
        EACH (op, bytecode_instructions(plan_code(plan, action->body))) {
            if (op->ok && op->value.op == OPCODE_COMMAND
                && slice_is(plan_str(plan, (struct str_id){(uint32_t)op->value.args.at[0]}), "openWindow"))
                return true;
        }
    }
    return false;
}

struct slice web_route_app_key(const struct web_projection *context) {
    struct sha256 digest = sha256_start();
    struct json app = json_member(&context->manifest->json, TEXT("app"));
    struct json id = json_member(&app, TEXT("id"));
    if (id.kind == JSON_STRING && id.string.length) {
        sha256_add(&digest, TEXT("app:"));
        sha256_add(&digest, id.string);
    } else {
        sha256_add(&digest, TEXT("routes:"));
        EACH (route, context->plan->routes) {
            sha256_add(&digest, plan_str(context->plan, route->name));
            sha256_add(&digest, TEXT("\0"));
            sha256_add(&digest, plan_str(context->plan, route->pattern));
            sha256_add(&digest, TEXT("\0"));
            uint32_t parent = route->parent.some ? route->parent.value : UINT32_MAX;
            char bytes[4];
            for (uint32_t i = 0; i < 4; i++)
                bytes[i] = (char)(parent >> (i * 8));
            sha256_add(&digest, (struct slice){bytes, sizeof bytes});
        }
    }
    struct u8_x32 hash = sha256_finish(&digest);
    return hex_text(hash.at, 8);
}

static void js_json(struct builder *out, struct json data) {
    put(out, slice_replace(json_print(data), TEXT("<"), TEXT("\\u003c")));
}

static void identity(const struct web_projection *context, struct builder *out) {
    const struct plan *plan = context->plan;
    struct json policies = json_object();
    EACH (window, plan->route_windows)
        json_set(&policies, plan_str(plan, plan->routes.at[window->route].name), json_u64(window->policy));
    put(out, TEXT("const routeWinPolicies="));
    js_json(out, policies);
    put(out, TEXT(",routeWinOrigin="));
    js_json(out, json_text(web_public_origin(context)));
    put(out,
        TEXT(
            ",routeWins=new Map(),routeWinAcks=new Map();"
            "function routeWinHash(s){let h=0xcbf29ce484222325n;"
            "for(const b of new TextEncoder().encode(s))h=((h^BigInt(b))*0x100000001b3n)&0xffffffffffffffffn;"
            "return 'exact_'+h.toString(16).padStart(16,'0')}"));
    bool any = false;
    EACH (param, plan->route_params)
        any |= param->is_query && param->identity;
    put(out, TEXT("function routeWinKey(d,p){if(p===2)return 'exact:route:'+d.row.name;"
                  "const [path,qs]=d.url.split('#',1)[0].split('?');let q='';"));
    if (any) {
        put(out,
            TEXT("const defs=d.row.idQ;if(defs&&qs){const map=new Map(),kept=[];"
                 "for(const pair of qs.split('&')){const eq=pair.indexOf('=');"
                 "if(eq>=0)try{map.set(codec.urlDecode(pair.slice(0,eq)),codec.urlDecode(pair.slice(eq+1)))}"
                 "catch{}}"
                 "for(const [k,def]of [...defs].sort((a,b)=>a[0]<b[0]?-1:a[0]>b[0]?1:0)){const v=map.get(k);"
                 "if(v!==undefined&&v!==def)kept.push(codec.urlEncode(k)+'='+codec.urlEncode(v))}"
                 "if(kept.length)q='?'+kept.join('&')}"));
    }
    put(out, TEXT("return routeWinOrigin?routeWinOrigin+path+q:'exact:entity:'+d.row.name+':'+path+q}"));
}

void web_route_window_runtime(const struct web_projection *context, struct builder *out) {
    if (!web_route_windows(context->plan))
        return;
    bool guarded = context->plan->route_guards.count;
    identity(context, out);
    put(out, TEXT("function routeWinOpenBc(){try{const c=new BroadcastChannel('exact:win:"));
    put(out, web_route_app_key(context));
    put(out, TEXT("');c.unref?.();c.onmessage=e=>{const m=e.data;if(!m||!m.key)return;"
                  "if(m.type==='ack'&&m.reqId){const done=routeWinAcks.get(m.reqId);"
                  "if(done){routeWinAcks.delete(m.reqId);done()}return}"
                  "if(window.name!==m.key)return;if(m.type==='focus')try{window.focus()}catch{}"
                  "else if(m.type==='nav'&&typeof m.url==='string'){"));
    if (guarded)
        put(out, TEXT("if(m.authGen!==routeAuthGen)return;"));
    put(out, TEXT("try{const d=codec.routeURL(m.url,false),raw=d.url+(d.fragment?'#'+d.fragment:'');"
                  "if(turn(s=>{const w=s.slice();w.mode=s.mode;"
                  "const nav=s[routerSlot],op=routeLeaf(nav)[1]===d.row.name?'replace':'open';"
                  "stageRoute(s,w,codec.move(nav,op,raw));if(w.navigate){paint(w);w.navigate()}})!=='"
                  "Accepted')return;"
                  "try{window.focus()}catch{}if(m.reqId)c.postMessage({type:'ack',key:m.key,reqId:m.reqId})}"
                  "catch{}}};"
                  "return c}catch{return null}}let routeWinBc=routeWinOpenBc();"
                  "addEventListener('pagehide',()=>{try{routeWinBc?.close()}catch{}routeWinBc=null});"
                  "addEventListener('pageshow',e=>{if(e.persisted&&!routeWinBc)routeWinBc=routeWinOpenBc()});"
                  "function routeOpenWindow(raw,reuseOpt){"
                  "const d=codec.routeURL(String(raw),false),pol=routeWinPolicies[d.row.name]||0,"
                  "reuse=typeof reuseOpt==='boolean'?reuseOpt:pol===1||pol===2,"
                  "full=d.url+(d.fragment?'#'+d.fragment:'');"));
    if (guarded)
        put(out, TEXT("const issued=routeAuthGen;"));
    put(out, TEXT("return ()=>{"));
    if (guarded)
        put(out, TEXT("if(issued!==routeAuthGen)return;"));
    put(out,
        TEXT("for(const [k,v]of routeWins){let "
             "dead=true;try{dead=!v||!!v.closed}catch{}if(dead)routeWins.delete(k)}"
             "if(!reuse){try{window.open(full,'_blank','noopener')}catch{}return}"
             "const name=routeWinHash(routeWinKey(d,pol)),held=routeWins.get(name);"
             "if(held&&!held.closed){try{held.focus()}catch{}"
             "const assign=()=>{try{if(!held.closed&&held.location.pathname+held.location.search!==d.url)"
             "held.location.assign(full)}catch{}};"
             "if(routeWinBc){const reqId=Math.random().toString(36).slice(2);"
             "const timer=setTimeout(()=>{routeWinAcks.delete(reqId);assign()},250);timer.unref?.();"
             "routeWinAcks.set(reqId,()=>clearTimeout(timer));"
             "try{routeWinBc.postMessage({type:'nav',key:name,url:full,reqId"));
    if (guarded)
        put(out, TEXT(",authGen:routeAuthGen"));
    put(out,
        TEXT("})}catch{}}else assign();return}"
             "try{const w=window.open(full,name);if(w){routeWins.set(name,w);try{w.focus()}catch{}}}catch{}"
             "try{routeWinBc?.postMessage({type:'focus',key:name})}catch{}}}"));
}
