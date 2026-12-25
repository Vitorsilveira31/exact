//! How many finished turns a session keeps, with and without a reader.
use super::*;

const TURN_RETENTION_COUNTER: &str = "component Counter
  state count = 0
  action increment
    count = count + 1
  view
    button press=increment
      text \"Press\"
";

fn check_turn_retention(steps: u64, expected: u64, prepare: impl FnOnce(&mut Session)) {
    let plan = contract::compile(TURN_RETENTION_COUNTER).unwrap().encode();
    let mut session =
        Session::boot::<true>(&plan, 10, 390., 700., 17., Box::new(Measured)).unwrap();
    let revision = presented(&mut session);
    let node = revision
        .nodes
        .iter()
        .find(|node| node.flags & exact_scene::flag::PRESSABLE != 0)
        .unwrap();
    let target = Target::new(revision.header.revision, node.node, node.generation);
    let engine = &mut session.engine().unwrap().engine;
    let first = engine.turns(0)[0].index;
    let start = engine.next_turn_index();
    assert_eq!(start, first + 1);
    prepare(&mut session);
    let raw = (&mut session as *mut Session).cast();
    let clock = std::time::Instant::now();
    for _ in 0..steps {
        assert!(unsafe { exact_session_press(raw, &target) });
        assert!(unsafe { exact_session_run(raw) });
    }
    let engine = &mut session.engine().unwrap().engine;
    let retained = engine.turns(0);
    eprintln!(
        "fixed {steps} presses: {} records in {:?}",
        retained.len(),
        clock.elapsed()
    );
    assert_eq!(engine.next_turn_index(), start + steps);
    assert_eq!(retained.len() as u64, expected, "turn record retention");
    assert_eq!(retained[0].index, start + steps - expected);
}

fn keep_turn_records(session: &mut Session) {
    unsafe { exact_session_keep_turns((session as *mut Session).cast()) };
}

#[test]
fn fixed_session_forgets_finished_turns() {
    for steps in [1_000, 100] {
        check_turn_retention(steps, 1, |_| {});
    }
}

#[test]
fn fixed_session_keeps_turns_when_requested() {
    for steps in [100, 1_000] {
        check_turn_retention(steps, steps + 1, keep_turn_records);
    }
}

#[test]
#[should_panic(expected = "turn record retention")]
fn keeping_without_a_reader_exceeds_the_fixed_session_bound() {
    check_turn_retention(100, 1, keep_turn_records);
}

#[test]
#[should_panic(expected = "turn record retention")]
fn forgetting_with_a_reader_loses_fixed_session_history() {
    check_turn_retention(100, 101, |_| {});
}

// A release product installs its bundled fixtures, so neither reader may keep records.
#[test]
fn fixed_session_forgets_through_inspection_and_fixtures() {
    for steps in [12, 100] {
        check_turn_retention(steps, 1, |session| {
            let step = br#"{"inspect":true}"#;
            let mut len = 0;
            let record: serde_json::Value = unsafe {
                let bytes = exact_session_drive(
                    (session as *mut Session).cast(),
                    step.as_ptr(),
                    step.len(),
                    &mut len,
                );
                serde_json::from_slice(slice::from_raw_parts(bytes, len)).unwrap()
            };
            assert_eq!(record["turns"][0]["index"], 0);
        });
        check_turn_retention(steps, 1, |session| {
            let fixtures = b"[]";
            assert!(unsafe {
                exact_session_fixtures(
                    (session as *mut Session).cast(),
                    fixtures.as_ptr(),
                    fixtures.len(),
                )
            });
        });
    }
}
