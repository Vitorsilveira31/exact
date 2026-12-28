import AppKit
import WebKit

/// Links between the places of a document without scripts.
@main
struct ReaderLinks {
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
      contentRect: NSRect(x: 0, y: 0, width: 400, height: 300), styleMask: [],
      backing: .buffered, defer: true)
    let page = NSScrollView(frame: window.contentView!.bounds)
    window.contentView!.addSubview(page)
    let reader = ExactWebViewReader(frame: page.bounds)
    page.documentView = reader

    let html = """
      <p id="sentence">Example <a id="to-note" href="#note%C3%A9">[1]</a></p>
      <a id="local" href="other.html">Other</a> <a id="file" href="file:///etc/hosts">File</a>
      <a id="script" href="javascript:document.body.remove()">Script</a>
      <a id="empty" href="about:blank">Empty</a>
      <div style="height:2000px"></div>
      <p id="noteé">Usage note. <a id="back" href="#sentence">Back</a>
      <a id="top" href="#">Top</a> <a id="cite" href="https://example.com/cite#1">Source</a></p>
      <div style="height:600px"></div>
      """
    var loads = 0
    var heard: [String] = []
    func present(_ node: UInt32, links: Bool) {
      loads = 0
      reader.present(
        session: 1, node: node, generation: 1, document: .max,
        source: "data:text/html;base64," + Data(html.utf8).base64EncodedString(),
        width: Float(reader.frame.width), policy: { true },
        resized: { _, height in
          if node == 3 { reader.frame.size.height = CGFloat(height) }
          return true
        },
        loaded: {
          loads += 1
          return true
        },
        makeGate: { policy, height in
          guard links else {
            return ExactWebViewNavigationGate(localPolicy: policy, height: height)
          }
          let gate = ReaderLinkGate(localPolicy: policy, height: height)
          gate.report = { _, address in
            heard.append(address)
            return true
          }
          return gate
        },
        csp: CommandLine.arguments[1], rules: CommandLine.arguments[2])
    }
    func run(_ script: String) async -> Any? {
      try? await reader.content?.callAsyncJavaScript(
        script, arguments: [:], in: nil, contentWorld: .world(name: "test"))
    }
    func follow(_ id: String) async { _ = await run("document.getElementById('\(id)').click()") }
    func expect(_ step: String, _ done: () async -> Bool) async {
      for _ in 0..<500 {
        if await done() { return }
        try? await Task.sleep(nanoseconds: 10_000_000)
      }
      let place =
        await run(
          "return `${location} ${scrollY} ${document.scrollingElement.scrollHeight} ${innerHeight}`"
        ) ?? "gone"
      fatalError("\(step): \(place), outside \(page.documentVisibleRect), heard \(heard)")
    }
    func scrolled() async -> Double { await run("return scrollY") as? Double ?? -1 }

    for (node, links) in [(UInt32(1), true), (2, false)] {
      present(node, links: links)
      await expect("the document loads") { loads == 1 }
      let content = reader.content
      for id in ["local", "file", "script", "empty"] { await follow(id) }
      try? await Task.sleep(nanoseconds: 200_000_000)
      let still = await run("return `${location} ${document.body.childElementCount}`") as? String
      precondition(still == "about:blank 8", "a link left the document: \(still ?? "gone")")
      _ = await run("document.body.dataset.kept = true")
      for _ in 0..<2 {
        await follow("to-note")
        await expect("the note") { await scrolled() > 1900 }
        await follow("back")
        await expect("the sentence") {
          let top = await scrolled()
          return top >= 0 && top < 100
        }
      }
      await follow("to-note")
      await expect("the note again") { await scrolled() > 1900 }
      await follow("cite")
      if links { await expect("the citation") { heard == ["https://example.com/cite#1"] } }
      let after = await scrolled()
      precondition(after > 1900, "the citation moved the document to \(after)")
      await follow("top")
      await expect("the top") { await scrolled() == 0 }
      let kept = await run("return document.body.dataset.kept") as? String
      precondition(
        kept == "true" && loads == 1 && reader.content === content, "the document loaded again")
      precondition(heard == ["https://example.com/cite#1"], "\(heard)")
    }

    // A frame as high as its document scrolls with the page.
    present(3, links: false)
    await expect("the whole document") {
      let height = await run("return innerHeight") as? Double ?? 0
      return loads == 1 && height > 2600
    }
    func shows(_ id: String) async -> Bool {
      let top = await run("return document.getElementById('\(id)').getBoundingClientRect().top")
      guard let content = reader.content, let top = top as? Double else { return false }
      return page.contentView.bounds.intersects(
        content.convert(NSRect(x: 0, y: top, width: 9, height: 9), to: page.documentView))
    }
    await follow("top")
    await expect("the page at the sentence") { await shows("sentence") }
    await follow("to-note")
    await expect("the page at the note") {
      let (note, sentence) = (await shows("noteé"), await shows("sentence"))
      return note && !sentence
    }
    await follow("back")
    await expect("the page back at the sentence") { await shows("sentence") }
  }
}
