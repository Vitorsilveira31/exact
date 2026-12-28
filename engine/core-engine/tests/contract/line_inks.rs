//! The colour of a text's lines, from the box that draws each line (CSS Text Decoration 3 §2.2).
use super::{find, host, present, VIEWPORT};
use exact_core_engine::CoreEngine;
use exact_engine_api::{Engine, Event, Verdict};
use exact_scene::{Snapshot, TextLineInk};

const PAGE: &str = r##"theme
  accent="light-dark(#245c46, #8fd6b5)"

component App:
  state step = 0
  action next:
    step = step + 1
  view:
    column:
      button "Next" press=next testId="next"
      text testId="green" text-decoration="underline #00ff00":
        text "before" testId="plain" color="#000000"
        text "link" testId="link" text-decoration="underline"
        text "struck" testId="struck" text-decoration="line-through #ff0000"
        text "quiet" testId="none" text-decoration="none"
      text "token" testId="token" text-decoration="accent underline"
      text "unlined" testId="unlined" text-decoration-color="#ff0000"
      text "state" testId="state" text-decoration-line=(step < 3 ? "underline line-through" : "none") text-decoration-color=(step == 0 ? "#0000ff" : step == 1 ? "currentcolor" : "accent")
"##;

fn inks(engine: &mut CoreEngine, scene: &Snapshot, id: &str) -> [Option<[u32; 2]>; 2] {
    let node = find(engine, id).unwrap();
    let Some((row, _)) = scene.row::<TextLineInk>(node) else {
        return [None; 2];
    };
    [
        (row.lines & 1 != 0).then_some([row.underline_light, row.underline_dark]),
        (row.lines & 2 != 0).then_some([row.through_light, row.through_dark]),
    ]
}

#[test]
fn each_line_has_the_colour_of_the_box_that_draws_it() {
    let plan = contract::compile(PAGE).unwrap();
    let mut engine = CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    present(&mut engine, &mut scene);
    const GREEN: Option<[u32; 2]> = Some([0x00ff00ff; 2]);
    const TOKEN: Option<[u32; 2]> = Some([0x245c46ff, 0x8fd6b5ff]);
    for (id, lines) in [
        ("green", [GREEN, None]),
        ("plain", [GREEN, None]),
        ("link", [None; 2]),
        ("struck", [GREEN, Some([0xff0000ff; 2])]),
        ("none", [GREEN, None]),
        ("token", [TOKEN, None]),
        ("unlined", [None; 2]),
    ] {
        assert_eq!(inks(&mut engine, &scene, id), lines, "{id}");
    }
    assert_eq!(
        inks(&mut engine, &scene, "state"),
        [Some([0x0000ffff; 2]); 2]
    );
    for lines in [[None; 2], [TOKEN; 2], [None; 2]] {
        let node = find(&mut engine, "next").unwrap();
        assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        present(&mut engine, &mut scene);
        assert_eq!(inks(&mut engine, &scene, "state"), lines);
    }
}
