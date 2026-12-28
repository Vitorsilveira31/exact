//! `lower-idle-button`: a button that nothing happens to when a person presses it.

const IDLE: &str = "lower-idle-button";

fn named(view: &str) -> usize {
    let (result, warnings) = contract::compile_warned(&app(view));
    result.unwrap_or_else(|e| panic!("{e}: {view}"));
    warnings.iter().filter(|w| w.id == IDLE).count()
}

fn app(view: &str) -> String {
    let view: String = view.lines().map(|l| format!("      {l}\n")).collect();
    format!(
        "component App:\n  state n = 0\n  action go:\n    n = n + 1\n  view:\n    column:\n{view}component Save(act: action):\n  view:\n    button \"Save\" press=act\n"
    )
}

#[test]
fn a_button_that_cannot_act_is_named_once() {
    for view in [
        "button \"Save\"",
        "button \"Save\" buttonStyle=\"filled\" aria-label=\"Save it\" testId=\"save\"",
        "button \"Save\" disabled=(n == 0)",
        "for i in [1, 2] key=i:\n  button `Save ${i}`",
        "if n == 0:\n  row:\n    button:\n      text \"Save\"",
    ] {
        assert_eq!(named(view), 1, "{view}");
    }
    let (_, warnings) = contract::compile_warned(&app("button \"Save\""));
    assert!(warnings[0]
        .message
        .contains("Give it `press=` with an action"));
}

#[test]
fn a_button_that_acts_in_another_way_is_not_named() {
    for view in [
        "button \"Save\" press=go",
        "Save(act=go)",
        "button \"Hold\" pointerdown=go",
        "button \"Later\" disabled=true",
        "column pointerup=go:\n  button \"Save\"",
        "button \"More\" popovertarget=\"more\"\ncolumn id=\"more\" popover=\"auto\":\n  button \"Close\"",
        "button \"Ask\" commandfor=\"ask\" command=\"show-modal\"\ndialog id=\"ask\" role=\"alertdialog\" aria-label=\"Remove?\":\n  button \"Remove\" press=go commandfor=\"ask\" command=\"close\"\n  button \"Cancel\" commandfor=\"ask\" command=\"close\"",
        "button \"Theme\" id=\"theme\"",
        "button \"Copy\" data-copy=\"true\"",
        "row role=\"tablist\":\n  button \"One\" role=\"tab\" aria-controls=\"one\"",
    ] {
        assert_eq!(named(view), 0, "{view}");
    }
}
