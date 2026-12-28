//! `select multiple`: what it takes, and the hosts that refuse it.

const APP: &str = r#"component App:
  state deck = true
  state verbs = false
  action choose(ids: string[]):
    deck = ids.includes("deck")
    verbs = ids.includes("verbs")
  view:
    column:
      select multiple change=choose aria-label="Filters":
        option "Study" value="deck" selected=deck
        option "Study" value="verbs" selected=verbs
"#;

#[test]
fn only_the_web_takes_a_multiple_select() {
    let dir = std::env::temp_dir().join(format!("exact-multiple-select-{}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    let path = dir.join("app.contract");
    std::fs::write(&path, APP).unwrap();
    contract::compile_path_ported_for_target(&path, "web").unwrap();
    for host in ["ios", "macos", "android", "linux", "windows"] {
        let errors = contract::compile_path_ported_for_target(&path, host)
            .err()
            .unwrap_or_else(|| panic!("{host} took a multiple select"));
        assert_eq!((errors[0].span.line, errors[0].span.col), (9, 14));
        assert!(
            errors[0]
                .message
                .contains("`select multiple` works only on the web")
                && errors[0]
                    .message
                    .contains(r#"`input type="checkbox" switch`"#),
            "{errors:?}"
        );
    }
    std::fs::remove_dir_all(dir).unwrap();
}

#[test]
fn a_multiple_select_refuses_what_would_hide_a_choice() {
    contract::compile(APP).unwrap();
    let call = "select(multiple, change=choose, aria-label=\"Filters\"):";
    let parens = APP.replace(
        r#"select multiple change=choose aria-label="Filters":"#,
        call,
    );
    assert_ne!(parens, APP);
    contract::compile(&parens).unwrap();
    let twice = parens.replace("(multiple,", "(multiple, multiple,");
    let error = format!("{:?}", contract::compile(&twice).err());
    assert!(error.contains("`multiple` appears twice"), "{error}");
    // The word is HTML's, whatever a state of that name holds.
    contract::compile(&APP.replace("  state deck", "  state multiple = 1\n  state deck")).unwrap();
    for (from, to, fix) in [
        (
            "multiple change",
            "multiple=deck change",
            "is the bare word",
        ),
        (
            "change=choose",
            r#"value="deck" change=choose"#,
            "takes no `value`",
        ),
        ("change=choose", "input=choose", "takes no `input`"),
        ("change=choose ", "", "needs `change=`"),
        ("change=choose", "bind=deck", "`selected=` on each `option`"),
        (" selected=verbs", "", "needs `selected=`"),
        (r#"value="verbs""#, r#"value="deck""#, "have the value"),
        ("ids: string[]", "ids: string", "string[]"),
        (
            "multiple change=choose",
            r#"value="deck""#,
            "of `select multiple`",
        ),
        ("selected=deck", r#"selected="deck""#, "selected"),
    ] {
        let source = APP.replacen(from, to, 1);
        assert_ne!(source, APP);
        let error = contract::compile(&source)
            .err()
            .unwrap_or_else(|| panic!("compiled {to}"));
        assert!(format!("{error:?}").contains(fix), "{to}: {error:?}");
    }
    // Every group of a select shows at once.
    let grouped = |value: &str| {
        format!(
            "{APP}        optgroup label=\"More\":\n          option \"Study\" value=\"{value}\" selected=deck\n"
        )
    };
    contract::compile(&grouped("nouns")).unwrap();
    let error = format!("{:?}", contract::compile(&grouped("deck")).err());
    assert!(error.contains("have the value"), "{error}");
    // Two arms of a condition never show together.
    let arms = APP.replace(
        "        option \"Study\" value=\"verbs\"",
        "        if deck:\n          option \"Verbs\" value=\"verbs\" selected=true\n        else:\n          option \"Study\" value=\"verbs\"",
    );
    contract::compile(&arms).unwrap();
    // What is around a condition shows with either arm, wherever it is written.
    let beside = arms.replacen("value=\"deck\"", "value=\"verbs\"", 1);
    // Without a `value`, HTML reads runs of spaces in the text as one.
    let spaces = APP
        .replace("\"Study\" value=\"deck\"", "\"Old  words\"")
        .replace("\"Study\" value=\"verbs\"", "\"Old words\"");
    for source in [beside, spaces] {
        let error = format!("{:?}", contract::compile(&source).err());
        assert!(error.contains("have the value"), "{error}");
    }
}
