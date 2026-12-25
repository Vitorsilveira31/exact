//! Headless C-ABI verification for `ExactApp`, `exact_session_create_in_app`,
//! RAII `wake_drop`, `exact_app_find_window_by_target`, `exact_app_auth_epoch`,
//! and `exact_session_set_fold_geometry` (`LLP 1212.003` D1, W1).

use core::ffi::c_void;
use core::ptr;
use exact_apple_session::{
    exact_app_auth_epoch, exact_app_create, exact_app_destroy, exact_app_find_window_by_target,
    exact_revision_header, exact_revision_release, exact_session_acknowledge,
    exact_session_create_in_app, exact_session_error, exact_session_free, exact_session_open,
    exact_session_scroll_clearance, exact_session_scroll_padding, exact_session_scroll_terms,
    exact_session_set_dual_screen, exact_session_set_fold_geometry, exact_session_set_modal_bounds,
    exact_session_take, exact_session_update_owner, exact_session_url, exact_snapshot_all,
    exact_snapshot_apply, exact_snapshot_create, exact_snapshot_entries, exact_snapshot_free,
    exact_snapshot_node, ContentOwnerId, OwnerSample, ScrollTerms,
};
use exact_scene::{Acknowledgement, MeasureParagraph, MeasureRun, Metrics};
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::Arc;

unsafe extern "C" fn fixed_measure(
    _bytes: *const u8,
    len: usize,
    size: f32,
    width: f32,
    out: *mut Metrics,
) {
    let w = (len as f32 * size * 0.5).min(width);
    // Below 100 points a line is taller than the solver can represent.
    let line = if width < 100. { 1e9 } else { size * 1.2 };
    *out = Metrics::new(w, line, size * 0.8);
}

unsafe extern "C" fn styled_measure(
    _runs: *const MeasureRun,
    _count: usize,
    _paragraph: *const MeasureParagraph,
    bytes: *const u8,
    len: usize,
    width: f32,
    out: *mut Metrics,
) {
    fixed_measure(bytes, len, 16.0, width, out);
}

struct WakeState {
    wakes: AtomicUsize,
    drops: Arc<AtomicUsize>,
}

unsafe extern "C" fn on_wake(ctx: *mut c_void) {
    let state = &*ctx.cast::<WakeState>();
    state.wakes.fetch_add(1, Ordering::SeqCst);
}

unsafe extern "C" fn on_wake_drop(ctx: *mut c_void) {
    let boxed = Box::from_raw(ctx.cast::<WakeState>());
    boxed.drops.fetch_add(1, Ordering::SeqCst);
}

fn hello_plan_bytes() -> Vec<u8> {
    let source =
        std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../apps/hello/app.contract");
    contract::compile_path_mapped(&source)
        .expect("hello compiles")
        .0
        .encode()
}

#[test]
fn exact_app_c_abi_raii_wake_drop_runs_exactly_once_on_success_and_error_1212_003() {
    check_window_lifetime(exact_session_create_in_app, Some(fixed_measure));
}

#[test]
fn styled_window_releases_the_wake_callback_once_on_failure_and_close() {
    check_window_lifetime(
        exact_apple_session::exact_session_create_styled_in_app,
        styled_measure,
    );
}

type Wake = Option<unsafe extern "C" fn(*mut c_void)>;
type WindowConstructor<M> = unsafe extern "C" fn(
    *mut c_void,
    u64,
    bool,
    bool,
    f32,
    f32,
    f32,
    M,
    *mut c_void,
    *const u8,
    usize,
    *mut c_void,
    Wake,
    Wake,
) -> *mut c_void;

