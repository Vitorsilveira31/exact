//! Changes that Windows can show immediately (LLP 1271.005 D5).
use super::{admit, plan, refused, view, App, Runner};

#[test]
fn a_transition_of_none_needs_no_player() {
    for body in [
        "column transition=\"none\"",
        "button \"a\" transition=\"none\"",
    ] {
        assert_eq!(refused(&view(body)), "", "{body}");
    }
    let chosen = |other: &str| {
        refused(&plan(&format!(
            "component App:\n  state on = true\n  view:\n    column transition=(on ? \"none\" : \"{other}\")\n"
        )))
    };
    assert_eq!(chosen("none"), "");
    assert!(chosen("opacity 1s").contains("`transition` only as a literal `none`"));
}

#[test]
fn a_scaled_box_holds_only_what_the_page_draws_itself() {
    let scaled = view("row scale=\"2 1\"");
    assert_eq!(admit(&scaled, &App::default()).unwrap(), Runner::Standard);
    let inside = |body: &str| refused(&view(&format!("row scale=2:\n        {body}")));
    for body in [
        "text \"a\"",
        "button \"a\"",
        "input type=\"checkbox\" aria-label=\"a\"",
        "column position=\"absolute\" top=4",
        "dialog id=\"d\":\n          input aria-label=\"a\"",
    ] {
        assert_eq!(inside(body), "", "{body}");
    }
    for body in [
        "input aria-label=\"a\"",
        "input type=\"range\" aria-label=\"a\" min=0 max=9 value=1",
        "column:\n          scroll height=20:\n            text \"a\"",
        "iframe src=\"https://example.com/\" title=\"a\"",
        "column position=\"sticky\" top=0",
        "column position=\"fixed\" top=0",
        "dialog id=\"d\" scale=2:\n          text \"a\"",
    ] {
        assert!(inside(body).contains("does not scale"), "{body}");
    }
    let own = refused(&view("scroll height=20 scale=2:\n        text \"a\""));
    assert!(own.contains("does not scale"), "{own}");
    // The box itself plays nothing.
    let played = refused(&plan(
        "keyframes grow\n  from scale=\"0 1\"\n  to scale=\"1 1\"\n\ncomponent App:\n  view:\n    column animation=\"grow 1s linear\"\n",
    ));
    assert!(played.contains("`animation`"), "{played}");
}

#[test]
fn a_dialog_shields_only_the_call_inside_it() {
    let dialog = "dialog id=\"d\":\n        Field()";
    let row = "row scale=2:\n        Field()";
    for (a, b) in [(dialog, row), (row, dialog)] {
        let page = plan(&format!(
            r#"component App:
  view:
    column:
      {a}
      {b}
component Field():
  view:
    column:
      input aria-label="Name"
"#
        ));
        assert_eq!(page.component_uses.len(), 2);
        assert!(refused(&page).contains("does not scale"), "{a} then {b}");
    }
}
