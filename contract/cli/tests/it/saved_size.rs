//! Warnings for a state that can outgrow its settings or window record.

/// What is said about a root state `kept` that starts as `declared`.
fn said(declared: &str) -> Vec<String> {
    let source = format!(
        r#"type Entry = {{ id: string, text: string, tags: string[4], at: number }}
type Mark = {{ x: number, on: bool, kind: enum<"a", "b"> }}
component App:
  state kept: {declared}
  view:
    text "Log"
"#
    );
    let (result, warnings) = contract::compile_warned(&source);
    result.unwrap_or_else(|e| panic!("{e}\n{source}"));
    let named = warnings.into_iter().filter(|w| w.id == "lower-saved-size");
    named
        .map(|w| {
            assert_eq!(w.span.line, 4);
            w.message
        })
        .collect()
}

#[test]
fn a_list_of_records_that_outgrows_what_is_saved_is_named() {
    let limits = "A device saves at most 256 KiB of a `persist` state, counted as JSON, and a browser 65,536 characters.";
    for (declared, cause) in [
        (
            "Entry[] = [] persist",
            "nothing limits how many records `kept` holds. ",
        ),
        (
            "Entry[]? = none persist",
            "nothing limits how many records `kept` holds. ",
        ),
        (
            "Entry[4000] = [] persist",
            "with 32 characters in each text, `kept` takes 840 KiB when it is full. ",
        ),
    ] {
        let said = said(declared);
        let [message] = &said[..] else {
            panic!("{declared}: {said:?}");
        };
        assert!(
            message.starts_with(&format!("{cause}{limits}")),
            "{message}"
        );
    }
}

#[test]
fn what_fits_and_what_is_not_kept_is_quiet() {
    for declared in [
        "Entry[] = []",
        "Entry[200] = [] persist",
        "Mark[20000] = [] persist",
        "string[] = [] persist",
        "string = \"\" persist",
    ] {
        assert_eq!(said(declared), Vec::<String>::new(), "{declared}");
    }
}

#[test]
fn window_values_share_a_smaller_record() {
    assert!(said("string[10] = [] restore").is_empty());
    for count in [500, 10000] {
        let messages = said(&format!("string[{count}] = [] restore"));
        let [message] = messages.as_slice() else {
            panic!("{messages:?}");
        };
        assert!(
            message.contains("16 KiB") && message.contains("`restore`"),
            "{message}"
        );
        assert!(!message.contains("persist"), "{message}");
    }
}

#[test]
fn window_restoration_needs_no_settings_store() {
    let source = r#"app App uses []
component App:
  state selection = "" restore
  view:
    text selection
"#;
    contract::compile(source).unwrap();
}
