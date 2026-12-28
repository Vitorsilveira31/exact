use exact_core_eval::routes::Routes;
use exact_plan::Value;
#[test]
fn a_forged_route_keeps_neither_a_duplicate_identity_nor_an_unmatched_url() {
    let p=contract::compile("routes nav\n  tab home \"/\"\n    post \"/p/:id\"\n\ncomponent App\n  view\n    text \"home\"\n").unwrap();
    let routes = Routes::new(&p).unwrap();
    let value = routes.launch("/p/1").unwrap();
    let mut r = routes.router(&value).unwrap();
    assert_eq!(routes.value(&r), value);
    let old = r.tabs[0].stack[1].id;
    r.tabs[0].stack[1].id = r.tabs[0].stack[0].id;
    assert!(routes.router(&routes.value(&r)).is_none());
    r.tabs[0].stack[1].id = old;
    r.tabs[0].stack[1].url = "/undeclared".into();
    assert!(routes.router(&routes.value(&r)).is_none());
    assert!(routes.router(&Value::Unit).is_none());
}

/// A refused launch boots `/` and a refused verb keeps the router; both are
/// journaled with the runner's words, once per commit.
#[test]
fn refused_launch_and_push_are_journaled_as_the_runner_journals_them() {
    let p = contract::compile(
        "routes nav\n  tab home \"/\"\n\ncomponent App\n  state target = \"/nowhere\"\n  state empty = \"\"\n  state answer = push(nav, target)\n  action again\n    answer = push(nav, target)\n  action bad\n    answer = push(nav, target)\n    target = encodeRouteSegment(empty)\n  view\n    text \"home\"\n",
    )
    .unwrap();
    let core = exact_core_link::boot_at(
        &p,
        1,
        Default::default(),
        "/missing",
        0.,
        exact_core_plan::StyleColumn::Web,
    )
    .unwrap();
    assert_eq!(core.journal().len(), 2, "{:?}", core.journal());
    assert!(core.journal().iter().all(|l| l.starts_with("router ")));
    let mut core = core;
    core.action(exact_plan::ActionsId(0), &[]).unwrap();
    assert_eq!(
        core.journal().len(),
        3,
        "a later commit journals its refusal again"
    );
    let refused = core.action(exact_plan::ActionsId(1), &[]).unwrap_err();
    assert!(
        format!("{refused:?}").contains("PathParameter"),
        "{refused:?}"
    );
    assert_eq!(core.journal().len(), 3, "a refused turn journals nothing");
    let home = exact_core_link::boot_at(
        &p,
        2,
        Default::default(),
        "/",
        0.,
        exact_core_plan::StyleColumn::Web,
    )
    .unwrap();
    assert_eq!(core.slot(p.router.unwrap()), home.slot(p.router.unwrap()));
    assert_eq!(home.journal().len(), 1);
}

#[test]
fn build_routes_select_deep_links_and_keep_the_session_router() {
    let p = contract::compile("routes nav\n  tab home \"/\" render=build\n    post \"/p/1\" render=build\n\ncomponent App\n  action home\n    nav = go(nav, \"/\")\n  view\n    text top(nav).url\n").unwrap();
    assert!(exact_core_link::admit(&p).unwrap().missing.is_empty());
    let mut session = exact_core_link::boot_at(
        &p,
        1,
        Default::default(),
        "/p/1",
        0.,
        exact_core_plan::StyleColumn::Web,
    )
    .unwrap();
    assert_eq!(session.reader().node_at(0).unwrap().text, "/p/1");
    session.action(exact_plan::ActionsId(0), &[]).unwrap();
    assert_eq!(session.reader().node_at(0).unwrap().text, "/");
}

thread_local! {
    /// The top URL of each router value the product's check was asked about.
    static ASKED: std::cell::RefCell<Vec<String>> = const { std::cell::RefCell::new(Vec::new()) };
}

fn top_url(routes: &Routes, value: &Value) -> Option<String> {
    let router = routes.router(value)?;
    let tab = router.tabs.iter().find(|t| t.name == router.tab)?;
    Some(tab.stack.last()?.url.clone())
}

/// A product's router check that records each value it is asked about and refuses a
/// router whose top visit is `/p/2`.
const PRODUCT: exact_core_plan::RouteLinks = exact_core_plan::RouteLinks {
    router: |_, routes, value| {
        let url = top_url(routes, value);
        ASKED.with(|asked| asked.borrow_mut().push(url.clone().unwrap_or_default()));
        url.is_some_and(|url| url != "/p/2")
    },
    ..exact_core_plan::ROUTES
};

