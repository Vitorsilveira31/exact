#[path = "../navigation_forms/observer.rs"]
pub mod observer;

use exact_apple_tool::{build, root, simulator::simctl, Result};
use std::path::Path;

pub struct Device(pub String);

impl Drop for Device {
    fn drop(&mut self) {
        let _ = simctl(&["shutdown", &self.0]);
        let _ = simctl(&["delete", &self.0]);
    }
}

#[test]
#[ignore = "opens a drawer over tabs on owned simulators"]
fn a_drawer_covers_the_pages_of_tabs() -> Result<()> {
    let source = root().join("apple/tool/tests/navigation/drawer/app.contract");
    observe_on(
        "drawer",
        &source,
        include_str!("drawer/Observe.swift"),
        &["iPhone 17"],
    )
}

#[test]
#[ignore = "turns the tab bar into a sidebar on owned simulators"]
fn a_person_turns_the_tab_bar_into_a_sidebar() -> Result<()> {
    let source = root().join("apple/tool/tests/navigation/sidebar/app.contract");
    let kinds = ["iPhone 17", "iPad Pro 11-inch (M5)"];
    observe_on(
        "sidebar",
        &source,
        include_str!("sidebar/Observe.swift"),
        &kinds,
    )
}

#[test]
#[ignore = "opens menus on tabs and drops a card on them on owned simulators"]
fn a_tab_opens_its_menu_and_takes_a_drop() -> Result<()> {
    let source = root().join("apple/tool/tests/navigation/tab_targets/app.contract");
    observe_on(
        "tab_targets",
        &source,
        include_str!("tab_targets/Observe.swift"),
        &["iPhone 17", "iPad Pro 11-inch (M5)"],
    )
}

fn observe_on(name: &str, source: &Path, swift: &str, kinds: &[&str]) -> Result<()> {
    let product = build::build_simulator_app(name, source)?;
    for kind in kinds {
        let out = build::product_directory("ui-tests").join(name);
        let device = Device(simctl(&["create", &format!("exact3-{name}"), kind])?);
        simctl(&["bootstatus", &device.0, "-b"])?;
        observer::install(&device.0, &product.bundle)?;
        let log = observer::observe(&device.0, &out, swift, "Test Case")?;
        let passed = |line: &str| line.contains("testTabs") && line.contains("passed");
        assert!(log.lines().any(passed), "{kind}");
    }
    Ok(())
}

#[test]
#[ignore = "checks sidebar content on owned phone and tablet simulators"]
fn account_stays_below_the_scrolling_decks() -> Result<()> {
    let source = tempfile::tempdir().unwrap();
    std::fs::write(
        source.path().join("app.json"),
        include_str!("sidebar/app.json"),
    )
    .unwrap();
    let path = source.path().join("app.contract");
    std::fs::write(
        &path,
        include_str!("../../../../apps/duo-lab/favorites.contract"),
    )
    .unwrap();
    let product = build::build_simulator_app("favorites", &path)?;
    let out = build::product_directory("ui-tests").join("favorites");
    for kind in ["iPhone 17 Pro", "iPad Pro 11-inch (M5)"] {
        let device = Device(simctl(&["create", "exact3-favorites", kind])?);
        simctl(&["bootstatus", &device.0, "-b"])?;
        simctl(&["ui", &device.0, "content_size", "accessibility-large"])?;
        observer::install(&device.0, &product.bundle)?;
        let log = observer::observe(
            &device.0,
            &out,
            include_str!("sidebar/Account.swift"),
            "Test Case",
        )?;
        assert!(log
            .lines()
            .any(|line| line.contains("testAccount") && line.contains("passed")));
    }
    Ok(())
}
