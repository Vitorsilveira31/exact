use crate::expr_tests::build;

const FLEX: &str = r#"display="flex" flex-direction="row""#;
const BARE: &str = r#"scrollbar-width="none""#;

fn shelf(words: &str, card: &str) -> String {
    format!(
        r#"component App:
  view:
    column:
      scroll overflow-x="scroll" overflow-y="hidden" height=120 {words}:
        for i in range(4) key=i:
          view width=175 height=120 flex-shrink=0 {card}
"#
    )
}

#[test]
fn a_shelf_adds_the_margin_to_its_own_lengths() {
    let words = format!("{FLEX} {BARE} gap=12 padding-left=16 margin-top=20");
    let plain = build(&shelf(&words, "")).unwrap();
    assert!(!plain.contains("exact-scroll-clip"), "{plain}");
    let html = build(&shelf(&format!("{words} -exact-scroll-clip-margin=8"), "")).unwrap();
    for part in [
        "[data-exact-scroll-clip]{pointer-events:none}",
        "margin-block:calc(20px - 8px) calc(0px - 8px)!important",
        "padding-block:calc(0px + 8px) calc(0px + 8px)!important",
        "::before{width:calc(100% + 16px + 0px);margin-inline:calc(-1*(16px + 0px)) calc(-100% - 12px);left:calc(-1*16px);right:calc(-1*0px)}",
    ] {
        assert!(html.contains(part), "{part}: {html}");
    }
}

#[test]
fn a_scroll_that_a_browser_cannot_widen_is_refused_with_the_remedy() {
    let on = "-exact-scroll-clip-margin=8";
    let whole = format!("{FLEX} {BARE} {on}");
    build(&shelf(&whole, r#"position="relative" top=1"#)).unwrap();
    for (words, card, remedy) in [
        (format!("{BARE} {on}"), "", "the `scroll`'s own children"),
        (format!("{FLEX} {on}"), "", "`scrollbar-width=\"none\"`"),
        (
            format!("{whole} background-color=\"red\""),
            "",
            "on a box around it",
        ),
        (
            format!("{whole} border-top-style=\"solid\""),
            "",
            "on a box around it",
        ),
        (
            format!("{whole} outline-style=\"solid\""),
            "",
            "on a box around it",
        ),
        (
            format!("{whole} box-sizing=\"border-box\""),
            "",
            "on a box around it",
        ),
        (
            format!("{whole} padding-left=\"5%\""),
            "",
            "a literal length",
        ),
        (
            whole,
            r#"position="absolute" top=0"#,
            "a box of its own inside",
        ),
    ] {
        let said = build(&shelf(&words, card)).unwrap_err();
        assert!(said.contains(remedy), "{words} {card}: {said}");
    }
    let down = shelf(on, "").replace(
        r#"overflow-x="scroll" overflow-y="hidden""#,
        r#"overflow-x="hidden" overflow-y="scroll""#,
    );
    let said = build(&down).unwrap_err();
    assert!(said.contains("a sideways `scroll` only"), "{said}");
}

#[test]
fn a_margin_of_zero_is_a_scroll_without_one() {
    for scroll in [
        r#"overflow-x="scroll" overflow-y="hidden""#,
        r#"overflow-x="hidden" overflow-y="scroll""#,
    ] {
        let page = |margin: &str| {
            let source = format!("component App:\n  view:\n    scroll {scroll} height=120 {margin}:\n      view height=300\n");
            build(&source).unwrap()
        };
        assert_eq!(page("-exact-scroll-clip-margin=0"), page(""));
    }
}
