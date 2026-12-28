//! An `input` names suggestions in a `datalist` (LLP 1258.001 D1).

const GOAL: &str = r#"component App:
  state goal = 15
  view:
    column:
      input type="range" min=5 max=25 step=5 list="goals" bind=goal aria-label="Minutes"
      datalist id="goals":
        option "5" value="5"
        option "15" value="15" disabled=true
        for n in ["20", "25"] key=n:
          option n value=n
"#;

const FRUIT: &str = r#"component App:
  state fruit = ""
  view:
    column:
      input list="fruits" bind=fruit aria-label="Fruit"
      datalist id="fruits":
        option "Apple"
        option "Pear" value="pear"
"#;

/// A field of `kind` that can hold `value`, with that value as its suggestion.
fn chosen(kind: &str, value: &str) -> String {
    FRUIT
        .replace("input list", &format!("input type=\"{kind}\" list"))
        .replace("bind=fruit", "value=fruit")
        .replace("\"Apple\"", &format!("value=\"{value}\""))
        .replace("fruit = \"\"", &format!("fruit = \"{value}\""))
}

#[test]
fn a_host_without_suggestions_refuses_the_list_by_name() {
    let path = std::path::Path::new("app.contract");
    let button = "show a `button` for each suggestion";
    let [day, time, moment, ink] = [
        ("date", "2026-12-24"),
        ("time", "09:00"),
        ("datetime-local", "2026-12-24T09:00"),
        ("color", "#112233"),
    ]
    .map(|(kind, value)| chosen(kind, value));
    for (source, hosts, instead) in [
        (
            GOAL,
            &["web", "linux", "windows", "ios", "macos"][..],
            "the slider moves by `step`",
        ),
        (FRUIT, &["web", "ios", "macos"][..], button),
        (&day, &["web", "ios"][..], button),
        (&time, &["web"][..], button),
        (&moment, &["web"][..], button),
        (&ink, &["web"][..], button),
    ] {
        let (plan, map) = contract::compile_path_source_mapped(path, source).unwrap();
        for host in contract::MODULE_TARGETS {
            let built = contract::check_plan_target(&plan, host, Some(&map), path);
            let saved = contract::check_plan_target(&plan, host, None, path);
            if hosts.contains(host) {
                built.unwrap();
                saved.unwrap();
                continue;
            }
            let refusal = &built.unwrap_err()[0];
            assert_eq!(refusal.span.line, 5);
            let message = &refusal.message;
            assert!(message.starts_with(&format!("`{host}`")), "{message}");
            assert!(message.contains("Remove `list`") && message.contains(instead));
            assert_eq!(saved.unwrap_err()[0].message, *message);
        }
    }
}

