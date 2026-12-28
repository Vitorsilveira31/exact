import WebKit

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    guard let host = sessionView else { fatalError("Missing window") }
    func node(_ id: String) -> UInt32? { host.testIds.first { $0.value == id }?.key }
    func reader() -> FindReader? { node("chapter").flatMap { host.views[$0] } as? FindReader }
    // An optimized build drops the message of a precondition.
    func require(_ held: Bool, _ step: String) { if !held { fatalError(step) } }
    func pump(_ step: String, _ done: () -> Bool) {
      let deadline = Date().addingTimeInterval(20)
      while !done() {
        let places = node("places").flatMap { host.snapshot?.text($0) }
        if Date() > deadline { fatalError("\(step): \(places ?? "nil")") }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.02))
      }
    }
    func saved(_ places: String) {
      pump("the app saves \(places)") {
        node("places").flatMap { host.snapshot?.text($0) } == places
      }
    }
    func press(_ id: String) { require(host.performAccessiblePress(node(id)!), id) }
    /// The heading of the document that shows, and how far it has scrolled.
    func shows(_ expected: String) {
      var now = ""
      var waiting = false
      pump("the reader shows \(expected)") {
        if !waiting, let web = reader()?.content {
          waiting = true
          let read = "`${document.querySelector('h1')?.textContent} ${scrollY}`"
          web.evaluateJavaScript(read, in: nil, in: .world(name: "test")) { result in
            now = (try? result.get()) as? String ?? ""
            waiting = false
          }
        }
        return now == expected
      }
    }
    func wheel(_ down: Int32) {
      // A document takes the wheel once it has drawn.
      RunLoop.main.run(until: Date().addingTimeInterval(0.5))
      let event = CGEvent(
        scrollWheelEvent2Source: nil, units: .pixel, wheelCount: 1, wheel1: -down, wheel2: 0,
        wheel3: 0)!
      reader()!.content!.scrollWheel(with: NSEvent(cgEvent: event)!)
    }

    require(macCoreOffMain == expectWorker, "worker")
    shows("One 640")
    saved("640 0")
    wheel(100)
    saved("740 0")
    press("turn")
    shows("Two 0")
    wheel(200)
    saved("740 200")
    press("turn")
    shows("One 740")
    saved("740 200")
    require(!reader()!.isFindBarVisible, "Find is closed")
    press("search")
    pump("the Find bar opens") { reader()!.isFindBarVisible }
    shows("One 740")

    // The app has a command for one of Find's keys.
    let window = host.window!
    host.isWindowKey = true
    require(window.makeFirstResponder(reader()!.content!), "the focus")
    let key = NSEvent.keyEvent(
      with: .keyDown, location: .zero, modifierFlags: .command, timestamp: 0,
      windowNumber: window.windowNumber, context: nil, characters: "g",
      charactersIgnoringModifiers: "g", isARepeat: false, keyCode: 5)!
    require(window.performKeyEquivalent(with: key), "the key")
    saved("740 201")
  }
}