type Session = exact_core_plan::Session;

fn booted(
    p: &exact_plan::Plan,
    at: &str,
    routes: exact_core_plan::RouteLinks,
) -> Result<Session, String> {
    let links = exact_core_plan::Links {
        routes: Some(routes),
        ..exact_core_link::DYNAMIC.in_column(exact_core_plan::StyleColumn::Web)
    };
    exact_core_plan::boot_selected(p, 1, Default::default(), at, 0., links)
}

fn top(session: &Session) -> String {
    let (routes, value) = session.route().unwrap();
    top_url(routes, value).unwrap()
}

fn action(p: &exact_plan::Plan, name: &str) -> exact_plan::ActionsId {
    let at = p.actions.iter().position(|r| p.str(r.name) == name);
    exact_plan::ActionsId(at.unwrap() as u32)
}

/// One way a router value enters a session: bring a router whose top visit is the URL
/// into a session of the product, and answer whether it was admitted and the top URL the
/// session then holds (none when no session stands).
type Entry = fn(&exact_plan::Plan, &str) -> (bool, Option<String>);

/// A session of the product open at `/`, with nothing yet asked of its check.
fn home(p: &exact_plan::Plan) -> Session {
    let session = booted(p, "/", PRODUCT).unwrap();
    ASKED.with(|asked| asked.borrow_mut().clear());
    session
}

/// Every place a router value enters a session. The core keeps no session to restore: a
/// restored session is a boot at the location a session held, so it is the first entry
/// again, reached from a location another product's session committed.
const ENTRIES: [(&str, Entry); 5] = [
    ("first open", |p, url| match booted(p, url, PRODUCT) {
        Ok(session) => (true, Some(top(&session))),
        Err(_) => (false, None),
    }),
    ("navigation", |p, url| {
        let mut session = home(p);
        let next = Routes::new(p).unwrap().launch(url).unwrap();
        let admitted = session.set_route(next, None).is_ok();
        (admitted, Some(top(&session)))
    }),
    ("a written router", |p, url| {
        let mut session = home(p);
        let admitted = session.action(action(p, "take"), &[Value::str(url)]);
        (admitted.is_ok(), Some(top(&session)))
    }),
    ("a reply", |p, url| {
        let mut session = home(p);
        session
            .action(action(p, "ask"), &[Value::str(url)])
            .unwrap();
        let [call] = session.take_calls().try_into().ok().expect("one send");
        assert!(ASKED.with(|asked| asked.borrow().is_empty()));
        let admitted = session.settle_work(call.capability, Some(Value::Number(1.)));
        (admitted.is_ok(), Some(top(&session)))
    }),
    ("a restored session", |p, url| {
        let mut kept = booted(p, "/", exact_core_plan::ROUTES).unwrap();
        kept.action(action(p, "take"), &[Value::str(url)]).unwrap();
        ASKED.with(|asked| asked.borrow_mut().clear());
        match booted(p, &top(&kept), PRODUCT) {
            Ok(session) => (true, Some(top(&session))),
            Err(_) => (false, None),
        }
    }),
];

/// A router value enters a session at its first open, by a navigation, by an action's
/// write, by the continuation of a reply and by a restored session's boot, and each of
/// them asks the product's router check about that value before it is installed: the
/// refused one is nowhere committed, and the admitted one is everywhere.
#[test]
fn every_entry_of_a_router_value_passes_the_products_check() {
    let p = contract::compile(
        "routes nav\n  tab home \"/\"\n    post \"/p/:id\"\n\ncomponent App\n  state wanted = \"/\"\n  mutation next as shape number then follow\n  action take(v: string)\n    nav = push(nav, v)\n  action ask(v: string)\n    wanted = v\n    send next = read()\n  action follow\n    nav = push(nav, wanted)\n  view\n    text top(nav).url\n",
    )
    .unwrap();
    for (name, entry) in ENTRIES {
        for (url, admitted) in [("/p/3", true), ("/p/2", false)] {
            ASKED.with(|asked| asked.borrow_mut().clear());
            let (found, then) = entry(&p, url);
            let asked = ASKED.with(|asked| asked.borrow().clone());
            assert!(
                asked.iter().any(|a| a == url),
                "{name} {url}: asked {asked:?}"
            );
            assert_eq!(found, admitted, "{name} {url}");
            let boots = matches!(name, "first open" | "a restored session");
            let kept = (!boots).then(|| "/".to_string());
            let expected = if admitted { Some(url.into()) } else { kept };
            assert_eq!(then, expected, "{name} {url}");
        }
    }
    println!("ROUTER entries checked: {}", ENTRIES.len());
}