#[test]
fn a_list_names_one_datalist_of_its_component() {
    let refused = |source: &str, from: &str, to: &str, says: &str| {
        assert!(source.contains(from), "{from}");
        let error = contract::compile(&source.replace(from, to)).unwrap_err();
        assert!(error.to_string().contains(says), "{to}: {error}");
    };
    let list = r#"list="goals""#;
    for (from, to, says) in [
        (list, r#"list="goal""#, "no `datalist` has `id=\"goal\"`"),
        (
            list,
            r#"list="goals more""#,
            "the literal id of one `datalist`",
        ),
        (
            list,
            "list=`goals${goal}`",
            "the literal id of one `datalist`",
        ),
        (
            r#"datalist id="goals""#,
            r#"select id="goals""#,
            "no `datalist` has",
        ),
        (
            r#"datalist id="goals""#,
            r#"datalist id="goals" gap=4"#,
            "takes no `gap`",
        ),
        (
            r#"option "5" value="5""#,
            r#"text "5""#,
            "a `datalist` holds `option`s",
        ),
        (
            r#"value="5""#,
            r#"value="5" selected=true"#,
            "takes no `selected`",
        ),
        (
            r#"type="range""#,
            r#"type="range" appearance="-exact-stepper""#,
            "no track to mark",
        ),
        (
            r#"type="range" min=5 max=25 step=5 list="goals" bind=goal"#,
            r#"type="checkbox" list="goals""#,
            "not on `type=\"checkbox\"`",
        ),
    ] {
        refused(GOAL, from, to, says);
    }
    let unused = GOAL.replace(" list=\"goals\"", "");
    let named = r#"datalist id="goals""#;
    refused(&unused, named, "datalist", "needs a literal `id`");
    let bound = r#"input list="fruits" bind=fruit"#;
    refused(
        FRUIT,
        bound,
        r#"input type=(fruit == "" ? "text" : "password") list="missing""#,
        "not on `type=\"password\"`",
    );
    for kind in ["checkbox", "hidden", "PASSWORD"] {
        for list in ["fruits", "missing"] {
            let typed = format!(r#"input type="{kind}" list="{list}""#);
            refused(FRUIT, bound, &typed, &format!("not on `type=\"{kind}\"`"));
        }
    }
    let area = r#"textarea list="fruits" bind=fruit"#;
    refused(
        FRUIT,
        bound,
        area,
        "`list` names the `datalist` of an `input`",
    );
}

#[test]
fn two_datalists_with_one_id_never_stand_together() {
    let list = |indent: &str, name: &str| {
        format!("{indent}datalist id=\"fruits\":\n{indent}  option \"{name}\"\n")
    };
    let source = |lists: &str| {
        let (field, _) = FRUIT.split_once("      datalist").unwrap();
        format!("{field}{lists}")
    };
    let [inner, plum] = [list("        ", "Pear"), list("        ", "Plum")];
    let fruit = "      if fruit == \"\":\n";
    for lists in [
        list("      ", "Pear") + &list("      ", "Plum"),
        format!("{fruit}{inner}") + &list("      ", "Plum"),
        format!("{fruit}{inner}      if fruit != \"\":\n{plum}"),
    ] {
        let error = contract::compile(&source(&lists)).unwrap_err();
        assert_eq!(error.span.line, 5, "{lists}");
        let says = "two datalists can have that id at once. Give each its own id.";
        assert!(error.to_string().contains(says), "{lists}: {error}");
    }
    contract::compile(&source(&format!("{fruit}{inner}      else:\n{plum}"))).unwrap();
}

#[test]
fn a_suggestion_needs_only_a_value() {
    let written = r#"option "5" value="5""#;
    contract::compile(&GOAL.replace(written, r#"option value="5""#)).unwrap();
    let error = contract::compile(&GOAL.replace(written, "option")).unwrap_err();
    assert!(error.to_string().contains("`value`"), "{error}");
}

#[test]
fn only_ios_can_limit_dates_to_the_list() {
    let source = r#"component App:
  state day = "2026-03-08"
  state history: string[] = ["2026-03-08", "2026-03-12"]
  view:
    column:
      input type="date" list="days" -exact-list-only=true bind=day aria-label="Day"
      datalist id="days":
        for d in history key=d:
          option value=d
"#;
    let path = std::path::Path::new("app.contract");
    let (plan, map) = contract::compile_path_source_mapped(path, source).unwrap();
    assert!(contract::unheeded_uses(&plan, "ios").is_empty());
    for host in contract::MODULE_TARGETS {
        for sites in [Some(&map), None] {
            let result = contract::check_plan_target(&plan, host, sites, path);
            if *host == "ios" {
                result.unwrap();
            } else {
                assert!(
                    result
                        .unwrap_err()
                        .iter()
                        .any(|e| e.message.contains("Remove `-exact-list-only`")),
                    "{host}"
                );
            }
        }
    }
    for invalid in [
        source.replace(r#"list="days""#, ""),
        source.replace(r#"type="date""#, r#"type="time""#),
        source.replace("only=true", r#"only="true""#),
    ] {
        let error = contract::compile(&invalid).unwrap_err();
        assert!(error.to_string().contains("-exact-list-only"), "{error}");
    }
}

#[test]
fn only_ios_binds_multiple_dates() {
    let source = r#"component App:
  state days: string[] = []
  view:
    input type="date" multiple=true bind=days aria-label="Days off" height=360
"#;
    let path = std::path::Path::new("app.contract");
    let (plan, map) = contract::compile_path_source_mapped(path, source).unwrap();
    for host in contract::MODULE_TARGETS {
        for sites in [Some(&map), None] {
            let result = contract::check_plan_target(&plan, host, sites, path);
            if *host == "ios" {
                result.unwrap();
            } else {
                assert!(
                    result
                        .unwrap_err()
                        .iter()
                        .any(|e| e.message.contains("Remove `multiple`")),
                    "{host}"
                );
            }
        }
    }
    let explicit = source
        .replace(
            "  view:",
            "  action choose(next: string[]):\n    days = next\n  view:",
        )
        .replace("bind=days", "value=days change=choose");
    contract::compile(&explicit).unwrap();
    for source in [source, explicit.as_str()] {
        let bare = source.replace("multiple=true", "multiple");
        let plan = contract::compile(&bare).unwrap();
        assert!(exact_core_plan::multiple_dates(&plan), "{bare}");
    }
    contract::compile(&explicit.replace("value=days", "value=[]")).unwrap();
    for (value, given) in [("\"2026-03-08\"", "string"), ("[1, 2]", "number[]")] {
        let invalid = explicit.replace("value=days", &format!("value={value}"));
        let error = contract::compile(&invalid).unwrap_err().to_string();
        assert!(
            error.contains(&format!("is a `string[]` of days, given `{given}`")),
            "{error}"
        );
    }
    for invalid in [
        source.replace("multiple=true", "multiple=false"),
        source.replace("multiple=true", "multiple multiple=false"),
        source.replace("multiple=true", "multiple=true list=\"marked\""),
        source.replace("string[] = []", "string = \"\""),
    ] {
        assert!(contract::compile(&invalid).is_err(), "{invalid}");
    }
}

#[test]
fn a_markdown_link_that_cannot_be_pressed_is_named_on_ios_and_macos() {
    let on = "user-select=\"text\" data-markdown-links=\"true\"";
    let written = "\"Read [it](https://example.org/).\"";
    let dir = std::env::temp_dir().join(format!("exact-dead-links-{}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    std::fs::write(
        dir.join("app.json"),
        r#"{"app":{"id":"org.example.read","name":"Read"},"data":["markdown-links"]}"#,
    )
    .unwrap();
    let warnings = |text: &str, rows: &str, host: &str| {
        let source = format!(
            "component App:\n  state body = \"\"\n  action go:\n    body = body + \"!\"\n  view:\n    column:\n      button \"Go\" press=go\n      text {text} {rows}\n"
        );
        let path = dir.join("app.contract");
        let (plan, _) = contract::compile_path_source_mapped(&path, &source)
            .unwrap_or_else(|e| panic!("{e:?}"));
        contract::unheeded_uses(&plan, host).len()
    };
    let markdown = "markup=\"markdown\"";
    for host in ["ios", "macos"] {
        for (text, rows, expected) in [
            (written, "", 1),
            ("(body + \" [it](https://example.org/)\")", "", 1),
            (written, on, 0),
            // It asks for links and is not selectable, so none can be pressed.
            ("body", "data-markdown-links=\"true\"", 1),
            ("body", on, 0),
            // What a state holds is not known, and a path is no web link.
            ("body", "", 0),
            ("\"See [it](who:1)\"", "", 0),
        ] {
            let found = warnings(text, &format!("{markdown} {rows}"), host);
            assert_eq!(found, expected, "{host}: {text} {rows}");
        }
        assert_eq!(warnings(written, "", host), 0, "plain text");
    }
    assert_eq!(warnings(written, markdown, "android"), 0);
    std::fs::remove_dir_all(dir).unwrap();
}
