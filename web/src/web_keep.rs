//! Opt-in `localStorage` repeat-visit hydration for declared `keep` resources (`LLP 1240.006` D3).
//!
//! Emits zero bytes on non-`keep`, `--embed`, `--fragment`, or account-server publications (`P9`, `P13`),
//! verifies raw JSON through `row.decode(JSON.parse(raw))` fail-closed, hashes full canonical request
//! payloads with a synchronous 128-bit `Math.imul` digest (never truncating GraphQL bodies), scrubs
//! `Cache-Control: no-store` and `Vary: *` entries, and bounds storage at `256 KiB` per entry and
//! `512 KiB` total across `exact:kept:v1:*` with stale-plan and oldest-entry eviction.
use crate::active::access;
use crate::control_emission::pick;
use crate::events::Template;
use crate::{census::Census, plan::Plan};
use exact_plan::Opcode;
use sha2::{Digest, Sha256};
use std::collections::BTreeSet;

/// Indices of root declared-source resources eligible for browser `localStorage` `keep` hydration.
/// Strictly excludes embed, fragment, auth, per-item `each`, transient, secret-header, cookie or
/// non-declared-source resources.
pub(crate) fn eligible_indices(plan: &Plan, census: &Census) -> Vec<usize> {
    if census.embed.is_some()
        || census.fragment.is_some()
        || crate::admission::auth::declared(plan)
        || plan.facts.cold_region.is_some()
    {
        return Vec::new();
    }
    let settings = census.settings.as_ref();
    let windows = settings.map_or_else(BTreeSet::new, |s| s.window_slots(plan));
    // A tab ends with what only it knows, and so does an answer that was asked with it.
    let ends = |i: usize| {
        let row = &plan.resources[i];
        let mut asks = row.args.iter().chain(row.gate.iter());
        asks.any(|id| !access(plan, plan.arg(id).expr, Opcode::LoadSlot).is_disjoint(&windows))
    };
    let rows = 0..plan.resources.len();
    rows.filter(|&i| stored(plan, i) && !ends(i)).collect()
}

fn stored(plan: &Plan, index: usize) -> bool {
    let row = &plan.resources[index];
    if !row.keep || row.transient || row.placeholder.is_some() || !row.each.is_empty() {
        return false;
    }
    if crate::resource::sources::bypasses_request(plan, row) {
        return false;
    }
    let Some(fetch) = plan.fetch_named(plan.str(row.source)) else {
        return false;
    };
    // The key covers each header as it is sent, so a request with another token never matches.
    !plan
        .fetch_parts(fetch.headers)
        .any(|(k, v)| v.contains("{secret:") || k.eq_ignore_ascii_case("cookie"))
}

/// Stable 12-hex prefix identifying this plan's resource/shape layout for `exact:kept:v1:<digest>:`.
pub(crate) fn plan_digest12(plan: &Plan) -> String {
    let mut h = Sha256::new();
    h.update(b"exact-web-kept-v1\0");
    h.update(plan.encode());
    format!("{:x}", h.finalize())[..12].to_owned()
}

/// Select the scalar reply and its request gate on the transaction template.
/// Pages and reads with context share the same gate for keyed and ordinary requests.
pub(crate) fn template(plan: &Plan, mut turn: String) -> Result<String, String> {
    use crate::active::events::replace_once;
    if crate::resource::sources::tracks_inputs(plan) {
        let active = "row.active={resource:index,request,forced:refresh};";
        turn.after(active, "keptHydrate(row.family??index,row,request);")?;
    } else if crate::resource::sources::keyed(plan) {
        turn.patch(
            "row.active=enabled?{resource:index,request:f.request(args),forced:force}:null;",
            "const req=enabled?f.request(args):null;row.active=enabled?{resource:index,request:req,forced:force}:null;if(req)keptHydrate(family,row,req);",
        )?;
    }
    // Also for a reply that no turn sees: a held ask can meet the refusal alone.
    let heard = "if(entry.mutation===undefined)keptHeard(resources[entry.resource].family??entry.resource,entry.request,reply);";
    turn.before("const apply=answer=>", heard)?;
    if crate::live_reads::enabled(plan) {
        // The headers that let a server hold an ask are not part of the key.
        let ask = "if(f.held)request={...request,headers:";
        let noted = "if(f.held)request={...request,plain:request,headers:";
        let note = pick(
            plan.facts.route_options.fresh.is_some(),
            "keptNote(request);",
        );
        turn.patch(ask, &format!("{note}{noted}"))?;
    }
    replace_once(
        &turn,
        "if(success)row.value=answer.value;",
        "if(success){row.value=answer.value;keptPersist(row.family??entry.resource,entry.request,reply);}else if(reply.status===401||reply.status===403)keptRefuse(row.family??entry.resource,row);",
    )
}

