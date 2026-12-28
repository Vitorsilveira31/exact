//! `lower-border-no-style`: a border width that no row gives a style, so nothing is drawn.

const ID: &str = "lower-border-no-style";

fn named(element: &str) -> usize {
    let source = format!(
        "style Edge\n  border-width=1\n  border-color=\"-exact-separator\"\n\nstyle Line\n  border-style=\"solid\"\n\nstyle Thick(n: number)\n  border-width=n\n\ncomponent App\n  state on = false\n  state name = \"\"\n  action flip\n    on = !on\n  view\n    column\n      button \"Flip\" press=flip\n      {element}\n"
    );
    let (plan, warnings) = contract::compile_warned(&source);
    plan.unwrap_or_else(|e| panic!("{element}: {e:?}"));
    warnings.iter().filter(|w| w.id == ID).count()
}

#[test]
fn a_border_width_without_a_style_is_named() {
    for rows in [
        "border-width=1",
        "border-bottom-width=\"2px\" border-color=\"-exact-separator\"",
        "border-width=(on ? 2 : 0)",
        "class=Edge",
        "class=(on ? Edge : none) border-radius=8",
        "style=[Edge]",
        "style=[on ? Edge : none]",
    ] {
        assert_eq!(named(&format!("text \"a\" {rows}")), 1, "{rows}");
        let field = format!("input bind=name aria-label=\"Name\" {rows}");
        assert_eq!(named(&field), 1, "{field}");
    }
}

#[test]
fn a_border_that_can_have_a_style_or_no_width_is_not() {
    for rows in [
        "border-width=0",
        "border-color=\"-exact-separator\" border-radius=8",
        "border-width=1 border-style=\"solid\"",
        "border-width=1 border-bottom-style=\"dashed\"",
        "border=\"1px solid -exact-separator\" border-width=2",
        "border-width=1 border-style=\"none\"",
        "border-width=1 border-style=(on ? \"solid\" : \"none\")",
        "class=Edge border-style=\"solid\"",
        "class=(on ? Edge : Line)",
        "style=[Edge, Line]",
        "style=[Thick(2), on ? Line : none]",
    ] {
        assert_eq!(named(&format!("text \"a\" {rows}")), 0, "{rows}");
    }
}
