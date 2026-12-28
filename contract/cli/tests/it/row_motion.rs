//! `lower-row-motion`: a layout transition on a virtualized row has a platform fallback.

fn said(view: &str) -> Vec<(u32, u32)> {
    let source = format!(
        r#"style Slides:
  -exact-layout-transition="300ms ease"
component App:
  state order = ["b", "a"]
  state still = false
  view:
    column height=300:
{view}
component Row(name: string):
  view:
    row -exact-layout-transition="300ms ease":
      text name
"#
    );
    let (result, warnings) = contract::compile_warned(&source);
    result.unwrap_or_else(|e| panic!("{e}\n{source}"));
    let named = warnings.iter().filter(|w| w.id == "lower-row-motion");
    named
        .map(|w| {
            assert!(w.message.contains("iOS and macOS slide keyed rows"));
            assert!(w.message.contains("web and Android"));
            (w.span.line, w.span.col)
        })
        .collect()
}

fn list(row: &str) -> String {
    format!("      list virtualized=true flex=1 estimated-item-height=40:\n        for name in order key=name:\n          {row}\n")
}

#[test]
fn the_row_of_a_virtualized_list_that_would_slide_is_named() {
    for (row, at) in [
        (
            r#"text name -exact-layout-transition="300ms ease""#,
            (10, 21),
        ),
        (
            r#"text name -exact-layout-transition=(still ? "none" : "300ms ease")"#,
            (10, 21),
        ),
        ("text name class=Slides", (2, 3)),
        ("Row(name=name)", (14, 9)),
    ] {
        assert_eq!(said(&list(row)), [at], "{row}");
    }
}

#[test]
fn what_slides_or_asks_for_nothing_is_quiet() {
    let inner = "column:\n            text name -exact-layout-transition=\"300ms ease\"";
    let none = r#"text name -exact-layout-transition="none""#;
    let plain = "      scroll flex=1:\n        column:\n          for name in order key=name:\n            text name class=Slides\n";
    for view in [list(inner), list(none), plain.into()] {
        assert_eq!(said(&view), [], "{view}");
    }
}
