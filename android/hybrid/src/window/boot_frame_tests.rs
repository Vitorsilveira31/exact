//! The web page of an `iframe`: its presenter, its commands and its reports.
use super::*;

#[test]
fn iframe_boot_requires_the_presenter_and_load_tracks_the_published_source() {
    let plan = contract::compile(
        r#"component App:
  state count = 0
  action loaded:
    count = count + 1
    reload("tab")
  view:
    column:
      text count.toString()
      iframe id="tab" src="data:text/html,Hello" sandbox="allow-scripts" load=loaded height=200
"#,
    )
    .unwrap();
    let result = Session::boot(
        &plan.encode(),
        1,
        exact_engine_api::DEFAULT_VIEWPORT,
        Default::default(),
        crate::FixedMeasure,
    );
    #[cfg(not(all(exact_native, exact_android_frames)))]
    assert!(result
        .err()
        .expect("missing iframe presenter")
        .contains("exact_android_frames"));
    #[cfg(all(exact_native, exact_android_frames))]
    {
        let mut session = result.unwrap();
        let bytes = session.take_and_acknowledge_delta().unwrap();
        let offset = bytes.windows(4).position(|tag| tag == b"EXWF").unwrap();
        let id = u32::from_le_bytes(bytes[offset + 4..offset + 8].try_into().unwrap());
        assert_eq!(
            &bytes[offset + 8..offset + 33],
            b"\x03\x14\0\0\0data:text/html,Hello"
        );
        let rev = session.snapshot().header.revision;
        let generation = session.snapshot().item(id).unwrap().node.generation;
        let load = exact_scene::NativeEvent::Load as u32;
        assert!(!session.native_event(rev, id, generation, load, "data:text/html,Old".into(), 1));
        assert!(session.take_delta().is_none());
        assert!(session.native_event(rev, id, generation, load, "data:text/html,Hello".into(), 2));
        let bytes = session.take_and_acknowledge_delta().unwrap();
        assert!(bytes
            .windows(8)
            .any(|w| &w[..4] == b"EXWR" && w[4..] == id.to_le_bytes()));
        assert!(session.take_delta().is_none());
        assert!(session
            .snapshot()
            .tables()
            .sides
            .texts
            .values()
            .any(|(_, text)| text == "1"));
    }
}

#[cfg(all(exact_native, exact_android_frames, exact_dialogs))]
#[test]
fn iframe_commands_and_reports_reach_a_page_behind_inert_content_and_a_dialog() {
    let plan = contract::compile(
        r#"component App:
  state seen = ""
  state zero = 0
  action changed(e: FrameNavigation):
    seen = e.url + " " + e.title + " " + (e.canGoBack ? "back" : "") + (e.canGoForward ? "ahead" : "") + (e.loading ? "loading" : "")
  action failed(e: FrameNavigation):
    seen = e.error + " " + e.message
  action go:
    navigate("tab", "https://example.com/é")
    traverseHistory("tab", -2)
    traverseHistory("tab", zero / zero)
    stopLoading("tab")
    showModal("ask")
  view:
    column:
      button "Go" press=go
      column inert=true:
        iframe id="tab" src="data:text/html,A\nB" height=200 currententrychange=changed navigateerror=failed
      text seen
      dialog id="ask":
        text "Allow?"
"#,
    )
    .unwrap();
    let mut session = open_with_kept(&Store::default(), &plan, None);
    let commands = |bytes: &[u8]| {
        let starts = bytes.windows(4).enumerate().filter(|(_, w)| w == b"EXWR");
        starts
            .map(|(at, _)| {
                let word =
                    |i: usize| i32::from_le_bytes(bytes[at + i..at + i + 4].try_into().unwrap());
                let url = &bytes[at + 17..at + 17 + word(13) as usize];
                let url = std::str::from_utf8(url).unwrap().to_owned();
                (word(4) as u32, bytes[at + 8], word(9), url)
            })
            .collect::<Vec<_>>()
    };
    press(&mut session, 1);
    let mut sent = commands(&session.take_and_acknowledge_delta().unwrap());
    while let Some(bytes) = session.take_and_acknowledge_delta() {
        sent.extend(commands(&bytes));
    }
    let frame = sent[0].0;
    assert_eq!(
        sent,
        [
            (frame, 1, 0, "https://example.com/é".to_owned()),
            (frame, 2, -2, String::new()),
            (frame, 2, 0, String::new()),
            (frame, 3, 0, String::new()),
        ]
    );
    let report = |session: &mut Session, value: &str| {
        let header = session.snapshot().header;
        let generation = session.snapshot().item(frame).unwrap().node.generation;
        let kind = exact_scene::NativeEvent::Navigate as u32;
        let ok = session.native_event(header.revision, frame, generation, kind, value.into(), 1);
        session.take_and_acknowledge_delta();
        ok
    };
    let shows = |session: &Session, seen: &str| {
        let texts = &session.snapshot().tables().sides.texts;
        assert!(texts.values().any(|(_, text)| text == seen), "{seen}");
    };
    let moved = "2\n5\nhttps://example.com/b\n\nTitle\n\n\ndata:text/html,A\nB";
    assert!(report(&mut session, moved));
    shows(&session, "https://example.com/b Title backloading");
    // Another source, an unread event, an unknown event and a short report.
    for refused in [
        "2\n0\nurl\n\n\n\n\ndata:text/html,Old",
        "3\n0\nurl\n\n\n\n\ndata:text/html,A\nB",
        "9\n0\nurl\n\n\n\n\ndata:text/html,A\nB",
        "2\n0\nurl",
    ] {
        report(&mut session, refused);
        shows(&session, "https://example.com/b Title backloading");
    }
    report(
        &mut session,
        "4\n0\nurl\n\n\nAbortError\nstopLoading\ndata:text/html,A\nB",
    );
    shows(&session, "AbortError stopLoading");
}

