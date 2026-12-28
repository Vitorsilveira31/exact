//! Offer a description list as the details of an element (LLP 1114.008).

const CARD: &str = r#"component App:
  state seen = 12
  view:
    column:
      column role="group" a11y-merge=true aria-details="history":
        text "Cat"
        dl id="history":
          dt:
            text "Seen"
          dd:
            text `${seen} times`
"#;

#[test]
fn hosts_without_element_details_refuse_the_attribute() {
    let hosts = (
        &["web", "ios", "macos", "linux"][..],
        "iOS, macOS, Linux or web entry",
    );
    super::speak_as::check_hosts_of(hosts, CARD, 5, "Remove `aria-details`");
}

#[test]
fn details_are_lists_of_the_same_component_and_row() {
    let rows = r#"component App:
  view:
    column:
      for word in ["cat", "dog"] key=word:
        view:
          text word aria-details="history"
          dl id="history":
            for year in [2025, 2026] key=year:
              dt:
                text `${year}`
              dd:
                text "Read"
"#;
    contract::compile(rows).unwrap();
    contract::compile(&rows.replace("text word", "button word")).unwrap();
    let detail = "aria-details=\"history\"";
    for (from, to, says) in [
        (detail, "aria-details=\"other\"", "names `other`, and no `dl` has"),
        (detail, "aria-details=\"\"", "one or more literal list ids"),
        ("dl id=\"history\"", "dl id=\"other\"", "names `history`"),
        ("text word aria", "view aria", "does not stop on this element"),
        ("text word aria", "column role=\"group\" aria-label=word aria", "a11y-merge=true"),
        (
            "        view:\n          text word aria-details=\"history\"\n",
            "        text word\n      text \"All\" aria-details=\"history\"\n      for word in [\"cow\"] key=word:\n        view:\n",
            "share the row",
        ),
    ] {
        let source = rows.replacen(from, to, 1);
        assert_ne!(source, rows, "{from}");
        let error = contract::compile(&source).unwrap_err().to_string();
        assert!(error.contains(says), "{to}: {error}");
    }
}