fn check_window_lifetime<M: Copy>(create: WindowConstructor<M>, measure: M) {
    let plan = hello_plan_bytes();
    unsafe {
        let app = exact_app_create(plan.as_ptr(), plan.len());
        assert!(!app.is_null());
        assert_eq!(exact_app_auth_epoch(app), 0);
        assert_eq!(exact_app_auth_epoch(ptr::null_mut()), 0);
        assert_eq!(
            exact_app_find_window_by_target(app, b"exact:entity:missing".as_ptr(), 20),
            0
        );
        assert_eq!(
            exact_app_find_window_by_target(ptr::null_mut(), b"x".as_ptr(), 1),
            0
        );

        // 1. Error path (null app handle): wake_drop MUST still run exactly once (zero leak).
        let err_drops = Arc::new(AtomicUsize::new(0));
        let err_ctx = Box::into_raw(Box::new(WakeState {
            wakes: AtomicUsize::new(0),
            drops: err_drops.clone(),
        }))
        .cast::<c_void>();
        let bad = create(
            ptr::null_mut(),
            1,
            true,
            false,
            390.0,
            844.0,
            16.0,
            measure,
            ptr::null_mut(),
            ptr::null(),
            0,
            err_ctx,
            Some(on_wake),
            Some(on_wake_drop),
        );
        assert!(!bad.is_null());
        let mut err_len = 0usize;
        assert!(!exact_session_error(bad, &mut err_len).is_null());
        assert!(err_len > 0);
        assert_eq!(
            err_drops.load(Ordering::SeqCst),
            1,
            "error path must invoke wake_drop exactly once"
        );
        exact_session_free(bad);
        assert_eq!(err_drops.load(Ordering::SeqCst), 1);

        // 2. Success path: wake_drop must NOT run prematurely while session is live, and MUST
        // run exactly once when the session is freed.
        let ok_drops = Arc::new(AtomicUsize::new(0));
        let ok_ctx = Box::into_raw(Box::new(WakeState {
            wakes: AtomicUsize::new(0),
            drops: ok_drops.clone(),
        }))
        .cast::<c_void>();
        let session = create(
            app,
            2,
            true,
            false,
            832.0,
            800.0,
            16.0,
            measure,
            ptr::null_mut(),
            b"/".as_ptr(),
            1,
            ok_ctx,
            Some(on_wake),
            Some(on_wake_drop),
        );
        assert!(!session.is_null());
        let mut ok_err_len = 0usize;
        let ok_err_ptr = exact_session_error(session, &mut ok_err_len);
        assert_eq!(
            ok_err_len,
            0,
            "session creation in app must succeed, got: {}",
            String::from_utf8_lossy(core::slice::from_raw_parts(ok_err_ptr, ok_err_len))
        );
        assert_eq!(
            ok_drops.load(Ordering::SeqCst),
            0,
            "wake_drop must not run while session is live"
        );
        assert!(exact_session_open(session, b"/".as_ptr(), 1));
        let mut url_len = 0usize;
        let url_ptr = exact_session_url(session, &mut url_len);
        assert!(!url_ptr.is_null());
        assert_eq!(core::slice::from_raw_parts(url_ptr, url_len), b"/");

        // Foldable hinge, dual-screen delegate, and modal bounds on a non-routed plan must not fault.
        exact_session_set_fold_geometry(session, true, 400, 32);
        exact_session_set_dual_screen(session, false);
        assert_eq!(exact_session_set_modal_bounds(session, 1, 653.0, 385.0), 0);

        exact_session_free(session);
        assert_eq!(
            ok_drops.load(Ordering::SeqCst),
            1,
            "wake_drop must run exactly once on session teardown"
        );
        exact_app_destroy(app);
    }
}

