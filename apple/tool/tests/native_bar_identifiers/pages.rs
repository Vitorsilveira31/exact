use super::{sdk_tool, strings, ui, Simulator};
use exact_apple_tool::build::{self, Options};
use std::fs;

/// Two tabs above a bar that the app draws, and a sheet with a field and a footer. `READ` is
/// a property of each page: with a local inset in it, UIKit's controllers size the pages.
const APP: &str = r##"routes nav:
  tab chart "/" Chart:
    add "/add" modal Add
  tab more "/more" More

component App:
  action pick(name: string):
    nav = select(nav, name)
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back" FIT width="100%" height="100%" display="flex" flex-direction="column" background-color="light-dark(#d8ecff, #0e1a24)" color="light-dark(#000000, #ffffff)":
      column flex=1 min-height=0 position="relative":
        outlet
      row role="tablist" appearance="none" height=56:
        button testId="tab-chart" role="tab" aria-controls="panel-chart" aria-selected=(nav.tab == "chart") press=pick("chart") flex=1:
          text "Chart tab"
        button testId="tab-more" role="tab" aria-controls="panel-more" aria-selected=(nav.tab == "more") press=pick("more") flex=1:
          text "More tab"

component Chart:
  action add:
    nav = push(nav, "/add")
  view:
    column position="absolute" inset=0 display="flex" flex-direction="column" READ:
      header padding="8px 16px":
        text "Chart" role="heading" aria-level=2
      button "Add" testId="add" press=add
      column flex=1 min-height=0 justify-content="flex-end":
        text "The chart ends here" testId="end" height=20

component More:
  view:
    column position="absolute" inset=0 display="flex" flex-direction="column" READ:
      header padding="8px 16px":
        text "More" role="heading" aria-level=1
      column flex=1 min-height=0 justify-content="flex-end":
        text "The rows end here" testId="end" height=20

component Add:
  state weight = ""
  action cancel:
    nav = back(nav)
  view:
    column position="absolute" inset=0 display="flex" flex-direction="column":
      header padding="8px 16px":
        button "Cancel" id="back" testId="cancel" press=cancel
        text "Add" role="heading" aria-level=2
      scroll flex=1 min-height=0:
        input testId="weight" value=weight aria-label="Weight" inputmode="numeric" height=44
        for n in range(20) key=n:
          text `Line ${n}` height=40
      button "Save" testId="save" press=cancel height=44
"##;

const TEST: &str = r#"import XCTest

final class Observe: XCTestCase {
  @MainActor func testPages() throws {
    let page = LOOK
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    let (chart, more) = (app.buttons["tab-chart"], app.buttons["tab-more"])
    let end = app.staticTexts["end"]
    let near = { (a: CGFloat, b: CGFloat) in abs(a - b) <= 1 }
    XCTAssertTrue(chart.waitForExistence(timeout: 10), app.debugDescription)
    // Only the home indicator can be below the bar.
    let window = app.windows.firstMatch.frame
    let bottom = window.maxY - INDICATOR

    func check(_ what: String) throws {
      settle({ near(chart.frame.maxY, bottom) }, "bar: \(what)") { "\(chart.frame)" }
      settle({ end.exists && near(end.frame.maxY, chart.frame.minY) }, "page: \(what)") {
        "\(end.frame) \(chart.frame)"
      }
      let strips = [window.minY + 40, chart.frame.minY - 30] + (INDICATOR > 0 ? [bottom + 22] : [])
      for y in strips {
        let shown = try colour(CGPoint(x: 4, y: y))
        let same = zip(shown, page).allSatisfy { abs($0 - $1) <= 6 }
        XCTAssertTrue(same, "colour at \(y): \(what): \(shown)")
      }
    }
    try check("at first")
    more.tap()
    try check("large title")
    chart.tap()
    try check("inline title")

    let (weight, save) = (app.textFields["weight"], app.buttons["save"])
    let press = { save.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.5)).tap() }
    app.buttons["add"].tap()
    settle({ save.exists && near(save.frame.maxY, window.maxY - 34) }, "sheet") { "\(save.frame)" }
    press()
    settle({ !save.exists }, "closed at rest") { "\(save.frame)" }
    app.buttons["add"].tap()
    XCTAssertTrue(weight.waitForExistence(timeout: 10))
    weight.tap()
    let key = app.keys["1"]
    XCTAssertTrue(key.waitForExistence(timeout: 10))
    // The first key is a few points below the keyboard's own edge.
    settle({ (key.frame.minY - 40...key.frame.minY).contains(save.frame.maxY) }, "footer") {
      "\(save.frame) \(key.frame)"
    }
    press()
    settle({ !save.exists }, "closed above the keys") { "\(save.frame)" }
    try check("after the sheet")
    more.tap()
    try check("large title after the sheet")
  }

  @MainActor private func settle(
    _ ready: @escaping () -> Bool, _ what: String, _ seen: () -> String
  ) {
    let arrival = XCTNSPredicateExpectation(
      predicate: NSPredicate { _, _ in ready() }, object: nil)
    let result = XCTWaiter.wait(for: [arrival], timeout: 5)
    if result != .completed { XCTFail("\(what): \(seen())") }
  }

  @MainActor private func colour(_ point: CGPoint) throws -> [Int] {
    let shot = XCUIScreen.main.screenshot().image
    let image = try XCTUnwrap(shot.cgImage)
    let scale = CGFloat(image.width) / shot.size.width
    let pixel = try XCTUnwrap(
      image.cropping(to: CGRect(x: point.x * scale, y: point.y * scale, width: 1, height: 1)))
    var bytes = [UInt8](repeating: 0, count: 4)
    let space = try XCTUnwrap(CGColorSpace(name: CGColorSpace.sRGB))
    let context = try XCTUnwrap(
      CGContext(
        data: &bytes, width: 1, height: 1, bitsPerComponent: 8, bytesPerRow: 4, space: space,
        bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue))
    context.draw(pixel, in: CGRect(x: 0, y: 0, width: 1, height: 1))
    return bytes.prefix(3).map(Int.init)
  }
}
"#;