#[cfg(all(exact_native, exact_android_frames))]
#[test]
fn a_tab_states_its_storage_and_answers_the_message_by_its_id() {
    let plan = contract::compile(
        r#"component App:
  state asked = ""
  state seen = ""
  action heard(e: FrameMessage):
    asked = e.id
    seen = e.origin + " " + e.data
  action answer:
    replyMessage(asked, "yes\né")
  view:
    column:
      button "Answer" press=answer
      text seen
      iframe id="tab" src="https://example.com/" partition="persist:work" height=200 messageOrigins="https://pay.example.com" message=heard
"#,
    )
    .unwrap();
    let mut session = open_with_kept(&Store::default(), &plan, None);
    let bytes = session.take_and_acknowledge_delta().unwrap();
    let at = bytes.windows(4).position(|tag| tag == b"EXWF").unwrap();
    let frame = u32::from_le_bytes(bytes[at + 4..at + 8].try_into().unwrap());
    assert_eq!(
        &bytes[at + 8..at + 68],
        b"\x41\x14\0\0\0https://example.com/\x04\0\0\0work\x17\0\0\0https://pay.example.com"
    );
    let hear = |session: &mut Session, value: &str| {
        let revision = session.snapshot().header.revision;
        let generation = session.snapshot().item(frame).unwrap().node.generation;
        let kind = exact_scene::NativeEvent::Message as u32;
        session.native_event(revision, frame, generation, kind, value.into(), 1);
    };
    let message = |source: &str| format!("{frame}.7\nhttps://pay.example.com\n{source}\npay\n12");
    // Another source and a short report change nothing.
    for refused in [&message("https://old.example.com/"), "short"] {
        hear(&mut session, refused);
        assert!(session.take_and_acknowledge_delta().is_none(), "{refused}");
    }
    hear(&mut session, &message("https://example.com/"));
    press(&mut session, 1);
    let shown = "https://pay.example.com pay\n12";
    let snapshot = session.snapshot();
    let tables = snapshot.tables();
    assert!(tables.sides.texts.values().any(|(_, text)| text == shown));
    drop(tables);
    let mut sent = Vec::new();
    while let Some(bytes) = session.take_and_acknowledge_delta() {
        sent.extend_from_slice(bytes.as_ref());
    }
    let at = sent.windows(4).position(|tag| tag == b"EXWR").unwrap();
    assert_eq!(sent[at + 4..at + 8], frame.to_le_bytes());
    assert_eq!(
        &sent[at + 8..at + 23],
        b"\x04\x07\0\0\0\x06\0\0\0yes\n\xc3\xa9"
    );
}

