//! `lower-align-self-on-block`: `align-self` on a child of a box that is `display: block`.

/// The warnings for the app whose view is `view`.
fn said(view: &str) -> Vec<String> {
    let source = format!("component App:\n  state on = true\n  view:\n{view}\n");
    let (plan, warnings) = contract::compile_warned(&source);
    plan.unwrap_or_else(|e| panic!("{e}\n{source}"));
    let warnings = warnings.into_iter();
    let named = warnings.filter(|w| w.id == "lower-align-self-on-block");
    named.map(|w| w.message).collect()
}

fn child(parent: &str, attributes: &str) -> Vec<String> {
    said(&format!(
        "    {parent}:\n      column max-width=860 {attributes}:\n        text \"Tools\""
    ))
}

#[test]
fn align_self_in_a_block_is_named_with_what_places_the_box() {
    let why = "`align-self` does nothing here: the `scroll` around this box is `display: block`, as in CSS, and `align-self` places a child of a `row`, a `column` or a grid only.";
    for (value, fix) in [
        (
            "center",
            "To center this box, write `margin-left=\"auto\" margin-right=\"auto\"`",
        ),
        (
            "flex-end",
            "To put this box at the end, write `margin-left=\"auto\"`",
        ),
        (
            "flex-start",
            "To make this box only as wide as its content, write `width=\"fit-content\"`",
        ),
    ] {
        let found = child("scroll flex=1", &format!("align-self=\"{value}\""));
        assert_eq!(found, [format!("{why} {fix} in place of `align-self`")]);
    }
    let branch = "    view:\n      if on:\n        text \"Tools\" align-self=\"center\"";
    assert!(said(branch)[0].contains("the `view` around this box"));
}

#[test]
fn align_self_that_can_place_the_box_is_not_named() {
    let none: [String; 0] = [];
    for parent in [
        "column",
        "view display=\"flex\"",
        "view display=\"grid\"",
        "view display=(on ? \"flex\" : \"block\")",
    ] {
        assert_eq!(child(parent, "align-self=\"center\""), none, "{parent}");
    }
    for attributes in [
        "align-self=\"stretch\"",
        "position=\"absolute\" align-self=\"center\"",
        "margin-left=\"auto\" margin-right=\"auto\"",
    ] {
        assert_eq!(
            child("view position=\"relative\"", attributes),
            none,
            "{attributes}"
        );
    }
    // One use of the component is in a column.
    let card = "    column:\n      Card()\n      view:\n        Card()\n\ncomponent Card:\n  view:\n    text \"Tools\" align-self=\"center\"";
    assert_eq!(said(card), none);
}
