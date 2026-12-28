import AppKit
import WebKit

/// Where a document without scripts opens, and what the app hears when the person scrolls it.
@main
struct ReaderPlaceWindow {
  @MainActor static func main() {
    NSApplication.shared.setActivationPolicy(.accessory)
    UserDefaults.standard.register(defaults: ["NSApplicationCrashOnExceptions": true])
    Task {
      await check()
      exit(0)
    }
    NSApplication.shared.run()
  }

  @MainActor static func check() async {
    let window = NSWindow(
      contentRect: NSRect(x: 100, y: 100, width: 400, height: 300), styleMask: [.titled],
      backing: .buffered, defer: false)
    let reader = ExactWebViewReader(frame: NSRect(x: 0, y: 0, width: 400, height: 300))
    window.contentView = NSView(frame: reader.frame)
    window.contentView!.addSubview(reader)
    window.orderFrontRegardless()

    var heard: [String] = []
    var busy = 0
    var measured = 0
    var held: (() -> Void)?
    /// `hold` keeps the first layout from the document until the check asks for it.
    func present(
      _ resource: UInt32, at top: CGFloat, width: Float = 400, hold: Bool = false,
      hears: Bool = true
    ) {
      let html =
        "<style>html { scroll-behavior: smooth }</style>"
        + (0..<200).map { "<p>Line \($0) of the chapter</p>" }.joined()
      reader.present(
        session: 1, node: 1, generation: 1, document: resource,
        source: "data:text/html;base64," + Data(html.utf8).base64EncodedString(), width: width,
        policy: { true }, resized: { _, _ in true },
        makeGate: { policy, height in
          let place = ReaderPlace(
            reader, start: { CGPoint(x: 0, y: top) },
            report: !hears
              ? nil
              : { value in
                if busy > 0 {
                  busy -= 1
                  return false
                }
                heard.append("\(resource): \(value)")
                return true
              })
          return ExactWebViewNavigationGate(localPolicy: policy) {
            height($0)
            measured += 1
            if hold && measured == 1 { held = place.begin } else { place.begin() }
          }
        },
        csp: CommandLine.arguments[1], rules: CommandLine.arguments[2])
    }
    func top() async -> Double {
      let value = try? await reader.content?.callAsyncJavaScript(
        "return scrollY", arguments: [:], in: nil, contentWorld: .world(name: "test"))
      return value as? Double ?? -1
    }
    func expect(_ step: String, _ done: () async -> Bool) async {
      for _ in 0..<500 {
        if await done() { return }
        try? await Task.sleep(nanoseconds: 10_000_000)
      }
      let now = await top()
      fatalError("\(step): at \(now), heard \(heard)")
    }
    func wheel(_ down: Int32) {
      let event = CGEvent(
        scrollWheelEvent2Source: nil, units: .pixel, wheelCount: 1, wheel1: -down, wheel2: 0,
        wheel3: 0)!
      reader.content!.scrollWheel(with: NSEvent(cgEvent: event)!)
    }

    present(1, at: 700)
    await expect("the document opens at its place") { await top() == 700 }
    try? await Task.sleep(nanoseconds: 300_000_000)
    precondition(heard.isEmpty, "the app knows the place it asked for: \(heard)")
    wheel(120)
    await expect("the app hears where the person scrolls") { heard.last == "1: 0 820" }
    busy = 3
    wheel(50)
    await expect("a busy app hears the last place") { heard.last == "1: 0 870" && busy == 0 }

    // The same document in a narrower frame keeps its own place.
    measured = 0
    reader.setFrameSize(NSSize(width: 300, height: 300))
    present(1, at: 700, width: 300)
    await expect("the new width") { measured == 1 }
    let kept = await top()
    precondition(kept > 700, "a second layout moves nothing: \(kept)")

    let before = reader.content!
    present(2, at: 90, width: 300)
    await expect("the next document opens at its own place") { await top() == 90 }
    heard = []
    before.evaluateJavaScript(
      "webkit.messageHandlers.place.postMessage('0 10')", in: nil,
      in: .world(name: "exact.webview.place"))
    try? await Task.sleep(nanoseconds: 300_000_000)
    precondition(heard.isEmpty, "the document before has no place any more: \(heard)")

    measured = 0
    present(3, at: 500, width: 300, hold: true)
    await expect("the layout") { held != nil }
    await expect("the person scrolls first") {
      // A document takes the wheel once it has drawn.
      if await top() == 0 { wheel(120) }
      return await top() > 0
    }
    try? await Task.sleep(nanoseconds: 300_000_000)
    let chosen = await top()
    held!()
    await expect("the app hears the place that the person chose") {
      heard == ["3: 0 \(Int(chosen))"]
    }
    let now = await top()
    precondition(chosen == now, "a late start moves the person from \(chosen) to \(now)")

    weak let gone = reader.content
    present(4, at: 1_000_000, width: 300)
    await expect("a place past the end opens at the end, and the app hears it") {
      let end = await top()
      return end > 1000 && heard.last == "4: 0 \(Int(end))"
    }
    await expect("a document that has gone leaves no web view") { gone == nil }

    present(5, at: 60, width: 300, hears: false)
    await expect("a document that the app does not hear opens at its place") { await top() == 60 }
    present(6, at: 0, width: 300, hears: false)
    await expect("a document without a place") { reader.content != nil && !reader.isLoading }
  }
}