#[cfg(all(exact_native, exact_android_frames))]
#[test]
fn a_tab_hands_its_new_windows_to_the_app() {
    for (handler, opens) in [(" newwindow=asked", 1), ("", 0)] {
        let plan = contract::compile(&format!(
            r#"component App:
  state seen = ""
  action asked(e: FrameNewWindow):
    seen = e.disposition + " " + e.url
    navigate("second", e.url)
  view:
    column:
      text seen
      iframe id="tab" src="https://example.com/" partition="persist:work" height=200{handler}
      if seen != "":
        iframe id="second" src="https://example.com/" partition="persist:work" height=200
"#
        ))
        .unwrap();
        let mut session = open_with_kept(&Store::default(), &plan, None);
        let bytes = session.take_and_acknowledge_delta().unwrap();
        let at = bytes.windows(4).position(|tag| tag == b"EXWF").unwrap();
        let frame = u32::from_le_bytes(bytes[at + 4..at + 8].try_into().unwrap());
        assert_eq!(
            &bytes[at + 33..at + 46],
            [&b"\x04\0\0\0work\0\0\0\0"[..], &[opens]].concat()
        );
        let revision = session.snapshot().header.revision;
        let generation = session.snapshot().item(frame).unwrap().node.generation;
        let kind = exact_scene::NativeEvent::Navigate as u32;
        let lines = "5\n0\nhttps://example.com/\nhttps://b.example/\n\n\nforeground-tab\nhttps://example.com/";
        session.native_event(revision, frame, generation, kind, lines.into(), 1);
        let mut sent = Vec::new();
        while let Some(bytes) = session.take_and_acknowledge_delta() {
            sent.extend_from_slice(bytes.as_ref());
        }
        // The page in the new tab, and the command to it.
        let has = |tag: &[u8]| sent.windows(4).any(|four| four == tag);
        assert_eq!([has(b"EXWF"), has(b"EXWR")], [opens == 1; 2]);
        let tables = session.snapshot().tables();
        let shown = |(_, text): &(_, String)| text == "foreground-tab https://b.example/";
        assert_eq!(tables.sides.texts.values().any(shown), opens == 1);
    }
}

/// A partition follows the account of the app. A name that is none never becomes the app's storage.
#[cfg(all(exact_native, exact_android_frames))]
#[test]
fn a_partition_follows_its_computed_name() {
    let plan = contract::compile(
        r#"component App:
  state account = "ann"
  action next:
    account = (account == "ann" ? "bob" : "a b")
    clearStorageData("tab")
  view:
    column:
      button "Next" press=next
      iframe id="tab" src="https://example.com/" partition=`persist:${account}` height=200
"#,
    )
    .unwrap();
    let mut session = open_with_kept(&Store::default(), &plan, None);
    let sent = |session: &mut Session| {
        let mut bytes = Vec::new();
        while let Some(delta) = session.take_and_acknowledge_delta() {
            bytes.extend_from_slice(delta.as_ref());
        }
        [b"EXWF", b"EXWR"].map(|tag| {
            let at = bytes.windows(4).position(|four| four == tag);
            at.map_or(vec![], |at| bytes[at + 8..].to_vec())
        })
    };
    let page = |name: &str| {
        let texts = ["https://example.com/", name, ""];
        let texts =
            texts.map(|text| [&(text.len() as u32).to_le_bytes()[..], text.as_bytes()].concat());
        [&b"\x41"[..], &texts.concat()].concat()
    };
    assert!(sent(&mut session)[0].starts_with(&page("ann")));
    for name in ["bob", "?"] {
        press(&mut session, 1);
        let [shown, asked] = sent(&mut session);
        assert!(shown.starts_with(&page(name)), "{name}");
        assert!(asked.starts_with(b"\x05\0\0\0\0\0\0\0\0"));
    }
}

#[cfg(all(exact_native, exact_android_frames))]
#[test]
fn a_reply_to_anything_but_a_mounted_page_reaches_nobody() {
    // No node, the button, a number that Android cannot hold, and no number.
    for id in ["0.1", "2.1", "3000000000.1", "tab.1"] {
        let plan = contract::compile(&format!(
            r#"component App:
  action answer:
    replyMessage("{id}", "yes")
  view:
    column:
      button "Answer" press=answer
      iframe id="tab" src="https://example.com/" height=200 partition="persist:work"
"#
        ))
        .unwrap();
        let mut session = open_with_kept(&Store::default(), &plan, None);
        press(&mut session, 1);
        while let Some(bytes) = session.take_and_acknowledge_delta() {
            assert!(!bytes.windows(4).any(|w| w == b"EXWR"), "{id}");
        }
    }
}

