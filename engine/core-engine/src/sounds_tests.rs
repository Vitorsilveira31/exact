use super::*;
use Op::*;
use Value::Number as N;

fn send() -> impl FnMut(f64, &str, &[Value]) -> Vec<Op> {
    let mut b = exact_plan::builder::PlanBuilder::new(0, 0);
    b.sound("a", 48000, 48000, 1, "");
    let mut voices = Voices::default();
    move |now, name, args| {
        let mut out = vec![];
        voices.apply(b.plan(), now, None, name, args, &mut out);
        out
    }
}

/// A host that plays sounds.
fn sounding(plan: &Plan) -> crate::failure_tests::Host {
    let host = crate::failure_tests::test_host(DEFAULT_VIEWPORT);
    let links = Links {
        native: Some(&exact_core_plan::native_tables::NativeTables::COMMAND_OBSERVER),
        ..exact_core_link::dynamic(host.column)
    };
    crate::failure_tests::Host {
        engine: CoreEngine::selected(plan, 7, host, links).unwrap(),
        scene: Default::default(),
        last: None,
    }
}

#[test]
fn only_committed_sounds_leave_the_engine_once_in_order() {
    use crate::failure_tests::Op as Input;
    let path = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../../semantics/corpus/actions/play-sound.contract");
    let plan = contract::compile_path(&path).unwrap();
    let mut h = sounding(&plan);
    let mut voices = Voices::default();
    for input in [Input::Open("/"), Input::Present, Input::Press("broken")] {
        h.apply(&input);
    }
    assert!(h.engine.take_sounds(&mut voices).is_empty());
    h.apply(&Input::Press("tick"));
    h.apply(&Input::Press("stop"));
    let ops = h.engine.take_sounds(&mut voices);
    assert!(
        matches!(
            ops[..],
            [
                Play { id: 1, .. },
                Play {
                    id: 2,
                    at: 100.,
                    gain: 0.5,
                    ..
                },
                Play {
                    id: 3,
                    rate: 2.,
                    pan: -0.5,
                    ..
                },
                End { id: 2, .. },
                End { id: 1, .. },
                End { id: 3, .. }
            ]
        ),
        "{ops:?}"
    );
    assert!(h.engine.take_sounds(&mut voices).is_empty());
}

