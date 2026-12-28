//! The rows of a `plain readable` list on iOS, against the guide that the list's own view reports.
use super::*;

const LIST: &str = r#"
component App:
  state wide = true
  state late = false
  action resize:
    wide = !wide
  action more:
    late = true
  view:
    column:
      button "Resize" testId="resize" press=resize
      button "More" testId="more" press=more
      list STYLE testId="list" height=600 width=(wide ? 1032 : 375):
        section:
          header testId="header":
            text "Today" testId="heading"
          row testId="row":
            text "Word" testId="word"
          row delete=more testId="swiped":
            text "Swiped" testId="swiped-word"
          if late:
            row testId="late":
              text "Late" testId="late-word"
          footer:
            text "Note" testId="note"
"#;

fn compiled(source: &str, target: &str) -> Plan {
    let dir = tempfile::tempdir().unwrap();
    let path = dir.path().join("app.contract");
    std::fs::write(&path, source).unwrap();
    match contract::compile_path_ported_for_target(&path, target).unwrap() {
        contract::PortCompiled::Ordinary(plan, _) => Plan::decode(&plan.encode()).unwrap(),
        contract::PortCompiled::Collection(_) => unreachable!("the app has no collection"),
    }
}

fn open(style: &str) -> (CoreEngine, Snapshot) {
    launch(&compiled(&LIST.replace("STYLE", style), "ios"))
}

fn launch(plan: &Plan) -> (CoreEngine, Snapshot) {
    let inputs = host(sample_at(1032., 800.).viewport());
    let mut engine = uikit(plan, inputs);
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    (engine, scene)
}

