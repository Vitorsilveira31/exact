//! Launches of another app: when a turn hands them over, and what a sign-out does to them.
use super::*;

#[cfg(all(exact_android_share, exact_list_reveals))]
#[test]
fn a_row_reveal_keeps_launches_for_acknowledgement_and_command_only_turns() {
    let plan = contract::compile(
        r#"component App:
  state label = "Jump"
  action go:
    label = "Again"
    openURL("app-settings:")
    scrollIntoView("chapters", "five")
    share(title="Chapters", text="Five", url="https://example.com")
  view:
    column width=320 height="100%":
      button label press=go
      list id="chapters" virtualized=true estimated-item-height=250 listStyle="none" height=350:
        for chapter in ["one", "two", "three", "four", "five", "six"] key=chapter:
          column height=250:
            text chapter
"#,
    )
    .unwrap();
    let mut session = open_with_kept(&Store::default(), &plan, None);
    let (button, generation) = press(&mut session, 1);
    let launches = ["app-settings:", "\0\0Chapters\0Five https://example.com"];
    session.take_delta().unwrap();
    assert!(session.engine.android_launches().is_empty());
    assert!(session.acknowledge_in_flight());
    assert_eq!(*session.engine.android_launches(), launches);
    session.engine.android_launches().clear();

    let revision = session.snapshot().header.revision;
    assert!(session.press(revision, button, generation, 2));
    session
        .take_delta()
        .expect("the mounted row still needs a reveal");
    assert_eq!(session.snapshot().header.revision, revision);
    assert_eq!(*session.engine.android_launches(), launches);
    assert!(session.acknowledge_in_flight());
    assert!(session.take_delta().is_none());
    assert_eq!(*session.engine.android_launches(), launches);
}

