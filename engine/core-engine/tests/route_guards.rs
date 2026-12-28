//! What a guarded page shows while its guard waits, and which visits a refusal leaves (LLP 1212.001 D1, D2).

use exact_core_engine::{CoreEngine, HostInputs};
use exact_core_plan::StyleColumn as Column;
use exact_engine_api::{
    Acknowledgement, Answered, Engine, Event, Metrics, Question, Reply, StyledPlatform, Verdict,
    Viewport,
};
use exact_plan::Plan;

struct FixedPlatform;
impl StyledPlatform for FixedPlatform {
    fn measure(&self, _: &exact_scene::text::Measurement<'_>) -> Metrics {
        Metrics::new(10., 10., 8.)
    }
}

fn opened(source: &str, url: &str) -> CoreEngine {
    let plan = contract::compile(source).expect("the app compiles");
    let plan = Plan::decode(&plan.encode()).unwrap();
    let host = HostInputs {
        viewport: Viewport {
            width: 390.,
            height: 844.,
            font: 16.,
        },
        platform: Box::new(FixedPlatform),
        column: Column::Web,
    };
    let mut engine = CoreEngine::new(&plan, 1, host).unwrap();
    engine.open(url).unwrap();
    engine
}

fn find(engine: &mut CoreEngine, id: &str) -> Option<u32> {
    while let Some(revision) = engine.take_revision().unwrap() {
        let header = revision.header;
        let shown = Acknowledgement::new(header.session, header.revision, header.generation);
        assert_eq!(engine.acknowledge(shown), Verdict::Accepted);
    }
    let test_id = id.into();
    match engine.sync(Question::Find { test_id }).unwrap() {
        Answered::Node(node) => node,
        other => panic!("{other:?}"),
    }
}

fn press(engine: &mut CoreEngine, id: &str) {
    let node = find(engine, id).unwrap();
    engine.post(Event::Press { node });
    assert_eq!(engine.run(), Verdict::Accepted);
}

#[test]
fn a_derive_can_start_reading_the_page_in_the_same_turn_that_changes_it() {
    const APP: &str = r#"
routes nav:
  main "/"
  setup "/setup"
  admin "/admin":
    when allowed else redirect main
component App:
  state allowed = false
  state enabled = false
  derive home = top(nav).name == "main"
  derive ready = enabled && home
  action enter:
    nav = push(nav, path("setup"))
  action finish:
    enabled = true
    nav = back(nav)
  view:
    column:
      if home:
        button "Enter" press=enter testId="enter"
      else:
        button "Done" press=finish testId="finish"
      if ready:
        text "Available" testId="ready"
"#;
    let mut engine = opened(APP, "/");
    assert!(find(&mut engine, "ready").is_none());
    press(&mut engine, "enter");
    // Before guard settlement, ready starts reading home while it is still false.
    press(&mut engine, "finish");
    assert!(find(&mut engine, "enter").is_some());
    assert!(find(&mut engine, "ready").is_some());
    press(&mut engine, "enter");
    assert!(find(&mut engine, "ready").is_none());
}

const SESSION: &str = r#"
type Session = {
  signedIn: bool,
}
source getSession() -> Session:
  url "https://notes.example/session"
routes nav pending=Waiting:
  tab home "/"
  tab private "/private"
    when session.signedIn else redirect login
    detail "/detail"
  login "/login"
component App:
  resource session = getSession() as shape Session else empty()
  view:
    column navigationKey=`${top(nav).id}`:
      text top(nav).name testId="page"
component Waiting:
  view:
    text "Waiting" testId="waiting"
"#;

#[test]
fn a_view_without_an_outlet_waits_for_the_guard_of_its_page() {
    let mut engine = opened(SESSION, "/detail");
    assert_eq!(find(&mut engine, "page"), None);
    assert!(find(&mut engine, "waiting").is_some());
    let session = engine.take_work().remove(0).capability;
    let answer = Reply::Response {
        status: 200,
        headers: vec![],
        body: br#"{"signedIn":true}"#.to_vec(),
    };
    assert_eq!(engine.deliver(&session, answer), Verdict::Accepted);
    assert!(find(&mut engine, "page").is_some());
    assert_eq!(find(&mut engine, "waiting"), None);
    assert_eq!(engine.url(), "/detail");
}

