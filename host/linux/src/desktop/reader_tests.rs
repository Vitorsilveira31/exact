use super::*;

#[test]
fn seeded_reader_rejects_invalid_viewport_metrics() {
    assert_eq!(height(312. / 790., 790), Some(312));
    assert_eq!(height(27.5 / 400., 800), Some(55));
    for ratio in [f64::NAN, f64::INFINITY, -1., 0., f64::MAX] {
        assert_eq!(height(ratio, 530), None);
    }
}

#[test]
fn seeded_reader_sources_accept_only_inline_html() {
    for (url, text) in [
        ("data:text/html,Short%20message", "Short message"),
        ("data:text/html;charset=utf-8,Reply%20%E2%9C%93", "Reply ✓"),
        ("data:text/html;base64,UmVzZXQ=", "Reset"),
    ] {
        assert_eq!(inline(url).as_deref(), Some(text));
    }
    for url in [
        "/note.html",
        "https://example.invalid/",
        "data:text/plain,Hi",
        "data:text/html,%ff",
        "data:text/html,%00",
        "data:text/html,%",
        "data:text/html;base64,SGk=!",
    ] {
        assert!(inline(url).is_none(), "{url}");
    }
}

#[test]
fn seeded_reader_reports_load_once_after_the_first_accepted_measurement() {
    use super::super::backend::Backend as _;
    let plan = contract::compile(
        r#"component App:
  state loads = 0
  state page = "data:text/html,One"
  action loaded:
    loads = loads + 1
  action replace:
    page = "data:text/html,Two"
  view:
    column:
      button "Replace" press=replace testId="replace"
      iframe src=page sandbox="" load=loaded width=240 testId="page"
      text `Loads ${loads}` testId="count"
"#,
    )
    .unwrap();
    let mut host: crate::Host = crate::Host::boot(plan, "/", (), (), (300, 400)).unwrap();
    host.frame().unwrap();
    let page = host.find("page").unwrap();
    let count = host.find("count").unwrap();
    let (target, resource, source) = host.engine().webview_grant(page).unwrap();
    let grant = Grant {
        visit: 1,
        session: host.snapshot().header.session,
        target,
        resource,
        source,
    };
    let mount = Arc::new(AtomicBool::new(false));
    let measure = |receipt: &Arc<AtomicBool>, width| Measurement {
        delivered: Arc::downgrade(receipt),
        grant: grant.clone(),
        size: Some((width, 120.)),
    };
    let check = |host: &crate::Host, expected: &str| {
        let (_, value) = host.snapshot().row::<exact_scene::Text>(count).unwrap();
        assert_eq!(value, expected);
    };
    let detached = measure(&Arc::default(), 240.);
    host.size_document(detached).unwrap();
    host.size_document(measure(&mount, 180.)).unwrap();
    check(&host, "Loads 0");
    let staged = host.stage();
    host.hold_presentation();
    host.size_document(measure(&mount, 240.)).unwrap();
    assert!(grant.current(&host.surface(), 1));
    assert!(!grant.current(&host.surface(), 2));
    host.present(staged).unwrap();
    check(&host, "Loads 1");
    let taller = Measurement {
        size: Some((240., 140.)),
        ..measure(&mount, 240.)
    };
    host.size_document(taller).unwrap();
    host.frame().unwrap();
    check(&host, "Loads 1");
    let pending = Arc::default();
    host.press(host.find("replace").unwrap()).unwrap();
    assert!(!grant.current(&host.surface(), 1));
    host.size_document(measure(&pending, 240.)).unwrap();
    check(&host, "Loads 1");
}

#[test]
fn seeded_reader_commands_reach_a_web_page_and_its_events_reach_the_app() {
    use super::super::backend::Backend as _;
    let plan = contract::compile(
        r#"component App:
  state at = "nowhere"
  action moved(e: FrameNavigation):
    at = `${e.url} ${e.canGoBack} ${e.canGoForward}`
  action failed(e: FrameNavigation):
    at = `${e.error}: ${e.message}`
  action go:
    navigate("page", "HTTPS://example.invalid")
    traverseHistory("page", -2)
    stopLoading("page")
    navigate("page", "file:///etc/passwd")
  view:
    column:
      button "Go" press=go testId="go"
      iframe id="page" "https://example.invalid/" sandbox="" height=200 testId="page" currententrychange=moved navigateerror=failed
      text at testId="at"
"#,
    )
    .unwrap();
    let links = api::window_links(&plan);
    let mut host: crate::Host =
        crate::Host::boot_product(plan, "/", (), (), (300, 400), links).unwrap();
    host.frame().unwrap();
    let page = host.find("page").unwrap();
    host.press(host.find("go").unwrap()).unwrap();
    let to = "https://example.invalid/".to_owned();
    let asks = [
        Ask::Navigate(to.clone()),
        Ask::Traverse(-2),
        Ask::Stop,
        Ask::Refused,
    ];
    assert_eq!(host.take_asks(), asks.map(|ask| (page, ask)));

    let (target, resource, source) = host.engine().webview_grant(page).unwrap();
    let grant = Grant {
        visit: 1,
        session: host.snapshot().header.session,
        target,
        resource,
        source,
    };
    let mount = Arc::new(AtomicBool::new(false));
    let mut tell = |event, error, message: &str| {
        let told = Told {
            event,
            url: to.clone(),
            title: String::new(),
            back: true,
            forward: false,
            loading: false,
            destination: String::new(),
            error,
            message: message.into(),
        };
        let message = Message {
            grant: grant.clone(),
            active: Arc::downgrade(&mount),
            said: Said::Moved(Arc::new(Mutex::new(Some(told)))),
            _slot: Arc::default(),
        };
        host.input(Action::Message(Box::new(message))).unwrap();
        host.frame().unwrap();
        let at = host.find("at").unwrap();
        let (_, text) = host.snapshot().row::<exact_scene::Text>(at).unwrap();
        text.to_owned()
    };
    use exact_plan::EventKind::{Currententrychange, Navigateerror};
    let moved = tell(Currententrychange, "", "");
    assert_eq!(moved, "https://example.invalid/ true false");
    let failed = tell(Navigateerror, "NetworkError", "HTTP 404");
    assert_eq!(failed, "NetworkError: HTTP 404");
}

#[path = "reader/display_tests.rs"]
mod display;
