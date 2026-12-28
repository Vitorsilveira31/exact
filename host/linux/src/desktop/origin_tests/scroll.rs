//! `scrollMetrics` and `scrollBy` in a window that shows a collection.
use super::*;

#[test]
fn seeded_collection_reads_where_a_scroller_is() {
    let root = tempfile::tempdir().unwrap();
    let source = with_controls(
        r#"  state heard = "Nothing heard"
  state seen = "Nothing read"
  action moved(x: number, y: number, e: ScrollEvent)
    heard = `Heard ${e.scrollTop} ${e.scrollHeight} ${e.clientHeight}`
  action look
    seen = (match scrollMetrics("feed") { case some(m) => `Saw ${m.scrollTop} ${m.scrollHeight} ${m.clientHeight}`, case none => "None" })"#,
        r#"button "Look" press=look
        text `${heard}`
        text `${seen}`
        scroll id="feed" scroll=moved testId="sample" height=60 flex-shrink=0
          column height=500 flex-shrink=0"#,
    );
    let entry = LaunchUrl::default();
    device(root.path(), &source, entry, |input, pages| {
        let look = |frame: &Frame| {
            input.send(Action::Presented(frame.receipt.id)).unwrap();
            let button = target(frame, "Look").unwrap();
            input.send(Action::Press(button)).unwrap();
        };
        let mut shown = |text: &str| wait_for(input, pages, |f| target(f, text).is_some());
        let first = shown("Nothing read");
        look(&first);
        let still = shown("Saw 0 500 60");
        let mut controls = still.controls.iter();
        let scroller = controls.find(|c| c.meta.test_id.as_deref() == Some("sample"));
        let scroller = scroller.unwrap().target;
        input.send(Action::Presented(still.receipt.id)).unwrap();
        let position = exact_engine_api::ScrollPosition {
            offset: 120.,
            maximum: 440.,
        };
        input.send(Action::Scroll(scroller, position)).unwrap();
        look(&shown("Heard 120 500 60"));
        shown("Saw 120 500 60");
    });
}

#[test]
fn a_collection_refuses_scroll_by_with_what_works_there() {
    for call in ["scrollBy(\"feed\", 0, 40)", "scrollBy(0, 40)"] {
        let root = tempfile::tempdir().unwrap();
        let source = with_controls(
            &format!("  action down\n    {call}"),
            r#"button "Down" press=down
        scroll document id="feed" height=60 flex-shrink=0
          column height=500 flex-shrink=0"#,
        );
        let fixture = concat!(
            env!("CARGO_MANIFEST_DIR"),
            "/../../apps/notes/fixtures/local/app.json"
        );
        std::fs::copy(fixture, root.path().join("app.json")).unwrap();
        let path = root.path().join("app.contract");
        std::fs::write(&path, source).unwrap();
        let plan = contract::compile_path_collection_mapped(&path).unwrap();
        let refused = api::origin::describe(root.path(), plan.envelope, false);
        let message = refused.err().unwrap().to_string();
        assert!(message.contains("cannot run `scrollBy` yet"), "{message}");
    }
}
