//! A box whose empty space moves the window (LLP 1252).

const PLAYER: &str = r#"component App:
  state locked = false
  action lock:
    locked = true
  view:
    main:
      column app-region=(locked ? "no-drag" : "drag"):
        row app-region="no-drag":
          text "Wave"
"#;

#[test]
fn hosts_that_move_a_window_by_its_title_bar_alone_refuse_the_property() {
    super::speak_as::check_hosts(PLAYER, 7, "Remove `app-region`");
}

#[test]
fn app_region_takes_the_words_of_css_on_a_box() {
    for (from, to, says) in [
        (
            r#""no-drag":"#,
            r#""move":"#,
            r#"`app-region` takes "drag" or "no-drag""#,
        ),
        (
            r#"text "Wave""#,
            r#"text "Wave" app-region="drag""#,
            "around `text`",
        ),
        (
            r#"text "Wave""#,
            r#"button "Play" app-region="no-drag""#,
            "around `button`",
        ),
        (
            r#"text "Wave""#,
            "dialog app-region=\"drag\":\n            text \"Wave\"",
            "around `dialog`",
        ),
        (
            "row app-region=\"no-drag\":",
            "label app-region=\"no-drag\":\n          input type=\"checkbox\"",
            "around `label`",
        ),
        (
            "row app-region",
            "row press=lock app-region",
            "around `row`",
        ),
        ("row app-region", "row -webkit-app-region", "`app-region`"),
    ] {
        let source = PLAYER.replacen(from, to, 1);
        assert_ne!(source, PLAYER, "{from}");
        let error = contract::compile(&source).unwrap_err().to_string();
        assert!(error.contains(says), "{to}: {error}");
    }
}

#[test]
fn only_macos_buttons_can_decline_the_activation_click() {
    let source = r#"component App:
  state count = 0
  action grade:
    count = count + 1
  view:
    button "Good" press=grade -exact-accepts-first-click=false
"#;
    super::speak_as::check_hosts_of(
        (&["macos"], "macOS entry"),
        source,
        6,
        "Remove `-exact-accepts-first-click`",
    );
    let text = source.replace("button \"Good\" press=grade", "text \"Good\"");
    let error = contract::compile(&text).unwrap_err().to_string();
    assert!(error.contains("on a `button`"), "{error}");
}

#[test]
fn native_buttons_refuse_first_click_policy() {
    for (place, view) in [
        (
            "toolbar",
            r#"main navigationKey="home":
      column navigationKey="home":
        header:
          text "Review" role="heading"
          button "Good" press=grade POLICY"#,
        ),
        (
            "alert",
            r#"column:
      button "Ask" commandfor="ask" command="show-modal"
      dialog id="ask" role="alertdialog" aria-label="Grade?":
        button "Good" press=grade commandfor="ask" command="close" POLICY"#,
        ),
    ] {
        let source = format!("component App:\n  state count = 0\n  action grade:\n    count = count + 1\n  view:\n    {view}\n");
        contract::compile(&source.replace("POLICY", "")).unwrap();
        let source = source.replace("POLICY", "-exact-accepts-first-click=false");
        if place == "toolbar" {
            contract::compile(&source.replace("header:", r#"header appearance="none":"#)).unwrap();
        }
        let message = contract::compile(&source).unwrap_err().to_string();
        assert!(
            message.contains(place) && message.contains("-exact-accepts-first-click"),
            "{message}"
        );
    }
}
