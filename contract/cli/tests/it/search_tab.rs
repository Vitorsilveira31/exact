//! The search tab's words (LLP 1141.002 D1): `rel="search"` on a root tab. And what stands
//! between the pages and the tabs.

use crate::warnings::{tabs, warned};

/// LLP 1141.002 D1: a root tab that says `rel="search"` is the app's search
/// tab. Written last it compiles quietly; anywhere else, or a second one,
/// is named. `rel` off a tab, a link or a form, and `role="search"` on a
/// tab, are refused with their repair.
#[test]
fn a_search_tab_is_written_last_and_once() {
    const HOME: &str = "  button role=\"tab\" aria-controls=\"panel-home\" aria-selected=true";
    const MORE: &str = "  button role=\"tab\" aria-controls=\"panel-more\" aria-selected=false";
    let last = tabs(&format!(
        "{HOME}\n    text \"Home\"\n{MORE} rel=\"search\"\n    text \"Search\""
    ));
    assert_eq!(warned(&last), []);
    let first = tabs(&format!(
        "{HOME} rel=\"Search\"\n    text \"Home\"\n{MORE}\n    text \"More\""
    ));
    assert_eq!(warned(&first), [("lower-search-tab-last".to_string(), 13)]);
    let both = tabs(&format!(
        "{HOME} rel=\"search\"\n    text \"Home\"\n{MORE} rel=\"search\"\n    text \"More\""
    ));
    assert_eq!(
        warned(&both),
        [
            ("lower-search-tab-second".to_string(), 15),
            ("lower-search-tab-last".to_string(), 13)
        ]
    );
    // Other link types say nothing about search.
    let other = tabs(&format!(
        "{HOME} rel=\"help\"\n    text \"Home\"\n{MORE}\n    text \"More\""
    ));
    assert_eq!(warned(&other), []);
    let off_tab = tabs(&format!(
        "{HOME}\n    text \"Home\" rel=\"search\"\n{MORE}\n    text \"More\""
    ));
    let e = contract::compile(&off_tab)
        .expect_err("rel on a text")
        .to_string();
    assert!(
        e.contains("lower-attr-tag") && e.contains("`rel` belongs to `link` and `form`"),
        "{e}"
    );
    let role = tabs(&format!("  button role=\"search\" aria-controls=\"panel-home\"\n    text \"Home\"\n{MORE}\n    text \"More\""));
    let e = contract::compile(&role)
        .expect_err("role=search on a tab")
        .to_string();
    assert!(
        e.contains("keep `role=\"tab\"`; write `rel=\"search\"`"),
        "{e}"
    );
}

/// UIKit's tab bar covers a box between the pages and the tabs.
#[test]
fn a_row_between_the_pages_and_a_native_tab_bar_is_named() {
    let app = |bar: &str, row: &str| {
        let source = format!(
            r#"routes nav:
  tab home "/"
  tab more "/more"
style Floating:
  position="absolute"
component App:
  state offline = true
  action pick(name: string):
    nav = select(nav, name)
  view:
    main height="100%" navigationKey=`${{top(nav).id}}`:
      row padding=8:
        text "Above the pages"
      column flex=1 navigationKey=`${{top(nav).id}}`:
        text "Page"
      if offline:
        {row}
      row role="tablist"{bar}:
        button role="tab" press=pick("home"):
          image "symbol:home"
          text "Home"
        button role="tab" press=pick("more"):
          image "symbol:list"
          text "More"
"#
        );
        warned(&source)
    };
    let words = "row padding=8:\n          text \"No connection\"";
    let named = [("lower-row-above-tabs".to_string(), 17)];
    assert_eq!(app("", words), named);
    // A bar that the app draws itself covers nothing.
    assert_eq!(app(" appearance=\"none\"", words), []);
    for quiet in [
        "row padding=8 navigationTabAccessory=true:\n          text \"No connection\"",
        "row class=Floating:\n          text \"No connection\"",
        "column height=1",
        "column popover=\"auto\" role=\"menu\":\n          button \"Settings\" press=pick(\"more\")",
    ] {
        assert_eq!(app("", quiet), [], "{quiet}");
    }
}
