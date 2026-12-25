#![cfg(exact_native)]
//! A view under another page reports on its own and takes no person's input.

use crate::native_views::{apply_next, compile_app, FixedMeasure};
use exact_core_engine::{CoreEngine, HostInputs};
use exact_core_plan::StyleColumn;
use exact_engine_api::{Answered, Engine, Event, Question, ShownInput, ShownInputs, Verdict};
use exact_scene::{NativeEvent, Snapshot, Target, Text};

const APP: &str = r#"routes nav:
  home "/" Home:
    list "/list" List

component App:
  view:
    main width="100%" height="100%" position="relative":
      outlet

component List:
  view:
    text "List"

component Home:
  state log = ""
  state locked = false
  action open:
    nav = push(nav, "/list")
  action lock:
    locked = true
  action loaded:
    log = log + "L"
  action message(value: string):
    log = log + value
  action submit:
    log = log + "S"
  action change(value: string):
    log = log + value
  view:
    column inert=locked:
      button "Open" press=open testId="open"
      button "Lock" press=lock testId="lock"
      map-view load=loaded message=message submit=submit change=change width=240 height=160 testId="map"
      text log testId="log"
"#;

#[test]
fn a_view_on_a_covered_page_reports_and_takes_no_input() {
    use NativeEvent::{ControlChange, Load, Message, Submit};
    let manifest =
        r#"{"name":"Map","app":{"id":"dev.exact.map","name":"Map"},"modules":["map-view"]}"#;
    for (button, expected, log) in [
        ("open", Verdict::Accepted, "LM"),
        ("lock", Verdict::Dropped, ""),
    ] {
        let host = HostInputs {
            viewport: exact_engine_api::DEFAULT_VIEWPORT,
            platform: Box::new(FixedMeasure),
            column: StyleColumn::Web,
        };
        let mut engine = CoreEngine::new(compile_app(manifest, APP).unwrap(), 1, host).unwrap();
        let shown = engine.shown_identity();
        let mut scene = Snapshot::default();
        engine.open("/").unwrap();
        apply_next(&mut engine, &mut scene);
        let mut find = |id: &str| {
            let found = engine.sync(Question::Find { test_id: id.into() });
            let Ok(Answered::Node(Some(node))) = found else {
                panic!("missing {id}")
            };
            node
        };
        let (map, text, node) = (find("map"), find("log"), find(button));
        assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        apply_next(&mut engine, &mut scene);
        assert!(scene.inert(map));
        for (kind, expected) in [
            (Load, expected),
            (Message, expected),
            (Submit, Verdict::Dropped),
            (ControlChange, Verdict::Dropped),
        ] {
            let generation = scene.item(map).unwrap().node.generation;
            let target = Target::new(scene.header.revision, map, generation);
            let event = Event::Native {
                target,
                kind,
                request: 0,
                value: "M".into(),
            };
            let input = ShownInput::from(event);
            let posted = engine.post_shown(shown, target.revision, generation, input);
            assert_eq!(posted, Verdict::Queued);
            assert_eq!(engine.run(), expected, "{button} {kind:?}");
            apply_next(&mut engine, &mut scene);
        }
        assert_eq!(scene.row::<Text>(text).map_or("", |(_, s)| s), log);
    }
}
