import XCTest

/// Counts what the documents ask of the network. The simulator shares its loopback with this test.
private final class Network: @unchecked Sendable {
  private let socket: Int32
  private let source: DispatchSourceRead
  private let lock = NSLock()
  private var asked = 0
  var count: Int { lock.withLock { asked } }

  init() {
    let socket = Darwin.socket(AF_INET, SOCK_STREAM, 0)
    self.socket = socket
    var yes: Int32 = 1
    setsockopt(socket, SOL_SOCKET, SO_REUSEADDR, &yes, socklen_t(MemoryLayout<Int32>.size))
    var address = sockaddr_in()
    address.sin_len = UInt8(MemoryLayout<sockaddr_in>.size)
    address.sin_family = sa_family_t(AF_INET)
    address.sin_port = in_port_t(48911).bigEndian
    address.sin_addr.s_addr = inet_addr("127.0.0.1")
    let bound = withUnsafePointer(to: &address) {
      $0.withMemoryRebound(to: sockaddr.self, capacity: 1) {
        bind(socket, $0, socklen_t(MemoryLayout<sockaddr_in>.size))
      }
    }
    precondition(bound == 0 && listen(socket, 8) == 0, "port 48911 is in use")
    source = DispatchSource.makeReadSource(fileDescriptor: socket, queue: .global())
    source.setEventHandler { [weak self] in
      guard let self else { return }
      Darwin.close(accept(socket, nil, nil))
      lock.withLock { self.asked += 1 }
    }
    source.activate()
  }

  func close() {
    source.cancel()
    Darwin.close(socket)
  }
}

/// The processes that show web pages in this simulator. They have the same parent as this test.
private func webProcesses() -> [pid_t] {
  let row = MemoryLayout<kinfo_proc>.stride
  var query = [CTL_KERN, KERN_PROC, KERN_PROC_ALL]
  var size = 0
  sysctl(&query, 3, nil, &size, nil, 0)
  var rows = [kinfo_proc](repeating: kinfo_proc(), count: size / row + 100)
  size = rows.count * row
  sysctl(&query, 3, &rows, &size, nil, 0)
  let children = rows.prefix(size / row).filter { $0.kp_eproc.e_ppid == getppid() }
  return children.map(\.kp_proc.p_pid).filter { id in
    var query = [CTL_KERN, KERN_PROCARGS2, id]
    var path = [UInt8](repeating: 0, count: 1 << 20)
    var size = path.count
    return sysctl(&query, 3, &path, &size, nil, 0) == 0
      && String(decoding: path.prefix(size), as: UTF8.self).contains("WebKit.WebContent")
  }
}

final class Observe: XCTestCase {
  private let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")

  private func element(_ id: String) -> XCUIElement {
    app.descendants(matching: .any).matching(identifier: id).firstMatch
  }

  private func waits(
    _ what: String, _ seconds: Double = 20, line: UInt = #line, _ done: () -> Bool
  ) {
    let end = Date().addingTimeInterval(seconds)
    while !done() {
      if Date() > end {
        return XCTFail("\(what)\n\(app.debugDescription)", line: line)
      }
      RunLoop.current.run(until: Date().addingTimeInterval(0.1))
    }
  }

  private func shows(_ id: String, _ text: String, line: UInt = #line) {
    waits("missing \(text) in \(id)", line: line) { element(id).label == text }
  }

  private func height(_ id: String, _ height: CGFloat, line: UInt = #line) {
    waits("\(id) is not \(height) high", line: line) {
      abs(element(id).frame.height - height) < 1
    }
  }

  /// Whether the frame shows this line of its document.
  private func sees(_ frame: XCUIElement, _ line: String) -> Bool {
    let line = frame.staticTexts[line]
    return line.exists && frame.frame.contains(line.frame)
  }

  private var place: Double { Double(element("place").label.dropFirst(3)) ?? -1 }

  private func picture(_ name: String) {
    let shot = XCTAttachment(screenshot: app.screenshot())
    (shot.name, shot.lifetime) = (name, .keepAlways)
    add(shot)
  }

