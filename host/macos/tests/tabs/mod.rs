use super::*;

#[test]
#[ignore = "builds Product Tabs and exercises its controls in AppKit offscreen"]
fn selecting_a_product_section_in_appkit() {
    let ws = workspace_root();
    let out = ws.join("target/macos-tab-window");
    let home = exercise_window(
        &ws.join("apps/product-tabs"),
        &out,
        "Product",
        include_str!("TabWindow.swift"),
        false,
    );
    fs::copy(home.path().join("tabs.png"), out.join("tabs.png")).unwrap();
}

#[test]
#[ignore = "drives symbol segments, an optional date and a pulled list in AppKit offscreen"]
fn choices_dates_and_refresh_use_the_controls_of_appkit() {
    let out = workspace_root().join("target/macos-choices-window");
    let home = exercise_window(
        &Path::new(env!("CARGO_MANIFEST_DIR")).join("tests/tabs/choices"),
        &out,
        "Choices",
        include_str!("ChoicesWindow.swift"),
        false,
    );
    for name in ["choices.png", "dated.png"] {
        fs::copy(home.path().join(name), out.join(name)).unwrap();
    }
}

#[test]
#[ignore = "drives the sidebar of a Mac window with symbol tabs in AppKit"]
fn the_root_tabs_are_a_sidebar_of_the_window() {
    let app = Path::new(env!("CARGO_MANIFEST_DIR")).join("tests/tabs/sidebar");
    let exercise = concat!(
        include_str!("SidebarChecks.swift"),
        include_str!("SidebarWindow.swift")
    );
    let out = workspace_root().join("target/macos-sidebar-window");
    let home = exercise_window(
        &app,
        &out,
        "Sidebar",
        &exercise.replace("expectsWorker", "false"),
        true,
    );
    fs::copy(home.path().join("tabs.png"), out.join("tabs.png")).unwrap();

    // A virtual list selects worker delivery in a release window.
    let worker = tempfile::tempdir().unwrap();
    let root = worker.path();
    fs::create_dir_all(root.join("assets/icons")).unwrap();
    for file in ["app.json", "assets/icons/review.png"] {
        fs::copy(app.join(file), root.join(file)).unwrap();
    }
    fs::write(
        root.join("app.contract"),
        concat!(
            include_str!("sidebar/app.contract"),
            r#"
      list virtualized=true listStyle="none" width=320 height=80:
        for i in range(30) key=i:
          row height=40:
            text `Entry ${i}`
"#,
        ),
    )
    .unwrap();
    exercise_window(
        root,
        &workspace_root().join("target/macos-sidebar-worker"),
        "Sidebar",
        &exercise.replace("expectsWorker", "true"),
        true,
    );
}

#[test]
#[ignore = "opens menus of sidebar tabs and drops a card on them in AppKit offscreen"]
fn a_sidebar_tab_opens_its_menu_and_takes_a_drop() {
    exercise_window(
        &Path::new(env!("CARGO_MANIFEST_DIR")).join("tests/tabs/sidebar-targets"),
        &workspace_root().join("target/macos-sidebar-targets"),
        "Targets",
        concat!(
            include_str!("../FileDrag.swift"),
            include_str!("SidebarChecks.swift"),
            include_str!("SidebarTargets.swift")
        ),
        false,
    );
}

#[test]
#[ignore = "launches a Mac app with two sidebars twice in AppKit"]
fn each_window_finds_its_sidebar_as_it_was() {
    let home = exercise_window(
        &Path::new(env!("CARGO_MANIFEST_DIR")).join("tests/tabs/sidebar-windows"),
        &workspace_root().join("target/macos-sidebar-windows"),
        "Sidebars",
        concat!(
            include_str!("SidebarChecks.swift"),
            include_str!("SidebarWindows.swift")
        ),
        true,
    );
    run_window(&home, "Sidebars", Some("again"));
}
