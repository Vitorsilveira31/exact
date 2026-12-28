//! Native callbacks that wait in the queue while an earlier turn publishes.
use super::*;

#[derive(Clone, Copy, Debug, PartialEq)]
enum QueuedInput {
    Raw,
    Press,
    Native,
}

fn queue<E: Engine + ShownInputs>(
    engine: &mut E,
    identity: Option<ShownIdentity>,
    t: Target,
    ingress: QueuedInput,
) {
    let event = activate_or_press(t, ingress != QueuedInput::Press);
    let verdict = match identity {
        Some(identity) => engine.post_shown(identity, t.revision, t.generation, event),
        None => engine.post(event),
    };
    assert_eq!(verdict, Verdict::Queued);
}

#[test]
fn a_queued_native_callback_follows_the_first_turns_publication() {
    let mut failures = Vec::new();
    for remove in [false, true] {
        for ingress in [QueuedInput::Raw, QueuedInput::Press, QueuedInput::Native] {
            let mut p = Publication::new(SOURCE, false, 7);
            let first = p.target(if remove { "hide" } else { "add" });
            let second = p.target("action");
            let identity = (ingress != QueuedInput::Raw).then(|| p.core.e.shown_identity());
            queue(&mut p.core.e, identity, first, ingress);
            queue(&mut p.core.e, identity, second, ingress);
            let first_result = p.core.e.run();
            if first_result != Verdict::Accepted {
                failures.push((remove, ingress, first_result, vec![], 0));
                continue;
            }
            let earlier = p
                .core
                .e
                .take_revision()
                .unwrap()
                .expect("the first turn publishes");
            assert!(earlier.header.revision > second.revision);
            let before = p.core.e.turns(0).len();
            let result = p.core.e.run();
            let count = p.core.e.state(&["count".into()]).unwrap();
            let turns = p.core.e.turns(0).len() - before;
            println!("removed={remove} ingress={ingress:?}: {result:?}, {count:?}, {turns} turns");
            let expected = if remove {
                (
                    Verdict::Dropped,
                    "0",
                    usize::from(ingress == QueuedInput::Raw),
                )
            } else {
                (Verdict::Accepted, "2", 1)
            };
            if (result, count[0].as_str(), turns) != expected {
                failures.push((remove, ingress, result, count, turns));
            }
        }
    }
    assert!(failures.is_empty(), "{failures:?}");
}

#[test]
fn a_queued_native_callback_runs_after_a_clock_or_reply_publication() {
    let source = format!(
        "type Answer = {{\n  value: number,\n}}\nsource read() -> Answer:\n  url \"https://door.example/answer\"\n{}",
        SOURCE.replace(
            "  view:\n",
            "  resource answer = read() as shape Answer else empty()\n  task tick when visible key=draft:\n    after(10, add)\n  view:\n",
        )
    ) + "      text `${answer.value}`\n";
    let mut failures = Vec::new();
    for clock in [false, true] {
        for ingress in [QueuedInput::Raw, QueuedInput::Press, QueuedInput::Native] {
            let mut d = Drive::new(captured::<true, true>(&source, 7));
            let t = target(&mut d, "action");
            let identity = (ingress != QueuedInput::Raw).then(|| d.e.shown_identity());
            let work = d.e.take_work();
            assert_eq!(work.len(), 1);
            if clock {
                let arm = d.e.armed_deadline().unwrap();
                assert_eq!(d.e.post_deadline(arm, 10.), Verdict::Queued);
            }
            queue(&mut d.e, identity, t, ingress);
            if clock {
                assert_eq!(d.e.run(), Verdict::Accepted);
                assert!(matches!(
                    d.e.turns(0).last().unwrap().cause,
                    Cause::ClockFired(_)
                ));
            } else {
                assert_eq!(
                    d.e.deliver(&work[0].capability, response(9)),
                    Verdict::Accepted
                );
                assert!(matches!(
                    d.e.turns(0).last().unwrap().cause,
                    Cause::Deliver(_)
                ));
            }
            let newer =
                d.e.take_revision()
                    .unwrap()
                    .expect("earlier work publishes");
            assert!(newer.header.revision > t.revision);
            let before = d.e.turns(0).len();
            let result = d.e.run();
            let count = d.e.state(&["count".into()]).unwrap();
            let turns = d.e.turns(0).len() - before;
            println!("clock={clock} ingress={ingress:?}: {result:?}, {count:?}, {turns} turns");
            if (result, count[0].as_str(), turns)
                != (Verdict::Accepted, if clock { "2" } else { "1" }, 1)
            {
                failures.push((clock, ingress, result, count, turns));
            }
        }
    }
    assert!(failures.is_empty(), "{failures:?}");
}

#[test]
fn captured_navigation_without_a_handler_uses_host_go() {
    let source = r#"routes nav
  home "/"
  detail "/detail"
component App
  state identity = 1
  state count = 0
  state draft = "start"
  state visible = true
  action openDetail
    nav = go(nav, path("detail"))
  view
    column
      button press=openDetail testId="open"
        text "Open"
"#;
    for companion in [false, true] {
        for ingress in [QueuedInput::Raw, QueuedInput::Press, QueuedInput::Native] {
            let mut p = Publication::new(source, companion, 7);
            let t = p.target("open");
            let event = if ingress != QueuedInput::Press {
                Event::Native {
                    target: t,
                    kind: NativeEvent::Navigate,
                    request: 37,
                    value: "/detail".into(),
                }
            } else {
                Event::Press { node: t.node }
            };
            let verdict = if ingress == QueuedInput::Raw {
                assert_eq!(p.core.e.post(event), Verdict::Queued);
                p.core.e.run()
            } else {
                let identity = p.core.e.shown_identity();
                p.dispatch(identity, t, event)
            };
            assert_eq!(verdict, Verdict::Accepted, "{ingress:?}");
            assert_eq!(p.core.e.url(), "/detail");
            assert_eq!(p.present(), 1);
            assert!(p.no_publication());
        }
    }
}