#[test]
fn exact_session_set_modal_bounds_relayouts_sheet_over_real_c_abi() {
    let src = r#"
routes nav
  home "/" Home
    edit "/edit" modal Edit
  notfound NotFound

component App
  view
    column width="100%" height="100%"
      outlet

component Home
  view
    text "Home"

component Edit
  state count = 0
  action increment
    count = count + 1
  view
    column width="100%" height="100%"
      scroll flex=1 min-height=0 padding-top="max(16px, var(--exact-safe-area-inset-top, 0px))" padding-bottom="var(--exact-safe-area-inset-bottom, 0px)"
        column height=960
          button press=increment
            text `Sheet ${count}`

component NotFound
  view
    text "404"
"#;
    let plan = contract::compile(src).unwrap().encode();
    unsafe {
        let app = exact_app_create(plan.as_ptr(), plan.len());
        assert!(!app.is_null());
        let session = exact_session_create_in_app(
            app,
            99,
            true,
            false,
            951.0,
            669.0,
            16.0,
            Some(fixed_measure),
            ptr::null_mut(),
            b"/edit".as_ptr(),
            5,
            ptr::null_mut(),
            None,
            None,
        );
        assert!(!session.is_null());
        assert!(exact_session_open(session, b"/edit".as_ptr(), 5));

        let snap = exact_snapshot_create();
        let rev1 = exact_session_take(session);
        assert!(!rev1.is_null());
        assert!(exact_snapshot_apply(snap, rev1));
        let h1 = *exact_revision_header(rev1);
        let ack1 = Acknowledgement::new(h1.session, h1.revision, h1.generation);
        assert!(exact_session_acknowledge(session, &ack1));
        exact_revision_release(rev1);

        let mut count = 0usize;
        let entries_ptr = exact_snapshot_entries(snap, &mut count);
        let entries = core::slice::from_raw_parts(entries_ptr, count);
        let modal = entries
            .iter()
            .find(|e| e.modal_group != 0)
            .copied()
            .expect("modal sheet entry");
        let before = *exact_snapshot_node(snap, modal.node);
        assert_eq!(before.width, 951.0);

        // Real C ABI must return 1 (layout changed) in default/catalogue/resident builds too.
        assert_eq!(
            exact_session_set_modal_bounds(session, modal.modal_group, 653.0, 385.0),
            1
        );
        let rev2 = exact_session_take(session);
        assert!(!rev2.is_null());
        assert!(exact_snapshot_apply(snap, rev2));
        let h2 = *exact_revision_header(rev2);
        let ack2 = Acknowledgement::new(h2.session, h2.revision, h2.generation);
        assert!(exact_session_acknowledge(session, &ack2));
        exact_revision_release(rev2);

        let after = *exact_snapshot_node(snap, modal.node);
        assert_eq!(after.width, 653.0);
        assert_eq!(after.height, 385.0);

        // Repeating the same bounds returns 0 (idle, P1).
        assert_eq!(
            exact_session_set_modal_bounds(session, modal.modal_group, 653.0, 385.0),
            0
        );
        // A mounted owner wins over the group until the host withdraws it.
        let owner = ContentOwnerId {
            node: modal.node,
            generation: after.generation,
        };
        let mut report = OwnerSample {
            width: 390.,
            height: 844.,
            ..Default::default()
        };
        report.safe_area.top = 47.;
        report.safe_area.bottom = 34.;
        let nodes = exact_snapshot_all(snap, &mut count);
        let scroller = core::slice::from_raw_parts(nodes, count)
            .iter()
            .copied()
            .find(|&id| (*exact_snapshot_node(snap, id)).flags & exact_scene::flag::SCROLLS != 0)
            .expect("sheet scroll port");
        let stale = ContentOwnerId {
            generation: owner.generation.wrapping_add(1),
            ..owner
        };
        assert_eq!(exact_session_update_owner(session, stale, &report), 0);
        assert!(exact_session_take(session).is_null());
        let inner = ContentOwnerId {
            node: scroller,
            generation: (*exact_snapshot_node(snap, scroller)).generation,
        };
        assert_eq!(exact_session_update_owner(session, inner, &report), -1);
        let reason = format!("node {scroller} is not a mounted route, dialog or pane");
        assert!(error(session).contains(&reason), "{}", error(session));
        let mut covered = report;
        covered.cover = 1;
        for (sample, expected) in [
            (ptr::from_ref(&report), (47., 390., 763.)),
            (ptr::from_ref(&covered), (0., 390., 844.)),
            (ptr::null(), (0., 653., 385.)),
        ] {
            assert_eq!(exact_session_update_owner(session, owner, sample), 1);
            let revision = exact_session_take(session);
            assert!(!revision.is_null());
            assert!(exact_snapshot_apply(snap, revision));
            let h = *exact_revision_header(revision);
            let mut padding = OwnerSample::default().safe_area;
            padding.top = -1.;
            for (revision, node) in [(h.revision - 1, scroller), (h.revision, modal.node)] {
                assert!(!exact_session_scroll_padding(
                    session,
                    revision,
                    node,
                    &mut padding
                ));
                assert_eq!(padding.top, -1.);
            }
            assert!(exact_session_scroll_padding(
                session,
                h.revision,
                scroller,
                &mut padding
            ));
            let covers = sample == ptr::from_ref(&covered);
            let mut measured = exact_apple_session::ScrollClearance::default();
            assert!(exact_session_scroll_clearance(
                session,
                h.revision,
                scroller,
                &mut measured
            ));
            assert_eq!(measured.credit, padding);
            assert_eq!(measured.padding.top, if covers { 47. } else { 16. });
            let saved = measured;
            assert!(!exact_session_scroll_clearance(
                session,
                h.revision - 1,
                scroller,
                &mut measured
            ));
            assert_eq!(measured, saved);
            assert_eq!(
                padding,
                if covers {
                    covered.safe_area
                } else {
                    OwnerSample::default().safe_area
                }
            );
            let mut terms = ScrollTerms::default();
            terms.reach.bottom = -1.;
            assert!(!exact_session_scroll_terms(
                session,
                h.revision - 1,
                scroller,
                &mut terms
            ));
            assert!(!exact_session_scroll_terms(
                session, h.revision, modal.node, &mut terms
            ));
            assert_eq!(terms.reach.bottom, -1.);
            assert!(exact_session_scroll_terms(
                session, h.revision, scroller, &mut terms
            ));
            assert_eq!(
                terms.reach.bottom,
                if sample.is_null() || covers { 0. } else { 34. }
            );
            assert_eq!(terms.overlap.bottom, if covers { 34. } else { 0. });
            assert!(exact_session_acknowledge(
                session,
                &Acknowledgement::new(h.session, h.revision, h.generation)
            ));
            exact_revision_release(revision);
            let sheet = *exact_snapshot_node(snap, modal.node);
            assert_eq!((sheet.y, sheet.width, sheet.height), expected);
            assert_eq!(exact_session_update_owner(session, owner, sample), 0);
            assert!(exact_session_take(session).is_null());
        }
        // The sheet can lay out between a press and its scheduled input callback.
        let controller = || {
            exact_apple_session::exact_session_update_controller(
                session,
                owner,
                &report,
                Default::default(),
                ptr::null(),
            )
        };
        assert_eq!(controller(), 1);
        let present = |expected: &[u8]| {
            let revision = exact_session_take(session);
            assert!(!revision.is_null());
            assert!(exact_snapshot_apply(snap, revision));
            let h = *exact_revision_header(revision);
            assert!(exact_session_acknowledge(
                session,
                &Acknowledgement::new(h.session, h.revision, h.generation)
            ));
            exact_revision_release(revision);
            let mut count = 0;
            let nodes = exact_snapshot_all(snap, &mut count);
            assert!(core::slice::from_raw_parts(nodes, count).iter().any(|&id| {
                let mut len = 0;
                let text = exact_apple_session::exact_snapshot_text(snap, id, &mut len);
                core::slice::from_raw_parts(text, len) == expected
            }));
            h.revision
        };
        let shown = present(b"Sheet 0");
        assert_eq!(controller(), 0);
        let nodes = exact_snapshot_all(snap, &mut count);
        let button = core::slice::from_raw_parts(nodes, count)
            .iter()
            .map(|&id| &*exact_snapshot_node(snap, id))
            .find(|node| node.flags & exact_scene::flag::PRESSABLE != 0)
            .unwrap();
        let target = exact_scene::Target::new(shown, button.node, button.generation);
        assert!(exact_apple_session::exact_session_press(session, &target));
        assert_eq!(
            controller(),
            1,
            "publish the press drained by an idle report"
        );
        present(b"Sheet 1");
        assert_eq!(controller(), 0);
        assert!(exact_session_take(session).is_null());

        // Invalid bounds return -1 (refused, P13).
        assert_eq!(
            exact_session_set_modal_bounds(session, modal.modal_group, -1.0, 385.0),
            -1
        );

        // A delayed dismissal of an earlier multi-page sheet must leave this visit alone.
        let dismiss = |visit| {
            assert!(exact_apple_session::exact_session_dismiss_modal(
                session, visit, 2
            ));
            assert!(exact_apple_session::exact_session_run(session));
            let mut len = 0;
            let url = exact_session_url(session, &mut len);
            core::slice::from_raw_parts(url, len).to_vec()
        };
        assert_eq!(dismiss(u64::MAX), b"/edit");
        assert_eq!(dismiss(modal.visit), b"/");

        exact_snapshot_free(snap);
        exact_session_free(session);
        exact_app_destroy(app);
    }
}

