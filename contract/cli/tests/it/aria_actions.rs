//! Offer other buttons' presses on an element (LLP 1114.008).

const PLAYER: &str = r#"component App:
  state playing = false
  action play:
    playing = !playing
  view:
    column:
      text "Example sentence" aria-actions="listen"
      button "Listen" id="listen" press=play
      text (playing ? "Playing" : "Paused")
"#;

#[test]
fn hosts_without_element_actions_refuse_the_attribute() {
    let path = std::path::Path::new("app.contract");
    let (plan, map) = contract::compile_path_source_mapped(path, PLAYER).unwrap();
    let mut session = contract::CompileSession::new();
    session.set_contract_overlay(path, PLAYER);
    for &host in contract::MODULE_TARGETS {
        let built = contract::check_plan_target(&plan, host, Some(&map), path);
        let saved = contract::check_plan_target(&plan, host, None, path);
        let checked = session.check_target(path, Some(host), &mut Default::default());
        if matches!(host, "web" | "ios" | "macos" | "android") {
            built.unwrap();
            saved.unwrap();
            checked.unwrap();
            continue;
        }
        let refusal = &checked.err().unwrap()[0];
        assert_eq!(refusal.span.line, 7);
        assert!(
            refusal.message.contains("Remove `aria-actions`"),
            "{refusal}"
        );
        assert_eq!(saved.unwrap_err()[0].message, refusal.message);
        assert_eq!(built.unwrap_err()[0].message, refusal.message);
    }
}

#[test]
fn every_named_button_presses_and_shares_the_component_and_row() {
    let rows = r#"component App:
  state plays = 0
  action play:
    plays = plays + 1
  view:
    column:
      for label in ["a", "b"] key=label:
        Row(label=label)
      for label in ["c", "d"] key=label:
        view:
          text label aria-actions="listen share"
          if label == "c":
            button "Listen" id="listen" press=play
          else:
            button "Listen again" id="listen" press=play
          button "Share" id="share" press=play
component Row(label: string):
  state plays = 0
  action play:
    plays = plays + 1
  view:
    column:
      text label aria-actions="play"
      button "Play" id="play" press=play
"#;
    contract::compile(rows).unwrap();
    contract::compile(&PLAYER.replace(
        "text \"Example sentence\"",
        "view role=\"spinbutton\" aria-label=\"Speed\" aria-valuenow=1",
    ))
    .unwrap();

    let button = "button \"Listen\" id=\"listen\" press=play";
    for (from, to, says) in [
        ("=\"listen\"\n", "=\"other\"\n", "names `other`"),
        ("=\"listen\"\n", "=\"\"\n", "one or more literal button ids"),
        (
            "aria-actions=\"listen\"",
            "aria-actions=(playing ? \"listen\" : \"listen\")",
            "one or more literal button ids",
        ),
        (button, "button \"Listen\" id=\"listen\"", "names `listen`"),
        (button, "text \"Listen\" id=\"listen\"", "names `listen`"),
        (
            button,
            "button \"A\" id=\"listen\" press=play\n      button \"B\" id=\"listen\" press=play",
            "two buttons",
        ),
        (
            button,
            "for label in [\"a\", \"b\"] key=label:\n        button label id=\"listen\" press=play",
            "share the row",
        ),
        (
            "text \"Example sentence\"",
            "column",
            "does not stop on this element",
        ),
    ] {
        let source = PLAYER.replacen(from, to, 1);
        assert_ne!(source, PLAYER, "{from}");
        let error = contract::compile(&source).unwrap_err().to_string();
        assert!(error.contains(says), "{to}: {error}");
    }
}