#[test]
fn a_view_without_an_outlet_shows_a_page_while_another_tab_waits() {
    for url in ["/", "/login"] {
        let mut engine = opened(SESSION, url);
        assert!(find(&mut engine, "page").is_some());
        assert_eq!(find(&mut engine, "waiting"), None);
    }
}

#[test]
fn a_refused_page_that_is_not_open_has_no_view_and_no_request() {
    let tab = r#"tab home "/" Login
  tab account "/account" Account:
    when allowed else redirect login
  login "/login" Login"#;
    let around = r#"tab home "/" Login
  area "/area" Area:
    when allowed else redirect login
    tab account "/area/account" Account
  login "/login" Login"#;
    let first = r#"account "/" Account
    when allowed else redirect login
  login "/login" modal Login"#;
    for (routes, url) in [
        (tab, "/"),
        (tab, "/account"),
        (around, "/"),
        (first, "/"),
        (first, "/login"),
    ] {
        let source = format!(
            r#"
type Profile = {{
  name: string,
}}
source getProfile() -> Profile:
  url "https://notes.example/profile"
routes nav:
  {routes}
component App:
  state allowed = false
  action enter:
    allowed = true
  action leave:
    allowed = false
  view:
    column:
      button "Enter" press=enter testId="enter"
      button "Leave" press=leave testId="leave"
      outlet
component Login:
  view:
    text "Login"
component Area:
  view:
    text "Area"
component Account:
  resource profile = getProfile() as shape Profile
  view:
    column:
      text "Account" testId="account"
      if profile.name == "Ada":
        text "Ada" testId="answer"
"#
        );
        let mut engine = opened(&source, url);
        assert_eq!(find(&mut engine, "account"), None, "{routes} at {url}");
        assert_eq!(engine.take_work().len(), 0, "{routes} at {url}");
        // Each time the guard allows the page again, the page asks again.
        for _ in 0..2 {
            press(&mut engine, "enter");
            assert!(find(&mut engine, "account").is_some(), "{routes} at {url}");
            assert_eq!(find(&mut engine, "answer"), None, "{routes} at {url}");
            let mut work = engine.take_work();
            assert_eq!(work.len(), 1, "{routes} at {url}");
            let answer = Reply::Response {
                status: 200,
                headers: vec![],
                body: br#"{"name":"Ada"}"#.to_vec(),
            };
            let profile = work.remove(0).capability;
            assert_eq!(engine.deliver(&profile, answer), Verdict::Accepted);
            assert!(find(&mut engine, "answer").is_some(), "{routes} at {url}");
            press(&mut engine, "leave");
            assert_eq!(find(&mut engine, "account"), None, "{routes} at {url}");
        }
    }
}

#[test]
fn a_covered_page_is_asked_for_its_own_address() {
    // A derive has one value for all visits, that of the open page.
    let page = "top(nav).params.id != hidden";
    for (guard, derives, asked) in [
        (page.to_owned(), String::new(), true),
        (
            "known".to_owned(),
            format!("  derive known = {page}\n"),
            false,
        ),
    ] {
        let source = format!(
            r#"
routes nav:
  home "/" Home
  note "/note/:id" Note:
    when {guard} else redirect home
  help "/help" Help
component App:
  state hidden = "0"
{derives}  action follow(url: string):
    nav = push(nav, url)
  action hide(id: string):
    hidden = id
  view:
    column:
      button "Note" press=follow("/note/7") testId="open"
      button "Help" press=follow("/help") testId="cover"
      button "Hide" press=hide("7") testId="hide"
      outlet
component Home:
  view:
    text "Home"
component Note(id: string):
  view:
    text id testId="note"
component Help:
  view:
    text "Help" testId="help"
"#
        );
        let mut engine = opened(&source, "/");
        press(&mut engine, "open");
        let note = find(&mut engine, "note");
        assert!(note.is_some(), "{guard}");
        press(&mut engine, "cover");
        assert!(find(&mut engine, "help").is_some(), "{guard}");
        assert_eq!(find(&mut engine, "note"), note, "{guard}");
        press(&mut engine, "hide");
        assert_eq!(find(&mut engine, "note").is_none(), asked, "{guard}");
        assert!(find(&mut engine, "help").is_some(), "{guard}");
    }
}

