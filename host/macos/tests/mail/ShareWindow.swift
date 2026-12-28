// Shadow the picker in this executable only. No service receives the items.
final class NSSharingServicePicker: AppKit.NSSharingServicePicker {
  let items: [Any]
  weak var source: NSView?
  var rect = NSRect.zero

  override init(items: [Any]) {
    precondition(items.first as? String != "Partial")
    self.items = items
    super.init(items: items)
  }

  override func show(relativeTo rect: NSRect, of view: NSView, preferredEdge: NSRectEdge) {
    precondition(source == nil)
    source = view
    self.rect = rect
  }
}

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("wrong session owner")
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while true {
        window.layoutIfNeeded()
        if ready() { return }
        if Date() > deadline { fatalError("waiting for \(label)") }
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
    }
    until("picture") {
      guard let node = find("hero"), let view = host.views[node] as? SceneImageView else {
        return false
      }
      return view.currentImage != nil && view.window === window
    }
    func press(_ name: String, from source: NSView? = nil, rect: NSRect? = nil)
      -> NSSharingServicePicker
    {
      let node = find(name)!
      precondition(host.performAccessiblePress(node))
      until(name) { host.sharing.picker != nil }
      let picker = host.sharing.picker!
      let view = source ?? host.views[node]!
      let expected = rect ?? view.bounds
      guard picker.source === view, view.window === window, !expected.isEmpty,
        picker.rect == expected
      else {
        fatalError(
          "Share \(name) expected \(view) \(expected), got \(String(describing: picker.source)) \(picker.rect)"
        )
      }
      host.sharing.sharingServicePicker(picker, didChoose: nil)
      return picker
    }
    let first = press("send").items
    precondition(first.count == 3 && first[0] as? String == "Look 🏔")
    precondition((first[1] as? URL)?.absoluteString == "https://example.org/")
    let image = first[2] as! NSImage
    let pixels = image.representations.first as! NSBitmapImageRep
    precondition(
      image.accessibilityDescription == "山" && image.size == NSSize(width: 40, height: 20))
    precondition(pixels.pixelsWide == Int(40 * window.backingScaleFactor))
    precondition(
      pixels.colorAt(x: pixels.pixelsWide / 2, y: pixels.pixelsHigh / 2)!.alphaComponent > 0)
    let second = press("resize").items
    precondition(second.count == 1 && (second[0] as? NSImage)?.size.width == 80)
    let chosen = press("chosen").items
    let shown = chosen.first as? NSPreviewRepresentingActivityItem
    precondition(chosen.count == 1 && shown?.title == "Report")
    precondition((shown?.item as? NSImage)?.size == NSSize(width: 80, height: 20))
    var preview: NSSize?
    _ = shown?.imageProvider?.loadObject(ofClass: NSImage.self) { image, _ in
      let size = (image as? NSImage)?.size ?? .zero
      DispatchQueue.main.async { preview = size }
    }
    until("preview") { preview != nil }
    precondition(preview == NSSize(width: 20, height: 20), "\(preview!)")
    let quote = press("excerpt").items
    until("next quote") { host.snapshot!.text(find("quote")!) == "Quote 次" }
    checkExcerpt(quote, ["<meta charset=\"utf-8\"><meta name=a content=charset><b>日本</b>", "日本"])
    checkExcerpt(
      press("excerpt").items, ["<meta charset=\"utf-8\"><meta charset=UTF-8><b>次</b>", "次"])
    let last = press("invalid").items
    precondition(last as? [String] == ["After"])

    func result(_ expected: String) {
      until(expected) { host.snapshot!.text(find("result")!) == expected }
    }
    func ask(_ name: String = "link") {
      precondition(host.performAccessiblePress(find(name)!))
    }
    func open(_ answers: Int) -> NSSharingServicePicker {
      ask()
      result("\(answers) waiting")
      until("share link") { host.sharing.picker != nil }
      let picker = host.sharing.picker!
      precondition(picker.source === host.views[find("link")!])
      precondition((picker.items.first as? URL)?.absoluteString == "https://example.org/word")
      return picker
    }
    let dismissed = open(0)
    dismissed.delegate!.sharingServicePicker?(dismissed, didChoose: nil)
    result("1 cancelled")
    ask("bad")
    result("1 failed")

    let service = NSSharingService(title: "Copy", image: image, alternateImage: nil) {}
    func choose(_ answers: Int) -> NSSharingServiceDelegate {
      let picker = open(answers)
      let observer = picker.delegate!
      if answers == 1 {
        service.delegate = nil
      } else {
        service.delegate = observer.sharingServicePicker?(picker, delegateFor: service) ?? nil
      }
      observer.sharingServicePicker?(picker, didChoose: service)
      precondition(service.subject == "Review")
      precondition(host.sharing.picker == nil)
      guard let delegate = service.delegate else { fatalError("chosen service has no delegate") }
      return delegate
    }
    let copy = choose(1)
    copy.sharingService?(service, didShareItems: [])
    result("2 completed")
    ask("missing")
    result("2 failed")
    let composer = choose(2)
    copy.sharingService?(service, didShareItems: [])
    composer.sharingService?(service, didFailToShareItems: [], error: CocoaError(.userCancelled))
    result("3 cancelled")
    let error = choose(3)
    error.sharingService?(service, didFailToShareItems: [], error: CocoaError(.fileWriteUnknown))
    error.sharingService?(service, didShareItems: [])
    result("3 failed")

    let actions = host.views[find("actions")!] as! NSScrollView
    let send = host.views[find("send")!]!
    let hero = host.views[find("hero")!]!
    func scroll(_ y: CGFloat) {
      actions.contentView.scroll(to: NSPoint(x: 0, y: y))
      until("actions at \(y)") { actions.documentVisibleRect.minY == y }
    }
    scroll(16)
    let partial = NSRect(x: 0, y: 16, width: send.bounds.width, height: 24)
    _ = press("send", rect: partial)
    scroll(120)
    _ = press("send", from: hero)
    let content = window.contentView!
    let center = NSRect(x: content.bounds.midX, y: content.bounds.midY, width: 1, height: 1)
    _ = press("invalid", from: content, rect: center)
    scroll(0)
    _ = press("send")

    window.styleMask.insert(.fullSizeContentView)
    window.layoutIfNeeded()
    let frame = send.convert(send.bounds, to: nil)
    let exposed = frame.intersection(window.contentLayoutRect)
    precondition(!exposed.isEmpty && exposed.height < frame.height)
    _ = press("send", rect: send.convert(exposed, from: nil))
    _ = choose(3)
    precondition(host.sharing.results.pending.count == 1)
    host.retireWindow()
    precondition(host.sharing.results.pending.isEmpty, "retired window kept the share delegate")
  }
}

/// A receiver finds one item and asks it for each version, after the page has moved on.
@MainActor func checkExcerpt(_ items: [Any], _ expected: [String]) {
  guard items.count == 1, let item = items[0] as? NSItemProvider else {
    fatalError("not one excerpt: \(items)")
  }
  let types = ["public.html", "public.utf8-plain-text"]
  precondition(item.registeredTypeIdentifiers == types, "\(item.registeredTypeIdentifiers)")
  let versions = types.map { type in
    var version: String?
    let asked = item.loadDataRepresentation(forTypeIdentifier: type) { data, _ in
      let text = data.flatMap { String(data: $0, encoding: .utf8) }
      DispatchQueue.main.async { version = text ?? "unreadable" }
    }
    let deadline = Date().addingTimeInterval(10)
    while version == nil && Date() < deadline {
      RunLoop.main.run(until: Date().addingTimeInterval(0.01))
    }
    precondition(asked.isFinished)
    return version
  }
  precondition(versions == expected, "\(versions)")
}