fn press(engine: &mut CoreEngine, scene: &mut Snapshot, name: &str) {
    let node = node_id(engine, name);
    let press = exact_engine_api::Event::Press { node };
    assert_eq!(engine.post(press), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    sync_snapshot(engine, scene);
}

/// What the list's view says of its guide, left and right.
fn guide(engine: &mut CoreEngine, scene: &mut Snapshot, left: f32, right: f32) -> Verdict {
    let list = mounted(engine, scene, "list");
    let guide = SafeAreaInsets {
        left,
        right,
        ..Default::default()
    };
    let none = LayoutRegions::default();
    let said = engine.update_view_geometry(scene.header.revision, list, none, Some(guide), None, 0);
    sync_snapshot(engine, scene);
    said
}

/// The left edge of a text in the list, and what its row leaves to the right of it.
fn sides(engine: &mut CoreEngine, scene: &Snapshot, name: &str) -> (f32, f32) {
    let (list, text) = (node_id(engine, "list"), node_id(engine, name));
    let (x, _, width, _) = scene.window_frame(text).unwrap();
    let (from, _, all, _) = scene.window_frame(list).unwrap();
    (x - from, from + all - x - width)
}

#[test]
fn readable_rows_follow_the_guide_of_their_list() {
    let (mut engine, mut scene) = open("listStyle=\"plain readable\"");
    let list = mounted(&mut engine, &scene, "list");
    // One view is measured, however many rows there are, and only for its guide.
    let mut cursor = 0;
    assert_eq!(engine.next_view_geometry(&mut cursor), Some((list, 2)));
    assert_eq!(engine.next_view_geometry(&mut cursor), None);
    let words = ["heading", "word", "swiped-word", "note"];
    let starts = |engine: &mut CoreEngine, scene: &Snapshot, at: f32| {
        for name in words {
            assert_eq!(sides(engine, scene, name).0, at, "{name}");
        }
        for name in ["header", "row", "swiped"] {
            let width = scene.window_frame(node_id(engine, name)).unwrap().2;
            let all = scene.window_frame(list.node).unwrap().2;
            assert_eq!(width, all, "{name} reaches across the list");
        }
    };
    starts(&mut engine, &scene, 20.);
    assert_eq!(guide(&mut engine, &mut scene, 68., 90.), Verdict::Accepted);
    starts(&mut engine, &scene, 68.);
    assert_eq!(sides(&mut engine, &scene, "word").1, 90.);
    assert_eq!(guide(&mut engine, &mut scene, 68., 90.), Verdict::Idle);
    // A row that comes later is laid out at the guide at once.
    press(&mut engine, &mut scene, "more");
    assert_eq!(sides(&mut engine, &scene, "late-word").0, 68.);
    press(&mut engine, &mut scene, "resize");
    guide(&mut engine, &mut scene, 16., 16.);
    // The guide of a narrow pane leaves the ordinary inset.
    starts(&mut engine, &scene, 20.);
}

#[test]
fn a_list_that_clears_a_side_itself_is_not_inset_twice() {
    let (mut engine, mut scene) = open("listStyle=\"plain readable\" padding-left=50");
    guide(&mut engine, &mut scene, 90., 68.);
    assert_eq!(sides(&mut engine, &scene, "word"), (90., 68.));
    // The ordinary inset is the least, beside the padding.
    guide(&mut engine, &mut scene, 60., 60.);
    assert_eq!(sides(&mut engine, &scene, "word"), (70., 60.));
}

#[test]
fn only_a_readable_list_on_ios_measures_a_guide() {
    let (mut engine, mut scene) = open("listStyle=\"plain\"");
    assert_eq!(engine.next_view_geometry(&mut 0), None);
    guide(&mut engine, &mut scene, 68., 68.);
    assert_eq!(sides(&mut engine, &scene, "word").0, 20.);
    for target in ["macos", "android", "linux", "windows"] {
        let [readable, plain] = ["plain readable", "plain"].map(|s| {
            compiled(
                &LIST.replace("STYLE", &format!("listStyle=\"{s}\"")),
                target,
            )
        });
        assert_eq!(readable.encode(), plain.encode(), "{target}");
    }
}

#[test]
fn readable_swipes_and_destructive_rows() {
    let source = r#"
component App:
  state on = true
  action toggle(e: ToggleEvent):
    on = e.newState == "open"
  action go:
    on = !on
  view:
    scroll overflow-x="scroll" overflow-y="hidden" width=800:
      list listStyle="plain readable" testId="list" width=1032 flex-shrink=0 height=600:
        section:
          button destructive=true press=go:
            text "Remove" testId="remove"
          details delete=go open=on toggle=toggle:
            summary:
              text "Details" testId="details"
            text "Body" testId="body"
          scroll swipeContent="r" swipeLeading="pin" overflow-x="scroll" overflow-y="hidden" scroll-snap-type="x mandatory":
            button "Pin" id="pin" press=go width="100%" flex-shrink=0 testId="action"
            row width="100%" flex-shrink=0:
              row id="r" width="100%" testId="content":
                text "Wrapped" testId="wrapped"
          row:
            text "Last"
"#;
    let plan = compiled(source, "ios");
    let policy = exact_core_plan::presentation::resolve_for(
        &plan,
        None,
        exact_core_plan::AdmissionHost::UIKit,
    );
    let (mut engine, mut scene) = launch(&plan);
    let list = mounted(&mut engine, &scene, "list");
    assert_eq!(engine.next_view_geometry(&mut 0), Some((list, 2)));
    assert_eq!(guide(&mut engine, &mut scene, 68., 90.), Verdict::Accepted);
    assert_eq!(sides(&mut engine, &scene, "remove"), (68., 90.));
    assert_eq!(sides(&mut engine, &scene, "details").0, 68.);
    assert_eq!(sides(&mut engine, &scene, "body").0, 68.);
    assert_eq!(node_frame(&mut engine, &scene, "wrapped").0, 68.);
    for name in ["action", "content"] {
        assert_eq!(node_frame(&mut engine, &scene, name).2, 1032.);
    }
    // Four separators and the two cells inside swipes, including the disclosure's summary.
    let marks: Vec<_> = policy
        .iter()
        .map(|(_, row)| row.grouped_edges & 9)
        .filter(|m| *m != 0)
        .collect();
    assert_eq!(marks, [9, 9, 8, 9, 8, 9]);
}
