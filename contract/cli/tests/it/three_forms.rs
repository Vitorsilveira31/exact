//! LLP 1116.017: the three forms the compiler accepts, each compiled to the
//! plan of the form it means, byte for byte.

fn same(written: &str, means: &str) {
    let a = contract::compile(written).unwrap_or_else(|e| panic!("{e}\n{written}"));
    let b = contract::compile(means).unwrap_or_else(|e| panic!("{e}\n{means}"));
    assert_eq!(a.encode(), b.encode(), "\n{written}\nis not\n{means}");
}

fn view(lines: &str) -> String {
    let body: String = lines.lines().map(|l| format!("      {l}\n")).collect();
    format!("component App\n  state on = true\n  state busy = false\n  view\n    column\n{body}")
}

#[test]
fn h1_to_h6_are_headings_of_their_level() {
    for level in 1..=6 {
        same(
            &view(&format!("h{level} \"Recipes\" testId=\"title\"")),
            &view(&format!(
                "text \"Recipes\" testId=\"title\" role=\"heading\" aria-level={level}"
            )),
        );
    }
    let e = contract::compile(&view("h2 \"Recipes\" aria-level=3")).unwrap_err();
    assert_eq!(e.id, "syntax-heading-level", "{e}");
}

#[test]
fn a_fn_body_may_start_on_the_next_line() {
    let app = "component App\n  view\n    text (mood(5))\n";
    same(
        &format!("fn mood(n: number) -> string =\n  n >= 4 ? \"Good\" : \"Low\"\n{app}"),
        &format!("fn mood(n: number) -> string = n >= 4 ? \"Good\" : \"Low\"\n{app}"),
    );
    // One expression: a second line at its level is refused.
    let e =
        contract::compile(&format!("fn mood(n: number) -> string =\n  n\n  n\n{app}")).unwrap_err();
    assert_eq!(e.id, "syntax-expected-expression", "{e}");
}

#[test]
fn a_section_label_that_chooses_its_text_is_one_text() {
    let list = |footer: &str| {
        let footer: String = footer.lines().map(|l| format!("    {l}\n")).collect();
        view(&format!(
            "list listStyle=\"inset-grouped\"\n  section\n    row\n      text \"x\"\n{footer}"
        ))
    };
    same(
        &list("footer\n  if on\n    text \"On\" testId=\"f\"\n  elif busy\n    text \"Busy\" testId=\"f\"\n  else\n    text \"Off\" testId=\"f\""),
        &list("footer\n  text (on ? \"On\" : busy ? \"Busy\" : \"Off\") testId=\"f\""),
    );
    let headed = |header: &str| {
        let header: String = header.lines().map(|l| format!("    {l}\n")).collect();
        view(&format!(
            "list listStyle=\"inset-grouped\"\n  section\n{header}    row\n      text \"x\"\n"
        ))
    };
    same(
        &headed("header\n  if on\n    text \"On\"\n  else\n    text \"Off\""),
        &headed("header\n  text (on ? \"On\" : \"Off\")"),
    );
    // Each arm keeps its own `testId`, and one without it has none.
    same(
        &list("footer\n  if on\n    text \"On\" testId=\"a\" color=\"red\"\n  elif busy\n    text \"Busy\" color=\"red\"\n  else\n    text \"Off\" color=\"red\" testId=\"b\""),
        &list("footer\n  text (on ? \"On\" : busy ? \"Busy\" : \"Off\") testId=(on ? \"a\" : busy ? \"\" : \"b\") color=\"red\""),
    );
    // A condition around the whole chain, or a last case left out, keeps the one text.
    same(
        &list("footer\n  if busy\n    if on\n      text \"On\"\n    else\n      text \"Off\""),
        &list("footer\n  if busy\n    text (on ? \"On\" : \"Off\")"),
    );
    same(
        &headed("header\n  if busy\n    if on\n      text \"On\"\n    else\n      text \"Off\""),
        &headed("header\n  if busy\n    text (on ? \"On\" : \"Off\")"),
    );
    // A condition cannot leave two texts in one label.
    for refused in [
        list("footer\n  if on\n    text \"On\"\n    text \"Two\""),
        list("footer\n  if on\n    text \"On\" color=\"red\"\n  elif busy\n    text \"Busy\""),
    ] {
        let e = contract::compile(&refused).unwrap_err();
        assert_eq!(e.id, "lower-grouped-list", "{e}");
    }
    for choice in [
        "if on\n    text \"On\"\n    text \"Two\"",
        "match who\n    case some(n)\n      text n\n      text \"Two\"\n    case none",
    ] {
        let source = headed(&format!("header\n  {choice}")).replace(
            "component App\n",
            "component App\n  state who: option<string> = none\n",
        );
        let e = contract::compile(&source).unwrap_err();
        assert_eq!(e.id, "lower-grouped-list", "{e}");
        assert!(e.message.contains("one `text` in each case"), "{e}");
    }
    // A component's state keeps two cases from being one text.
    let source = list("footer\n  if on\n    Hint()\n  elif busy\n    text \"Busy\"")
        + "component Hint\n  state word = \"On\"\n  view\n    text word\n";
    let e = contract::compile(&source).unwrap_err();
    assert_eq!(e.id, "lower-grouped-list", "{e}");
    assert!(e.message.contains("have no `state`"), "{e}");

    // The section cannot read a condition local to the arm to choose its margin.
    let source = headed("header\n  if on\n    Hint()")
        + "component Hint\n  state word = \"On\"\n  view\n    if word != \"\"\n      text word\n";
    let e = contract::compile(&source).unwrap_err();
    assert_eq!(e.id, "lower-grouped-list", "{e}");
    assert!(e.message.contains("margin-top"), "{e}");
    contract::compile(&source.replace("section\n", "section margin-top=4\n")).unwrap();
}

