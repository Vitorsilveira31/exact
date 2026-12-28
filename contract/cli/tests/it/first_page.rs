//! `lower-first-page-only`: a list that ends at its first page without a word.

/// A glossary of `rows`, with `more` in the component before its view and `view` in it.
fn glossary(rows: &str, more: &str, view: &str) -> String {
    format!(
        r#"type Term = {{ id: string, text: string }}
type Terms = {{ rows: {rows}, next: string? }}
source termsAfter(cursor: string) -> Terms:
  url "https://desk.example/terms?after={{cursor}}"
fn total(t: Terms) -> number = t.rows.length
component Desk:
{more}
  view:
    column:
      for t in shown key=t.id:
        text t.text
{view}"#
    )
}

const ONE: &str = "  resource terms = termsAfter(\"\")\n  derive shown = terms.rows";

fn named(source: &str) -> Vec<String> {
    let (result, warnings) = contract::compile_warned(source);
    result.unwrap_or_else(|e| panic!("{e}\n{source}"));
    (warnings.into_iter())
        .filter(|w| w.id == "lower-first-page-only")
        .map(|w| w.message)
        .collect()
}

#[test]
fn a_long_list_that_ends_at_its_first_page_is_named() {
    let said = "only the first page is loaded of `terms`, and nothing reads `next` there. When there are more rows, they are not shown and nothing says so. In a list sorted from old to new, the newest rows are the missing ones. Load them with `pages`, or show that there are more when `terms.next != none`. If an answer can hold only a few rows, give its list a maximum below 50, as in `Row[10]`";
    for rows in ["Term[200]", "Term[]"] {
        assert_eq!(named(&glossary(rows, ONE, "")), [said], "{rows}");
    }
    let failed = "      if failed(terms) || !current(terms):\n        text \"No terms\"\n";
    assert_eq!(named(&glossary("Term[200]", ONE, failed)), [said]);
}

#[test]
fn a_list_that_loads_more_says_so_or_is_short_is_quiet() {
    let paged = "  resource terms = termsAfter(cursor ?? \"\")\n    pages cursor: string\n    next page => page.next\n    limit 10\n  derive shown = terms.map(page => page.rows).flat()";
    let more = format!("{ONE}\n  derive more = terms.next != none");
    let read = "      if more:\n        text \"There are more\"\n";
    for (rows, lines, view) in [
        ("Term[200]", paged, ""),
        ("Term[200]", &more, read),
        ("Term[200]", ONE, "      text `${total(terms)}`\n"),
        ("Term[5]", ONE, ""),
    ] {
        assert_eq!(
            named(&glossary(rows, lines, view)),
            [""; 0],
            "{lines}\n{view}"
        );
    }
}

#[test]
fn one_warning_names_every_such_list() {
    let two = "  resource terms = termsAfter(\"\")\n  resource late = termsAfter(\"m\")\n  derive shown = terms.rows.concat(late.rows)";
    let named = named(&glossary("Term[200]", two, ""));
    assert_eq!(named.len(), 1, "{named:?}");
    assert!(named[0].contains("of `terms`, `late`, and"), "{named:?}");
}

#[test]
fn a_list_that_the_app_pages_by_hand_is_quiet() {
    let by_hand = "  resource terms = termsAfter(\"\")\n  resource second = termsAfter(terms.next ?? \"\") when terms.next != none\n  derive shown = terms.rows.concat(second.rows)";
    assert_eq!(named(&glossary("Term[200]", by_hand, "")), [""; 0]);
}