fn observe(name: &str, fit: &str, read: &str, indicator: &str) -> exact_apple_tool::Result<()> {
    let dir = tempfile::tempdir().map_err(|e| e.to_string())?;
    let source = dir.path().join("app.contract");
    let app = APP.replace("FIT", fit).replace(" READ", read);
    fs::write(&source, app).map_err(|e| e.to_string())?;
    let options = Options {
        simulator: true,
        development: false,
        reference: false,
    };
    let app = build::build_app_core_from(options, name, &source)?;
    let mut device = Simulator::named_for_automation(&format!("{name}-{}", std::process::id()))?;
    let looks = [
        ("light", "[0xd8, 0xec, 0xff]"),
        ("dark", "[0x0e, 0x1a, 0x24]"),
    ];
    let mut result = Ok(());
    for (look, colour) in looks {
        let args = ["simctl", "ui", &device.id, "appearance", look];
        sdk_tool("xcrun", &strings(&args))?;
        // A new installation starts on the first tab.
        device.install(&app)?;
        let test = TEST
            .replace("PRODUCT_IDENTIFIER", &app.identifier)
            .replace("INDICATOR", indicator)
            .replace("LOOK", colour);
        result = result.and(ui::run_xctest(&device, "testPages", &test));
        let args = ["simctl", "uninstall", &device.id, &app.identifier];
        sdk_tool("xcrun", &strings(&args))?;
    }
    let deleted = device.delete();
    result?;
    deleted
}

/// The page fills the screen with its own background and ends at the bar, whatever title or
/// sheet was shown before. A sheet ends at the keyboard.
#[test]
#[ignore = "drives a linked release app on the iOS simulator"]
fn a_page_ends_at_the_bar_that_the_app_draws() -> exact_apple_tool::Result<()> {
    observe("page-ends", "", "", "34")
}

/// The same with `viewport-fit="cover"` and the local inset as padding.
#[test]
#[ignore = "drives a linked release app on the iOS simulator"]
fn a_covering_page_ends_at_the_bar_that_the_app_draws() -> exact_apple_tool::Result<()> {
    let read = r#" padding-top="var(--exact-safe-area-inset-top, 0px)""#;
    observe("page-covers", r#"viewport-fit="cover""#, read, "0")
}
