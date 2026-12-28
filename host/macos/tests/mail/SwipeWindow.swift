extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("missing swipe window or wrong engine")
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func text(_ name: String) -> String { find(name).flatMap { host.snapshot?.text($0) } ?? "" }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(15)
      while !ready() {
        if Date() > deadline {
          fatalError("waiting for \(label), score \(text("score")), log \(text("log"))")
        }
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
    }
    until("the card") { find("card") != nil }
    if !window.isKeyWindow { window.becomeKey() }
    func view(_ name: String) -> NSView { host.views[find(name)!]! }
    func point(_ view: NSView, _ x: CGFloat) -> NSPoint {
      view.convert(NSPoint(x: x, y: view.bounds.midY), to: nil)
    }
    func send(_ type: NSEvent.EventType, _ p: NSPoint) {
      window.sendEvent(
        NSEvent.mouseEvent(
          with: type, location: p, modifierFlags: [],
          // An event can be older than the frame drawn before it arrives.
          timestamp: ProcessInfo.processInfo.systemUptime - 0.03,
          windowNumber: window.windowNumber,
          context: nil, eventNumber: 1, clickCount: 1, pressure: type == .leftMouseUp ? 0 : 0.5)!)
    }
    func drag(_ start: NSPoint, _ dx: CGFloat, _ dy: CGFloat = 0, events: Int = 10) {
      send(.leftMouseDown, start)
      for i in 1...events {
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
        let part = CGFloat(i) / CGFloat(events)
        send(.leftMouseDragged, NSPoint(x: start.x + dx * part, y: start.y - dy * part))
      }
    }
    func end(_ start: NSPoint, _ dx: CGFloat, _ dy: CGFloat = 0) {
      send(.leftMouseUp, NSPoint(x: start.x + dx, y: start.y - dy))
    }
    func swipe(_ name: String, _ dx: CGFloat, at x: CGFloat = 150) {
      let start = point(view(name), x)
      drag(start, dx)
      end(start, dx)
    }
    func press(_ p: NSPoint) {
      send(.leftMouseDown, p)
      send(.leftMouseUp, p)
    }
    func check(_ ok: Bool, _ message: @autoclosure () -> String, line: Int = #line) {
      if !ok {
        fatalError("line \(line): \(message()), score \(text("score")), log \(text("log"))")
      }
    }
    var logged = ""
    func logs(_ more: String, line: Int = #line) {
      logged += more
      until("line \(line) to log \(logged)") { text("log") == logged }
    }

    // The threshold counts on release, and each direction has its own action.
    let card = view("card")
    let home = card.frame.minX
    let start = point(card, 150)
    let recorder = PressRecorder.install()
    func toggle(_ on: Bool) {
      let before = card.frame
      check(host.performAccessiblePress(find("cues")!), "missing switch")
      until("the cue setting") {
        host.snapshot?.sideText(find("card")!, .gesture).contains(
          on ? "haptic=both" : "haptic=none") == true
      }
      check(card.frame == before, "changing cues moved the held card")
    }
    for sign: CGFloat in [-1, 1] {
      recorder.patterns = []
      drag(start, sign * 90)
      send(.leftMouseDragged, NSPoint(x: start.x + sign * 30, y: start.y))
      end(start, sign * 30)
      until("the card at rest") { card.frame.minX == home }
      check(recorder.patterns == [.alignment, .alignment], "missing paired cues")
      check(text("score") == "0", "a return graded the card")
    }
    recorder.patterns = []
    drag(start, 30)
    toggle(false)
    send(.leftMouseDragged, NSPoint(x: start.x + 90, y: start.y))
    toggle(true)
    check(recorder.patterns.isEmpty, "a silent crossing replayed")
    send(.leftMouseDragged, NSPoint(x: start.x + 30, y: start.y))
    check(recorder.patterns == [.alignment], "missing return after enabling cues")
    send(.leftMouseDragged, NSPoint(x: start.x + 90, y: start.y))
    toggle(false)
    end(start, 90)
    until("the silent release") { text("score") == "1" && card.frame.minX == home }
    swipe("card", -90)
    until("the silent left swipe") { text("score") == "0" && card.frame.minX == home }
    check(recorder.patterns == [.alignment, .alignment], "a silent swipe played a cue")
    toggle(true)
    drag(start, 40)
    check(abs(card.frame.minX - home - 40) < 6, "the card moved \(card.frame.minX - home)")
    end(start, 40)
    until("the card at rest") { card.frame.minX == home }
    check(text("score") == "0", "a short drag counted")
    swipe("card", 90)
    until("one swipe to the right") { text("score") == "1" }
    until("the card back") { card.frame.minX == home }
    swipe("card", -90)
    until("one swipe to the left") { text("score") == "0" }
    until("the card back") { card.frame.minX == home }
    // A fast mouse sends few events.
    drag(start, 90, events: 2)
    end(start, 90)
    until("a fast swipe to the right") { text("score") == "1" }
    until("the card back") { card.frame.minX == home }
    drag(start, -90, events: 1)
    end(start, -90)
    until("a fast swipe to the left") { text("score") == "0" }
    until("the card back") { card.frame.minX == home }
    // The next drag catches a card that is still on its way back.
    swipe("card", 90)
    until("the card to return") { card.frame.minX < home + 60 }
    check(card.frame.minX > home, "the card is back already")
    swipe("card", 90)
    until("two swipes in a row") { text("score") == "2" }
    for score in ["1", "0"] {
      until("the card back") { card.frame.minX == home }
      swipe("card", -90)
      until("a score of \(score)") { text("score") == score }
    }
    until("the card back") { card.frame.minX == home }
    // A drag that returns before the release does not count.
    drag(start, 90)
    send(.leftMouseDragged, NSPoint(x: start.x + 20, y: start.y))
    end(start, 20)
    until("the returned card") { card.frame.minX == home }

    // Scrolling and a vertical drag belong to the page.
    drag(start, 6, 100)
    end(start, 6, 100)
    let page = host.views[find("page")!] as! SceneScrollView
    for (down, across) in [(-120, 0), (0, -120), (0, 120)] {
      let wheel = CGEvent(
        scrollWheelEvent2Source: nil, units: .pixel, wheelCount: 2, wheel1: Int32(down),
        wheel2: Int32(across), wheel3: 0)!
      host.contentHit(at: start)!.scrollWheel(with: NSEvent(cgEvent: wheel)!)
    }
    until("the page to scroll") { page.contentView.bounds.minY > 60 }
    check(text("score") == "0" && card.frame.minX == home, "a vertical movement swiped the card")
    page.contentView.scroll(to: .zero)

    // A drag that the window interrupts neither counts nor leaves the card away.
    drag(start, 120)
    check(card.frame.minX > home + 60, "the card does not follow")
    window.resignKey()
    end(start, 120)
    check(text("score") == "0", "an interrupted drag counted")
    // The next one can begin at once.
    window.becomeKey()
    drag(start, 90)
    end(start, 90)
    until("a swipe after the interrupted one") { text("score") == "1" }
    until("the card back") { card.frame.minX == home }
    swipe("card", -90)
    until("the score back") { text("score") == "0" }
    until("the card back") { card.frame.minX == home }

    // A click still presses the card. Its shadow follows it.
    press(point(view("flip"), 20))
    logs("F")
    let flip = view("flip")
    let shadow = appOuterShadowCarriers(host, find("flip")!).first!
    let gap = shadow.frame.minX - flip.frame.minX
    let flipStart = point(flip, 150)
    drag(flipStart, 90, events: 1)
    check(
      flip.frame.minX > home + 60 && abs(shadow.frame.minX - flip.frame.minX - gap) < 1,
      "the shadow stayed at \(shadow.frame) for \(flip.frame)")
    end(flipStart, 90)
    logs("R")
    swipe("flip", -90)
    until("the flipped card") { flip.frame.minX == home }

    // A drag can start on a button in the card, or on a card in a button.
    let read = point(view("read"), 20)
    check(host.contentHit(at: read) is MacLinkControl, "missing link")
    let down = NSEvent.mouseEvent(
      with: .leftMouseDown, location: read, modifierFlags: [],
      timestamp: ProcessInfo.processInfo.systemUptime - 0.03, windowNumber: window.windowNumber,
      context: nil, eventNumber: 1, clickCount: 1, pressure: 1)!
    check(host.routePointer(down, from: window), "link took the swipe")
    send(.leftMouseDragged, NSPoint(x: read.x + 90, y: read.y))
    end(read, 90)
    logs("R")
    until("the link back") { view("holder").frame.minX == home }
    press(point(view("answer"), 20))
    logs("A")
    let answer = point(view("answer"), 20)
    drag(answer, 90)
    end(answer, 90)
    logs("R")
    press(point(view("inner"), 20))
    logs("B")
    swipe("inner", -90, at: 150)
    logs("L")

    // With `cancel-press=knee` the button keeps its press until the drag reaches the knee.
    let flashcard = view("flashcard")
    let show = point(view("show"), 150)
    func review(_ stops: [CGFloat], _ more: String, line: Int = #line) {
      send(.leftMouseDown, show)
      for x in stops {
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
        send(.leftMouseDragged, NSPoint(x: show.x + x, y: show.y))
      }
      end(show, stops.last ?? 0)
      logs(more, line: line)
      until("the flashcard back") { flashcard.frame.minX == home }
    }
    review([], "A")
    review([20, 40], "A")
    review([20, 40, 0], "A")
    for side: CGFloat in [1, -1] {
      review([20, 90, 20].map { $0 * side }, "")
      review([20, 90].map { $0 * side }, side > 0 ? "R" : "L")
      review([90 * side], side > 0 ? "R" : "L")
    }
    // Nothing is left of a drag that crossed the knee.
    review([], "A")

    // `commit` leaves the card away. It takes clicks where it is shown.
    let stay = view("stay")
    let stayID = find("stay")!
    func timing() -> ExactSceneTransform { host.snapshot!.row(stayID, .transform)! }
    let origin = stay.frame.minX
    let place = stay.accessibilityFrame().minX
    let from = point(stay, 20)
    drag(from, 90)
    let lifted = stay.frame.minX - origin
    let release = ProcessInfo.processInfo.systemUptime - 0.03
    end(from, 90)
    var pose = [Double](repeating: 0, count: 6)
    _ = exact_gesture_sample_transform(
      host.pointerInput.raw, UInt64(stayID), release + 0.3, &pose)
    check(abs(pose[0] - (lifted + 110) / 2) < 3, "halfway from \(lifted) to 110 at \(pose[0])")
    logs("R")
    until("the card to stay") {
      !exact_gesture_sample_transform(
        host.pointerInput.raw, UInt64(stayID), 0, &pose)
        && abs(stay.frame.minX - origin - 110) < 0.01
    }
    check(
      abs(stay.accessibilityFrame().minX - place - 110) < 0.01,
      "accessibility has the card at \(stay.accessibilityFrame().minX - place)")
    check(
      host.contentHit(at: NSPoint(x: point(stay, 0).x - 60, y: point(stay, 0).y)) !== stay,
      "the card still takes clicks at its old place")
    let top = stay.frame.minY
    press(point(stay, 190))
    logs("S")
    until("the layout to change") { stay.frame.minY != top }
    check(
      abs(stay.frame.minX - origin - 110) < 0.01,
      "a new layout took the card to \(stay.frame.minX - origin)")
    // Once no frame is due, the app moves it from there to the place that it gives.
    RunLoop.main.run(until: Date().addingTimeInterval(0.1))
    check(host.performAccessiblePress(find("home")!), "no home button")
    until("the new target") { timing().tx == 30 }
    // The worker can publish the target before the run loop returns. Measure a quarter
    // of the curve from the current sample, wherever the first frame fell.
    let now = CACurrentMediaTime()
    _ = exact_gesture_sample_transform(host.pointerInput.raw, UInt64(stayID), now, &pose)
    let first = pose[0]
    _ = exact_gesture_sample_transform(host.pointerInput.raw, UInt64(stayID), now + 0.15, &pose)
    check(abs(first - pose[0] - 20) < 0.01, "150 ms of the edit moved from \(first) to \(pose[0])")
    check(host.performAccessiblePress(find("freeze")!), "no freeze button")
    let deadline = Date().addingTimeInterval(15)
    while timing().translate_timing.curve != .max && Date() < deadline {
      RunLoop.main.run(mode: .default, before: deadline)
    }
    check(timing().translate_timing.curve == .max, "transition still enabled")
    check(
      abs(stay.frame.minX - origin - 30) < 0.01, "none left the card at \(stay.frame.minX - origin)"
    )
    let authored = stay.frame.minX
    swipe("stay", -120, at: 150)
    logs("L")
    until("the card to its other side") { abs(stay.frame.minX - authored + 110) < 0.01 }

    // A knee in percent follows the width that the card has when a drag starts.
    let share = view("share")
    for (width, short, long) in [(320.0, 70.0, 100.0), (600, 130, 170)] {
      until("a width of \(width)") { share.frame.width == width }
      for distance in [short, long] {
        swipe("share", distance, at: 20)
        if distance == long { logs("W") }
        until("the card back") { share.frame.minX == home }
      }
    }

    // A nested box with its own drag keeps it.
    let pan = point(view("pan"), 20)
    let around = view("around")
    drag(pan, 90)
    check(around.frame.minX == home, "a pan inside moved the card around it")
    end(pan, 90)
    until("the pan") { text("log").contains("P") }

    // An action can remove its own row, and a card can go during a drag.
    swipe("row-one", -90)
    until("another row") { find("row-one") == nil && find("row-one+") != nil }
    for name in ["row-two", "row-three", "row-one+"] {
      check(view(name).frame.minX == home, "\(name) is at \(view(name).frame.minX - home)")
    }
    // The new row can have the number of the old one in the scene.
    swipe("row-one+", -90)
    until("the new row gone") { find("row-one+") == nil }
    let gone = point(view("gone"), 150)
    drag(gone, 90)
    check(host.performAccessiblePress(find("stop")!), "no stop button")
    until("the card gone") { find("gone") == nil }
    end(gone, 90)

    // The app can give the card another place during a drag. It goes there afterwards.
    check(host.performAccessiblePress(find("watch")!), "no watch button")
    drag(start, 50)
    until("the new place") {
      host.snapshot!.row(find("card")!, .transform).map { (row: ExactSceneTransform) in row.tx }
        == 20
    }
    window.resignKey()
    until("the card at its new place") { card.frame.minX == home + 20 }
    window.becomeKey()
    check(text("score") == "0", "a drag to a new place counted")
    let moved = home + 20

    // With Reduce Motion the card follows the pointer and is home at the release.
    exact_gesture_set_still(host.pointerInput.raw, true)
    drag(start, 90)
    check(card.frame.minX > moved + 40, "the card does not follow with Reduce Motion")
    end(start, 90)
    check(card.frame.minX == moved, "the card is still on its way at \(card.frame.minX - moved)")
    until("the last swipe") { text("score") == "1" }
    check(text("log").filter { $0 != "P" } == logged, "another action ran")
  }
}
