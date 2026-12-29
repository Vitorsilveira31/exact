//! End-to-end hostless multi-window, adaptive split projection, typed `WindowIntent`,
//! cross-window `auth-fence`, fenced `NavSnapshot`, and atomic `Event::DismissModal`
//! verification for `LLP 1212.000` (D1–D4, W1 seeded-failure checks).

use exact_core_engine::{CoreEngine, ExactApp, HostInputs, NavSnapshot};
use exact_core_plan::StyleColumn as Column;
use exact_engine_api::{
    Acknowledgement, Answered, Engine, Event, Metrics, Question, Reply, StyledPlatform, Verdict,
    Viewport, WindowIntent,
};
use exact_plan::Plan;
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::Arc;

#[cfg(exact_confirm_leave)]
mod departure;
mod guards;
mod visit_visible;

struct FixedPlatform;
impl StyledPlatform for FixedPlatform {
    fn measure(&self, r: &exact_scene::text::Measurement<'_>) -> Metrics {
        let size = r.runs.first().map_or(16.0, |run| run.style.font_size);
        let chars: usize = r.runs.iter().map(|run| run.text.chars().count()).sum();
        Metrics::new(chars as f32 * size * 0.5, size * 1.2, size * 0.8)
    }
}

fn host(width: f32) -> HostInputs {
    HostInputs {
        viewport: Viewport {
            width,
            height: 800.0,
            font: 16.0,
        },
        platform: Box::new(FixedPlatform),
        column: Column::Web,
    }
}

fn find_node(engine: &mut CoreEngine, test_id: &str) -> u32 {
    match engine
        .sync(Question::Find {
            test_id: test_id.into(),
        })
        .expect("find sync succeeds")
    {
        Answered::Node(Some(id)) => id,
        other => panic!("expected node `{test_id}`, got {other:?}"),
    }
}

fn apply_entries(live: &mut exact_scene::Snapshot, rev: &exact_scene::Revision) {
    live.apply(rev).expect("snapshot applies revision");
}

fn sorted_entries(live: &exact_scene::Snapshot) -> Vec<exact_scene::Entry> {
    live.entries().into_iter().map(|(e, _)| *e).collect()
}

fn take_and_ack(engine: &mut CoreEngine) -> exact_scene::Revision {
    let rev = engine
        .take_revision()
        .expect("take_revision ok")
        .expect("expected revision");
    let ack = Acknowledgement::new(
        rev.header.session,
        rev.header.revision,
        rev.header.generation,
    );
    assert_eq!(engine.acknowledge(ack), Verdict::Accepted);
    rev
}