  func testReader() {
    let network = Network()
    defer { network.close() }
    XCUIDevice.shared.orientation = .portrait
    let existing = Set(webProcesses())
    app.launch()
    defer { app.terminate() }
    // Each document loads once, and a frame without a height takes that of its document.
    shows("loads", "4 loads")
    height("fixed", 300)
    height("row-one", 90)
    height("whole", 2000)
    XCTAssertFalse(app.staticTexts["The script ran"].exists)
    XCTAssertTrue(app.staticTexts["Chapter one"].firstMatch.exists)

    // The capped frame opens at its place and scrolls by itself.
    let fixed = element("fixed")
    let top = fixed.frame.minY
    let line = fixed.staticTexts["Line 11"]
    waits("the chapter does not open at Line 11") { abs(line.frame.minY - top) < 20 }
    picture("opened")
    fixed.swipeUp(velocity: .slow)
    waits("the chapter did not scroll") { place > 550 }
    XCTAssertEqual(fixed.frame.minY, top)

    // A second load returns to the same place.
    waits("the chapter does not come to rest") {
      let before = place
      RunLoop.current.run(until: Date().addingTimeInterval(0.5))
      return place == before
    }
    let kept = place
    app.buttons["again"].tap()
    shows("loads", "5 loads")
    XCTAssertEqual(place, kept)

    // A row that moves keeps its document. A row that leaves releases it.
    app.buttons["turn"].tap()
    waits("the rows did not turn") { element("row-two").frame.minY < element("row-one").frame.minY }
    XCTAssertEqual(element("loads").label, "5 loads")
    app.buttons["toggle"].tap()
    waits("the rows did not leave") { !element("row-one").exists }
    app.buttons["toggle"].tap()
    shows("loads", "7 loads")

    // A rotation lays the document out again.
    XCUIDevice.shared.orientation = .landscapeLeft
    height("whole", 1200)
    // The app hears where the chapter is now.
    let line20 = fixed.staticTexts["Line 20"]
    waits("the place is not that of the chapter") {
      abs(line20.frame.minY - fixed.frame.minY - (19 * 30 - place)) < 6
    }
    picture("landscape")
    XCUIDevice.shared.orientation = .portrait
    height("whole", 2000)
    XCTAssertEqual(element("loads").label, "7 loads")

    // A link inside the document scrolls it, and loads nothing.
    let start = fixed.links["To the start"]
    waits("the link is out of reach") {
      if start.exists, fixed.frame.contains(start.frame) { return true }
      fixed.swipeUp(velocity: .slow)
      return false
    }
    start.tap()
    let first = fixed.staticTexts["Chapter one"]
    waits("the link did not scroll") { place == 0 && abs(first.frame.minY - top) < 5 }
    XCTAssertEqual(element("loads").label, "7 loads")

    // The system searches the document, which stays at the second match when Find closes.
    app.buttons["find"].tap()
    let field = app.searchFields.firstMatch
    XCTAssertTrue(field.waitForExistence(timeout: 20), app.debugDescription)
    field.typeText("harbour\n")
    let matches = [8, 33].map { "Line \($0), the harbour" }
    func match() -> Int? { matches.firstIndex { sees(fixed, $0) } }
    waits("Find did not show a match") { match() != nil }
    let found = match()
    app.buttons["find.nextButton"].tap()
    waits("Find did not go to the other match") { match().map { $0 != found } == true }
    let second = matches[match()!]
    picture("found")
    app.buttons["find.doneButton"].tap()
    waits("Find did not close") { !field.exists }
    XCTAssertTrue(sees(fixed, second))

    // A frame that fits its document leaves the drag to the page.
    let whole = element("whole")
    let edge = whole.frame.minY
    whole.swipeUp(velocity: .slow)
    waits("the page did not scroll") { whole.frame.minY < edge - 50 }
    // Its text stays in place where the frame passes the edges of the screen.
    let text = whole.staticTexts["Line 20"]
    waits("Line 20 moved in its frame") {
      if whole.frame.minY > 0 { whole.swipeUp(velocity: .slow) }
      return whole.frame.minY <= 0 && abs(text.frame.minY - whole.frame.minY - 950) < 5
    }

    // The app hears of a link. The document stays.
    let note = whole.links["Read the note"]
    waits("the note is out of reach") {
      // XCTest can call a link hittable that the page has clipped.
      if element("page").frame.contains(note.frame) { return true }
      element("page").swipeDown(velocity: .slow)
      return false
    }
    note.tap()
    shows("went", "https://example.org/note")
    whole.buttons["Send the form"].tap()
    XCTAssertTrue(whole.staticTexts["Chapter one"].exists)

    func endPages() {
      let processes = webProcesses().filter { !existing.contains($0) }
      XCTAssertFalse(processes.isEmpty)
      for process in processes { XCTAssertEqual(kill(process, SIGKILL), 0) }
    }

    // Each document opens again at its saved place after the first process loss.
    let before = place
    let startTime = ProcessInfo.processInfo.systemUptime
    endPages()
    shows("loads", "11 loads")
    XCTAssertEqual(place, before)
    waits("the chapter lost its place") { sees(fixed, second) }

    // Only the two replacement documents may recover from the next loss.
    app.buttons["next"].tap()
    shows("loads", "13 loads")
    endPages()
    let refusal = "Unable to display this document. Use a local HTML file or UTF-8 HTML data."
    waits("the chapter kept reopening") { fixed.staticTexts[refusal].exists }
    XCTAssertLessThan(ProcessInfo.processInfo.systemUptime - startTime, 10)
    shows("loads", "15 loads")
    XCTAssertTrue(element("row-one").staticTexts["Row one edition 2"].exists)
    XCTAssertEqual(network.count, 0)
    // The count hears of a connection when there is one.
    URLSession.shared.dataTask(with: URL(string: "http://127.0.0.1:48911/")!).resume()
    waits("the count is deaf") { network.count > 0 }
  }
}
