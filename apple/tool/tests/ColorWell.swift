import XCTest

final class Observe: XCTestCase {
  let app = XCUIApplication(bundleIdentifier: "BUNDLE")

  private func shows(_ text: String) {
    XCTAssertTrue(app.staticTexts[text].waitForExistence(timeout: 5), app.debugDescription)
  }

  private func cell(_ name: String) -> XCUIElement {
    app.otherElements["UIColorPicker"].firstMatch.otherElements[name].firstMatch
  }

  /// Open a well's picker and choose the cell with this name in the grid.
  private func choose(_ name: String, in well: String) {
    app.buttons[well].firstMatch.tap()
    let picker = app.otherElements["UIColorPicker"].firstMatch
    XCTAssertTrue(picker.waitForExistence(timeout: 5), app.debugDescription)
    XCTAssertTrue(app.staticTexts[well].exists, app.debugDescription)
    let choice = cell(name)
    XCTAssertTrue(choice.waitForExistence(timeout: 5), app.debugDescription)
    choice.tap()
  }

  private func closed() {
    let picker = app.otherElements["UIColorPicker"].firstMatch
    XCTAssertTrue(picker.waitForNonExistence(timeout: 5), app.debugDescription)
  }

  func testColor() {
    continueAfterFailure = false
    app.launch()
    let well = app.buttons["Highlight color"].firstMatch
    XCTAssertTrue(well.waitForExistence(timeout: 20), app.debugDescription)
    let azure = well.value as? String
    shows("No preview")

    // Six digits are an opaque colour at first, too.
    let slider = app.sliders["sliderAlpha"].firstMatch
    app.buttons["Solid"].firstMatch.tap()
    XCTAssertTrue(slider.waitForExistence(timeout: 5), app.debugDescription)
    XCTAssertEqual(slider.value as? String, "100%")
    app.buttons["close"].firstMatch.tap()
    closed()
    shows("Solid #ffff00")

    // The page has the colour while the picker is open. It keeps white in place of black, which
    // the open picker and the well show too.
    choose("black 0", in: "Highlight color")
    shows("Tint #ffffff")
    shows("Previewed")
    let white = expectation(
      for: NSPredicate(format: "isSelected == true"), evaluatedWith: cell("white 100"))
    wait(for: [white], timeout: 5)
    XCTAssertEqual(well.value as? String, "white")
    // It saves when the picker closes.
    shows("Saved")
    app.buttons["close"].firstMatch.tap()
    closed()
    shows("Saved #ffffff;")

    // A tap beside the picker closes it too.
    choose("red 64", in: "Highlight color")
    shows("Tint #ff8c82")
    app.coordinate(withNormalizedOffset: CGVector(dx: 0.9, dy: 0.1)).tap()
    closed()
    shows("Saved #ffffff;#ff8c82;")

    // The same colour again is no change.
    choose("red 64", in: "Highlight color")
    app.buttons["close"].firstMatch.tap()
    closed()
    shows("Saved #ffffff;#ff8c82;")

    // The app sets the colour.
    XCTAssertNotEqual(well.value as? String, azure)
    app.buttons["Reset"].firstMatch.tap()
    shows("Tint #336699")
    XCTAssertEqual(well.value as? String, azure)
    shows("Saved #ffffff;#ff8c82;")

    // An action that keeps its colour takes the choice back.
    let strict = app.buttons["Fixed color"].firstMatch
    let before = strict.value as? String
    choose("white 100", in: "Fixed color")
    shows("Asked 0")
    app.buttons["close"].firstMatch.tap()
    closed()
    shows("Asked 1")
    XCTAssertEqual(strict.value as? String, before)

    app.buttons["Opacity"].firstMatch.tap()
    XCTAssertTrue(slider.waitForExistence(timeout: 5), app.debugDescription)
    slider.adjust(toNormalizedSliderPosition: 0)
    shows("Highlight #ffff0000")
    shows("Saved #ffffff;#ff8c82;")
    app.buttons["close"].firstMatch.tap()
    closed()
    shows("Saved #ffffff;#ff8c82;#ffff0000;")

    // The app has set six digits, an opaque colour. The picker answers with eight.
    shows("Solid #00ff00")
    app.buttons["Solid"].firstMatch.tap()
    XCTAssertTrue(slider.waitForExistence(timeout: 5), app.debugDescription)
    XCTAssertEqual(slider.value as? String, "100%")
    slider.adjust(toNormalizedSliderPosition: 0)
    // The drag ends near zero, not always on it.
    let faded = app.staticTexts.matching(
      NSPredicate(format: "label MATCHES %@", "Solid #00ff000[0-9a-f]")
    ).firstMatch
    XCTAssertTrue(faded.waitForExistence(timeout: 5), app.debugDescription)
    let answer = faded.label.dropFirst("Solid ".count)
    app.buttons["close"].firstMatch.tap()
    closed()
    shows("Saved #ffffff;#ff8c82;#ffff0000;\(answer);")
  }
}