#[test]
fn a_loop_ends_with_the_page_that_started_it() {
    use crate::failure_tests::Op as Input;
    const APP: &str = r#"sound "assets/tick.wav"
routes nav:
  home "/":
    song "/song"
    more "/more" modal
    asked "/asked"
component App:
  action loop:
    playSound("assets/tick.wav", loop=true)
  action once:
    playSound("assets/tick.wav")
  action open(path: string):
    nav = push(nav, path)
  action leave:
    nav = back(nav)
  view:
    main navigationBack="leave":
      button "Loop" press=loop testId="loop"
      button "Once" press=once testId="once"
      button "Song" press=open("/song") testId="song"
      button "More" press=open("/more") testId="more"
      button "Asked" press=open("/asked") testId="asked"
      button "Back" press=leave testId="back"
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` navigationPresentation=(e.name == "asked" ? "modal" : ""):
          text e.name
"#;
    let dir = tempfile::tempdir().unwrap();
    let tick = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../../semantics/corpus/actions/assets/tick.wav");
    std::fs::create_dir(dir.path().join("assets")).unwrap();
    std::fs::copy(tick, dir.path().join("assets/tick.wav")).unwrap();
    std::fs::write(dir.path().join("app.contract"), APP).unwrap();
    let plan = contract::compile_path(&dir.path().join("app.contract")).unwrap();
    let mut h = sounding(&plan);
    h.apply(&Input::Open("/"));
    h.apply(&Input::Present);
    let mut voices = Voices::default();
    let mut run = |inputs: &[&'static str]| {
        let mut ops = vec![];
        for &input in inputs {
            h.apply(&Input::Press(input));
            h.apply(&Input::Present);
            ops.extend(
                h.engine
                    .take_sounds(&mut voices)
                    .into_iter()
                    .map(|op| match op {
                        Play { id, looped, .. } => (id, Some(looped)),
                        End { id, .. } => (id, None),
                        op => panic!("{op:?}"),
                    }),
            );
        }
        ops
    };
    // A short sound goes on when its page is left.
    assert_eq!(run(&["loop", "once"]), [(1, Some(true)), (2, Some(false))]);
    assert_eq!(run(&["song"]), [(1, None)]);
    // The page beneath a modal is still there. What the modal started ends with it.
    assert_eq!(
        run(&["loop", "more", "loop"]),
        [(3, Some(true)), (4, Some(true))]
    );
    assert_eq!(run(&["back"]), [(4, None)]);
    // A modal can push a page of its own, and stays where it is.
    assert_eq!(run(&["more", "song"]), []);
    assert_eq!(run(&["back", "back"]), []);
    assert_eq!(run(&["back"]), [(3, None)]);
    // So it is beneath a page that asks to be a modal where its route does not say so.
    assert_eq!(run(&["loop", "asked"]), [(5, Some(true))]);
    assert_eq!(run(&["song", "back", "back"]), []);
    assert_eq!(run(&["song"]), [(5, None)]);
}

#[test]
fn reloading_the_plan_keeps_voices_until_session_end() {
    let mut voices = Voices::default();
    let mut ops = vec![];
    let mut old = exact_plan::builder::PlanBuilder::new(0, 0);
    old.sound("a", 48000, 48000, 1, "");
    for t in [0., 100.] {
        voices.apply(
            old.plan(),
            0.,
            None,
            "playSound",
            &[Value::str("a"), N(t)],
            &mut ops,
        );
    }
    let new = exact_plan::builder::PlanBuilder::new(0, 0);
    ops.clear();
    voices.apply(
        new.plan(),
        10.,
        None,
        "setSounds",
        &[Value::NONE, N(0.)],
        &mut ops,
    );
    assert!(matches!(
        ops[..],
        [
            Set {
                id: 1,
                ramp: 20.,
                ..
            },
            Set {
                id: 2,
                ramp: 0.,
                ..
            }
        ]
    ));
    assert_eq!(
        voices.end(20.),
        [End { id: 1, at: 20. }, End { id: 2, at: 20. }]
    );
    assert!(voices.end(20.).is_empty());
}

#[test]
fn clock_bounds_and_bad_values() {
    let mut run = send();
    let mut hit = [Value::str("a"), N(-1.), N(2.), Value::NONE, N(9.), N(-3.)];
    for i in [1, 2, 4, 5] {
        let good = core::mem::replace(&mut hit[i], N(f64::NAN));
        assert!(matches!(run(30., "playSound", &hit)[..], [Dropped(_)]));
        hit[i] = good;
    }
    assert_eq!(
        run(30., "playSound", &hit),
        [Play {
            id: 1,
            src: "a".into(),
            at: 30.,
            gain: 1.,
            rate: 4.,
            pan: -1.,
            looped: false,
        }]
    );
    assert!(matches!(
        run(30., "playSound", &[Value::str("missing")])[..],
        [Dropped(_)]
    ));
    assert!(matches!(
        run(
            30.,
            "setSounds",
            &[Value::NONE, N(-1.), N(0.), N(2.), Value::NONE]
        )[..],
        [Set {
            id: 1,
            gain: Some(0.),
            rate: Some(0.25),
            pan: Some(1.),
            ramp: 20.
        }]
    ));
}

#[test]
fn scheduled_group_cuts_and_live_changes() {
    let mut run = send();
    let group = Value::str("pad");
    let hit = |t| Value::record(vec![Value::str("a"), N(t), N(1.), group.clone()]);
    let ops = run(
        0.,
        "playSounds",
        &[Value::list(vec![hit(200.), hit(0.), hit(100.)])],
    );
    assert!(ops.contains(&End { id: 2, at: 100. }) && ops.contains(&End { id: 3, at: 200. }));
    run(10., "playSound", &[Value::str("a")]);
    let ops = run(
        110.,
        "setSounds",
        &[group.clone(), N(0.), Value::NONE, Value::NONE, N(40.)],
    );
    assert!(matches!(
        ops[..],
        [
            Set {
                id: 1,
                ramp: 0.,
                ..
            },
            Set {
                id: 3,
                ramp: 40.,
                ..
            }
        ]
    ));
    assert_eq!(
        run(110., "stopSounds", &[group]),
        [End { id: 1, at: 110. }, End { id: 3, at: 110. }]
    );
    assert_eq!(run(110., "stopSounds", &[]), [End { id: 4, at: 110. }]);
    assert!(run(111., "stopSounds", &[]).is_empty());
}

/// The web player answers to the same table (`web/tests/sounds-browser.test.mjs`).
#[test]
fn capacity_and_groups_match_the_shared_table() {
    fn value(json: &serde_json::Value) -> Value {
        match json {
            serde_json::Value::Null => Value::NONE,
            serde_json::Value::Bool(b) => Value::Bool(*b),
            serde_json::Value::String(s) if s == "NaN" => N(f64::NAN),
            serde_json::Value::String(s) => Value::str(s),
            serde_json::Value::Array(hits) => Value::list(
                hits.iter()
                    .map(|hit| Value::record(hit.as_array().unwrap().iter().map(value).collect()))
                    .collect(),
            ),
            n => N(n.as_f64().unwrap()),
        }
    }
    let cases: serde_json::Value =
        serde_json::from_str(include_str!("../tests/fixtures/sounds.json")).unwrap();
    for case in cases.as_array().unwrap() {
        let mut run = send();
        let (mut plays, mut drops) = (std::collections::BTreeMap::new(), 0);
        for step in case["steps"].as_array().unwrap() {
            let command = step["command"].as_array().unwrap();
            let mut args: Vec<_> = command[1..].iter().map(value).collect();
            for _ in 0..step["times"].as_u64().unwrap_or(1) {
                let now = step["now"].as_f64().unwrap();
                for op in run(now, command[0].as_str().unwrap(), &args) {
                    match op {
                        Play { id, at, .. } => _ = plays.insert(id, (at, None)),
                        End { id, at } => plays.get_mut(&id).unwrap().1 = Some(at),
                        Dropped(_) => drops += 1,
                        Set { .. } => {}
                    }
                }
                if let (Some(every), Some(N(at))) = (step["every"].as_f64(), args.get_mut(1)) {
                    *at += every;
                }
            }
        }
        let name = &case["name"];
        assert_eq!(
            (plays.len() as u64, drops),
            (
                case["plays"].as_u64().unwrap(),
                case["drops"].as_u64().unwrap()
            ),
            "{name}"
        );
        if let Some(ends) = case["ends"].as_array() {
            let mut ended: Vec<_> = plays
                .values()
                .filter_map(|&(at, end)| Some([at, end?]))
                .collect();
            ended.sort_by(|a, b| a.partial_cmp(b).unwrap());
            let ends: Vec<_> = ends
                .iter()
                .map(|e| [e[0].as_f64().unwrap(), e[1].as_f64().unwrap()])
                .collect();
            assert_eq!(ended, ends, "{name}");
        }
    }
}