#[test]
fn window_focus_samples_only_its_own_subscribed_page() {
    const SOURCE: &str = r#"
type Page = { hasFocus: bool, onLine: bool }
component App:
  resource page = exactPage() as shape Page
  view:
    text(page.hasFocus ? "Key" : "Inactive", testId="state")
"#;
    fn app(source: &str) -> Arc<ExactApp> {
        ExactApp::new(Plan::decode(&contract::compile(source).unwrap().encode()).unwrap())
    }
    fn text(window: &mut CoreEngine) -> String {
        let node = find_node(window, "state");
        let Answered::Texts(values) = window.sync(Question::Text { node }).unwrap() else {
            panic!("missing window state");
        };
        values.join("")
    }
    let shared = app(SOURCE);
    let mut first = CoreEngine::new(shared.plan(), 1, host(600.0)).unwrap();
    let mut second = CoreEngine::new(shared.plan(), 2, host(600.0)).unwrap();
    first.attach_app(shared.clone(), true, || {});
    second.attach_app(shared.clone(), false, || {});
    assert_eq!(second.set_window_focus(false), Verdict::Accepted);
    for window in [&mut first, &mut second] {
        window.open("/").unwrap();
        take_and_ack(window);
    }
    assert_eq!(text(&mut first), "Key");
    assert_eq!(text(&mut second), "Inactive");
    for focused in [false, true, false] {
        assert_eq!(first.set_window_focus(focused), Verdict::Accepted);
        let revision = take_and_ack(&mut first);
        assert_eq!(revision.header.whole, 0);
        assert_eq!(text(&mut first), if focused { "Key" } else { "Inactive" });
        assert_eq!(first.set_window_focus(focused), Verdict::Accepted);
        assert!(first.take_revision().unwrap().is_none());
        assert!(second.take_revision().unwrap().is_none());
    }
    assert_eq!(second.set_window_focus(true), Verdict::Accepted);
    take_and_ack(&mut second);
    assert_eq!(text(&mut first), "Inactive");
    assert_eq!(text(&mut second), "Key");

    // A focus-only reader loses focus before stop and stays idle until start.
    assert!(!first.set_window_visibility(false, true).unwrap());
    assert_eq!(first.set_window_focus(true), Verdict::Accepted);
    assert!(first.take_revision().unwrap().is_none());
    assert!(first.set_window_visibility(true, false).unwrap());
    take_and_ack(&mut first);
    assert_eq!(text(&mut first), "Key");

    let report = |window: &mut CoreEngine, focused, hidden, kept, count| {
        let verdict = window.set_window_page(focused, hidden, kept, count);
        assert_eq!(verdict, Verdict::Accepted);
    };
    // A page without the field never subscribes, even with a live exactPage row.
    let unread = app(&SOURCE
        .replace("hasFocus: bool, ", "")
        .replace("page.hasFocus", "page.onLine"));
    let mut idle = CoreEngine::new(unread.plan(), 3, host(600.0)).unwrap();
    idle.open("/").unwrap();
    take_and_ack(&mut idle);
    assert_eq!(idle.set_window_focus(false), Verdict::Accepted);
    report(&mut idle, false, true, true, 2);
    assert!(idle.take_revision().unwrap().is_none());
    assert_eq!(text(&mut idle), "Key");

    // A kept page cannot be key. A new count can be the first update after
    // a full queue. Replaying that sample must not count a second restore.
    let observed = app(r#"
type Page = { visibilityState: string, persisted: bool, restores: number, hasFocus: bool }
component App:
  resource page = exactPage() as shape Page
  view:
    text(`${page.visibilityState} ${page.persisted ? "kept" : "live"} ${page.restores} ${page.hasFocus ? "key" : "idle"}`, testId="state")
"#);
    let mut window = CoreEngine::new(observed.plan(), 4, host(600.0)).unwrap();
    report(&mut window, true, false, true, 0);
    window.open("/").unwrap();
    take_and_ack(&mut window);
    assert_eq!(text(&mut window), "hidden kept 0 idle");
    for (hidden, kept, count, expected) in [
        (false, false, 1, "visible live 1 key"),
        (true, false, 4, "hidden live 4 idle"),
        (false, false, 4, "visible live 4 key"),
        (true, true, u16::MAX, "hidden kept 65535 idle"),
        (false, false, 0, "visible live 0 key"),
        (false, false, 3, "visible live 3 key"),
    ] {
        report(&mut window, true, hidden, kept, count);
        take_and_ack(&mut window);
        assert_eq!(text(&mut window), expected);
        report(&mut window, true, hidden, kept, count);
        assert!(window.take_revision().unwrap().is_none());
    }

    // Backgrounding preserves the restore count. A late focus sample must leave it hidden.
    for (focused, hidden, expected) in [
        (false, false, "visible live 3 idle"),
        (true, true, "hidden live 3 idle"),
        (true, false, "visible live 3 key"),
    ] {
        assert!(window.set_window_visibility(focused, hidden).unwrap());
        take_and_ack(&mut window);
        assert_eq!(text(&mut window), expected);
        if hidden {
            assert_eq!(window.set_window_focus(true), Verdict::Accepted);
            assert!(window.take_revision().unwrap().is_none());
        }
        assert!(!window.set_window_visibility(focused, hidden).unwrap());
        assert!(window.take_revision().unwrap().is_none());
    }
}

const SPLIT_AND_WINDOW_APP: &str = r#"
routes nav
  folders "/" split FoldersList width=240 minWidth=600 empty=NoFolder
    folder "/folders/:fid: uint" split NotesList width=300 minWidth=960 empty=NoNote
      note "/folders/:fid: uint/notes/:id: uint" ?edit: bool = false NoteDetail window=reuse
    compose "/compose" modal Compose
  notfound NotFound

component App
  action openModal
    nav = push(nav, path("compose"))
  action pushInsideModal
    nav = push(nav, path("note", 1, 9))
  action popOutNote
    openWindow(path("note", 1, 2))
  action popOutFresh
    openWindow(path("note", 1, 2), reuse=false)
  action resetLocal
    nav = reset(nav, "/")
  provide
    openModal = openModal
    pushInsideModal = pushInsideModal
    popOutNote = popOutNote
    popOutFresh = popOutFresh
    resetLocal = resetLocal
  view
    main navigationKey=`${top(nav).id}` width="100%" height="100%"
      outlet

component FoldersList
  inject
    openModal: action
    popOutNote: action
    popOutFresh: action
    resetLocal: action
  view
    column
      text "Folders"
      button press=openModal testId="open-modal"
        text "Compose"
      button press=popOutNote testId="pop-out"
        text "Pop Out"
      button press=popOutFresh testId="pop-out-fresh"
        text "Pop Out Fresh"
      button press=resetLocal testId="reset-local"
        text "Reset Local"

component NotesList
  props
    fid: number
  view
    text `Folder ${fid}`

component NoteDetail
  props
    fid: number
    id: number
  inject
    popOutNote: action
  view
    column
      text `Note ${fid}/${id}`
      button press=popOutNote testId="detail-pop-out"
        text "Open in Window"

component Compose
  inject
    pushInsideModal: action
  view
    column
      text "Compose"
      button press=pushInsideModal testId="push-in-modal"
        text "Push Inside"

component NoFolder
  view
    text "Select a folder"

component NoNote
  view
    text "Select a note"

component NotFound
  props
    url: string
  view
    text url
"#;

#[test]
fn adaptive_split_reprojects_columns_across_min_widths_and_foldable_without_visit_id_churn() {
    let plan = contract::compile(SPLIT_AND_WINDOW_APP).expect("compiles");
    let decoded = Plan::decode(&plan.encode()).expect("decodes");
    let app = ExactApp::new(decoded);

    let mut engine = CoreEngine::new(app.plan(), 1, host(390.0)).expect("engine");
    engine.attach_app(app.clone(), true, || {});
    engine
        .open("/folders/1/notes/2?edit=true#sec")
        .expect("open deep 3-pane path");

    // Canonical targetContentIdentifier strips non-identity `?edit=true` and `#sec`.
    assert_eq!(
        engine.target_content_identifier().as_deref(),
        Some("exact:entity:note:/folders/1/notes/2")
    );
    assert_eq!(
        app.find_window_by_target("exact:entity:note:/folders/1/notes/2"),
        Some(1)
    );

    let mut live = exact_scene::Snapshot::default();
    let rev_compact = take_and_ack(&mut engine);
    apply_entries(&mut live, &rev_compact);
    let compact = sorted_entries(&live);
    assert_eq!(compact.len(), 3);
    let visit_ids: Vec<u64> = compact.iter().map(|e| e.visit).collect();
    let outlets: Vec<u32> = compact.iter().map(|e| e.outlet).collect();
    // `Entry.outlet` stays the real scene container NodeId (nonzero), distinct from `Entry.column`.
    assert!(outlets.iter().all(|&o| o != 0));
    assert_eq!(
        compact.iter().map(|e| e.column).collect::<Vec<_>>(),
        vec![0, 0, 0]
    );

    // Resize to 720px (>= 600, < 960): 2 columns (0, 1, 1), identical VisitIds!
    assert_eq!(engine.resize(host(720.0).viewport), Verdict::Accepted);
    let rev_two = take_and_ack(&mut engine);
    apply_entries(&mut live, &rev_two);
    let two = sorted_entries(&live);
    assert_eq!(two.iter().map(|e| e.visit).collect::<Vec<_>>(), visit_ids);
    assert_eq!(
        two.iter().map(|e| e.column).collect::<Vec<_>>(),
        vec![0, 1, 1]
    );

    // Resize to 1024px (>= 960): 3 columns (0, 1, 2), identical VisitIds!
    assert_eq!(engine.resize(host(1024.0).viewport), Verdict::Accepted);
    let rev_three = take_and_ack(&mut engine);
    apply_entries(&mut live, &rev_three);
    let three = sorted_entries(&live);
    assert_eq!(three.iter().map(|e| e.visit).collect::<Vec<_>>(), visit_ids);
    assert_eq!(
        three.iter().map(|e| e.column).collect::<Vec<_>>(),
        vec![0, 1, 2]
    );

    // Resize back to 560px (< 600) and toggle dual-screen foldable posture: opens splits again!
    assert_eq!(engine.resize(host(560.0).viewport), Verdict::Accepted);
    let rev_narrow = take_and_ack(&mut engine);
    apply_entries(&mut live, &rev_narrow);
    let narrow = sorted_entries(&live);
    assert_eq!(
        narrow.iter().map(|e| e.column).collect::<Vec<_>>(),
        vec![0, 0, 0]
    );
    engine.set_dual_screen(true);
    let rev_fold = take_and_ack(&mut engine);
    apply_entries(&mut live, &rev_fold);
    let fold = sorted_entries(&live);
    assert_eq!(
        fold.iter().map(|e| e.column).collect::<Vec<_>>(),
        vec![0, 1, 2]
    );
    assert_eq!(fold.iter().map(|e| e.visit).collect::<Vec<_>>(), visit_ids);
}

#[test]
fn fullscreen_keeps_the_split_columns() {
    check_presented_split("fullscreen", true);
}

#[test]
fn inspector_keeps_the_split_columns() {
    check_presented_split("inspector", true);
}

#[test]
fn modal_keeps_the_split_columns_without_an_empty_detail() {
    check_presented_split("modal", false);
}

fn check_presented_split(presentation: &str, empty: bool) {
    let source = SPLIT_AND_WINDOW_APP.replace("modal Compose", &format!("{presentation} Compose"));
    let source = if !empty {
        source.replace(" empty=NoFolder", "")
    } else {
        source
    };
    let plan = contract::compile(&source).expect("compiles");
    let mut engine = CoreEngine::new(plan, 1, host(1024.)).unwrap();
    engine.open("/").unwrap();
    let mut live = exact_scene::Snapshot::default();
    apply_entries(&mut live, &take_and_ack(&mut engine));
    let before = sorted_entries(&live);
    let columns = engine.column_rects();
    assert_eq!(before.len(), 1 + usize::from(empty));
    assert_eq!(columns.len(), 2);
    let node = find_node(&mut engine, "open-modal");
    assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    apply_entries(&mut live, &take_and_ack(&mut engine));
    assert_eq!(columns, engine.column_rects(), "{presentation}");
    let after = sorted_entries(&live);
    assert_eq!(after.len(), before.len() + 1, "{presentation}");
    for entry in before {
        assert!(after.contains(&entry));
    }
}

#[test]
fn open_window_drains_once_non_auth_reset_spares_siblings_and_dismiss_modal_is_atomic() {
    let plan = contract::compile(SPLIT_AND_WINDOW_APP).expect("compiles");
    let app = ExactApp::new(Plan::decode(&plan.encode()).expect("decodes"));

    let wakes_b = Arc::new(AtomicUsize::new(0));
    let wakes_b_cb = wakes_b.clone();

    let mut win_a = CoreEngine::new(app.plan(), 1, host(1024.0)).expect("win_a");
    win_a.attach_app(app.clone(), true, || {});
    win_a.open("/").expect("open A");
    let mut live_a = exact_scene::Snapshot::default();
    let rev_a0 = take_and_ack(&mut win_a);
    apply_entries(&mut live_a, &rev_a0);

    let mut win_b = CoreEngine::new(app.plan(), 2, host(1024.0)).expect("win_b");
    win_b.attach_app(app.clone(), false, move || {
        wakes_b_cb.fetch_add(1, Ordering::SeqCst);
    });
    win_b.open("/folders/1/notes/2").expect("open B");
    let _ = take_and_ack(&mut win_b);

    // Press `pop-out` -> commit-drained WindowIntent::Open with canonical entity target_id.
    let pop_btn = find_node(&mut win_a, "pop-out");
    assert_eq!(win_a.post(Event::Press { node: pop_btn }), Verdict::Queued);
    assert_eq!(win_a.run(), Verdict::Accepted);
    let intents = win_a.take_window_intents();
    assert_eq!(
        intents,
        vec![WindowIntent::Open {
            url: "/folders/1/notes/2".into(),
            target_id: Some("exact:entity:note:/folders/1/notes/2".into()),
            reuse: true,
            placement: Default::default(),
            issued_epoch: 0,
        }]
    );
    // W1: draining again or taking scene revision NEVER double-fires the intent.
    assert!(win_a.take_window_intents().is_empty());
    // Navigating/opening in Window A performs ZERO wakes on Window B (P1).
    assert_eq!(wakes_b.load(Ordering::SeqCst), 0);

    // `openWindow(..., reuse=false)` explicitly disables reuse.
    let fresh_btn = find_node(&mut win_a, "pop-out-fresh");
    assert_eq!(
        win_a.post(Event::Press { node: fresh_btn }),
        Verdict::Queued
    );
    assert_eq!(win_a.run(), Verdict::Accepted);
    assert_eq!(
        win_a.take_window_intents(),
        vec![WindowIntent::Open {
            url: "/folders/1/notes/2".into(),
            target_id: None,
            reuse: false,
            placement: Default::default(),
            issued_epoch: 0,
        }]
    );

    // W1: non-auth `reset` (plan has NO route_guards) MUST NOT wake or close sibling Window B.
    let reset_btn = find_node(&mut win_a, "reset-local");
    assert_eq!(
        win_a.post(Event::Press { node: reset_btn }),
        Verdict::Queued
    );
    assert_eq!(win_a.run(), Verdict::Accepted);
    let rev_reset = take_and_ack(&mut win_a);
    apply_entries(&mut live_a, &rev_reset);
    assert_eq!(app.auth_epoch(), 0);
    assert_eq!(wakes_b.load(Ordering::SeqCst), 0);
    assert!(!win_b.sync_auth_fence());
    assert!(win_b.take_window_intents().is_empty());

    // Atomic `Event::DismissModal` removes a 2-level modal stack in ONE turn.
    let before = sorted_entries(&live_a);
    let check_columns = |live: &exact_scene::Snapshot| {
        for entry in &before {
            assert!(sorted_entries(live).contains(entry));
            let expected = if entry.column == 0 { 240.0 } else { 784.0 };
            assert_eq!(live.item(entry.node).unwrap().node.width, expected);
        }
    };
    assert_eq!(before.len(), 2);
    assert!(before
        .iter()
        .any(|entry| entry.column == 1 && entry.visit & exact_route::PLACEHOLDER_VISIT_BIT != 0));
    check_columns(&live_a);
    let modal_btn = find_node(&mut win_a, "open-modal");
    assert_eq!(
        win_a.post(Event::Press { node: modal_btn }),
        Verdict::Queued
    );
    assert_eq!(win_a.run(), Verdict::Accepted);
    let rev_modal = take_and_ack(&mut win_a);
    apply_entries(&mut live_a, &rev_modal);
    check_columns(&live_a);
    let modal_root = sorted_entries(&live_a)
        .iter()
        .find(|e| e.modal_group != 0)
        .expect("modal root")
        .visit;
    let inner_btn = find_node(&mut win_a, "push-in-modal");
    assert_eq!(
        win_a.post(Event::Press { node: inner_btn }),
        Verdict::Queued
    );
    assert_eq!(win_a.run(), Verdict::Accepted);
    let rev_deep = take_and_ack(&mut win_a);
    apply_entries(&mut live_a, &rev_deep);
    assert_eq!(sorted_entries(&live_a).len(), 4);
    check_columns(&live_a);
    assert_eq!(
        win_a.post(Event::DismissModal {
            modal_root_visit: modal_root
        }),
        Verdict::Queued
    );
    assert_eq!(win_a.run(), Verdict::Accepted);
    let rev_after = take_and_ack(&mut win_a);
    apply_entries(&mut live_a, &rev_after);
    let after = sorted_entries(&live_a);
    let real_after: Vec<_> = after
        .iter()
        .filter(|e| e.visit & exact_route::PLACEHOLDER_VISIT_BIT == 0)
        .collect();
    assert_eq!(real_after.len(), 1);
    assert_eq!(real_after[0].modal_group, 0);
    assert_eq!(after.len(), 2);
    check_columns(&live_a);
}

#[test]
fn link_window_and_target_blank_emit_window_intent_on_native_navigate_1212_002() {
    let src = r#"
routes nav
  home "/" Home
    note "/notes/:id: uint" Note window=reuse
  notfound NotFound

component App
  view
    main navigationKey=`${top(nav).id}` width="100%" height="100%"
      outlet

component Home
  view
    column
      link href="/notes/42" window="reuse" testId="lnk-reuse"
        text "Reuse"
      link href="/notes/42" window="auto" testId="lnk-auto"
        text "Auto"
      link href="/notes/42" window="tab" testId="lnk-tab"
        text "Tab"
      link href="/notes/42" window="separate" testId="lnk-separate"
        text "Separate"
      link href="/notes/42" window="new" testId="lnk-new"
        text "New"
      link href="https://example.com/docs" target="_blank" testId="lnk-blank"
        text "Blank"

component Note
  props
    id: number
  view
    text `Note ${id}`

component NotFound
  props
    url: string
  view
    text url
"#;
    let plan = contract::compile(src).expect("link window app compiles");
    let app = ExactApp::new(plan);
    let mut engine = CoreEngine::new(app.plan(), 1, host(800.0)).expect("engine");
    engine.attach_app(app.clone(), true, || {});
    assert_eq!(engine.open("/").unwrap(), "/");
    let rev = take_and_ack(&mut engine);
    let mut live = exact_scene::Snapshot::default();
    apply_entries(&mut live, &rev);

    let send_nav =
        |engine: &mut CoreEngine, _live: &exact_scene::Snapshot, test_id: &str, _url: &str| {
            let node_id = find_node(engine, test_id);
            assert_eq!(engine.post(Event::Press { node: node_id }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted);
            engine.take_window_intents()
        };

    use exact_engine_api::WindowPlacement;
    for (id, expected) in [
        ("lnk-tab", WindowPlacement::Tab),
        ("lnk-separate", WindowPlacement::Separate),
        ("lnk-new", WindowPlacement::Automatic),
    ] {
        let intents = send_nav(&mut engine, &live, id, "/notes/42");
        assert!(
            matches!(intents.as_slice(), [WindowIntent::Open {placement, reuse:false, target_id:None, ..}] if *placement == expected)
        );
    }
    let reuse = send_nav(&mut engine, &live, "lnk-reuse", "/notes/42");
    assert_eq!(reuse.len(), 1);
    assert!(matches!(
        &reuse[0],
        WindowIntent::Open {
            url,
            target_id: Some(k),
            reuse: true,
            ..
        } if url == "/notes/42" && k.contains("/notes/42")
    ));

    let auto = send_nav(&mut engine, &live, "lnk-auto", "/notes/42");
    assert_eq!(auto.len(), 1);
    assert!(matches!(
        &auto[0],
        WindowIntent::Open {
            url,
            target_id: Some(_),
            reuse: true,
            ..
        } if url == "/notes/42"
    ));

    let fresh = send_nav(&mut engine, &live, "lnk-new", "/notes/42");
    assert_eq!(fresh.len(), 1);
    assert!(matches!(
        &fresh[0],
        WindowIntent::Open {
            url,
            target_id: None,
            reuse: false,
            ..
        } if url == "/notes/42"
    ));

    let blank = send_nav(&mut engine, &live, "lnk-blank", "https://example.com/docs");
    assert_eq!(blank.len(), 1);
    assert!(matches!(
        &blank[0],
        WindowIntent::Open {
            url,
            target_id: None,
            reuse: false,
            ..
        } if url == "https://example.com/docs"
    ));
}

#[test]
fn per_column_layout_foldable_hinge_native_placeholder_and_rooted_launch_1212_003() {
    let plan = contract::compile(SPLIT_AND_WINDOW_APP).expect("compiles");
    let app = ExactApp::new(Plan::decode(&plan.encode()).expect("decodes"));

    // 1. Open split at depth 1 on 1024px viewport: column 0 lays out at authored 240px (NOT 1024px)
    // and active `empty=NoFolder` placeholder lays out at 784px in column 1 on the VERY FIRST
    // boot layout pass (zero second layout turn, P1).
    let mut engine = CoreEngine::new(app.plan(), 10, host(1024.0)).expect("engine");
    engine.attach_app(app.clone(), true, || {});
    engine.open("/").expect("open split root");
    let boot_pass = engine.viewport_layout_pass();
    assert_eq!(
        boot_pass, 1,
        "column constraints must apply before first layout.flush() (P1)"
    );

    let mut live = exact_scene::Snapshot::default();
    let rev = take_and_ack(&mut engine);
    apply_entries(&mut live, &rev);
    let entries = sorted_entries(&live);
    assert_eq!(
        entries.len(),
        2,
        "root visit + active empty=NoFolder placeholder"
    );
    let col0 = entries.iter().find(|e| e.column == 0).expect("col 0");
    let ph = entries
        .iter()
        .find(|e| e.column == 1)
        .expect("placeholder col 1");
    assert_eq!(col0.visit & exact_route::PLACEHOLDER_VISIT_BIT, 0);
    assert_ne!(ph.visit & exact_route::PLACEHOLDER_VISIT_BIT, 0);
    assert_ne!(col0.node, 0);
    assert_ne!(ph.node, 0);
    assert_eq!(col0.outlet, ph.outlet);

    let col0_box = live.item(col0.node).expect("col0 item").node;
    let ph_box = live.item(ph.node).expect("placeholder item").node;
    assert_eq!(col0_box.x, 0.0, "column-local origin x=0");
    assert_eq!(
        col0_box.width, 240.0,
        "col 0 constrained to authored 240px pre-flush"
    );
    assert_eq!(ph_box.x, if cfg!(exact_host_appkit) { 240. } else { 0. });
    assert_eq!(
        ph_box.width, 784.0,
        "placeholder constrained to remaining 1024-240=784px"
    );

    // 2. Collapse viewport to 390px (< 600): single layout turn restores col 0 to 390px and
    // hides empty=NoFolder (no placeholder entry, zero width).
    let before_collapse = engine.viewport_layout_pass();
    assert_eq!(engine.resize(host(390.0).viewport), Verdict::Accepted);
    assert_eq!(engine.viewport_layout_pass(), before_collapse + 1);
    let rev_compact = take_and_ack(&mut engine);
    apply_entries(&mut live, &rev_compact);
    let compact_entries = sorted_entries(&live);
    assert_eq!(
        compact_entries.len(),
        1,
        "collapsed split emits no placeholder entry"
    );
    assert_eq!(compact_entries[0].column, 0);
    let compact_box = live
        .item(compact_entries[0].node)
        .expect("col0 compact")
        .node;
    assert_eq!(
        compact_box.width, 390.0,
        "collapsed col 0 restores full 390px viewport width"
    );

    // 3. Foldable hinge at 832px with hinge=[400, 432): col 0 lays out at 400px, col 1 at 400px,
    // zero overlap with [400, 432); degenerate (true, 0, 0) normalizes to hinge=None (authored 240px).
    assert_eq!(engine.resize(host(832.0).viewport), Verdict::Accepted);
    let rev_832 = take_and_ack(&mut engine);
    apply_entries(&mut live, &rev_832);
    engine.set_fold_geometry(true, 400, 32);
    let rects = engine.column_rects();
    assert_eq!(rects.len(), 2);
    assert_eq!((rects[0].x_px, rects[0].width_px), (0, 400));
    assert_eq!((rects[1].x_px, rects[1].width_px), (432, 400));
    let rev_fold = take_and_ack(&mut engine);
    apply_entries(&mut live, &rev_fold);
    let fold_entries = sorted_entries(&live);
    let fold_col0 = fold_entries
        .iter()
        .find(|e| e.column == 0)
        .expect("fold col0");
    let fold_ph = fold_entries
        .iter()
        .find(|e| e.column == 1)
        .expect("fold placeholder");
    assert_eq!(live.item(fold_col0.node).unwrap().node.width, 400.0);
    let folded = live.item(fold_ph.node).unwrap().node;
    assert_eq!(folded.width, 400.0);
    assert_eq!(folded.x, if cfg!(exact_host_appkit) { 432. } else { 0. });

    // Degenerate (true, 0, 0) normalizes to hinge=None (authored width 240px, never width 0).
    engine.set_fold_geometry(true, 0, 0);
    let norm_rects = engine.column_rects();
    assert_eq!((norm_rects[0].x_px, norm_rects[0].width_px), (0, 240));
    assert_eq!((norm_rects[1].x_px, norm_rects[1].width_px), (240, 592));

    // 4. Secondary window booted with `open_rooted` retains ONLY the target route (no ancestors).
    let mut secondary = CoreEngine::new(app.plan(), 11, host(1024.0)).expect("secondary");
    secondary.attach_app(app.clone(), false, || {});
    let url = secondary
        .open_rooted("/folders/1/notes/2")
        .expect("open_rooted secondary");
    assert_eq!(url, "/folders/1/notes/2");
    let mut sec_live = exact_scene::Snapshot::default();
    let rev_sec = take_and_ack(&mut secondary);
    apply_entries(&mut sec_live, &rev_sec);
    let sec_entries = sorted_entries(&sec_live);
    assert_eq!(
        sec_entries.len(),
        1,
        "rooted secondary window must not retain ancestor folders/folder visits"
    );
    assert_eq!(sec_entries[0].column, 0);

    // 5. Concurrent `broadcast_fence` vs `unregister_window` with RAII drop guard:
    // drop runs *exactly once*, strictly after any in-flight `WindowWaker::wake()` finishes.
    struct Guard(Arc<AtomicUsize>);
    impl Drop for Guard {
        fn drop(&mut self) {
            self.0.fetch_add(1, Ordering::SeqCst);
        }
    }
    let drop_count = Arc::new(AtomicUsize::new(0));
    let entered = Arc::new(std::sync::Barrier::new(2));
    let release = Arc::new(std::sync::Barrier::new(2));
    let entered_cb = entered.clone();
    let release_cb = release.clone();
    let guard = Guard(drop_count.clone());
    app.register_window(
        99,
        Some("exact:entity:note:/folders/1/notes/99".into()),
        move || {
            let _keep = &guard;
            entered_cb.wait();
            release_cb.wait();
        },
    );
    assert_eq!(
        app.find_window_by_target("exact:entity:note:/folders/1/notes/99"),
        Some(99)
    );
    let app_b = app.clone();
    let broadcaster = std::thread::spawn(move || {
        app_b.broadcast_fence(10, "/".into());
    });
    entered.wait();
    // Unregister while `broadcast_fence` holds a cloned `Arc<WindowWaker>` mid-callback!
    app.unregister_window(99);
    assert_eq!(
        drop_count.load(Ordering::SeqCst),
        0,
        "RAII wake guard must not drop while broadcast_fence holds an in-flight Arc clone"
    );
    assert_eq!(
        app.find_window_by_target("exact:entity:note:/folders/1/notes/99"),
        None
    );
    release.wait();
    broadcaster.join().expect("broadcaster joins cleanly");
    assert_eq!(
        drop_count.load(Ordering::SeqCst),
        1,
        "RAII wake guard must drop exactly once after in-flight broadcast completes"
    );
}

#[test]
fn split_column_layout_preserves_authored_styles_and_pops_window_intents_fifo() {
    let app_src = r##"
routes nav
  inbox "/" split Inbox width=320 minWidth=600 empty=NoMessage
    thread "/inbox/:id: uint" Thread
  viewer "/viewer/:id: uint" Viewer window=reuse
    when signedIn else redirect signedOut
  scratch "/scratch" Scratch window=new
  signedOut "/signed-out" SignedOut
  notfound NotFound

component App
  state signedIn = true
  action openBoth
    openWindow("/viewer/1")
    openWindow("/scratch")
  action signOut
    signedIn = false
    nav = reset(nav, "/signed-out")
  provide
    openBoth = openBoth
    signOut = signOut
  view
    main width="100%" height="100%" background-color="#ffffff"
      outlet

component Inbox
  inject
    openBoth: action
    signOut: action
  action open1
    nav = push(nav, "/inbox/1")
  view
    column position="absolute" inset=0 padding=20 background-color="#f1f5f9"
      text "Inbox"
      button press=open1 testId="open-1"
        text "Message 1"
      button press=openBoth testId="open-both"
        text "Open Two Windows"
      button press=signOut testId="sign-out"
        text "Sign Out"

component NoMessage
  view
    column position="absolute" inset=0 padding=40 background-color="#ffffff"
      text "Select a Message"

component Thread
  props
    id: number
  view
    column position="absolute" inset=0 padding=32 background-color="#eff6ff"
      text `Thread ${id}`
      link href=path("viewer", id) target="_blank" testId="blank-link"
        text "Open in Window"

component Viewer
  props
    id: number
  view
    column position="absolute" inset=0 padding=32 background-color="#fef3c7"
      text `Viewer ${id}`

component Scratch
  view
    column position="absolute" inset=0 padding=32 background-color="#dcfce7"
      text "Scratch"

component SignedOut
  view
    column position="absolute" inset=0 padding=40 background-color="#fee2e2"
      text "Signed Out"

component NotFound
  props
    url: string
  view
    column position="absolute" inset=0 padding=32
      text url
"##;
    let plan = contract::compile(app_src).expect("compiles");
    // Static Core linking accepts `<link href=path("viewer", id)>` without `style-binding.computed`.
    let decoded = Plan::decode(&plan.encode()).expect("decodes");
    let app = ExactApp::new(decoded);
    let mut eng = CoreEngine::new(app.plan(), 1, host(1032.0)).expect("engine");
    eng.attach_app(app.clone(), true, || {});
    eng.open("/").expect("open");
    let rev = take_and_ack(&mut eng);
    let mut nodes = std::collections::BTreeMap::new();
    for n in &rev.nodes {
        nodes.insert(n.node, (n.x, n.y, n.width, n.height));
    }
    let sidebar = rev
        .entries
        .iter()
        .find(|e| e.column == 0)
        .expect("sidebar entry");
    let placeholder = rev
        .entries
        .iter()
        .find(|e| e.visit & exact_route::PLACEHOLDER_VISIT_BIT != 0)
        .expect("placeholder entry");
    assert_eq!(nodes[&sidebar.node], (0.0, 0.0, 320.0, 800.0));
    let detail_x = if cfg!(exact_host_appkit) { 320.0 } else { 0.0 };
    assert_eq!(nodes[&placeholder.node], (detail_x, 0.0, 712.0, 800.0));

    // UIKit can extend the detail controller under the primary column.
    let node = placeholder.node;
    let generation = rev
        .nodes
        .iter()
        .find(|n| n.node == node)
        .unwrap()
        .generation;
    let owner = exact_engine_api::ContentOwnerId { node, generation };
    let mut allocation = exact_engine_api::OwnerSample {
        width: 1032.,
        height: 800.,
        ..Default::default()
    };
    allocation.safe_area.left = 320.;
    allocation.safe_area.top = 86.;
    assert_eq!(eng.update_owner(owner, Some(allocation)), Verdict::Accepted);
    let placed = take_and_ack(&mut eng);
    let frame = placed.nodes.iter().find(|n| n.node == node).unwrap();
    assert_eq!((frame.x, frame.y, frame.width), (320., 86., 712.));

    // The detail replaces its placeholder in the same column.
    let open1 = find_node(&mut eng, "open-1");
    assert_eq!(eng.post(Event::Press { node: open1 }), Verdict::Queued);
    assert_eq!(eng.run(), Verdict::Accepted);
    let rev_thread = take_and_ack(&mut eng);
    for n in &rev_thread.nodes {
        nodes.insert(n.node, (n.x, n.y, n.width, n.height));
    }
    let detail = rev_thread
        .entries
        .iter()
        .find(|e| e.column == 1 && e.visit & exact_route::PLACEHOLDER_VISIT_BIT == 0)
        .expect("thread entry");
    assert_eq!(nodes[&detail.node], (detail_x, 0.0, 712.0, 800.0));

    // Pop two queued window intents in FIFO order.
    let open_both = find_node(&mut eng, "open-both");
    assert_eq!(eng.post(Event::Press { node: open_both }), Verdict::Queued);
    assert_eq!(eng.run(), Verdict::Accepted);
    let first = eng.pop_window_intent().expect("first window intent");
    let second = eng.pop_window_intent().expect("second window intent");
    assert!(eng.pop_window_intent().is_none());
    match first {
        exact_engine_api::WindowIntent::Open { url, reuse, .. } => {
            assert_eq!(url, "/viewer/1");
            assert!(reuse);
        }
        other => panic!("expected reuse Open first, got {other:?}"),
    }
    match second {
        exact_engine_api::WindowIntent::Open { url, reuse, .. } => {
            assert_eq!(url, "/scratch");
            assert!(!reuse);
        }
        other => panic!("expected new Open second, got {other:?}"),
    }

    // Reset to non-split SignedOut: authored `position="absolute" inset=0` stays intact on
    // SignedOut AND is restored on Inbox (full 1032x800 at y=0, never vertically stacked).
    let sign_out = find_node(&mut eng, "sign-out");
    assert_eq!(eng.post(Event::Press { node: sign_out }), Verdict::Queued);
    assert_eq!(eng.run(), Verdict::Accepted);
    let rev_out = take_and_ack(&mut eng);
    for n in &rev_out.nodes {
        nodes.insert(n.node, (n.x, n.y, n.width, n.height));
    }
    let signed_out_entry = rev_out.entries.iter().last().expect("signed out entry");
    assert_eq!(nodes[&signed_out_entry.node], (0.0, 0.0, 1032.0, 800.0));

    // Rooted secondary window (Viewer #1) never loses its authored `position="absolute" inset=0`.
    let mut win2 = CoreEngine::new(app.plan(), 2, host(1032.0)).expect("win2");
    win2.attach_app(app.clone(), false, || {});
    win2.open_rooted("/viewer/1").expect("open_rooted");
    let rev_v = take_and_ack(&mut win2);
    let viewer_entry = rev_v.entries.first().expect("viewer entry");
    let viewer_node = rev_v
        .nodes
        .iter()
        .find(|n| n.node == viewer_entry.node)
        .expect("viewer node");
    assert_eq!(
        (
            viewer_node.x,
            viewer_node.y,
            viewer_node.width,
            viewer_node.height
        ),
        (0.0, 0.0, 1032.0, 800.0)
    );
}

#[test]
fn inbound_window_uses_front_order_opening_reservations_and_live_targets() {
    let plan = contract::compile(
        r#"
routes nav:
  home "/"
  order "/open" ?source: string identity window=reuse
  utility "/utility" ?source: string window=single
  fresh "/new" window=new
component App:
  view:
    text top(nav).name
"#,
    )
    .unwrap();
    let app = ExactApp::new(plan);
    let link = "/open?source=orders-demo%3A%2F%2Forders%2F42";
    let mut first = CoreEngine::new(app.plan(), 1, host(600.)).unwrap();
    first.attach_app(app.clone(), true, || {});
    first.open(link).unwrap();
    let second = app.register_window(2, first.target_content_identifier(), || {});
    let front = [(2, None), (1, None)];
    assert_eq!(app.inbound_window(link, front).unwrap(), Some(2));
    assert_eq!(app.inbound_window("/", front).unwrap(), Some(2));
    assert_eq!(app.inbound_window("/new", front).unwrap(), None);
    assert!(app.inbound_window("/unknown", front).is_err());
    second.close();
    assert_eq!(app.inbound_window(link, [(2, Some(link))]).unwrap(), None);
    assert_eq!(app.inbound_window(link, front).unwrap(), Some(1));
    let opening = [(3, Some("/utility?source=a")), (1, None)];
    assert_eq!(
        app.inbound_window("/utility?source=b", opening).unwrap(),
        Some(3)
    );
    assert_eq!(
        app.inbound_window(link, [(4, Some("/open?source=other"))])
            .unwrap(),
        None
    );
    assert_eq!(
        app.inbound_window(
            link,
            [(4, Some("/open?source=orders-demo%3a%2f%2forders%2f42"))]
        )
        .unwrap(),
        Some(4)
    );
}

const LIBRARY: &str = r#"
routes nav:
  home "/" Home
  library "/library" Home
  notfound Missing

component App:
  state selection = "" restore
  state collapsed = false restore
  state note: string? = none restore
  state marks = [1, 2] restore
  action first:
    selection = "A"
    collapsed = true
    note = some("line\nend")
    marks = [3]
  action second:
    selection = "B"
  view:
    main:
      text(selection, testId="selection")
      outlet

component Home:
  view:
    text "Library"

component Missing:
  props:
    url: string
  view:
    text url
"#;

#[test]
fn unnamed_windows_restore_independent_values() {
    use exact_plan::Value;
    let plan = contract::compile(LIBRARY).unwrap();
    let app = ExactApp::new(Plan::decode(&plan.encode()).unwrap());
    let open = |id, url: &str| {
        let mut window = CoreEngine::new(app.plan(), id, host(600.)).unwrap();
        window.attach_app(app.clone(), false, || {});
        window.open(url).unwrap();
        window
    };
    let check = |window: &CoreEngine, selection: &str, collapsed, url: &str| {
        assert_eq!(window.url(), url);
        assert_eq!(
            window.slot_by_name("selection"),
            Some(&Value::str(selection))
        );
        assert_eq!(
            window.slot_by_name("collapsed"),
            Some(&Value::Bool(collapsed))
        );
    };
    let mut a = open(1, "/library");
    a.act_by_name("first", &[]).unwrap();
    let saved_a = a.export_nav_snapshot().unwrap();
    let mut b = open(2, "/library");
    b.act_by_name("second", &[]).unwrap();
    let saved_b = b.export_nav_snapshot().unwrap();
    drop((a, b));
    let mut b = open(3, "/");
    b.restore_nav_snapshot(&saved_b).unwrap();
    check(&b, "B", false, "/library");
    let mut a = open(4, "/");
    a.restore_nav_snapshot(&saved_a).unwrap();
    check(&a, "A", true, "/library");
    assert_eq!(
        a.slot_by_name("marks"),
        Some(&Value::list(vec![Value::Number(3.)]))
    );
    assert_eq!(
        a.slot_by_name("note"),
        Some(&Value::some(Value::str("line\nend")))
    );
    take_and_ack(&mut a);
    let node = find_node(&mut a, "selection");
    assert!(
        matches!(a.sync(Question::Text{node}).unwrap(),Answered::Texts(values) if values.join("")=="A")
    );

    let mut fresh = open(5, "/");
    check(&fresh, "", false, "/");
    let mut corrupted = saved_a.clone();
    let at = corrupted.windows(3).position(|w| w == b"[3]").unwrap();
    corrupted[at + 1] = b'x';
    assert!(fresh.restore_nav_snapshot(&corrupted).is_err());
    let mut schema = saved_a.clone();
    let at = schema.iter().position(|b| *b == b'\n').unwrap();
    schema[at - 1] ^= 1;
    assert!(fresh.restore_nav_snapshot(&schema).is_err());
    assert!(fresh
        .restore_nav_snapshot(&saved_a[..saved_a.len() - 1])
        .is_err());
    let mut oversized = saved_a.clone();
    let at = oversized.iter().position(|b| *b == 0).unwrap();
    oversized.splice(at..at, std::iter::repeat_n(b' ', 16384));
    assert!(fresh.restore_nav_snapshot(&oversized).is_err());
    check(&fresh, "", false, "/");
    let legacy = saved_a.splitn(2, |b| *b == 0).nth(1).unwrap();
    fresh.restore_nav_snapshot(legacy).unwrap();
    check(&fresh, "", false, "/library");
    let mut explicit = open(6, "/library");
    assert!(explicit
        .restore_window_at_launch(&saved_a, Some("/library"))
        .is_err());
    check(&explicit, "", false, "/library");
    let slot = plan.restoration_state[0].slot;
    fresh.settle_root_state(vec![(slot, Value::str(&"é".repeat(8192)))]);
    assert!(fresh.export_nav_snapshot().is_none());
    app.broadcast_fence(6, "/".into());
    assert!(a.export_nav_snapshot().is_none());
    assert!(a.restore_nav_snapshot(&saved_a).is_err());
    check(&a, "", false, "/");
    assert!(open(7, "/").restore_nav_snapshot(&saved_b).is_err());
}

#[test]
fn restore_requires_a_root_value_and_one_storage_policy() {
    let plan = contract::compile(LIBRARY).unwrap();
    let path = std::path::Path::new("app.contract");
    for target in ["macos", "ios", "web", "android", "linux"] {
        contract::check_plan_target(&plan, target, None, path).unwrap();
    }
    let errors = contract::check_plan_target(&plan, "windows", None, path).unwrap_err();
    assert!(
        errors[0].message.contains("`restore`") && errors[0].message.contains("ordinary `state`")
    );
    let child = LIBRARY.replace(
        "component Home:",
        "component Home:\n  state local = 0 restore",
    );
    assert_eq!(
        contract::compile(&child).err().unwrap().id,
        "type-persist-child"
    );
    for declaration in [
        "false persist restore",
        "false restore persist",
        "[[1]] restore",
        "false persist window",
    ] {
        let source = format!(
            "component App:\n  state value = {declaration}\n  view:\n    text \"Library\"\n"
        );
        let err = contract::compile(&source).err().unwrap();
        assert!(err.message.contains("restore"), "{err:?}");
    }
}

#[test]
fn returning_accounts_use_the_partition_that_keeps_settings() {
    let source = LIBRARY.replace(
        "component App:",
        r#"type Account = { state: string, subject: string, error: string }
component App:
  resource account = exactAccount() as shape Account else empty()"#,
    );
    let plan = contract::compile(&source).unwrap();
    let open = |key: &str, url: &str| {
        let mut engine = CoreEngine::new_with_accounts(&plan, 1, host(600.)).unwrap();
        engine.open_kept_for_account(url, key, &[]).unwrap();
        assert!(engine.account_seal().is_some());
        engine
    };
    let snapshot = |key| {
        let mut engine = open(key, "/library");
        engine.act_by_name("first", &[]).unwrap();
        engine.export_nav_snapshot().unwrap()
    };
    let saved = snapshot("one");
    let mut other = open("two", "/");
    assert!(other.restore_nav_snapshot(&saved).is_err());
    assert_eq!(other.url(), "/");
    assert_eq!(
        other.slot_by_name("selection"),
        Some(&exact_plan::Value::str(""))
    );
    let mut same = open("one", "/");
    same.restore_nav_snapshot(&saved).unwrap();
    assert_eq!(same.url(), "/library");
    assert_eq!(
        same.slot_by_name("selection"),
        Some(&exact_plan::Value::str("A"))
    );
    let unscoped = snapshot("");
    NavSnapshot::decode(&unscoped).expect("no partition at launch, save only visits");
    let mut returning = open("", "/");
    returning.restore_nav_snapshot(&unscoped).unwrap();
    assert_eq!(returning.url(), "/library");
    assert_eq!(
        returning.slot_by_name("selection"),
        Some(&exact_plan::Value::str(""))
    );
}

#[test]
fn reset_uses_the_initial_values_even_before_registration() {
    let app = ExactApp::new(contract::compile(LIBRARY).unwrap());
    let mut window = CoreEngine::new(app.plan(), 1, host(600.)).unwrap();
    window.open("/library").unwrap();
    window.act_by_name("first", &[]).unwrap();
    window.attach_app(app.clone(), true, || {});
    app.broadcast_fence(2, "/".into());
    assert!(window.sync_auth_fence());
    assert_eq!(
        window.slot_by_name("selection"),
        Some(&exact_plan::Value::str(""))
    );

    let mut local = CoreEngine::new(app.plan(), 3, host(600.)).unwrap();
    local.open("/library").unwrap();
    local.act_by_name("first", &[]).unwrap();
    assert_eq!(local.reset("/"), Verdict::Accepted);
    assert_eq!(
        local.slot_by_name("selection"),
        Some(&exact_plan::Value::str(""))
    );
}

#[test]
fn the_launch_destination_is_independent_of_the_first_page() {
    let source = LIBRARY.replace(
        "home \"/\" Home",
        "home \"/home\" Home\n  redirect \"/\" -> home",
    );
    let plan = contract::compile(&source).unwrap();
    let open = |url| {
        let mut engine = CoreEngine::new(&plan, 1, host(600.)).unwrap();
        engine.open(url).unwrap();
        engine
    };
    let mut old = open("/library");
    old.act_by_name("first", &[]).unwrap();
    let saved = old.export_nav_snapshot().unwrap();
    let legacy = saved.splitn(2, |b| *b == 0).nth(1).unwrap();
    for record in [&saved[..], legacy] {
        let mut returning = open("/");
        assert_eq!(returning.url(), "/home");
        let mut explicit = open("/");
        assert!(explicit
            .restore_window_at_launch(record, Some("/"))
            .is_err());
        assert_eq!(explicit.url(), "/home");
        returning.restore_window_at_launch(record, None).unwrap();
        assert_eq!(returning.url(), "/library");
        let selection = if record == legacy { "" } else { "A" };
        assert_eq!(
            returning.slot_by_name("selection"),
            Some(&exact_plan::Value::str(selection))
        );
    }
}

#[test]
fn a_window_without_routes_validates_every_value_before_the_turn() {
    use exact_plan::Value;
    let plan = contract::compile(
        r#"component App:
  state level: enum<"a", "b"> = "a" restore
  state marks: number[2] = [1] restore
  action edit:
    level = "b"
    marks = [2]
  view:
    text level
"#,
    )
    .unwrap();
    let mut old = CoreEngine::new(&plan, 1, host(600.)).unwrap();
    old.open("/").unwrap();
    old.act_by_name("edit", &[]).unwrap();
    let saved = String::from_utf8(old.export_nav_snapshot().unwrap()).unwrap();
    let mut new = CoreEngine::new(&plan, 2, host(600.)).unwrap();
    new.open("/").unwrap();
    let turn = new.next_turn_index();
    for corrupt in [
        saved.replace("\"b\"", "\"z\""),
        saved.replace("[2]", "[1,2,3]"),
        saved.replace("[2]", "[\"NaN\"]"),
        saved.replace("[2]", "[\"Infinity\"]"),
    ] {
        assert!(
            new.restore_nav_snapshot(corrupt.as_bytes()).is_err(),
            "{corrupt}"
        );
        assert_eq!(new.refusal(turn), None, "{corrupt}");
        assert_eq!(new.next_turn_index(), turn);
        assert_eq!(new.slot_by_name("level"), Some(&Value::str("a")));
    }
    new.restore_nav_snapshot(saved.as_bytes()).unwrap();
    assert_eq!(new.slot_by_name("level"), Some(&Value::str("b")));
    assert_eq!(
        new.slot_by_name("marks"),
        Some(&Value::list(vec![Value::Number(2.)]))
    );
}

#[test]
fn restored_reader_tracks_the_existing_call_until_its_answer() {
    use exact_engine_api::Calls;
    let app = tempfile::tempdir().unwrap();
    let root = app.path();
    std::fs::create_dir_all(root.join("modules/reader/ios")).unwrap();
    std::fs::write(root.join("modules/reader/ios/Reader.swift"), "").unwrap();
    std::fs::write(
        root.join("app.json"),
        r#"{"app":{"id":"test.reader","name":"Reader"},"packages":["local/reader"]}"#,
    )
    .unwrap();
    std::fs::write(
        root.join("modules/reader/module.contract"),
        "module:\n  read lookup(id: string) -> number\n",
    )
    .unwrap();
    let path = root.join("app.contract");
    std::fs::write(
        &path,
        r#"use lookup from "local/reader"
routes nav:
  home "/" Home
  article "/articles/:id" Reader restore=position
  note "/notes/:id" Reader restore=position
component App:
  view:
    main:
      outlet
component Home:
  view:
    text "Home"
component Reader:
  props:
    id: string
  resource position = lookup(id=id) as shape number else empty()
  view:
    text position.toString()
"#,
    )
    .unwrap();
    let app = ExactApp::new(contract::compile_path(&path).unwrap());
    for url in ["/articles/a", "/notes/b"] {
        let mut engine = CoreEngine::new(app.plan(), 1, host(390.)).unwrap();
        engine.open(url).unwrap();
        take_and_ack(&mut engine);
        let saved = engine.export_nav_snapshot().unwrap();
        let mut restored = CoreEngine::new(app.plan(), 2, host(390.)).unwrap();
        restored.open("/").unwrap();
        take_and_ack(&mut restored);
        assert_eq!(restored.restoration_ticket(), 0);
        restored.restore_nav_snapshot(&saved).unwrap();
        take_and_ack(&mut restored);
        let [call] = restored.take_calls().try_into().ok().expect("one lookup");
        assert_ne!(restored.restoration_ticket(), 0);
        assert_eq!(restored.restoration_ticket(), call.capability.ticket());
        let reply = Reply::Called(Ok(exact_plan::Value::Number(42.).to_bytes()));
        assert_eq!(restored.deliver(&call.capability, reply), Verdict::Accepted);
        take_and_ack(&mut restored);
        assert_eq!(restored.restoration_ticket(), 0);
        assert!(restored.take_calls().is_empty());
    }
}
