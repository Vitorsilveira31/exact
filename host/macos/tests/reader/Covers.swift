import AppKit
import WebKit

typealias EdgeReaderBase = FindReader

/// The end of a document under a bar that floats over its frame.
@main
struct ReaderCovers {
  @MainActor static func main() {
    NSApplication.shared.setActivationPolicy(.prohibited)
    Task {
      await check()
      exit(0)
    }
    NSApplication.shared.run()
  }

  @MainActor static func check() async {
    let window = NSWindow(
      contentRect: NSRect(x: 0, y: 0, width: 400, height: 400), styleMask: [],
      backing: .buffered, defer: true)
    let reader = EdgeReader(frame: NSRect(x: 0, y: 0, width: 400, height: 300))
    window.contentView!.addSubview(reader)
    var loads = 0
    var marked = false
    func present(_ name: String, scripted: Bool = false) {
      var receive: (@MainActor (String?) -> Bool)?
      if scripted { receive = { _ in true } }
      let html = """
        <style>html { padding-bottom: 5vw } body { margin: 0 }</style>
        <p id="first" style="margin:0">\(name)</p><div style="height:2000px"></div>
        <p id="last" style="margin:0">The end</p>
        """
      reader.present(
        session: 1, node: 1, generation: 1, document: .max,
        source: "data:text/html;base64," + Data(html.utf8).base64EncodedString(), width: 400,
        policy: { true }, resized: { _, _ in true },
        loaded: {
          loads += 1
          return true
        },
        receive: receive, csp: CommandLine.arguments[1], rules: CommandLine.arguments[2])
    }
    /// How far the first line starts and the last line ends from the edges of the frame.
    func room() async -> [Double] {
      window.layoutIfNeeded()
      let value = try? await reader.content?.callAsyncJavaScript(
        """
        const top = document.getElementById("first"), end = document.getElementById("last");
        scrollTo({ top: 0, behavior: "instant" });
        const start = top.getBoundingClientRect().top;
        scrollTo({ top: 1e6, behavior: "instant" });
        return [start, end.getBoundingClientRect().bottom, document.body.dataset.kept ?? ""];
        """, arguments: [:], in: nil, contentWorld: .world(name: "test"))
      guard let value = value as? [Any], let start = value[0] as? Double,
        let end = value[1] as? Double
      else { return [] }
      precondition(!marked || value[2] as? String == "yes", "the document loaded again")
      var origin = 0.0
      if #available(macOS 26.0, *) { origin = reader.content!.obscuredContentInsets.top }
      return [start + origin, reader.content!.frame.height - origin - end]
    }
    func expect(_ step: String, top: Double = 0, bottom: Double) async {
      let expected = [top, bottom + reader.frame.width * 0.05]
      var last: [Double] = []
      for _ in 0..<300 {
        last = await room()
        if loads > 0 && last == expected { return }
        try? await Task.sleep(nanoseconds: 10_000_000)
      }
      fatalError("\(step): \(last), expected \(expected)")
    }

    reader.additionalSafeAreaInsets.bottom = 34
    reader.covered.bottom = 80
    present("One")
    await expect("a bar over the safe area", bottom: 80)
    let content = reader.content!
    _ = try? await content.callAsyncJavaScript(
      "document.body.dataset.kept = 'yes'", arguments: [:], in: nil,
      contentWorld: .world(name: "test"))
    marked = true
    reader.covered.bottom = 34
    await expect("the bar collapses", bottom: 34)
    reader.covered.bottom = 80
    await expect("the bar opens", bottom: 80)
    reader.setFrameSize(NSSize(width: 400, height: 380))
    await expect("a higher frame", bottom: 80)
    reader.covered = NSEdgeInsets(top: 50, left: 0, bottom: 80, right: 0)
    await expect("a bar at each end", top: 50, bottom: 80)
    reader.additionalSafeAreaInsets.top = 10
    reader.openFind()
    for _ in 0..<300 where !reader.isFindBarVisible {
      try? await Task.sleep(nanoseconds: 10_000_000)
    }
    window.layoutIfNeeded()
    guard let bar = reader.findBarView, reader.isFindBarVisible else { fatalError("no Find bar") }
    precondition(bar.frame.maxY == 370, "Find starts at \(bar.frame.maxY)")
    precondition(content.frame.maxY == bar.frame.minY)
    await expect("Find above the document", bottom: 80)
    reader.isFindBarVisible = false
    reader.additionalSafeAreaInsets.top = 0
    await expect("Find closed", top: 50, bottom: 80)
    // An earlier system tells WebKit nothing of the safe area.
    if #available(macOS 26.0, *), content.obscuredContentInsets.bottom > 0 {
      reader.additionalSafeAreaInsets.bottom = 90
      await expect("a safe area larger than the bar", top: 50, bottom: 90)
      reader.additionalSafeAreaInsets.bottom = 0
    }
    reader.covered = NSEdgeInsets()
    await expect("no bar", bottom: 0)
    precondition(reader.content === content && loads == 1, "the document loaded again")

    reader.covered.bottom = 60
    marked = false
    loads = 0
    reader.reload()
    await expect("reload under the bar", bottom: 60)
    precondition(reader.content !== content)
    let reloaded = reader.content
    loads = 0
    present("Two", scripted: true)
    await expect("the next document under the same bar", bottom: 60)
    precondition(reader.content !== reloaded)
    reader.setFrameSize(NSSize(width: 300, height: 380))
    await expect("the document keeps its own relative padding", bottom: 60)
  }
}
