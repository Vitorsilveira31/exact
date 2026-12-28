import XCTest

final class Observe: XCTestCase {
  @MainActor private func expect(_ element: XCUIElement, present: Bool = true) {
    let deadline = Date().addingTimeInterval(90)
    while element.exists != present && Date() < deadline {
      RunLoop.main.run(until: Date().addingTimeInterval(0.08))
    }
    XCTAssertEqual(element.exists, present)
  }

  @MainActor func testReceiveLink() throws {
    continueAfterFailure = false
    let sender = XCUIApplication(bundleIdentifier: "com.example.sender")
    let reader = XCUIApplication(bundleIdentifier: "com.example.reader")
    let send = sender.buttons["Share score"].firstMatch
    let target = sender.cells["Reader"].firstMatch
    sender.launch()
    expect(send)
    send.tap()
    expect(sender.cells["League"].firstMatch)
    XCTAssertFalse(target.exists, "an app that takes no text")
    share("Share link", from: sender, to: target)
    expect(target, present: false)
    XCTAssertEqual(sender.state, .runningForeground)
    reader.launch()
    expect(reader.staticTexts["https://example.org/a+b?x=1&y=%26z#part-2"].firstMatch)
    reader.launch()
    expect(reader.staticTexts["Home"].firstMatch)
  }

  /// Opens the sheet of the sender and taps the app in it. Returns the time of the tap.
  @MainActor @discardableResult private func share(
    _ button: String, from sender: XCUIApplication, to target: XCUIElement
  ) -> ContinuousClock.Instant {
    sender.launch()
    let send = sender.buttons[button].firstMatch
    expect(send)
    send.tap()
    expect(target)
    // A tap on the sheet while it slides in is lost.
    var frame = CGRect.null
    while target.frame != frame {
      frame = target.frame
      RunLoop.main.run(until: Date().addingTimeInterval(0.3))
    }
    let start = ContinuousClock.now
    target.tap()
    return start
  }

  /// The share opens in the app once.
  @MainActor private func expectDraft(
    _ text: String, in app: XCUIApplication, from sender: XCUIApplication, to target: XCUIElement
  ) {
    expect(target, present: false)
    XCTAssertEqual(sender.state, .runningForeground)
    app.launch()
    expect(app.staticTexts[text].firstMatch)
    app.launch()
    expect(app.staticTexts["Home"].firstMatch)
  }

  @MainActor func testPostText() throws {
    continueAfterFailure = false
    let sender = XCUIApplication(bundleIdentifier: "com.example.sender")
    let ranking = XCUIApplication(bundleIdentifier: "com.example.ranking")
    let target = sender.cells["Ranking"].firstMatch
    let score = "Puzzle 0:39 + 5% & #place café"
    share("Share score", from: sender, to: target)
    expectDraft(score, in: ranking, from: sender, to: target)
    ranking.buttons["Sign in"].firstMatch.tap()
    expect(ranking.staticTexts["Signed in"].firstMatch)
    ranking.terminate()

    share("Share score", from: sender, to: target)
    expect(sender.staticTexts["✓"].firstMatch)
    let line = sender.staticTexts["Ranked 2 of 4"].firstMatch
    expect(line)
    let sheet = XCTAttachment(screenshot: XCUIScreen.main.screenshot())
    sheet.lifetime = .keepAlways
    add(sheet)
    sender.buttons["OK"].firstMatch.tap()
    expect(target, present: false)
    XCTAssertEqual(sender.state, .runningForeground)
    XCTAssertEqual(ranking.state, .notRunning)
    ranking.launch()
    expect(ranking.staticTexts["Home"].firstMatch)

    for (button, draft) in [
      ("Throw", "Throw"), ("Share practice", "Practice 0:39"), ("Multiline", "Multiline"),
      ("Oversized", "Oversized"), ("Timeout", "Timeout"),
    ] {
      share(button, from: sender, to: target)
      expectDraft(draft, in: ranking, from: sender, to: target)
    }
  }