/// `outer` guards the page around the tab `account`, and `inner` that tab. `outlet` stands in `view`.
fn closed_tab(outer: &str, inner: &str, view: &str) -> CoreEngine {
    let source = format!(
        r#"
routes nav:
  tab home "/" Login
  area "/area" Login:
    when {outer} else redirect login
    tab account "/area/account" Account:
      when {inner} else redirect login
  login "/login" Login
component App:
  state allowed = false
  state count = -1
  view:
    column:
{view}
component Login:
  view:
    text "Login" testId="login"
component Account:
  view:
    text "Account" testId="account"
"#
    );
    opened(&source, "/")
}

#[test]
fn each_guard_that_the_view_can_ask_keeps_a_refused_page_away() {
    let outlet = "      outlet";
    // A name that a component around the outlet binds is another one.
    let wrapped = r#"      Frame():
        outlet
component Frame:
  slot
  view:
    match some("text"):
      some(allowed):
        children
      none:
        text "None""#;
    for (outer, inner, view) in [
        ("allowed", "depth(nav) > 0", outlet),
        ("depth(nav) > 0", "allowed", outlet),
        ("allowed", "allowed", wrapped),
    ] {
        let mut engine = closed_tab(outer, inner, view);
        assert_eq!(find(&mut engine, "account"), None, "{outer}, {inner}");
        assert!(find(&mut engine, "login").is_some(), "{outer}, {inner}");
    }
}

#[test]
fn a_view_does_not_ask_a_guard_that_it_cannot_answer_for() {
    let bound = r#"      match some("text"):
        some(allowed):
          outlet
        none:
          text "None""#;
    for (guard, view) in [
        ("range(count).length > 0", "      outlet"),
        ("allowed", bound),
    ] {
        let mut engine = closed_tab(guard, guard, view);
        assert!(find(&mut engine, "login").is_some(), "{guard}");
    }
}

#[test]
fn a_name_of_the_app_that_a_guard_would_read_differently_in_a_page_still_compiles() {
    let own_top = "fn top(r: Router) -> number = stack(r).length\n";
    for (own, param) in [("", "allowed"), (own_top, "name")] {
        let source = format!(
            r#"
{own}type Profile = {{
  name: string,
}}
source getProfile() -> Profile:
  url "https://notes.example/profile"
routes nav:
  home "/" Home
  account "/account" Account:
    when allowed else redirect home
component App:
  state allowed = true
  view:
    column navigationKey="app":
      outlet
component Home:
  view:
    text "Home"
component Account:
  resource profile = getProfile() as shape Profile
  state saved = ""
  action save({param}: string):
    saved = `${{profile.name}} ${{{param}}}`
  view:
    column:
      button "Save" press=save("now") testId="save"
      if saved == " now":
        text "Saved" testId="saved"
"#
        );
        let mut engine = opened(&source, "/account");
        press(&mut engine, "save");
        assert!(find(&mut engine, "saved").is_some(), "{param}");
    }
}

fn visits(routes: &str) -> CoreEngine {
    let source = format!(
        r#"
routes nav:
{routes}  list "/list"
  login "/login"
    ?next: string = ""
component App:
  state allowed = false
  state count = 0
  action more:
    count = count + 1
  action list:
    nav = push(nav, "/list")
  action private:
    nav = push(nav, "/private")
  action leave:
    nav = back(nav)
  view:
    column navigationKey=`${{top(nav).id}}`:
      text `${{allowed}} ${{count}}`
      button "More" press=more testId="more"
      button "List" press=list testId="list"
      button "Private" press=private testId="private"
      button "Back" press=leave testId="back"
"#
    );
    opened(&source, "/")
}

#[test]
fn back_from_a_refused_visit_shows_the_page_under_it() {
    let mut engine = visits(
        r#"  home "/"
  private "/private"
    when allowed else redirect login
"#,
    );
    press(&mut engine, "list");
    press(&mut engine, "private");
    assert_eq!(engine.url(), "/login?next=%2Fprivate");
    press(&mut engine, "back");
    assert_eq!(engine.url(), "/list");
}

#[test]
fn the_page_that_a_guard_names_opens_once() {
    let mut engine = visits(
        r#"  home "/"
    when allowed else redirect login
  private "/private"
"#,
    );
    let router = |engine: &CoreEngine| format!("{:?}", engine.slot_by_name("nav"));
    assert_eq!(engine.url(), "/login?next=%2F");
    let opened = router(&engine);
    press(&mut engine, "more");
    assert_eq!(router(&engine), opened);
}