#[cfg(all(exact_native, exact_android_frames))]
#[test]
fn a_command_to_an_iframe_that_left_reaches_nobody() {
    let plan = contract::compile(
        r#"component App:
  state open = true
  action drop:
    open = false
    stopLoading("tab")
  view:
    column:
      button "Drop" press=drop
      if open:
        iframe id="tab" src="data:text/html,Hello" height=200
"#,
    )
    .unwrap();
    let mut session = open_with_kept(&Store::default(), &plan, None);
    press(&mut session, 1);
    while let Some(bytes) = session.take_and_acknowledge_delta() {
        assert!(!bytes.windows(4).any(|w| w == b"EXWR"));
    }
}

#[cfg(all(exact_native, exact_android_frames, exact_dialogs))]
#[test]
fn iframe_reload_waits_for_the_dialog_and_a_refused_turn_drops_it() {
    let plan = contract::compile(
        r#"component App:
  action refresh:
    reload("tab")
    showModal("notice")
  view:
    column:
      button "Refresh" press=refresh
      iframe id="tab" src="data:text/html,Hello" height=200
      dialog id="notice":
        text "Notice"
"#,
    )
    .unwrap();
    for refuse in [true, false] {
        let mut session = open_with_kept(&Store::default(), &plan, None);
        press(&mut session, 1);
        let reloads = |b: &[u8]| b.windows(4).filter(|&tag| tag == b"EXWR").count();
        assert_eq!(reloads(session.take_delta().unwrap()), 0);
        if refuse {
            assert!(session.rollback_failed_take());
        } else {
            assert!(session.acknowledge_in_flight());
        }
        assert_eq!(
            reloads(&session.take_and_acknowledge_delta().unwrap()),
            usize::from(!refuse)
        );
    }
}

#[cfg(all(not(exact_native), exact_android_frames, exact_field_commands))]
#[test]
fn iframe_reload_with_a_dynamic_non_frame_target_does_not_enter_the_field_tail() {
    let plan = contract::compile(
        r#"component App:
  state name = "tab"
  action go:
    reload(name)
  view:
    column id="tab":
      button "Refresh" press=go
"#,
    )
    .unwrap();
    let mut session = open_with_kept(&Store::default(), &plan, None);
    press(&mut session, 1);
    session.take_and_acknowledge_delta();
    assert!(session.take_delta().is_none());
}

#[cfg(all(exact_native, exact_android_frames))]
#[test]
fn a_frame_takes_the_height_of_its_document_and_keeps_its_cap() {
    let plan = contract::compile(
        r#"component App:
  view:
    column:
      iframe src="data:text/html,A\nB" width=200 frame-sizing="content-height" max-height=300
      iframe src="data:text/html,C" width=200 frame-sizing="auto"
"#,
    )
    .unwrap();
    let mut session = open_with_kept(&Store::default(), &plan, None);
    let bytes = session.take_and_acknowledge_delta().unwrap();
    let frames: Vec<_> = bytes
        .windows(9)
        .filter(|w| w.starts_with(b"EXWF"))
        .map(|w| (u32::from_le_bytes(w[4..8].try_into().unwrap()), w[8]))
        .collect();
    let [(fits, 128), (plain, 0)] = frames[..] else {
        panic!("{frames:?}")
    };
    let height = |session: &Session, id| session.snapshot().item(id).unwrap().node.height;
    let report = |session: &mut Session, value: &str| {
        let header = session.snapshot().header;
        let generation = session.snapshot().item(fits).unwrap().node.generation;
        let kind = exact_scene::NativeEvent::IntrinsicSize as u32;
        session.native_event(header.revision, fits, generation, kind, value.into(), 1);
        session.take_and_acknowledge_delta();
    };
    assert_eq!(height(&session, fits), 150.);
    report(&mut session, "200.0\n240.5\ndata:text/html,A\nB");
    assert_eq!(height(&session, fits), 240.5);
    // Another source, another width, a height that is no number and a short report.
    for refused in [
        "200.0\n90.0\ndata:text/html,A",
        "180.0\n90.0\ndata:text/html,A\nB",
        "200.0\nNaN\ndata:text/html,A\nB",
        "200.0\n90.0",
    ] {
        report(&mut session, refused);
        assert_eq!(height(&session, fits), 240.5, "{refused}");
    }
    report(&mut session, "200.0\n480.0\ndata:text/html,A\nB");
    assert_eq!(height(&session, fits), 300.);
    assert_eq!(height(&session, plain), 150.);
}
