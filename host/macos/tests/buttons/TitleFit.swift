extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    defer { window.orderOut(nil) }
    window.layoutIfNeeded()
    // A release build drops the message of `precondition`.
    func check(_ passed: Bool, _ message: String) {
      if !passed { fatalError(message) }
    }
    func control(_ name: String) -> SceneControlView {
      guard let id = host.testIds.first(where: { $0.value == name })?.key,
        let view = host.views[id] as? SceneControlView
      else { fatalError("\(name) is no control") }
      return view
    }
    func face(_ name: String) -> MacButtonFace {
      guard let face = control(name).subviews.compactMap({ $0 as? MacButtonFace }).first else {
        fatalError("\(name) is no native button")
      }
      return face
    }
    /// The box around what differs from the bezel, in points.
    func ink(_ name: String, _ part: (NSButtonCell, NSRect) -> NSRect) -> NSRect {
      let face = face(name)
      let picture = face.bitmapImageRepForCachingDisplay(in: face.bounds)!
      face.cacheDisplay(in: face.bounds, to: picture)
      let share = CGFloat(picture.pixelsWide) / face.bounds.width
      let place = part(face.cell, face.bounds)
      func value(_ x: Int, _ y: Int) -> (alpha: CGFloat, light: CGFloat) {
        let colour = picture.colorAt(x: x, y: y)!
        return (colour.alphaComponent, colour.alphaComponent * colour.brightnessComponent)
      }
      let ground = value(Int(8 * share), picture.pixelsHigh / 2)
      var box = NSRect.null
      for x in Int(place.minX * share)..<Int(place.maxX * share) {
        for y in Int(4 * share)..<Int((face.bounds.height - 4) * share) {
          let here = value(x, y)
          if max(abs(here.alpha - ground.alpha), abs(here.light - ground.light)) > 0.3 {
            box = box.union(NSRect(x: x, y: y, width: 1, height: 1))
          }
        }
      }
      return NSRect(
        x: box.minX / share, y: box.minY / share, width: box.width / share,
        height: box.height / share)
    }
    func title(_ name: String) -> NSRect { ink(name) { $0.titleRect(forBounds: $1) } }
    func symbol(_ name: String) -> NSRect { ink(name) { $0.imageRect(forBounds: $1) } }
    func press(_ name: String) {
      control(name).onPress?(nil)
      window.layoutIfNeeded()
    }
    let names = ["title", "symbol"]
    let whole = names.map { title($0) }
    let icon = symbol("symbol")
    let height = face("title").bounds.height
    for step in 0...4 {
      let room = step == 1 ? 150.0 : step == 2 ? 125 : step == 3 ? 90 : 240
      check(face("title").bounds.size == NSSize(width: room, height: height), "\(step)")
      for (name, whole) in zip(names, whole) {
        let shown = title(name)
        let (wide, high) = (shown.width / whole.width, shown.height / whole.height)
        print("TitleFit \(step) \(name) \(shown) \(wide) \(high)")
        switch step {
        case 2:
          check(wide < 0.97 && wide > 0.76, "\(name) does not shrink: \(shown)")
          check(abs(wide - high) < 0.05, "\(name) is cut before the limit: \(shown)")
        case 3:
          check(high < 0.85 && high > 0.7, "\(name) passes the limit: \(shown)")
          check(wide < 0.72, "\(name) does not end with an ellipsis: \(shown)")
        default: check(shown.size == whole.size, "\(name) keeps a smaller size: \(shown)")
        }
        check(abs(shown.midY - whole.midY) < 1.5, "\(step): \(name) moves: \(shown)")
      }
      check(symbol("symbol").size == icon.size, "\(step): the symbol shrinks")
      let kept = title("kept")
      check(abs(kept.height - whole[0].height) < 1, "\(step): \(kept) shrinks without `text-fit`")
      if step == 2 {
        let child = title("child")
        check(title("choice") == title("title"), "a choice of `text-fit` does not shrink")
        press("keep")
        check(title("child").height > child.height, "the child stays small at `none`")
        check(title("choice") == kept, "`none` does not restore the size")
        press("keep")
        check(title("child") == child, "the child does not shrink again")
        check(title("choice") == title("title"), "the title does not shrink again")
      }
      press("next")
    }
  }
}
