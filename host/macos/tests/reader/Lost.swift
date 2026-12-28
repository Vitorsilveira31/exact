import AppKit
import WebKit

/// A document without scripts whose process ends.
@main
struct ReaderLost {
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
    let reader = ExactWebViewReader(frame: NSRect(x: 0, y: 0, width: 400, height: 300))
    window.contentView!.addSubview(reader)

    var heard: [String] = []
    var busy = 0
    func present(
      _ chapter: String, width: Float = 400, links: Bool = false, hears: Bool = true
    ) {
      let lost: @MainActor () -> Bool = {
        if busy > 0 {
          busy -= 1
          return false
        }
        heard.append("\(chapter) lost")
        return true
      }
      reader.present(
        session: 1, node: 1, generation: 1, document: .max,
        source: "data:text/html,<p>Chapter \(chapter)</p>", width: width,
        policy: { true }, resized: { _, _ in true },
        loaded: {
          heard.append("\(chapter) loaded")
          return true
        },
        lost: hears ? lost : nil,
        makeGate: { policy, height in
          if links { return ReaderLinkGate(localPolicy: policy, height: height) }
          return ExactWebViewNavigationGate(localPolicy: policy, height: height)
        },
        csp: CommandLine.arguments[1], rules: CommandLine.arguments[2])
    }
    func expect(_ texts: [String]) async {
      for _ in 0..<500 where heard != texts || busy > 0 {
        try? await Task.sleep(nanoseconds: 10_000_000)
      }
      // Nothing follows.
      try? await Task.sleep(nanoseconds: 100_000_000)
      guard heard == texts else { fatalError("expected \(texts), heard \(heard)") }
      heard = []
    }
    func end(_ content: WKWebView, _ delegate: (any WKNavigationDelegate)?) {
      delegate?.webViewWebContentProcessDidTerminate?(content)
    }

    // A frame that shows nothing has nothing to load again.
    reader.reload()
    precondition(reader.content == nil)

    for links in [false, true] {
      present("one", links: links)
      await expect(["one loaded"])
      let first = reader.content!
      let gate = first.navigationDelegate
      end(first, gate)
      end(first, gate)
      await expect(["one lost"])
      precondition(reader.subviews.isEmpty, "an empty page stays in the frame")
      // The next turn of the app presents the same document.
      present("one", links: links)
      await expect([])
      precondition(reader.content == nil, "the document opened by itself")
      reader.reload()
      await expect(["one loaded"])
      let text = try? await reader.content!.evaluateJavaScript("document.body.innerText")
      precondition(reader.content !== first && text as? String == "Chapter one")

      // Another chapter takes the place of one that is gone, and keeps it.
      let second = reader.content!
      let late = second.navigationDelegate
      end(second, late)
      await expect(["one lost"])
      present("two", links: links)
      await expect(["two loaded"])
      let shown = reader.content!
      end(second, late)
      end(first, gate)
      await expect([])
      precondition(reader.content === shown && shown.superview === reader)
      reader.detach()
    }

    // A busy app hears of it later, also when the frame changes its width meanwhile.
    present("one")
    await expect(["one loaded"])
    busy = 20
    end(reader.content!, reader.content!.navigationDelegate)
    present("one", width: 300)
    await expect(["one lost"])

    // Without a listener the frame says it.
    present("three", hears: false)
    await expect(["three loaded"])
    end(reader.content!, reader.content!.navigationDelegate)
    await expect([])
    precondition(reader.content == nil && reader.subviews.first is NSTextField)
    reader.reload()
    await expect(["three loaded"])
    precondition(reader.subviews.count == 1 && reader.subviews.first is WKWebView)
  }
}