#[test]
fn a_refusal_keeps_only_the_same_login_address_and_stacks() {
    let source = r#"routes nav:
  tab home "/"
  tab account "/account"
    when allowed else redirect login
  login "/login"
    ?next: string = ""
component App:
  state allowed = true
  action refuse:
    allowed = false
  action allow:
    allowed = true
  view:
    column:
      button "Refuse" press=refuse testId="refuse"
      button "Allow" press=allow testId="allow"
"#;
    for path in ["/login", "/login?next=old", "/login#part", "/account#part"] {
        let mut engine = opened(source, path);
        let router = |engine: &CoreEngine| format!("{:?}", engine.slot_by_name("nav"));
        let before = router(&engine);
        press(&mut engine, "refuse");
        let login = router(&engine);
        assert_eq!(before == login, path == "/login", "{path}");
        let expected = if path == "/account#part" {
            "/login?next=%2Faccount%23part"
        } else {
            "/login"
        };
        assert_eq!(engine.url(), expected, "{path}");
        press(&mut engine, "refuse");
        assert_eq!(router(&engine), login, "{path}");
        press(&mut engine, "allow");
        assert_eq!(router(&engine), login, "{path}");
    }
}

#[test]
fn a_tab_that_nobody_was_let_into_moves_nobody() {
    // The guard names a page beside the tabs, the open tab, and a third tab.
    for (target, asked) in [
        ("login", "/login?next=%2Fprivate"),
        ("home", "/"),
        ("help", "/help"),
    ] {
        let next = if target == "login" {
            "\n    ?next: string = \"\""
        } else {
            ""
        };
        let source = format!(
            r#"
routes nav:
  tab home "/":
    plain "/plain"
  tab private "/private":
    when allowed else redirect {target}
    detail "/detail"
  tab help "/help"
  login "/login"{next}
component App:
  state allowed = false
  action allow(to: bool):
    allowed = to
  action follow(url: string):
    nav = push(nav, url)
  action pick(name: string):
    nav = select(nav, name)
  view:
    column navigationKey=`${{top(nav).id}}`:
      text `${{allowed}}`
      button "Allow" press=allow(true) testId="allow"
      button "Refuse" press=allow(false) testId="refuse"
      button "Plain" press=follow("/plain") testId="plain"
      button "Detail" press=follow("/detail") testId="detail"
      button "Home" press=pick("home") testId="home"
      button "Private" press=pick("private") testId="private"
"#
        );
        let mut engine = opened(&source, "/");
        assert_eq!(engine.url(), "/", "{target}");
        press(&mut engine, "plain");
        assert_eq!(engine.url(), "/plain", "{target}");
        let saved = engine.export_nav_snapshot().unwrap();
        press(&mut engine, "private");
        assert_ne!(engine.url(), "/private", "{target}");
        press(&mut engine, "home");
        let left = if target == "help" { "/plain" } else { "/" };
        assert_eq!(engine.url(), left, "{target}");
        let mut next = opened(&source, "/");
        assert!(next.restore_nav_snapshot(&saved).is_err(), "{target}");
        assert_eq!(next.url(), "/", "{target}");

        // Losing the access leads to the page that the guard names, also where the visitor has not
        // opened the tab. That happens once.
        for open in [false, true] {
            press(&mut next, "allow");
            press(&mut next, "plain");
            if open {
                press(&mut next, "private");
                press(&mut next, "detail");
                press(&mut next, "home");
            }
            let saved = next.export_nav_snapshot().unwrap();
            let epoch = next.navigation_epoch();
            press(&mut next, "refuse");
            let named = asked.replace("private", "plain");
            assert_eq!(next.url(), named, "{target}, opened {open}");
            assert_ne!(next.navigation_epoch(), epoch, "{target}, opened {open}");
            assert!(next.restore_nav_snapshot(&saved).is_err(), "{target}");
            press(&mut next, "home");
            press(&mut next, "plain");
            assert_eq!(next.url(), "/plain", "{target}, opened {open}");
        }
    }
}

