use super::*;

fn exercise(app: &str, name: &str, checks: &str) {
    exercise_window(
        &Path::new(env!("CARGO_MANIFEST_DIR")).join(app),
        &workspace_root().join(format!("target/macos-{}", name.to_lowercase())),
        name,
        &[include_str!("PaneChecks.swift"), checks].concat(),
        true,
    );
}

#[test]
#[ignore = "hides the library of one Mac window with the menu, its shortcut and the app"]
fn each_window_hides_its_own_pane() {
    exercise("tests/panes", "Panes", include_str!("PaneWindows.swift"));
}

#[test]
#[ignore = "switches between a tab with a split and one without in a Mac window"]
fn the_menu_hides_the_pane_of_its_tab_alone() {
    exercise(
        "tests/panes/tabs",
        "PaneTabs",
        include_str!("PaneTabs.swift"),
    );
}
