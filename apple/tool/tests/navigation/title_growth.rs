use super::{build, fs, root, Options, Result, Simulator};

#[path = "../support/ui.rs"]
pub(super) mod ui;

fn observe(device: &Simulator, app: &str, test: &str, steps: &str) -> Result<()> {
    let source = format!(
        r#"import XCTest
final class Observe: XCTestCase {{
  @MainActor func {test}() {{
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "{app}")
    // The running app stays, with its bar as the new text size left it.
    app.activate()
    let row = app.descendants(matching: .any)["Row 0"].firstMatch
    XCTAssertTrue(row.waitForExistence(timeout: 20))
    {steps}
  }}
}}"#
    );
    ui::run_xctest(device, test, &source)
}

#[test]
#[ignore = "changes the text size of a running app and goes Back through XCTest"]
fn back_returns_to_a_large_title_that_grew_while_it_was_on_screen() -> Result<()> {
    let app = "navigation-title-growth";
    let source = tempfile::tempdir_in(root().join("target"))?;
    fs::copy(
        root().join("apps/apple-navigation/app.json"),
        source.path().join("app.json"),
    )?;
    let contract = source.path().join("app.contract");
    fs::write(&contract, include_str!("title_growth.contract"))?;
    let options = Options {
        simulator: true,
        development: false,
        reference: false,
    };
    let product = build::build_app_core_from(options, app, &contract)?;
    let mut device = Simulator::named_for_automation(&format!("{app}-{}", std::process::id()))?;
    let result = (|| {
        device.content_size("large")?;
        device.install(&product)?;
        let pid = device.start(&product, &[])?;
        observe(&device, &product.identifier, "testOpens", "")?;
        device.content_size("accessibility-large")?;
        let steps = r#"row.tap()
    XCTAssertTrue(app.staticTexts["This is row 0"].waitForExistence(timeout: 10))
    app.navigationBars.buttons.firstMatch.tap()
    XCTAssertTrue(row.waitForExistence(timeout: 10))
    XCTAssertTrue(row.isHittable)"#;
        observe(&device, &product.identifier, "testReturns", steps)?;
        device.stop(pid)
    })();
    let deleted = device.delete();
    result?;
    deleted
}