#[test]
fn cutting_a_background_stack_still_requires_a_reset_for_a_refused_root() {
    let source = r#"
routes nav:
  tab home "/"
  tab other "/other":
    secret "/other/secret"
      when allowed else redirect login
  tab account "/account"
    when allowed else redirect login
  login "/login"
component App:
  state allowed = true
  action visit(url: string):
    nav = open(nav, url)
  action refuse:
    allowed = false
  view:
    column navigationKey=`${top(nav).id}`:
      text `Visit ${top(nav).id}` testId="visit"
      button "Secret" press=visit("/other/secret") testId="secret"
      button "Login" press=visit("/login") testId="login"
      button "Refuse" press=refuse testId="refuse"
"#;
    let mut engine = opened(source, "/");
    press(&mut engine, "secret");
    assert_eq!(engine.url(), "/other/secret");
    press(&mut engine, "login");
    assert_eq!(engine.url(), "/login");
    let before = engine.navigation_epoch();
    press(&mut engine, "refuse");
    assert_eq!(engine.url(), "/login");
    let reset = engine.navigation_epoch();
    assert_ne!(reset, before);
    press(&mut engine, "refuse");
    assert_eq!(engine.navigation_epoch(), reset);
}

#[test]
fn a_refused_tab_keeps_nothing_of_the_last_person() {
    // The view can ask the first guard. The page of the second one stays mounted.
    for guard in [r#"person != """#, r#"person != "" && zero + 1 == 1"#] {
        let source = r#"
routes nav:
  tab home "/" Home
  tab account "/account" Account:
    ?q: string = ""
    when GUARD else redirect login
  login "/login" Home
    ?next: string = ""
component App:
  state person = ""
  state zero = 0
  state count = 0
  action enter(name: string):
    person = name
  action more:
    count = count + 1
  action visit(url: string):
    nav = open(nav, url)
  action pick(name: string):
    nav = select(nav, name)
  view:
    column navigationKey=`${top(nav).id}`:
      column:
        outlet
      row role="tablist" aria-label="Sections":
        button "Home" role="tab" aria-controls="panel-home" aria-selected=(nav.tab == "home") press=pick("home") testId="home"
        button "Account" role="tab" aria-controls="panel-account" aria-selected=(nav.tab == "account") press=pick("account") testId="account"
      button "Ann" press=enter("Ann") testId="ann"
      button "Bo" press=enter("Bo") testId="bo"
      button "Out" press=enter("") testId="out"
      button `More ${count}` press=more testId="more"
      button "Find" press=visit("/account?q=private#part") testId="find"
component Home:
  view:
    text "Home"
component Account:
  state draft = ""
  action write:
    draft = "written"
  view:
    column:
      button "Write" press=write testId="write"
      if draft != "":
        text draft testId="draft"
"#
        .replace("GUARD", guard);
        let router = |engine: &CoreEngine| format!("{:?}", engine.slot_by_name("nav"));
        for open in ["account", "find"] {
            let mut engine = opened(&source, "/");
            let first = router(&engine);
            press(&mut engine, "more");
            assert_eq!(router(&engine), first, "nobody has opened the tab");
            // The address that a refused visitor asked for does not wait for the next person.
            press(&mut engine, "find");
            assert_eq!(engine.url(), "/login?next=%2Faccount%3Fq%3Dprivate%23part");
            press(&mut engine, "home");
            assert_eq!(engine.url(), "/");
            let home = router(&engine);
            assert!(
                !home.contains("private") && !home.contains("part"),
                "{home}"
            );
            press(&mut engine, "ann");
            press(&mut engine, open);
            press(&mut engine, "write");
            assert!(find(&mut engine, "draft").is_some());
            press(&mut engine, "home");
            let saved = engine.export_nav_snapshot().unwrap();
            assert!(opened(&source, "/").restore_nav_snapshot(&saved).is_err());

            press(&mut engine, "out");
            assert_eq!(engine.url(), "/login?next=%2F");
            assert_eq!(find(&mut engine, "draft"), None);
            let left = router(&engine);
            assert!(
                !left.contains("private") && !left.contains("part"),
                "{left}"
            );
            press(&mut engine, "more");
            assert_eq!(router(&engine), left, "a later turn makes no other visit");

            press(&mut engine, "account");
            assert_eq!(engine.url(), "/login?next=%2Faccount");
            press(&mut engine, "home");
            press(&mut engine, "bo");
            press(&mut engine, "account");
            assert_eq!(engine.url(), "/account");
            assert_eq!(find(&mut engine, "draft"), None);
        }
    }
}