#[test]
fn route_font_size_checks_closed_alternatives_for_named_text_styles() {
    use exact_core_link::DYNAMIC;
    use exact_core_plan::{
        guard_calls, names_text_style, Links, StyleColumn, StyleUnit, GUARD_CALLS,
    };

    const CLOSED: Links = Links {
        styles: Some(&StyleUnit {
            bind: Some(exact_core_plan::bind_guarded_style),
            ..*DYNAMIC.styles.unwrap()
        }),
        ..DYNAMIC
    };
    let source = include_str!("fixtures/route-font.contract");
    let cap = r#""min(-exact-body, 19px)""#;
    let inspect = |source: &str| {
        let plan = contract::compile(source).unwrap();
        let missing = CLOSED
            .in_column(StyleColumn::Web)
            .admit_linked::<true, { CLOSED.selection() }>(&plan)
            .unwrap()
            .missing;
        let named = plan
            .bindings
            .iter()
            .any(|b| names_text_style(&plan, &b, DYNAMIC));
        (missing, guard_calls(&plan), named)
    };
    assert_eq!(inspect(source), (Default::default(), GUARD_CALLS, true));
    assert_eq!(
        inspect(&source.replace(cap, r#""18px""#)),
        (Default::default(), GUARD_CALLS, false)
    );
    for seed in [
        source.replace(cap, "top(nav).name"),
        source.replace(
            r#"top(nav).name == "home""#,
            r#"top(nav).name.endsWith("e")"#,
        ),
    ] {
        let (missing, calls, named) = inspect(&seed);
        assert_eq!(
            missing.get("style-binding.computed"),
            Some(&1),
            "{missing:?}"
        );
        assert_eq!(calls, 0, "{seed}");
        assert!(!named, "{seed}");
    }
}

const PICKER: &str = include_str!("../../../apple/tool/tests/navigation/visit_picker.contract");

#[test]
fn picker_returns_to_the_presenting_visit() {
    use exact_plan::{EventKind, Plan};
    let plan = contract::compile(PICKER).unwrap();
    let plain = contract::compile(
        &PICKER
            .replace(", result=choose", "")
            .replace(", result=\"Travel\"", ""),
    )
    .unwrap();
    for (p, expected) in [(&plan, true), (&plain, false)] {
        assert_eq!(
            exact_core_link::emit(p)
                .unwrap()
                .contains(exact_plan::code_links::ROUTE_RESULTS),
            expected
        );
        assert_eq!(exact_core_link::archive_code(p).route_results, expected);
    }
    let plan = Plan::decode(&plan.encode()).unwrap();
    let mut session = booted(&plan, "/", exact_core_plan::ROUTES).unwrap();
    let title = session.target("title-0").unwrap();
    session
        .dispatch(title, EventKind::Input, Some(Value::str("Unsaved")))
        .unwrap();
    press(&mut session, "show-0");
    assert_eq!(top(&session), "/pick");
    // Both open pickers have the same URL, as do the two editors.
    press(&mut session, "edit-1");
    press(&mut session, "show-2");
    press(&mut session, "select-3");
    assert_eq!(draft(&session, "draft-2"), "Draft / Travel");
    assert_eq!(draft(&session, "draft-0"), "Unsaved / Inbox");
    press(&mut session, "leave-2");
    press(&mut session, "select-1");
    assert_eq!(top(&session), "/");
    assert_eq!(draft(&session, "draft-0"), "Unsaved / Travel");

    let mut direct = booted(&plan, "/pick", exact_core_plan::ROUTES).unwrap();
    press(&mut direct, "select-1");
    assert_eq!(top(&direct), "/");
    assert_eq!(draft(&direct, "draft-0"), "Draft / Inbox");
}

#[test]
fn picker_requires_a_typed_visit_receiver() {
    let mut invalid = contract::compile(PICKER).unwrap();
    let check = |target| {
        contract::check_plan_target(&invalid, target, None, std::path::Path::new("app.contract"))
    };
    assert!(check("web").is_ok());
    let errors = check("terminal").unwrap_err();
    assert!(errors
        .iter()
        .any(|e| e.message.contains("result=") && e.message.contains("dialog")));
    invalid.route_results[0].receiver = None;
    assert!(exact_plan::Plan::decode(&invalid.encode()).is_err());
    let wrong = PICKER.replace("result=\"Travel\"", "result=42");
    let e = contract::compile(&wrong).unwrap_err();
    assert!(
        e.message.contains("result") && e.message.contains("string"),
        "{e}"
    );
}

fn press(session: &mut Session, id: &str) {
    let node = session.target(id).unwrap();
    session
        .dispatch(node, exact_plan::EventKind::Press, None)
        .unwrap();
}

fn draft(session: &Session, id: &str) -> String {
    let node = session.target(id).unwrap();
    session
        .reader()
        .get(node)
        .unwrap()
        .text
        .try_string()
        .unwrap()
}

#[test]
fn a_receiver_keeps_its_final_write_when_the_value_is_unchanged() {
    let twice = PICKER.replace(
        "    deck = value\n",
        "    deck = \"Other\"\n    deck = value\n",
    );
    let plan = contract::compile(&twice).unwrap();
    let mut session = booted(&plan, "/", exact_core_plan::ROUTES).unwrap();
    for (show, select) in [("show-0", "select-1"), ("show-0", "select-2")] {
        press(&mut session, show);
        press(&mut session, select);
        assert_eq!(draft(&session, "draft-0"), "Draft / Travel");
    }
}

#[test]
fn a_canceled_or_remounted_editor_receives_nothing() {
    let source = PICKER
        .replace("      outlet", "      if shown:\n        outlet")
        .replace(
            "component App:\n",
            "component App:\n  state shown = true\n  action toggle:\n    shown = !shown\n",
        );
    let plan = contract::compile(&source).unwrap();
    let mut session = booted(&plan, "/", exact_core_plan::ROUTES).unwrap();
    press(&mut session, "show-0");
    press(&mut session, "cancel-1");
    assert_eq!(draft(&session, "draft-0"), "Draft / Inbox");
    press(&mut session, "show-0");
    for _ in 0..2 {
        session.action(action(&plan, "toggle"), &[]).unwrap();
    }
    press(&mut session, "select-2");
    assert_eq!(top(&session), "/");
    assert_eq!(draft(&session, "draft-0"), "Draft / Inbox");
}

#[test]
fn a_mutation_can_open_the_picker_when_it_ends() {
    let source = PICKER
        .replace(
            "  action leave:\n",
            "  mutation saved as shape bool then show\n  action save:\n    send saved = save(title)\n  action leave:\n",
        )
        .replace(
            "      button \"Leave\"",
            "      button \"Save\" press=save testId=`save-${visitId}`\n      button \"Leave\"",
        );
    let plan = contract::compile(&source).unwrap();
    let mut session = booted(&plan, "/", exact_core_plan::ROUTES).unwrap();
    press(&mut session, "save-0");
    let calls = session.take_calls();
    session
        .settle_work(calls[0].capability, Some(Value::Bool(true)))
        .unwrap();
    assert_eq!(top(&session), "/pick");
    press(&mut session, "select-1");
    assert_eq!(draft(&session, "draft-0"), "Draft / Travel");
}

#[test]
fn a_relative_child_returns_to_each_route_of_its_editor() {
    let source = include_str!("../../../contract/tests/fixtures/editor-steps.contract")
        .replace(
            "  action pick:\n    nav = push(nav, path(\"./picker\"))",
            "  state deck = \"Inbox\"\n  action choose(value: string):\n    deck = value\n  action pick:\n    nav = push(nav, path(\"./picker\"), result=choose)",
        )
        .replace(
            "      link \"Sentence\" href=path(\"./sentence\")",
            "      text deck testId=\"deck\"",
        );
    let (editor, picker) = source.split_once("component Picker:").unwrap();
    let picker = picker
        .replace("nav = back(nav)", "nav = back(nav, result=\"Travel\")")
        .replace("press=leave", "press=leave testId=\"done\"");
    let source = format!("{editor}component Picker:{picker}");
    let plan = contract::compile(&source).unwrap();
    for at in ["/cards/7/edit", "/archive/7/edit"] {
        let mut session = booted(&plan, at, exact_core_plan::ROUTES).unwrap();
        press(&mut session, "pick");
        assert_eq!(top(&session), format!("{at}/picker"));
        press(&mut session, "done");
        assert_eq!(draft(&session, "deck"), "Travel");
    }
    let wrong = source.replace("result=\"Travel\"", "result=42");
    assert_eq!(contract::compile(&wrong).unwrap_err().id, "route-result");
}
