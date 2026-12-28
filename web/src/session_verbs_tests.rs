use super::*;

#[test]
fn compiled_plan_codec_and_session_verbs_execute_typed_params_redirects_guards_reset_and_replace() {
    let src = r#"
enum SortOrder = Relevance | Newest

routes nav:
  notes "/" NotesList:
    newNote "/notes/new" modal NewNote
    note "/notes/:id: uint" ?edit: bool = false & sort: SortOrder = Relevance & rev: string = "" identity NoteDetail:
      when signedIn && !locked else redirect login
  login "/login" ?next: string = "" Login
  redirect "/n/:id: uint" -> note status = 301
  notfound NotFound

component App:
  state signedIn = true
  state locked = false
  action openNote(n: number):
    nav = push(nav, path("note", n))
  action swapNote(n: number):
    nav = replace(nav, path("note", n))
  action signOut:
    signedIn = false
    nav = reset(nav, "/login")
  view:
    main:
      outlet

component NotesList:
  view:
    text "Notes"

component NewNote:
  view:
    text "New"

component NoteDetail:
  props:
    id: number
    edit: bool
    sort: string
    rev: string
  view:
    text `${id}`

component Login:
  view:
    text "Login"

component NotFound:
  view:
    text "404"
"#;

    let compiled = contract::compile(src).expect("declarative routes compile");
    let plan = Plan::new(&compiled);
    let spec = CodecSpec::from_plan(&plan);
    assert!(spec.has_typed_params());
    assert!(spec.has_route_scoped_queries());
    assert_eq!(spec.redirects.len(), 1);
    assert_eq!(plan.route_guards.len(), 1);
    let note = spec.routes.iter().find(|r| r.name == "note").unwrap();
    assert_eq!(note.row["idQ"], json!([["rev", ""]]));

    let codec_js = emit_for_plan(&plan);
    let reached = crate::resource::slots(&plan);
    let guards_js = emit_guards(&plan, reached).expect("emit_guards");
    let signed_in_idx = plan
        .slots
        .iter()
        .position(|s| plan.str(s.name) == "signedIn")
        .expect("signedIn slot") as u32;
    let signed_in_var = reached
        .iter()
        .position(|id| *id == signed_in_idx)
        .expect("signedIn in reached slots");

    let locked_idx = plan
        .slots
        .iter()
        .position(|s| plan.str(s.name) == "locked")
        .expect("locked slot") as u32;
    let locked_var = reached
        .iter()
        .position(|id| *id == locked_idx)
        .expect("locked in reached slots");

    // 1. Verify routeURL stays 100% pure over (Table, URL), while routeAdmit enforces
    //    compiled compound predicate bytecode (`signedIn and not locked`) after slot declarations
    //    with `?next=` forwarding.
    let guard_script = format!(
        r#"{codec_js}
let s{signed_in_var} = false;
let s{locked_var} = false;
{guards_js}
const pureWhenSignedOut = routeURL('/notes/42#sec');
const blocked = routeAdmit(routeURL('/notes/42#sec'));
const blockedRedir = routeAdmit(routeURL('/n/42#sec'));
s{signed_in_var} = true;
s{locked_var} = true;
const blockedLocked = routeAdmit(routeURL('/notes/42#sec'));
s{locked_var} = false;
const allowed = routeAdmit(routeURL('/notes/42?edit=true&sort=Newest&rev=v1#sec'));
const literalNew = routeAdmit(routeURL('/notes/new'));
const redirAllowed = routeAdmit(routeURL('/n/42#sec'));
let badOverflow = null;
try {{ routeURL('/notes/9007199254740992'); }} catch (e) {{ badOverflow = e.reason; }}
let badEnum = null;
try {{ routeURL('/notes/42?sort=Invalid'); }} catch (e) {{ badEnum = e.reason; }}
console.log(JSON.stringify({{
  pureWhenSignedOut: {{ route: pureWhenSignedOut.row.name, url: pureWhenSignedOut.url, fragment: pureWhenSignedOut.fragment }},
  blocked: {{ route: blocked.row.name, url: blocked.url, redirected: !!blocked.redirected, status: blocked.status, fragment: blocked.fragment }},
  blockedLocked: {{ route: blockedLocked.row.name, url: blockedLocked.url, redirected: !!blockedLocked.redirected }},
  blockedRedir: {{ route: blockedRedir.row.name, url: blockedRedir.url, redirected: !!blockedRedir.redirected }},
  allowed: {{ route: allowed.row.name, url: allowed.url, redirected: !!allowed.redirected, fragment: allowed.fragment }},
  literalNew: {{ route: literalNew.row.name, url: literalNew.url }},
  redirAllowed: {{ route: redirAllowed.row.name, url: redirAllowed.url, redirected: !!redirAllowed.redirected, status: redirAllowed.status, fragment: redirAllowed.fragment }},
  badOverflow,
  badEnum,
}}));
"#
    );
    let res: serde_json::Value =
        serde_json::from_slice(&crate::tests::run_js(&guard_script)).unwrap();
    assert_eq!(res["pureWhenSignedOut"]["route"], "note");
    assert_eq!(res["pureWhenSignedOut"]["url"], "/notes/42");
    assert_eq!(res["blocked"]["route"], "login");
    assert_eq!(res["blocked"]["url"], "/login?next=%2Fnotes%2F42%23sec");
    assert_eq!(res["blocked"]["redirected"], true);
    assert_eq!(res["blocked"]["fragment"], "");
    assert_eq!(res["blockedLocked"]["route"], "login");
    assert_eq!(
        res["blockedLocked"]["url"],
        "/login?next=%2Fnotes%2F42%23sec"
    );
    assert_eq!(res["blockedLocked"]["redirected"], true);
    assert_eq!(res["blockedRedir"]["route"], "login");
    assert_eq!(res["allowed"]["route"], "note");
    assert_eq!(res["allowed"]["fragment"], "sec");
    assert_eq!(res["literalNew"]["route"], "newNote");
    assert_eq!(res["redirAllowed"]["route"], "note");
    assert_eq!(res["redirAllowed"]["url"], "/notes/42");
    assert_eq!(res["redirAllowed"]["redirected"], true);
    assert_eq!(res["redirAllowed"]["status"], 301);
    assert_eq!(res["redirAllowed"]["fragment"], "sec");
    assert_eq!(res["badOverflow"], "Type");
    assert_eq!(res["badEnum"], "Type");

    // 2. Verify emitted routeMove entity-aware `replace` (VisitId minted on path or identity-query
    //    change, preserved on ordinary query/fragment update) and `reset` (clears stacks and mints
    //    strictly fresh VisitIds above prior `next`).
    let session_js = crate::routes::session(
        &plan,
        crate::routes::Session {
            deferred_local: true,
            ..Default::default()
        },
    )
    .unwrap();
    // Extract routeMove & helpers by running in a tiny stubbed environment.
    let session_script = format!(
        r#"((pathname) => {{
{codec_js}
const r = {{ isConnected: false, querySelector: () => null,
  set textContent(text) {{ throw Error('session refused the initial URL: '+text); }}
}};
globalThis.navigation = {{
  currentEntry: {{ key: 'k0', index: 0, getState: () => ({{}}) }},
  entries: () => [],
  updateCurrentEntry() {{}},
  addEventListener() {{}},
}};
const location = {{ pathname, search: '', hash: '', origin: 'http://localhost' }};
const history = {{ pushState() {{}}, replaceState() {{}} }};
const addEventListener = () => {{}};
const routeRetire = () => {{}};
const turn = fn => fn();
{session_js}
let s{signed_in_var} = false;
let s{locked_var} = false;
{guards_js}
routeGuardEnforce();
if(pathname==='/notes/1'){{
  if(routeTop()[1]!=='login'||routeTop()[2]!=='/login?next=%2Fnotes%2F1')
    throw Error('signed-out initial URL did not redirect: '+JSON.stringify(routeTop()));
  return;
}}
if(routeTop()[1]!=='notes')throw Error('a guarded detail prevented opening the root');
const allowed=nav;nav=routeMove('open',nav,'/notes/1');routeGuardEnforce();
if(routeTop()[1]!=='login')throw Error('signed-out visit admitted');
nav=allowed;
s{signed_in_var} = true;
let st = routeMove('open', nav, '/notes/1?edit=false&rev=a#h1');
const v1 = st.stack.at(-1)[0];
const frag1 = st.stack.at(-1)[5];
// Ordinary query + fragment update keeps VisitId!
st = routeMove('replace', st, '/notes/1?edit=true&rev=a#h2');
const v1Same = st.stack.at(-1)[0];
const frag2 = st.stack.at(-1)[5];
// Identity query change mints fresh VisitId at same depth!
const depthBefore = st.stack.length;
st = routeMove('replace', st, '/notes/1?edit=true&rev=b');
const v1NewRev = st.stack.at(-1)[0];
const depthAfterRev = st.stack.length;
// Path param change mints fresh VisitId at same depth!
st = routeMove('replace', st, '/notes/2?edit=true&rev=b');
const v2 = st.stack.at(-1)[0];
const depthAfterPath = st.stack.length;
// Reset discards stack and mints strictly fresh VisitId above prior next!
const nextBeforeReset = st.next;
st = routeMove('reset', st, '/login');
const vReset = st.stack.at(-1)[0];
console.log(JSON.stringify({{ v1, frag1, v1Same, frag2, v1NewRev, v2, depthBefore, depthAfterRev, depthAfterPath, nextBeforeReset, vReset, resetUrls: st.stack.map(e => e[2]) }}));
}})
"#
    );
    let session_script =
        format!("const openSession = {session_script}; openSession('/notes/1'); openSession('/');");
    let sres: serde_json::Value =
        serde_json::from_slice(&crate::tests::run_js(&session_script)).unwrap();
    assert_eq!(sres["frag1"], "h1");
    assert_eq!(
        sres["v1Same"], sres["v1"],
        "ordinary query/fragment replace must keep VisitId"
    );
    assert_eq!(sres["frag2"], "h2");
    assert!(
        sres["v1NewRev"].as_u64().unwrap() > sres["v1"].as_u64().unwrap(),
        "identity query replace must mint fresh VisitId: {sres}"
    );
    assert_eq!(sres["depthAfterRev"], sres["depthBefore"]);
    assert!(
        sres["v2"].as_u64().unwrap() > sres["v1NewRev"].as_u64().unwrap(),
        "path param replace must mint fresh VisitId: {sres}"
    );
    assert_eq!(sres["depthAfterPath"], sres["depthBefore"]);
    assert!(
        sres["vReset"].as_u64().unwrap() >= sres["nextBeforeReset"].as_u64().unwrap(),
        "reset must mint VisitId >= prior next: {sres}"
    );
    let (reset, refusal) = exact_route::reset(plan.route_table(), Default::default(), "/login");
    assert!(refusal.is_none());
    let urls: Vec<_> = exact_route::stack(&reset).iter().map(|e| &e.url).collect();
    assert_eq!(sres["resetUrls"], serde_json::json!(urls));
}