  @MainActor func testPostSignedIn() throws {
    continueAfterFailure = false
    let sender = XCUIApplication(bundleIdentifier: "com.example.sender")
    let club = XCUIApplication(bundleIdentifier: "com.example.club")
    let target = sender.cells["Club"].firstMatch
    let score = "Puzzle 0:39 + 5% & #place café"
    share("Share score", from: sender, to: target)
    expectDraft(score, in: club, from: sender, to: target)
    club.terminate()

    let system = XCUIApplication(bundleIdentifier: "com.apple.springboard")
    func signIn(_ answer: String) {
      club.buttons["Sign in"].firstMatch.tap()
      let prompt = system.buttons[answer].firstMatch
      expect(prompt)
      prompt.tap()
    }
    func openShare() {
      share("Throw", from: sender, to: target)
      expect(target, present: false)
      club.launch()
      expect(club.staticTexts["Throw"].firstMatch)
    }
    // A cancelled sign-in keeps the page and nothing else: a later one opens where it began.
    openShare()
    signIn("Cancel")
    expect(system.buttons["Cancel"].firstMatch, present: false)
    expect(club.staticTexts["Throw"].firstMatch)
    club.buttons["Back to scores"].firstMatch.tap()
    expect(club.staticTexts["Home"].firstMatch)
    signIn("Continue")
    expect(club.staticTexts["Signed in as ada"].firstMatch)
    expect(club.staticTexts["Home"].firstMatch)
    XCTAssertFalse(club.staticTexts["Throw"].exists)
    club.buttons["Sign out"].firstMatch.tap()
    expect(club.buttons["Sign in"].firstMatch)
    club.terminate()

    openShare()
    signIn("Continue")
    expect(club.staticTexts["Signed in as ada"].firstMatch)
    expect(club.staticTexts["Throw"].firstMatch)
    club.terminate()

    share("Share score", from: sender, to: target)
    expect(sender.staticTexts["Ranked 2 of 4"].firstMatch)
    sender.buttons["OK"].firstMatch.tap()
    expect(target, present: false)
    XCTAssertEqual(club.state, .notRunning)

    share("Throw", from: sender, to: target)
    expectDraft("Throw", in: club, from: sender, to: target)
    expect(club.staticTexts["Signed in as ada"].firstMatch)
  }

  @MainActor func testReviewQueue() throws {
    continueAfterFailure = false
    let sender = XCUIApplication(bundleIdentifier: "com.example.sender")
    let queue = XCUIApplication(bundleIdentifier: "com.example.queue")
    let target = sender.cells["Queue"].firstMatch
    let texts = ["Practice 0:39", "Throw", "Multiline"]
    for button in ["Share practice", "Throw", "Multiline"] {
      sender.launch()
      let send = sender.buttons[button].firstMatch
      expect(send)
      send.tap()
      expect(target)
      target.tap()
      expect(target, present: false)
    }
    // The app stops before it saves the first share.
    queue.launch()
    expect(queue.staticTexts[texts[0]].firstMatch)
    queue.terminate()
    queue.launch()
    for (index, text) in texts.enumerated() {
      expect(queue.staticTexts[text].firstMatch)
      let note = queue.textFields["Note"].firstMatch
      expect(note)
      note.tap()
      note.typeText("Draft \(index)")
      // A tap is lost while one app still covers the other.
      sender.activate()
      XCTAssertTrue(queue.wait(for: .runningBackground, timeout: 90))
      queue.activate()
      XCTAssertTrue(sender.wait(for: .runningBackground, timeout: 90))
      expect(queue.staticTexts[text].firstMatch)
      XCTAssertEqual(note.value as? String, "Draft \(index)", "a share opened over a draft")
      queue.buttons["Next"].firstMatch.tap()
      expect(queue.staticTexts["Save this one first"].firstMatch)
      XCTAssertEqual(note.value as? String, "Draft \(index)", "a share opened over a draft")
      queue.buttons["Save"].firstMatch.tap()
      expect(queue.staticTexts["Saved"].firstMatch)
      queue.buttons["Next"].firstMatch.tap()
    }
    expect(queue.staticTexts["All done"].firstMatch)
    // Each share took the place of the one before.
    queue.buttons["Back"].firstMatch.tap()
    expect(queue.staticTexts["Library"].firstMatch)
  }

  @MainActor func testReceiveText() throws {
    continueAfterFailure = false
    let sender = XCUIApplication(bundleIdentifier: "com.example.sender")
    let league = XCUIApplication(bundleIdentifier: "com.example.league")
    let target = sender.cells["League"].firstMatch
    for (button, title, line) in [
      ("Share invalid", "Can't accept share", "That isn't a puzzle result."),
      ("Share practice", "✓", "Practice time: 39 seconds"),
    ] {
      share(button, from: sender, to: target)
      expect(sender.staticTexts[title].firstMatch)
      let result = sender.staticTexts[line].firstMatch
      expect(result)
      sender.buttons["OK"].firstMatch.tap()
      expect(result, present: false)
      if button == "Share practice" { expect(target, present: false) }
      XCTAssertEqual(sender.state, .runningForeground)
      XCTAssertEqual(league.state, .notRunning)
    }
    let score = "Puzzle 0:39 + 5% & #place café"
    for (index, (button, draft)) in [
      ("Share score", score), ("Share score", score), ("Throw", "Throw"),
      ("Multiline", "Multiline"), ("Oversized", "Oversized"), ("Timeout", "Timeout"),
    ].enumerated() {
      let start = share(button, from: sender, to: target)
      expect(target, present: false)
      if button == "Timeout" {
        XCTAssertGreaterThanOrEqual(start.duration(to: .now), .seconds(9))
      }
      XCTAssertEqual(sender.state, .runningForeground)
      if index == 0 {
        XCTAssertEqual(league.state, .notRunning)
        league.launch()
      } else {
        league.activate()
      }
      expect(league.staticTexts[draft].firstMatch)
      league.launch()
      expect(league.staticTexts["Home"].firstMatch)
    }
  }
}