#[cfg(exact_android_share)]
#[test]
fn shares_only_the_nodes_of_the_acknowledged_scene_or_nothing() {
    let source = r##"component App:
  state label = "Share"
  state missing = "#gone"
  state path = "app:/data/notes.txt"
  action send:
    label = "Again"
    share(title="Cards", text="Both", files=["#button", "#card"])
    share(text="Missing", files=["#card", missing])
    share(text="Path", files=[path])
    share(text="Too many", files=[CARDS])
  view:
    column(id="card"):
      button(label, id="button", press=send)
"##;
    let cards = [r##""#card""##; 17].join(", ");
    let plan = contract::compile(&source.replace("CARDS", &cards)).unwrap();
    let mut session = open_with_kept(&Store::default(), &plan, None);
    let (button, generation) = press(&mut session, 1);
    session.take_delta().unwrap();
    assert!(session.engine.android_launches().is_empty());
    assert!(session.acknowledge_in_flight());
    let revision = session.snapshot().header.revision;
    let card = session.roots()[0];
    let picture = format!("\0{revision},{button},{card}\0Cards\0Both");
    for time in [1, 2] {
        if time == 2 {
            assert!(session.press(revision, button, generation, time));
            assert!(session.take_delta().is_none());
        }
        assert_eq!(
            *session.engine.android_launches(),
            [picture.as_str(), "\0\0\0", "\0\0\0", "\0\0\0"]
        );
        session.engine.android_launches().clear();
    }
}

#[test]
fn the_page_offers_a_share_only_in_an_app_that_links_the_sheet() {
    let plan = contract::compile(
        r#"type Page = { canShare: bool, canSharePictures: bool }
component App
  resource page = exactPage() as shape Page
  view
    text (page.canShare ? "Share" : "Copy")
"#,
    )
    .unwrap();
    let mut session = open_with_kept(&Store::default(), &plan, None);
    session.take_and_acknowledge_delta().unwrap();
    let page = session.engine().resource_by_name("page");
    let Some(Value::Record(page)) = page else {
        panic!("missing page facts");
    };
    assert_eq!(page[0], Value::Bool(cfg!(exact_android_share)));
    assert_eq!(page[1], Value::Bool(cfg!(exact_android_share_pictures)));
}

#[cfg(exact_android_share)]
#[test]
fn the_action_that_signs_out_cannot_open_another_app_in_the_next_epoch() {
    let reset = r#"nav = reset(nav, "/login")"#;
    let guard = "      when signedIn else redirect login\n";
    for guarded in [true, false] {
        for action in [
            format!("{LAUNCH}\n    {reset}"),
            format!("{reset}\n    {LAUNCH}"),
        ] {
            let mut source = super::super::tests::ANDROID_MULTI_WINDOW_APP.replace(reset, &action);
            if !guarded {
                source = source.replace(guard, "");
            }
            let plan = contract::compile(&source).unwrap();
            assert_eq!(plan.route_guards.is_empty(), !guarded);
            for attached in [true, false] {
                let mut session = launch_window(&plan, attached);
                press(&mut session, 1);
                session.take_and_acknowledge_delta().unwrap();
                assert_eq!(
                    session.engine().seen_auth_epoch(),
                    u64::from(attached && guarded)
                );
                if guarded {
                    assert!(
                        session.engine.android_launches().is_empty(),
                        "attached={attached}: {action}"
                    );
                } else {
                    assert_eq!(
                        *session.engine.android_launches(),
                        LAUNCHED,
                        "attached={attached}: {action}"
                    );
                }
            }
        }
    }
}

#[cfg(exact_android_share)]
#[test]
fn a_sign_out_retires_launches_waiting_for_a_frame() {
    let source = super::super::tests::ANDROID_MULTI_WINDOW_APP
        .replace(
            "component Home",
            &format!(
                r#"component Home
  state label = "Open"
  action launch
    label = "Sent"
    {LAUNCH}"#
            ),
        )
        .replace(
            "      text \"Home\"",
            "      button press=launch testId=\"launch\"\n        text label",
        );
    let plan = contract::compile(&source).unwrap();
    let bytes = plan.encode();
    let viewport = Viewport {
        width: 412.,
        height: 800.,
        font: 16.,
    };
    for (attached, sibling, in_flight) in [
        (true, true, true),
        (true, true, false),
        (true, false, true),
        (true, false, false),
        (false, false, true),
        (false, false, false),
    ] {
        let app = attached.then(|| super::super::AndroidApp::from_bytes(&bytes).unwrap());
        let open = || match &app {
            Some(app) => Session::new_in_app(
                app,
                1,
                true,
                false,
                "/",
                None,
                viewport,
                Default::default(),
                crate::FixedMeasure,
                || {},
            )
            .unwrap(),
            None => {
                Session::boot(&bytes, 1, viewport, Default::default(), crate::FixedMeasure).unwrap()
            }
        };
        let mut session = open();
        press(&mut session, 1);
        if in_flight {
            session.take_delta().unwrap();
        }
        if sibling {
            app.as_ref()
                .unwrap()
                .app
                .broadcast_fence(2, "/login".into());
            assert!(session.sync_auth_fence());
        } else {
            assert_eq!(
                session.engine_mut().reset("/login"),
                exact_engine_api::Verdict::Accepted
            );
        }
        if let Some(app) = &app {
            assert_eq!(app.auth_epoch(), 1);
        }
        if !in_flight {
            session.take_delta().unwrap();
        }
        assert!(session.acknowledge_in_flight());
        assert!(
            session.engine.android_launches().is_empty(),
            "old launch escaped, attached={attached}, sibling={sibling}, in_flight={in_flight}"
        );

        drop(session);
        let mut fresh = open();
        press(&mut fresh, 2);
        fresh.take_and_acknowledge_delta().unwrap();
        assert_eq!(fresh.engine().seen_auth_epoch(), u64::from(attached));
        assert_eq!(*fresh.engine.android_launches(), LAUNCHED);
        assert_eq!(
            fresh.engine_mut().reset("/login"),
            exact_engine_api::Verdict::Accepted
        );
        assert!(fresh.engine.android_launches().is_empty());
    }
}

#[cfg(all(exact_android_open_url, exact_native, exact_dialogs))]
#[test]
fn signing_out_on_dialog_close_retires_the_acknowledged_launch() {
    use exact_engine_api::Engine;

    let source = super::super::tests::ANDROID_MULTI_WINDOW_APP
        .replace(
            "component Home",
            r#"component Home
  action leave
    openURL("https://example.com")
    close("confirm")"#,
        )
        .replace(
            r#"      text "Home""#,
            r#"      button "Show" commandfor="confirm" command="show-modal"
      dialog id="confirm" close=signOut
        button "Leave" press=leave testId="leave""#,
        );
    let plan = contract::compile(&source).unwrap();
    for attached in [false, true] {
        let mut session = launch_window(&plan, attached);
        press(&mut session, 1);
        session.take_and_acknowledge_delta().unwrap();
        assert_eq!(session.dialogs.open.len(), 1);
        let (&id, _) = session
            .test_ids
            .iter()
            .find(|(_, name)| *name == "leave")
            .unwrap();
        let generation = session.snapshot().item(id).unwrap().node.generation;
        assert!(session.press(session.snapshot().header.revision, id, generation, 2));
        session.take_and_acknowledge_delta().unwrap();
        assert_eq!(session.engine().url(), "/login");
        assert_eq!(session.engine().seen_auth_epoch(), u64::from(attached));
        let launches = session.engine.android_launches();
        assert!(launches.is_empty(), "attached={attached}: {launches:?}");
    }
}

#[cfg(all(exact_android_share, exact_dialogs))]
#[test]
fn a_dialog_that_signs_out_as_it_closes_retires_the_launch_before_it() {
    let viewport = Viewport {
        width: 390.,
        height: 844.,
        font: 16.,
    };
    for (cancel, attached) in [
        ("signOut", true),
        ("signOut", false),
        ("stay", true),
        ("stay", false),
    ] {
        let source = super::super::tests::ANDROID_MULTI_WINDOW_APP
            .replace(
                "  provide\n",
                &format!(
                    r#"  action launch
    {LAUNCH}
  task launchLater mount
    after(50, launch)
  provide
"#
                ),
            )
            .replace(
                "component Home\n",
                r#"component Home
  action stay
    share(text="Stay")
"#,
            )
            .replace(
                "      text \"Home\"\n",
                &format!(
                    r#"      button "Leave" commandfor="leave" command="show-modal"
      dialog id="leave" closedby="any" cancel={cancel}
        text "Leaving"
"#
                ),
            );
        let plan = contract::compile(&source).unwrap();
        let mut session = if attached {
            open_with_kept(&Store::default(), &plan, None)
        } else {
            let bytes = plan.encode();
            Session::boot(&bytes, 1, viewport, Default::default(), crate::FixedMeasure).unwrap()
        };
        session.set_test_clock_ms(0.0);
        press(&mut session, 1);
        let _ = session.take_and_acknowledge_delta();
        let (dialog, _) = session.dialogs.open[0];
        session.set_test_clock_ms(50.0);
        let due = session.next_deadline().unwrap();
        assert_eq!(
            session.wake_deadline(due.token, 50),
            crate::WakeOutcome::Ran
        );
        assert!(session.request_close_dialog(dialog, None, false, 60));
        let _ = session.take_and_acknowledge_delta();
        let mut expected = Vec::new();
        if cancel == "stay" {
            expected.extend(LAUNCHED);
            expected.push("\0\0\0Stay");
        }
        assert_eq!(
            *session.engine.android_launches(),
            expected,
            "{cancel}, {attached}"
        );
    }
}

#[cfg(exact_android_share)]
#[test]
fn a_timer_after_a_sign_out_in_the_same_wake_opens_another_app() {
    let source = super::super::tests::ANDROID_MULTI_WINDOW_APP.replace(
        "  provide\n",
        &format!(
            r#"  action first
    openURL("https://example.com/old")
    share(text="Old")
  action launch
    {LAUNCH}
  task firstLater mount
    after(50, first)
  task signOutLater mount
    after(100, signOut)
  task launchLater mount
    after(150, launch)
  provide
"#
        ),
    );
    let plan = contract::compile(&source).unwrap();
    for separate in [true, false] {
        let mut session = open_with_kept(&Store::default(), &plan, None);
        session.set_test_clock_ms(0.0);
        let _ = session.take_and_acknowledge_delta();
        let first = session.next_deadline().unwrap();
        assert_eq!(first.at_ms, 50.0);
        if separate {
            session.set_test_clock_ms(100.0);
            assert_eq!(
                session.wake_deadline(first.token, 100),
                crate::WakeOutcome::Ran
            );
            let _ = session.take_and_acknowledge_delta();
        }
        // A late wake runs all three timers before the host presents a frame.
        session.set_test_clock_ms(150.0);
        let due = session.next_deadline().unwrap();
        assert_eq!(
            session.wake_deadline(due.token, 150),
            crate::WakeOutcome::Ran
        );
        let _ = session.take_and_acknowledge_delta();
        assert_eq!(session.engine().seen_auth_epoch(), 1, "separate={separate}");
        assert_eq!(
            *session.engine.android_launches(),
            LAUNCHED,
            "post-reset timer launch dropped, separate={separate}"
        );
    }
}