#[test]
fn a_tab_that_a_guard_let_in_resets_the_router_when_it_is_refused() {
    let source = r#"
routes nav:
  tab home "/":
    plain "/plain"
  tab first "/first"
    when one else redirect login
  tab second "/second"
    ?q: string = ""
    when two else redirect login
  login "/login"
component App:
  state one = false
  state two = false
  action set(first: bool, second: bool, url: string):
    one = first
    two = second
    nav = go(nav, url)
  action leave:
    nav = open(open(nav, "/second"), "/plain")
    two = false
  view:
    column navigationKey=`${top(nav).id}`:
      button "First" press=set(true, false, "/plain") testId="first"
      button "Second" press=set(false, true, "/plain") testId="second"
      button "Second at login" press=set(false, true, "/login") testId="secondAtLogin"
      button "Look" press=set(false, true, "/second?q=1") testId="look"
      button "Neither" press=set(false, false, "/plain") testId="neither"
      button "Leave" press=leave testId="leave"
"#;
    for turns in [
        // The reset for the first tab lets the visitor into the second one.
        &["first", "second", "neither"][..],
        // So does a turn on the page that the first guard names.
        &["first", "secondAtLogin", "neither"],
        // The app makes a new visit of the tab in the turn that refuses it.
        &["look", "leave"],
    ] {
        let mut engine = opened(source, "/");
        let (last, turns) = turns.split_last().unwrap();
        turns.iter().for_each(|turn| press(&mut engine, turn));
        let epoch = engine.navigation_epoch();
        press(&mut engine, last);
        assert_ne!(engine.navigation_epoch(), epoch, "{turns:?}");
        assert!(engine.url().starts_with("/login"), "{turns:?}");
        press(&mut engine, "neither");
        assert_eq!(engine.url(), "/plain", "{turns:?}");
    }
}

#[test]
fn a_tab_is_asked_about_with_the_page_that_a_redirect_opens() {
    let source = r#"
routes nav:
  tab home "/"
  tab private "/private"
    when allowed else redirect login
  tab help "/help"
    when top(nav).name == "login" else redirect login
  login "/login"
component App:
  state allowed = false
  action allow(to: bool):
    allowed = to
    nav = select(nav, "home")
  action pick(name: string):
    nav = select(nav, name)
  view:
    column navigationKey=`${top(nav).id}`:
      button "Allow" press=allow(true) testId="allow"
      button "Refuse" press=allow(false) testId="refuse"
      button "Home" press=pick("home") testId="home"
      button "Private" press=pick("private") testId="private"
"#;
    // The guard of the open tab redirects, and the guard of another tab resets the router.
    for turns in [&["private"][..], &["allow", "refuse"]] {
        let mut engine = opened(source, "/");
        turns.iter().for_each(|turn| press(&mut engine, turn));
        assert_eq!(engine.url(), "/login", "{turns:?}");
        let epoch = engine.navigation_epoch();
        press(&mut engine, "home");
        assert_ne!(engine.navigation_epoch(), epoch, "{turns:?}");
    }
}

#[test]
fn a_restored_place_that_waits_for_a_guard_is_reset_when_the_guard_refuses() {
    let source = SESSION
        .replace(
            "  tab home \"/\"\n",
            "  tab home \"/\":\n    plain \"/plain\"\n",
        )
        .replace(
            "  view:\n    column",
            "  action more:\n    nav = go(nav, \"/plain\")\n  view:\n    column",
        )
        .replace(
            "testId=\"page\"\n",
            "testId=\"page\"\n      button \"More\" press=more testId=\"more\"\n",
        );
    let mut engine = opened(&source, "/");
    press(&mut engine, "more");
    let saved = engine.export_nav_snapshot().unwrap();
    for restores in [false, true] {
        let mut engine = opened(&source, "/");
        if restores {
            engine.restore_nav_snapshot(&saved).unwrap();
            assert_eq!(engine.url(), "/plain");
        }
        let session = engine.take_work().remove(0).capability;
        let answer = Reply::Response {
            status: 200,
            headers: vec![],
            body: br#"{"signedIn":false}"#.to_vec(),
        };
        assert_eq!(engine.deliver(&session, answer), Verdict::Accepted);
        assert_eq!(engine.url(), if restores { "/login" } else { "/" });
    }
}

const SIGN_OUT: &str = r#"
type Session = {
  signedIn: bool,
}
source getSession() -> Session:
  url "https://notes.example/session"
type Screen = {
  width: number,
}
source leave() -> Session:
  method "POST"
  url "https://notes.example/leave"
routes nav:
  tab home "/"
  tab private "/private"
    when session.signedIn else redirect login
  tab screen "/screen"
    when viewport.width > 100 else redirect login
  login "/login"
