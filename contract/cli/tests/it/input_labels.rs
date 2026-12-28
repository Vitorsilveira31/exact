//! The names that Voice Control takes for a button (LLP 1172.015 E3).

const PLAYER: &str = r#"component App:
  state playing = false
  action toggle:
    playing = !playing
  view:
    column:
      button "Play Japanese pronunciation" press=toggle -exact-input-labels=(playing ? ["Stop"] : ["Play Japanese pronunciation", "Listen", "Replay"])
"#;

#[test]
fn only_apple_hosts_take_other_spoken_names() {
    let path = std::path::Path::new("app.contract");
    let (plan, map) = contract::compile_path_source_mapped(path, PLAYER).unwrap();
    let mut session = contract::CompileSession::new();
    session.set_contract_overlay(path, PLAYER);
    for &host in contract::MODULE_TARGETS {
        let built = contract::check_plan_target(&plan, host, Some(&map), path);
        let saved = contract::check_plan_target(&plan, host, None, path);
        let checked = session.check_target(path, Some(host), &mut Default::default());
        if matches!(host, "ios" | "macos") {
            built.unwrap();
            saved.unwrap();
            checked.unwrap();
            continue;
        }
        let refusal = &checked.err().unwrap()[0];
        assert_eq!(refusal.span.line, 7);
        assert!(refusal.message.contains("keep one concise `aria-label`"));
        assert_eq!(saved.unwrap_err()[0].message, refusal.message);
        assert_eq!(built.unwrap_err()[0].message, refusal.message);
    }
}

#[test]
fn the_names_are_a_list_on_a_button() {
    let button = "button \"Play\" press=toggle";
    let list = "-exact-input-labels=[\"Play\", \"Listen\"]";
    let app = |line: &str| {
        let start = PLAYER.find("button ").unwrap();
        contract::compile(&format!("{}{line}\n", &PLAYER[..start]))
    };
    app(&format!("{button} {list}")).unwrap();
    app(&format!("{button} -exact-input-labels=[]")).unwrap();
    for (line, remedy) in [
        (
            format!("{button} -exact-input-labels=\"Listen, now\""),
            "Write `-exact-input-labels=[\"Listen, now\"]`",
        ),
        (
            format!("{button} -exact-input-labels=[1, 2]"),
            "takes a list of names",
        ),
        (
            format!("{button} accessibilityInputLabels=[\"Listen\"]"),
            "`-exact-input-labels`",
        ),
        (format!("text \"Play\" {list}"), "Move it to the `button`"),
    ] {
        let error = app(&line).unwrap_err().to_string();
        assert!(error.contains(remedy), "{line}: {error}");
    }
}

#[test]
fn only_ios_offers_a_rotor_on_mounted_keyed_rows() {
    let source = include_str!("../../../../apps/apple-list/a-rotor.contract");
    let path = std::path::Path::new("app.contract");
    let (plan, map) = contract::compile_path_source_mapped(path, source).unwrap();
    for &host in contract::MODULE_TARGETS {
        let result = contract::check_plan_target(&plan, host, Some(&map), path);
        if host == "ios" {
            result.unwrap();
        } else {
            assert!(result.unwrap_err()[0]
                .message
                .contains("Remove `-exact-rotor`"));
        }
    }
    for (from, to) in [
        ("list id", "column id"),
        ("list id", "list virtualized=true id"),
        ("Missed answers", " "),
        ("keys=missedIds", "name=missedIds"),
        ("Rotor(", "Other("),
    ] {
        let refusal = contract::compile(&source.replace(from, to)).unwrap_err();
        assert!(refusal.to_string().contains("-exact-rotor"), "{refusal}");
    }
    let keys = |value: &str| source.replace("keys=missedIds", &format!("keys={value}"));
    contract::compile(&keys("[]")).unwrap();
    for invalid in [
        keys("[1]"),
        keys("\"A\""),
        keys("false"),
        source.replace("key=row:", "key=1:"),
        keys("[1]").replace("key=row:", "key=1:"),
    ] {
        let refusal = contract::compile(&invalid).unwrap_err().to_string();
        assert!(
            refusal.contains("Give `-exact-rotor`") && refusal.contains("string"),
            "{refusal}"
        );
    }
}
