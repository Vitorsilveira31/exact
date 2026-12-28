use super::{sdk_tool, strings, ui, Simulator};
use exact_apple_tool::build::{self, Options};
use std::fs;

/// One page with its own scheme, pushed and in a sheet, and a page without a scheme. Edit turns
/// the scheme of the first page. Share opens the other page.
const APP: &str = r##"routes nav:
  home "/" Home:
    pushed "/pushed" Own
    sheet "/sheet" modal Own
    plain "/plain" Plain

component App:
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back" FIT width="100%" height="100%":
      outlet

component Bars(name: string, close: action(), edit: action(), share: action()):
  view:
    header:
      button id="back" press=close aria-label="Close":
        image "symbol:close"
      text name role="heading"
      button "Edit" press=edit testId="edit"
    scroll height="100%":
      text "Line"
    row role="toolbar" toolbarPlacement="bottom" aria-label="Actions":
      button "Share" press=share testId="share"

component Home:
  action pushed:
    nav = push(nav, "/pushed")
  action sheet:
    nav = push(nav, "/sheet")
  action plain:
    nav = push(nav, "/plain")
  view:
    column position="absolute" inset=0 padding-top=160 gap=20:
      button "Pushed" testId="pushed" press=pushed
      button "Sheet" testId="sheet" press=sheet
      button "Plain" testId="plain" press=plain

component Own:
  state turned = false
  action close:
    nav = back(nav)
  action turn:
    turned = !turned
  action plain:
    nav = push(nav, "/plain")
  view:
    column position="absolute" inset=0 color-scheme=(turned ? "OTHER" : "SCHEME"):
      Bars(name="Own page", close=close, edit=turn, share=plain)

component Plain:
  action close:
    nav = back(nav)
  view:
    column position="absolute" inset=0:
      Bars(name="Plain page", close=close, edit=close, share=close)
"##;

const TEST: &str = r#"import XCTest

final class Observe: XCTestCase {
  let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")

  @MainActor func testSchemes() throws {
    let own = OWN
    let phone = !own
    app.launch()
    XCTAssertTrue(app.buttons["pushed"].waitForExistence(timeout: 10), app.debugDescription)

    app.buttons["pushed"].tap()
    try check("Own page", dark: own, "pushed")
    let window = app.windows.firstMatch
    let at = { (x: CGFloat) in
      window.coordinate(withNormalizedOffset: CGVector(dx: x, dy: 0.5))
    }
    // A slow drag that ends before the middle cancels Back.
    at(0.005).press(
      forDuration: 0.05, thenDragTo: at(0.3), withVelocity: 150, thenHoldForDuration: 0.5)
    try check("Own page", dark: own, "after a cancelled swipe")
    app.buttons["edit"].tap()
    try check("Own page", dark: phone, "after a change of the scheme")
    app.buttons["edit"].tap()
    try check("Own page", dark: own, "after the change back")
    app.buttons["Close"].firstMatch.tap()
    app.buttons["plain"].tap()
    try check("Plain page", dark: phone, "after Back")
    app.buttons["Close"].firstMatch.tap()
    app.buttons["sheet"].tap()
    try check("Own page", dark: own, "sheet")
    app.buttons["share"].tap()
    try check("Plain page", dark: phone, "pushed in the sheet")
  }

  /// The buttons have the scheme of the page. The title and the clock are readable.
  @MainActor private func check(_ title: String, dark: Bool, _ what: String) throws {
    let text = app.staticTexts[title].firstMatch
    XCTAssertTrue(text.waitForExistence(timeout: 10), what)
    var seen = ""
    let ready = XCTNSPredicateExpectation(
      predicate: NSPredicate { _, _ in
        MainActor.assumeIsolated {
          guard let shot = XCUIScreen.main.screenshot().image.cgImage else { return false }
          let scale = CGFloat(shot.width) / self.app.windows.firstMatch.frame.width
          let clock = CGRect(x: 40, y: 20, width: 90, height: 26)
          let read = { self.levels(shot, $0, scale) }
          let buttons = ["edit", "share"].map { read(self.app.buttons[$0].firstMatch.frame).mean }
          let marks = [text.frame, clock].map(read)
          seen = "buttons \(buttons), title and clock \(marks)"
          return buttons.allSatisfy { dark ? $0 < 100 : $0 > 155 }
            && marks.allSatisfy { $0.range > 120 }
        }
      }, object: nil)
    if XCTWaiter.wait(for: [ready], timeout: 6) != .completed { XCTFail("\(what): \(seen)") }
  }

  private func levels(_ shot: CGImage, _ frame: CGRect, _ scale: CGFloat) -> (
    mean: Int, range: Int
  ) {
    let area = frame.applying(CGAffineTransform(scaleX: scale, y: scale)).integral
    guard !area.isEmpty, let part = shot.cropping(to: area) else { return (-1, 0) }
    var bytes = [UInt8](repeating: 0, count: part.width * part.height)
    let context = CGContext(
      data: &bytes, width: part.width, height: part.height, bitsPerComponent: 8,
      bytesPerRow: part.width, space: CGColorSpaceCreateDeviceGray(),
      bitmapInfo: CGImageAlphaInfo.none.rawValue)
    context?.draw(part, in: CGRect(x: 0, y: 0, width: part.width, height: part.height))
    let sum = bytes.reduce(0) { $0 + Int($1) }
    return (sum / bytes.count, Int(bytes.max()!) - Int(bytes.min()!))
  }
}
"#;

fn observe(name: &str, fit: &str) -> exact_apple_tool::Result<()> {
    let dir = tempfile::tempdir().map_err(|e| e.to_string())?;
    let mut device = Simulator::named_for_automation(&format!("{name}-{}", std::process::id()))?;
    let mut result = Ok(());
    for (look, scheme) in [("light", "dark"), ("dark", "light")] {
        let source = dir.path().join("app.contract");
        let app = APP
            .replace("FIT", fit)
            .replace("SCHEME", scheme)
            .replace("OTHER", look);
        fs::write(&source, app).map_err(|e| e.to_string())?;
        let options = Options {
            simulator: true,
            development: false,
            reference: false,
        };
        let app = build::build_app_core_from(options, name, &source)?;
        let args = ["simctl", "ui", &device.id, "appearance", look];
        sdk_tool("xcrun", &strings(&args))?;
        device.install(&app)?;
        let test = TEST
            .replace("PRODUCT_IDENTIFIER", &app.identifier)
            .replace("OWN", &(scheme == "dark").to_string());
        result = result.and(ui::run_xctest(&device, "testSchemes", &test));
        let args = ["simctl", "uninstall", &device.id, &app.identifier];
        sdk_tool("xcrun", &strings(&args))?;
    }
    let deleted = device.delete();
    result?;
    deleted
}

/// The bars of a page have its `color-scheme`, on a phone with the other one. The app has a
/// background, and the strip above the page keeps it with a readable clock.
#[test]
#[ignore = "drives a linked release app on the iOS simulator"]
fn bars_follow_the_scheme_of_their_page() -> exact_apple_tool::Result<()> {
    observe(
        "bar-schemes",
        r#"background-color="light-dark(#ffffff, #000000)""#,
    )
}

/// The same for a page that starts behind the status bar, in an app that also links the
/// declared style of the status bar.
#[test]
#[ignore = "drives a linked release app on the iOS simulator"]
fn bars_follow_the_scheme_of_a_covering_page() -> exact_apple_tool::Result<()> {
    observe(
        "bar-schemes-cover",
        r#"viewport-fit="cover" status-bar-style="auto""#,
    )
}
