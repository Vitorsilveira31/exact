import XCTest

final class Observe: XCTestCase {
  func testTitleSegments() {
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    defer { app.terminate() }

    let bar = app.navigationBars.firstMatch
    let deck = bar.buttons["Deck"]
    let cards = bar.buttons["Cards"]
    let back = bar.buttons.firstMatch
    let page = app.staticTexts["Card page"]
    func expect(_ text: String) {
      XCTAssertTrue(app.staticTexts[text].waitForExistence(timeout: 10), text)
    }
    func expectCards(_ step: String) {
      let shown = NSPredicate { _, _ in
        cards.exists && cards.isHittable && cards.isSelected && !deck.isSelected
      }
      wait(for: [expectation(for: shown, evaluatedWith: app)], timeout: 10)
      XCTAssertEqual(app.segmentedControls.count, 1, step)
    }

    expect("Deck panel, 0 edits")
    XCTAssertTrue(deck.isSelected)
    XCTAssertEqual(bar.segmentedControls["Views"].buttons.count, 2)
    cards.tap()
    expect("Cards panel, 0 edits")
    expectCards("after a tap")
    expect("Changes 1, repeats 0")
    cards.tap()
    expect("Changes 1, repeats 1")

    let center = cards.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.5))
    let outside = cards.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 6))
    center.press(forDuration: 0.1, thenDragTo: outside)

    // Wait for the next action to reach the bar before checking that the drag sent no press.
    app.buttons["Freeze"].tap()
    XCTAssertTrue(
      bar.segmentedControls["Frozen views"].waitForExistence(timeout: 10), "a new list name")
    expect("Changes 1, repeats 1")
    expectCards("after dragging off the selected segment")

    // The app keeps its selection when it declines a tap.
    deck.tap()
    expectCards("after a declined tap")

    app.buttons["Open card"].tap()
    XCTAssertTrue(page.waitForExistence(timeout: 10))
    let edge = app.coordinate(withNormalizedOffset: CGVector(dx: 0.005, dy: 0.5))
    let short = app.coordinate(withNormalizedOffset: CGVector(dx: 0.13, dy: 0.5))
    edge.press(forDuration: 0.05, thenDragTo: short, withVelocity: .slow, thenHoldForDuration: 0.3)
    XCTAssertTrue(page.waitForExistence(timeout: 10))
    XCTAssertFalse(cards.exists, "a cancelled swipe keeps the card's bar")
    let far = app.coordinate(withNormalizedOffset: CGVector(dx: 0.9, dy: 0.5))
    edge.press(forDuration: 0.05, thenDragTo: far)
    expectCards("after a swipe")
    XCTAssertFalse(page.exists)

    bar.buttons["More"].tap()
    app.buttons["Edit"].tap()
    expect("Cards panel, 1 edits")
    expectCards("after the menu")

    // Back's menu names the deck by its heading. UIKit puts the first row over the button.
    app.buttons["Open card"].tap()
    XCTAssertTrue(page.waitForExistence(timeout: 10))
    back.coordinate(withNormalizedOffset: CGVector(dx: 0.1, dy: 0.5)).press(forDuration: 0.9)
    let choice = app.buttons["Kanji"]
    XCTAssertTrue(choice.isHittable, "Back names the deck")
    choice.tap()
    expectCards("after Back's menu")
  }
}