#[test]
fn a_windowed_section_can_choose_its_own_opening_gap() {
    let optional = view(
        r#"list listStyle="grouped" virtualized=true height=400
  for s in [1, 2] key=s
    section
      header
        if on
          text "Title"
      row
        text "x""#,
    );
    contract::compile(&optional).unwrap();
    contract::compile(&optional.replace("grouped", "grouped compact")).unwrap();
    let whole = optional.replace(" virtualized=true", "");
    contract::compile(&whole).unwrap();
    let compact = whole.replace("\"grouped\"", "\"grouped compact\"");
    for list in [
        &compact,
        &compact.replace("for s in [1, 2] key=s", "if busy"),
    ] {
        let e = contract::compile(list).unwrap_err();
        assert_eq!(e.id, "lower-grouped-list", "{e}");
        assert!(
            e.message.contains("compact") && e.message.contains("every case"),
            "{e}"
        );
    }
}

/// A windowed section takes the margin below it by its footer's own conditions, which it has to
/// be able to read.
#[test]
fn a_windowed_section_chooses_its_margin_by_the_conditions_of_its_footer() {
    let windowed = |section: &str, footer: &str| {
        view(&format!(
            "list {section} virtualized=true height=400\n  for s in [1, 2] key=s\n    section\n      row\n        text \"x\"\n      footer\n{footer}"
        ))
    };
    let hint = "\ncomponent Hint\n  state word = \"\"\n  view\n";
    for style in ["inset-grouped", "inset-grouped compact", "grouped", "plain"] {
        let compile = |footer: &str, component: &str| {
            let list = format!("listStyle=\"{style}\"");
            contract::compile(&(windowed(&list, footer) + component))
        };
        for footer in [
            "        if on\n          text \"On\"",
            "        if on\n          text \"On\"\n        elif busy\n          text \"Busy\"",
            "        if on\n          if busy\n            text \"Both\"",
        ] {
            compile(footer, "").unwrap();
        }
        if style != "plain" {
            let both = view(&format!(
                r#"list listStyle="{style}" virtualized=true height=400
  for s in [1, 2] key=s
    section
      header
        if busy
          text "Busy"
      row
        text "x"
      footer
        if on
          text "Hint""#
            ));
            let error = contract::compile(&both).unwrap_err();
            assert!(
                error.message.contains("`margin-top` or `margin-bottom`"),
                "{error}"
            );
            for margin in ["margin-top", "margin-bottom"] {
                contract::compile(&both.replace("section\n", &format!("section {margin}=8\n")))
                    .unwrap();
            }
        }
        let footer = "        if on\n          Hint()";
        compile(footer, &format!("{hint}    text word\n")).unwrap();
        let inner = format!("{hint}    if word == \"\"\n      text \"Empty\"\n");
        let hidden = compile(footer, &inner);
        if style == "plain" {
            hidden.unwrap();
            continue;
        }
        let e = hidden.unwrap_err();
        assert_eq!(e.id, "lower-grouped-list", "{e}");
        assert!(e.message.contains("move that condition out"), "{e}");
        // A margin of the footer's own would add to the section's.
        let spaced = "        if on\n          text \"On\"";
        for (footer, margin) in [
            ("footer margin-bottom=20", ""),
            ("footer class=Spaced", ""),
            ("footer", " margin-bottom=20"),
        ] {
            let source = windowed(
                &format!("listStyle=\"{style}\""),
                &format!("{spaced}{margin}"),
            );
            let source = source.replace("footer\n", &format!("{footer}\n"))
                + "\nstyle Spaced\n  margin-bottom = 20\n";
            let e = contract::compile(&source).unwrap_err();
            assert_eq!(e.id, "lower-grouped-list", "{e}");
            assert!(e.message.contains("use `padding-bottom`"), "{e}");
            contract::compile(&source.replace("margin-bottom", "padding-bottom")).unwrap();
            contract::compile(
                &source
                    .replace(" virtualized=true", "")
                    .replace("height=400", ""),
            )
            .unwrap();
        }
    }
    // An author's margin is one length for every section.
    let source = windowed(
        "listStyle=\"grouped\"",
        "        if on\n          text \"On\"",
    )
    .replace("    section\n", "    section margin-bottom=(on ? 4 : 8)\n");
    assert_eq!(
        contract::compile(&source).unwrap_err().id,
        "lower-collection-flow"
    );
}

