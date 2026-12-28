//! `exactFrames()` on an Android session: when the app gets new counts, and when it does not.

mod wire;

use exact_android::{FixedMeasure, Session};
use exact_engine_api::Viewport;
use wire::Mirror;

const APP: &str = r#"
type Frames = { updates: number, late: number }
type Time = { utcOffset: number }
component App:
  state other = 0
  state seen = 0
  resource frames = exactFrames() as shape Frames
  resource time = exactTime() as shape Time
  action read:
    refresh frames
  action touch:
    other = other + 1
  action note:
    seen = seen + 1
  task changed key=frames.updates:
    change(note)
  view:
    column:
      text(`${frames.late} of ${frames.updates}`, testId="counts")
      text(`${seen}`, testId="seen")
      text(`${time.utcOffset}`, testId="offset")
      button(`${other}`, testId="touch", press=touch)
      button("Read", testId="read", press=read)
"#;

fn boot(source: &str) -> (Session, Mirror) {
    let plan = contract::compile(source).expect("compile").encode();
    let viewport = Viewport {
        width: 390.0,
        height: 844.0,
        font: 16.0,
    };
    let session = Session::boot(&plan, 1, viewport, Default::default(), FixedMeasure).unwrap();
    (session, Mirror::default())
}

fn text(session: &mut Session, mirror: &mut Mirror, id: &str) -> String {
    if let Some(delta) = session.take_and_acknowledge_delta() {
        mirror.apply(&delta);
    }
    mirror.nodes[&mirror.by_test_id(id).unwrap()].text.clone()
}

fn press(session: &mut Session, mirror: &Mirror, id: &str) {
    let node = mirror.by_test_id(id).unwrap();
    assert!(session.press(mirror.revision, node, mirror.nodes[&node].generation, 0));
}

#[test]
fn the_app_reads_new_counts_when_it_asks_and_when_its_window_leaves_or_returns() {
    let (mut session, mut mirror) = boot(APP);
    let counts = session.frame_counts().unwrap();
    assert_eq!(text(&mut session, &mut mirror, "counts"), "0 of 0");

    counts.add(1, 0);
    counts.add(3, 1);
    assert!(session.take_and_acknowledge_delta().is_none());
    press(&mut session, &mirror, "touch");
    assert!(session.refresh_wall_clock(
        exact_android::WallClockSample {
            epoch_ms: 1000.0,
            utc_offset_minutes: 60.0,
            time_zone: "UTC".into(),
            locale: "en-US".into(),
            format_locale: "en-US".into(),
            installed_version: None,
        },
        0
    ));
    assert_eq!(text(&mut session, &mut mirror, "offset"), "60");
    assert_eq!(text(&mut session, &mut mirror, "counts"), "0 of 0");

    press(&mut session, &mirror, "read");
    assert_eq!(text(&mut session, &mut mirror, "counts"), "1 of 4");

    let seen = text(&mut session, &mut mirror, "seen");
    counts.add(1, 1);
    assert!(session.refresh_frame_counts(0));
    assert_eq!(text(&mut session, &mut mirror, "counts"), "2 of 5");
    // The task ran in the same turn, before Android can end the process.
    let after = text(&mut session, &mut mirror, "seen");
    assert_eq!(
        after.parse::<u32>().unwrap(),
        seen.parse::<u32>().unwrap() + 1
    );
}

#[test]
fn an_app_that_does_not_read_the_counts_has_no_counter() {
    let (mut session, _) = boot("component App:\n  view:\n    text \"Hello\"\n");
    assert!(session.frame_counts().is_none());
    assert!(!session.refresh_frame_counts(0));
}

#[test]
fn attaching_the_counter_does_not_refresh_the_clock() {
    let mut session = exact_core_link::boot_at_with_facts(
        contract::compile(APP).unwrap(),
        1,
        Default::default(),
        "/",
        0.,
        exact_core_plan::StyleColumn::Web,
        None,
    )
    .unwrap();
    let mut facts = session.host_facts().unwrap().clone();
    facts.frames.open();
    assert!(!session.update_host_facts(facts).unwrap());
}

#[test]
fn unchanged_counts_need_no_window_turn() {
    let (mut session, _) = boot(APP);
    let counts = session.frame_counts().unwrap();
    assert!(!session.refresh_frame_counts(0));
    counts.add(1, 0);
    assert!(session.refresh_frame_counts(0));
    assert!(!session.refresh_frame_counts(0));
}