#[test]
fn a_replaced_visits_last_controller_report_leaves_the_session_usable() {
    let source = r#"
routes nav
  items "/" split Items width=320 minWidth=600 empty=Nothing
    cards "/items/:id: uint/cards" ?q: string = "" Cards
    item "/items/:id: uint" ?q: string = "" Summary
  notfound Nothing

component App
  view
    column width="100%" height="100%"
      outlet

component Items
  view
    text "Items"

component Nothing
  view
    text "Nothing"

component Cards
  props
    id: number
    q: string
  action type
    nav = replace(nav, path("cards", id) + `?q=ab`)
  action summary
    nav = replace(nav, path("item", id) + `?q=${q}`)
  view
    column navigationScroll="" position="absolute" inset=0
      text `Cards ${q}`
      button press=type
        text "Type"
      button press=summary
        text "Show summary"

component Summary
  props
    id: number
    q: string
  view
    column navigationScroll="summary" position="absolute" inset=0
      scroll id="summary" flex=1 min-height=0
        text `Summary ${q}`
"#;
    let plan = contract::compile(source).unwrap().encode();
    // The host reports the outgoing page before the queued replacement runs, or after
    // it ran while an earlier revision was still waiting to be acknowledged.
    for (width, ran) in [(402., false), (402., true), (951., false), (951., true)] {
        unsafe {
            let app = exact_app_create(plan.as_ptr(), plan.len());
            let url = b"/items/1/cards?q=a";
            let session = exact_session_create_in_app(
                app,
                7,
                true,
                false,
                width,
                800.,
                16.,
                Some(fixed_measure),
                ptr::null_mut(),
                url.as_ptr(),
                url.len(),
                ptr::null_mut(),
                None,
                None,
            );
            assert!(exact_session_open(session, url.as_ptr(), url.len()));
            let snap = exact_snapshot_create();
            let nodes = || {
                let mut count = 0;
                let all = exact_snapshot_all(snap, &mut count);
                core::slice::from_raw_parts(all, count).to_vec()
            };
            let find = |wanted: &str| {
                nodes().into_iter().find(|&id| {
                    let mut len = 0;
                    let text = exact_apple_session::exact_snapshot_text(snap, id, &mut len);
                    len == wanted.len()
                        && core::slice::from_raw_parts(text, len) == wanted.as_bytes()
                })
            };
            let take = || {
                let revision = exact_session_take(session);
                assert!(!revision.is_null(), "{}", error(session));
                assert!(exact_snapshot_apply(snap, revision));
                let h = *exact_revision_header(revision);
                exact_revision_release(revision);
                Acknowledgement::new(h.session, h.revision, h.generation)
            };
            // Type is the first button and Show summary the second.
            let press = |index: usize, shown: &Acknowledgement| {
                let button = nodes()
                    .into_iter()
                    .map(|id| &*exact_snapshot_node(snap, id))
                    .filter(|node| node.flags & exact_scene::flag::PRESSABLE != 0)
                    .nth(index)
                    .unwrap();
                let target =
                    exact_scene::Target::new(shown.revision, button.node, button.generation);
                assert!(exact_apple_session::exact_session_press(session, &target));
            };
            let detail = || {
                let mut count = 0;
                let entries = exact_snapshot_entries(snap, &mut count);
                let top = core::slice::from_raw_parts(entries, count).last().unwrap();
                ContentOwnerId {
                    node: top.node,
                    generation: (*exact_snapshot_node(snap, top.node)).generation,
                }
            };
            let report = OwnerSample {
                width: 390.,
                height: 700.,
                ..Default::default()
            };
            let keyboard = 320.;
            let measure = |owner| {
                exact_apple_session::exact_session_update_controller(
                    session,
                    owner,
                    &report,
                    Default::default(),
                    &keyboard,
                )
            };
            let first = take();
            assert!(exact_session_acknowledge(session, &first));
            let list = detail();
            assert_eq!(measure(list), 1, "{}", error(session));
            let shown = take();
            assert!(exact_session_acknowledge(session, &shown));
            press(0, &shown);
            assert!(exact_apple_session::exact_session_run(session));
            let typed = take();
            assert_eq!(detail(), list, "a query keeps the visit");
            press(1, &typed);
            if ran {
                assert!(exact_apple_session::exact_session_run(session));
            }
            let late = measure(list);
            assert_ne!(late, -1, "width={width} ran={ran}: {}", error(session));
            assert_eq!(late == 1, !ran, "publish the turn that the report ran");
            assert!(exact_session_acknowledge(session, &typed));
            let summary = take();
            assert!(find("Summary ab").is_some() && find("Cards ab").is_none());
            assert_ne!(detail(), list);
            assert!(exact_session_acknowledge(session, &summary));
            assert_eq!(measure(detail()), 1, "{}", error(session));

            exact_snapshot_free(snap);
            exact_session_free(session);
            exact_app_destroy(app);
        }
    }
}

