use super::*;

#[test]
fn restart_session_revokes_held_reads_writes_and_observations() {
    use exact_core_plan::native_tables::NativeTables;
    let plan = module_plan(
        r#"use searchCards, observeDeck, mark, Sample from "local/meter"
routes nav:
  home "/"
  login "/login"
component App:
  state leaving = ""
  resource page = searchCards(deckID="7", query="", offset=0) as shape Sample
  resource row = observeDeck(deckID="7", search="") as shape Sample
  action edit:
    mark()
  action leaveShowing:
    leaving = "Signing out"
    blur()
    restartSession(path("login"))
  action leave:
    blur()
    restartSession(path("login"))
  view:
    column:
      text page.code
      text row.code testId="current"
      text leaving
      button "Show" press=leaveShowing testId="show"
      button "Edit" press=edit testId="edit"
      button "Leave" press=leave testId="leave"
"#,
    );
    let mut links = exact_core_link::dynamic(StyleColumn::Ios);
    let host = || HostInputs {
        viewport: DEFAULT_VIEWPORT,
        platform: Box::new(Fixed),
        column: StyleColumn::Ios,
    };
    links.native = Some(&NativeTables::UIKIT_TEST);
    assert!(CoreEngine::selected(&plan, 1, host(), links)
        .err()
        .unwrap()
        .contains("restartSession"));
    links.native = Some(&const { NativeTables::UIKIT_TEST.with_session_restart() });
    for action in ["leave", "show", "refuse"] {
        let mut engine = CoreEngine::selected(&plan, 1, host(), links).unwrap();
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        present(&mut engine, &mut scene);
        let mut held = engine.take_calls();
        assert_eq!(held.len(), 2);
        let stream = held
            .iter()
            .find(|call| plan.module_named(&call.source).unwrap().live)
            .unwrap()
            .capability
            .clone();
        assert_eq!(
            engine.publish_module_value(&stream, 1, sample("private")),
            Verdict::Accepted
        );
        present(&mut engine, &mut scene);
        expect_text(&mut engine, "current", "private");
        let node = find(&mut engine, "current");
        press(&mut engine, "edit");
        held.extend(engine.take_calls());
        assert_eq!(held.len(), 3);
        let commands = if action == "leave" {
            press(&mut engine, "leave");
            assert!(engine.take_revision().unwrap().is_none());
            engine.take_host_commands()
        } else {
            press(&mut engine, "show");
            let h = engine.take_revision().unwrap().unwrap().header;
            let ack = Acknowledgement::new(h.session, h.revision, h.generation);
            assert!(engine.take_host_commands().is_empty());
            assert!(held
                .iter()
                .all(|call| engine.accepts_reply(&call.capability)));
            if action == "refuse" {
                assert_eq!(engine.refuse(ack), Verdict::Accepted);
                assert!(engine.take_acknowledged_host_commands(ack).is_empty());
                assert_eq!(
                    engine.publish_module_value(&stream, 2, sample("live")),
                    Verdict::Accepted
                );
                continue;
            }
            assert_eq!(engine.acknowledge(ack), Verdict::Accepted);
            engine.take_acknowledged_host_commands(ack)
        };
        assert_eq!(
            commands,
            [exact_core_engine::HostCommand::RestartSession(
                "/login".into()
            )]
        );
        assert_eq!(engine.sync(Question::Text { node }), Err(Verdict::Ended));
        assert_eq!(
            engine.publish_module_value(&stream, 2, sample("late")),
            Verdict::StaleGeneration
        );
        for call in held {
            assert_eq!(
                engine.deliver_reply(&call.capability, unavailable()),
                Verdict::StaleGeneration
            );
        }
        assert!(engine.take_host_commands().is_empty());
        assert!(engine.url().is_empty());
        assert!(engine.open("/login").is_err());
    }
}