/// Compact `localStorage` `keep` runtime injected ONLY when `eligible_indices` is non-empty (`P9`).
/// Exposes:
/// - Only a cold patch calls `keptHasAny()` to decide whether to paint before the first turn.
/// - `keptHydrate(index, row, req)` — synchronously hydrates `row.value` via `row.decode(JSON.parse(b))`
/// - `keptHeard(index, req, reply)` — deletes the stored answer on `no-store` and `Vary: *`, and all
///   of them on 401 and 403: a refused request can close the `when` of another, which then never
///   hears for itself that the person is out.
/// - `keptRefuse(index, row)` — after a 401 or 403 shows the first value again, which `keptHydrate`
///   noted in `_kh`.
/// - `keptPersist(index, req, reply)` — scrubs on `no-store`/`Vary: *`, else writes raw JSON under
///   256 KiB entry / 512 KiB total cap with stale-plan and oldest-entry eviction.
/// - `keptDrop()` removes every stored answer, also after a `reset`, which ends a person's use of
///   the app. `keptNote(req)` notes the last `reset` before a request, in any window. An answer
///   from before a later one is not stored.
pub(crate) fn runtime(plan: &Plan, indices: &[usize], cold_patch: bool) -> String {
    const KEPT_ONE: usize = 256 * 1024;
    const KEPT_MAX: usize = 512 * 1024;
    let digest = plan_digest12(plan);
    let scan = pick(cold_patch, "function keptHasAny(){try{const s=globalThis.localStorage;if(!s)return false;for(let i=0;i<s.length;i++)if(s.key(i)?.startsWith(KEPT_PRE))return true;}catch{}return false;}");
    let resets = plan.facts.route_options.fresh.is_some();
    let asked = pick(resets, "const keptAsked=new WeakMap();function keptNote(req){keptAsked.set(req,+(routeFenceNext||routeAfRead()?.g||0));}");
    let note = pick(resets, "keptNote(req);");
    let late = pick(
        resets,
        "if(!(keptAsked.get(req)>=(routeAfRead()?.g||0)))return;",
    );
    // A Set initializer would keep the storage prefix in every route module.
    let (ids, skip) = if indices.len() == plan.resources.len() {
        (String::new(), "")
    } else {
        let set = crate::resource::comma(indices.iter());
        (format!(",KEPT_IDS=new Set([{set}])"), "!KEPT_IDS.has(i)||")
    };
    format!(
        r#"const KEPT_PRE='exact:kept:v1:{digest}:'{ids};
function keptHash(s){{let a=0x243f6a88,b=0x85a308d3,c=0x13198a2e,d=0x03707344;for(let i=0;i<s.length;i++){{const x=s.charCodeAt(i);a=Math.imul(a^x,0x9e3779b1);b=Math.imul(b^(x+1),0x85ebca6b);c=Math.imul(c^(x+2),0xc2b2ae35);d=Math.imul(d^(x+3),0x27d4eb2f);a^=b>>>13;b^=c>>>15;c^=d>>>11;d^=a>>>16;}}return [a,b,c,d].map(v=>(v>>>0).toString(16).padStart(8,'0')).join('');}}
function keptKey(i,req){{const h=(req.headers||[]).map(([k,v])=>[String(k).toLowerCase(),String(v)]).sort((x,y)=>x[0]<y[0]?-1:x[0]>y[0]?1:x[1]<y[1]?-1:x[1]>y[1]?1:0);return KEPT_PRE+i+':'+keptHash(JSON.stringify([req.method,req.url,h,req.body||'']));}}
{scan}{asked}
function keptDrop(){{try{{const s=globalThis.localStorage;for(let j=s.length;j--;){{const k=s.key(j);if(k?.startsWith('exact:kept:v1:'))s.removeItem(k);}}}}catch{{}}}}
function keptForbids(reply){{return /(^|,)\s*no-store\s*(,|$)/i.test(reply.cc)||/(^|,)\s*\*\s*(,|$)/.test(reply.vary);}}
function keptHydrate(i,row,req){{{note}if({skip}row._kh)return;row._kh=[row.value];try{{const raw=globalThis.localStorage?.getItem(keptKey(i,req));const env=raw&&JSON.parse(raw);if(typeof env?.b==='string')row.value=row.decode(JSON.parse(env.b));}}catch{{}}}}
function keptHeard(i,req,reply){{const n=reply.status;if({skip}!n)return;if(n===401||n===403)keptDrop();else if((n>=200&&n<300||req.plain&&(n===304||n===412))&&keptForbids(reply))try{{globalThis.localStorage?.removeItem(keptKey(i,req.plain||req));}}catch{{}}}}
function keptRefuse(i,row){{if({skip}!row._kh)return;row.value=row._kh[0];row.answered=null;}}
function keptPersist(i,req,reply){{req=req.plain||req;{late}if({skip}typeof reply?.body!=='string')return;try{{const s=globalThis.localStorage;if(!s)return;const k=keptKey(i,req);if(keptForbids(reply)||reply.body.length>{KEPT_ONE}){{s.removeItem(k);return;}}const val=JSON.stringify({{t:Date.now(),b:reply.body}});const items=[];let total=val.length;for(let j=s.length-1;j>=0;j--){{const x=s.key(j);if(!x?.startsWith('exact:kept:v1:')||x===k)continue;if(!x.startsWith(KEPT_PRE)){{s.removeItem(x);continue;}}const v=s.getItem(x)||'';let t=0;try{{t=JSON.parse(v)?.t||0;}}catch{{}}items.push([x,t,v.length]);total+=v.length;}}if(total>{KEPT_MAX}){{items.sort((a,b)=>a[1]-b[1]);for(const [x,,len]of items){{if(total<={KEPT_MAX})break;s.removeItem(x);total-=len;}}}}if(total<={KEPT_MAX})s.setItem(k,val);}}catch{{}}}}"#,
    )
}

#[cfg(test)]
#[path = "web_keep_tests.rs"]
mod tests;