unsafe fn error(session: *mut c_void) -> String {
    let mut len = 0;
    let bytes = exact_session_error(session, &mut len);
    String::from_utf8_lossy(core::slice::from_raw_parts(bytes, len)).into_owned()
}

unsafe fn open(source: &str, width: f32) -> (*mut c_void, *mut c_void) {
    let plan = contract::compile(source).unwrap().encode();
    let app = exact_app_create(plan.as_ptr(), plan.len());
    let session = exact_session_create_in_app(
        app,
        8,
        true,
        false,
        width,
        600.,
        16.,
        Some(fixed_measure),
        ptr::null_mut(),
        b"/".as_ptr(),
        1,
        ptr::null_mut(),
        None,
        None,
    );
    assert!(exact_session_open(session, b"/".as_ptr(), 1));
    (app, session)
}

unsafe fn resize(session: *mut c_void, width: f32) -> i32 {
    let insets = Default::default();
    exact_apple_session::exact_session_resize_with_insets(session, width, 600., 16., insets)
}

#[test]
fn a_refused_resize_names_the_reader_that_refused_it() {
    let source = r#"
type Window = { width: number, height: number }
fn half(width: number) -> number = width < 500 ? pow(10, width) : width / 2
component App
  resource window = exactViewport() as shape Window
  derive middle = half(window.width)
  view
    text `${middle}`
"#;
    unsafe {
        let (app, session) = open(source, 800.);
        assert_eq!(resize(session, 700.), 1, "{}", error(session));
        assert_eq!(resize(session, 400.), -1);
        assert!(error(session).contains("middle"), "{}", error(session));
        // The engine refuses these values before it measures, so no earlier cause applies.
        assert!(!exact_apple_session::exact_session_resize(
            session, 399., 600., 16.
        ));
        let covered = OwnerSample {
            cover: 2,
            ..Default::default()
        };
        let owner = ContentOwnerId {
            node: 0,
            generation: 0,
        };
        assert_eq!(exact_session_update_owner(session, owner, &covered), -1);
        assert!(error(session).contains("finite"), "{}", error(session));
        exact_session_free(session);
        exact_app_destroy(app);
    }
}

#[test]
fn a_refused_resize_names_the_solver_and_its_repair() {
    let source = "component App\n  view\n    text \"Tall when narrow\"\n";
    unsafe {
        let (app, session) = open(source, 800.);
        assert_eq!(resize(session, 50.), -1);
        let error = error(session);
        for part in ["layout.measured-leaf", "repair the plan or launch URL"] {
            assert!(error.contains(part), "{error}");
        }
        exact_session_free(session);
        exact_app_destroy(app);
    }
}