component App:
  resource session = getSession() as shape Session else empty()
  resource other = getSession() as shape Session else empty()
  resource viewport = exactViewport() as shape Screen
  mutation left as shape Session
  action out:
    nav = reset(nav, "/login")
  action outAndAsk:
    refresh session
    nav = reset(nav, "/login")
  action tell:
    send left = leave()
    nav = reset(nav, "/login")
  action ask:
    refresh session
  action pick(url: string):
    nav = go(nav, url)
  view:
    column navigationKey=`${top(nav).id}`:
      button "Out" press=out testId="out"
      button "Out and ask" press=outAndAsk testId="outAndAsk"
      button "Tell" press=tell testId="tell"
      button "Ask" press=ask testId="ask"
      button "Private" press=pick("/private") testId="private"
      button "Screen" press=pick("/screen") testId="screen"
      button "Home" press=pick("/") testId="home"
"#;

type Asked = Vec<exact_engine_api::Work<exact_core_engine::Capability>>;

fn targets(work: &Asked) -> Vec<&str> {
    let mut names: Vec<_> = work.iter().map(|ask| ask.target.as_str()).collect();
    names.sort_unstable();
    names
}

fn signed(engine: &mut CoreEngine, asked: Asked, signed_in: bool) {
    for ask in asked {
        let answer = Reply::Response {
            status: 200,
            headers: vec![],
            body: format!(r#"{{"signedIn":{signed_in}}}"#).into_bytes(),
        };
        engine.deliver(&ask.capability, answer);
    }
}

/// The app at its first page, after the first answers.
fn signed_in() -> CoreEngine {
    let mut engine = opened(SIGN_OUT, "/");
    let first = engine.take_work();
    signed(&mut engine, first, true);
    engine
}

#[test]
fn a_guard_asks_for_its_answer_again_after_a_reset() {
    for out in ["out", "outAndAsk"] {
        let mut engine = signed_in();
        press(&mut engine, out);
        press(&mut engine, "private");
        assert_eq!(find(&mut engine, "ask"), None, "the page waits after {out}");
        let asked = engine.take_work();
        assert_eq!(targets(&asked), ["session"], "{out}");
        signed(&mut engine, asked, true);
        assert_eq!(engine.url(), "/private", "{out}");
        assert!(find(&mut engine, "ask").is_some(), "{out}");
        assert!(engine.take_work().is_empty(), "{out}");
    }
}

#[test]
fn a_guard_keeps_the_readings_of_the_host_after_a_reset() {
    let source = SIGN_OUT.replace("    when session.signedIn else redirect login\n", "");
    let mut engine = opened(&source, "/screen");
    assert!(find(&mut engine, "ask").is_some());
    engine.take_work();
    press(&mut engine, "out");
    press(&mut engine, "screen");
    assert_eq!(engine.url(), "/screen");
    assert!(find(&mut engine, "ask").is_some());
    assert!(engine.take_work().is_empty());
}

#[test]
fn a_guard_asks_again_when_the_call_that_signs_out_has_ended() {
    for fails in [false, true] {
        let mut engine = signed_in();
        press(&mut engine, "ask");
        let early = engine.take_work();
        press(&mut engine, "tell");
        let mut call = engine.take_work();
        assert_eq!(targets(&call), ["left"]);
        // The server can have answered this one before it heard of the sign-out.
        signed(&mut engine, early, true);
        press(&mut engine, "private");
        assert_eq!(
            find(&mut engine, "ask"),
            None,
            "an answer from before counts"
        );
        assert!(engine.take_work().is_empty());
        if fails {
            let lost = Reply::Failed {
                kind: exact_engine_api::FailureKind::Network,
                message: String::new(),
            };
            engine.deliver(&call.remove(0).capability, lost);
        } else {
            signed(&mut engine, call, false);
        }
        let asked = engine.take_work();
        assert_eq!(targets(&asked), ["session"], "{fails}");
        signed(&mut engine, asked, false);
        assert_eq!(engine.url(), "/login", "{fails}");
    }
}

#[test]
fn a_guard_asks_again_after_the_reset_that_it_started() {
    let mut engine = signed_in();
    press(&mut engine, "private");
    press(&mut engine, "screen");
    press(&mut engine, "ask");
    let asked = engine.take_work();
    signed(&mut engine, asked, false);
    assert_eq!(engine.url(), "/login");
    let asked = engine.take_work();
    assert_eq!(targets(&asked), ["session"]);
    signed(&mut engine, asked, false);
    assert!(engine.take_work().is_empty());
    press(&mut engine, "screen");
    assert!(find(&mut engine, "ask").is_some());
    press(&mut engine, "private");
    assert_eq!(engine.url(), "/login");
}

#[test]
fn a_guard_asks_again_after_a_reset_in_another_window() {
    let plan = contract::compile(SIGN_OUT).unwrap();
    let app = exact_core_engine::ExactApp::new(&plan);
    let mut windows = [true, false].map(|first| {
        let mut engine = signed_in();
        engine.attach_app(app.clone(), first, || {});
        engine
    });
    let [first, second] = &mut windows;
    press(first, "out");
    second.sync_auth_fence();
    let asked = second.take_work();
    assert_eq!(targets(&asked), ["other", "session"]);
    press(second, "private");
    assert_eq!(
        find(second, "ask"),
        None,
        "the answer from before does not count"
    );
    signed(second, asked, true);
    assert_eq!(second.url(), "/private");
    assert!(find(second, "ask").is_some());
}

#[test]
fn windows_that_ask_again_after_a_sign_out_do_not_reset_each_other() {
    let plan = contract::compile(SIGN_OUT).unwrap();
    let app = exact_core_engine::ExactApp::new(&plan);
    let mut windows = [true, false].map(|first| {
        let mut engine = signed_in();
        engine.attach_app(app.clone(), first, || {});
        press(&mut engine, "private");
        engine
    });
    press(&mut windows[0], "out");
    // The guarded tab is new in both, so its refusal moves nobody.
    for window in &mut windows {
        window.sync_auth_fence();
        press(window, "home");
    }
    for _ in 0..3 {
        for window in &mut windows {
            window.sync_auth_fence();
            let asked = window.take_work();
            signed(window, asked, false);
        }
    }
    assert_eq!(app.auth_epoch(), 1);
    for mut window in windows {
        assert_eq!(window.url(), "/");
        assert!(window.take_work().is_empty());
    }
}

/// The sign-in page sends a signed-in person on, and the other page sends everyone else to it.
#[test]
fn two_pages_with_opposite_guards_redirect_to_each_other_without_a_cycle() {
    const APP: &str = r#"
routes nav:
  diary "/"
    when signedIn else redirect login
  login "/login"
    when !signedIn else redirect diary
component App:
  state token = "TOKEN"
  derive signedIn = token != ""
  action toggle():
    token = token == "" ? "a" : ""
  view:
    column navigationKey=`${top(nav).id}`:
      button "Toggle" press=toggle testId="toggle"
"#;
    for (token, first, then) in [("", "/login", "/"), ("a", "/", "/login")] {
        for url in ["/", "/login"] {
            let mut engine = opened(&APP.replace("TOKEN", token), url);
            for wanted in [first, then, first] {
                assert_eq!(engine.url(), wanted, "{token:?} at {url}");
                press(&mut engine, "toggle");
            }
        }
    }
}

#[test]
fn restoring_equal_values_waits_for_the_background_tab() {
    let source = SESSION.replace(
        "component App:",
        "component App:\n  state collapsed = false restore",
    );
    let saved = opened(&source, "/").export_nav_snapshot().unwrap();
    let mut engine = opened(&source, "/");
    let turn = engine.next_turn_index();
    engine.restore_nav_snapshot(&saved).unwrap();
    assert_eq!(
        engine.slot_by_name("@route_hold"),
        Some(&exact_plan::Value::Bool(true))
    );
    assert_eq!(engine.next_turn_index(), turn + 1);
    assert!(find(&mut engine, "page").is_some());

    let refuse = |engine: &mut CoreEngine| {
        let call = engine.take_work().remove(0).capability;
        let answer = Reply::Response {
            status: 200,
            headers: vec![],
            body: br#"{"signedIn":false}"#.to_vec(),
        };
        assert_eq!(engine.deliver(&call, answer), Verdict::Accepted);
    };
    refuse(&mut engine);
    assert_eq!(engine.url(), "/login");
    let mut denied = opened(&source, "/");
    refuse(&mut denied);
    assert!(denied
        .restore_nav_snapshot(&saved)
        .unwrap_err()
        .contains("route_guards"));
    assert_eq!(denied.url(), "/");
}