/// The refusal names the attribute that keeps the texts apart and points at it.
#[test]
fn a_label_of_texts_that_differ_names_the_attribute() {
    let on = r#"text "On" color="red" opacity=1"#;
    for (off, at, why) in [
        (r#"text "Off" color="red""#, "opacity=1", "not on every"),
        (
            r#"text "Off" color="red" opacity=1 font-weight=700"#,
            "font-weight",
            "not on every",
        ),
        (
            r#"text "Off" color="blue" opacity=1"#,
            "color=\"blue\"",
            "another value",
        ),
        (
            r#"text "Off" color="red" opacity=(busy ? 1 : 0)"#,
            "opacity=(",
            "is computed",
        ),
        (
            r#"text "Off" opacity=1 color="red""#,
            "opacity=1 color",
            "another place",
        ),
    ] {
        for tag in ["header", "footer"] {
            let label = format!(
                "        {tag}\n          if on\n            {on}\n          else\n            {off}\n"
            );
            let row = "        row\n          text \"x\"\n";
            let body = if tag == "header" {
                label + row
            } else {
                row.to_owned() + &label
            };
            let source = format!("component App\n  state on = true\n  state busy = false\n  view\n    list listStyle=\"inset-grouped\"\n      section\n{body}");
            let e = contract::compile(&source).unwrap_err();
            let before = &source[..source.find(at).unwrap()];
            let line = before.lines().count();
            let column = before.lines().last().unwrap().len() + 1;
            assert_eq!(
                (e.span.line as usize, e.span.col as usize),
                (line, column),
                "{off}: {e}"
            );
            let name = at.split(['=', ' ']).next().unwrap();
            assert_eq!(e.id, "lower-grouped-list", "{e}");
            assert!(e.message.starts_with(&format!("`{name}` ")), "{off}: {e}");
            assert!(e.message.contains(why), "{off}: {e}");
            assert!(e.message.contains(&format!("section's `{tag}`")), "{e}");
        }
    }
}

#[test]
fn a_footer_that_chooses_its_text_by_a_match_is_one_text() {
    let list = |footer: &str| {
        let footer: String = footer.lines().map(|l| format!("        {l}\n")).collect();
        format!("component App\n  state who: option<string> = some(\"One\")\n  view\n    list listStyle=\"inset-grouped\"\n      section\n        row\n          text \"x\"\n{footer}")
    };
    same(
        &list("footer\n  match who\n    case some(n)\n      text `Signed in as ${n}` testId=\"f\"\n    case none\n      text \"Signed out\" testId=\"f\""),
        &list("footer\n  text (match who { case some(n) => `Signed in as ${n}`, case none => \"Signed out\" }) testId=\"f\""),
    );
    same(
        &list("footer\n  match who\n    case some(n)\n      text `Signed in as ${n}` testId=`user-${n}`\n    case none\n      text \"Signed out\""),
        &list("footer\n  text (match who { case some(n) => `Signed in as ${n}`, case none => \"Signed out\" }) testId=(match who { case some(n) => `user-${n}`, case none => \"\" })"),
    );
}
