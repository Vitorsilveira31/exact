import AppKit
import WebKit

@main
struct ReaderPictures {
  @MainActor static func main() {
    UserDefaults.standard.register(defaults: ["NSApplicationCrashOnExceptions": true])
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
    window.isReleasedWhenClosed = false
    let reader = ExactWebViewReader(frame: window.contentView!.bounds)
    window.contentView!.addSubview(reader)
    window.orderFrontRegardless()

    func png(_ red: Bool) -> Data {
      let image = NSBitmapImageRep(
        bitmapDataPlanes: nil, pixelsWide: 1, pixelsHigh: 1,
        bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false,
        colorSpaceName: .deviceRGB, bytesPerRow: 4, bitsPerPixel: 32)!
      let data = image.bitmapData!
      data[0] = red ? 255 : 0
      data[1] = 0
      data[2] = red ? 0 : 255
      data[3] = 255
      return image.representation(using: .png, properties: [:])!
    }
    let blue = png(false)
    var calls: [String] = []
    var loaded = false
    func show(_ html: String, _ book: String, _ answer: @escaping ReaderImages.Read) {
      loaded = false
      calls.removeAll()
      reader.illustrations = {
        ReaderImages(policy: CommandLine.arguments[1], rules: CommandLine.arguments[2]) {
          calls.append($0)
          return try await answer($0)
        }
      }
      reader.present(
        session: 1, node: 1, generation: 1, document: .max,
        source: book + "\ndata:text/html;base64," + Data(html.utf8).base64EncodedString(),
        width: 400, policy: { true }, resized: { _, _ in true },
        loaded: {
          loaded = true
          return true
        },
        makeGate: { ReaderLinkGate(localPolicy: $0, height: $1) }, csp: "", rules: "")
    }
    func test(_ script: String) async -> Bool {
      (try? await reader.content?.callAsyncJavaScript(
        script, arguments: [:], in: nil, contentWorld: .world(name: "test"))) as? Bool == true
    }
    func wait(_ name: String, _ ready: () async -> Bool) async {
      for _ in 0..<400 {
        if await ready() { return }
        try? await Task.sleep(nanoseconds: 50_000_000)
      }
      fatalError(
        "\(name), loaded \(loaded), requests \(calls), url \(String(describing: reader.content?.url))"
      )
    }

    // Leave the compiled file as if the app quit before WebKit could remove it.
    let store = WKContentRuleListStore.default()!
    let identifier = "exact.webview.reader.images"
    _ = try! await store.compileContentRuleList(
      forIdentifier: identifier, encodedContentRuleList: CommandLine.arguments[2])
    let svg = "<svg xmlns='http://www.w3.org/2000/svg' width='7' height='7'/>"
    show("<img src='data:image/svg+xml;base64,\(Data(svg.utf8).base64EncodedString())'>", "A") {
      _ in ("image/png", blue)
    }
    await wait("embedded SVG") { loaded }
    let refused = await test("return document.images[0].naturalWidth === 0")
    precondition(refused && calls.isEmpty, "embedded SVG loaded")
    let identifiers = await store.availableIdentifiers()
    precondition(identifiers?.contains(identifier) == false, "stale rule list")

    let map = "<img width=120 height=120 src='./images/map.png?q=1#note'>"
    show(
      map + """
        <div style="height:15000px"></div>
        <img loading="lazy" src="two.png"><img loading="lazy" src="../../secret.png">
        <img src="https://example.invalid/no"><link rel="stylesheet" href="bad.css">
        <script src="bad.js"></script><script>document.body.remove()</script>
        """, "A"
    ) { _ in ("image/png", blue) }
    await wait("first image") { loaded }
    precondition(calls == ["images/map.png?q=1"], "\(calls)")
    let gate = reader.content!.navigationDelegate as! ReaderLinkGate
    let address = reader.content!.url!
    var link: String?
    gate.report = { _, url in
      link = url
      return true
    }
    for (path, expected) in [
      ("#note", true), ("images/map.png", false), ("https://example.invalid/", false),
    ] {
      let decision = await gate.decision(
        URL(string: path, relativeTo: address)?.absoluteURL,
        .linkActivated, fromMain: true, toMain: true, current: address)
      precondition((decision == .allow) == expected)
    }
    await wait("external link") { link == "https://example.invalid/" }
    await wait("lazy images") {
      await test(
        "scrollTo(0, 16000); return Array.from(document.images, i => i.naturalWidth).join() === '1,1,1,0'"
      )
    }
    precondition(calls.sorted() == ["images/map.png?q=1", "secret.png", "two.png"], "\(calls)")

    var cancelled = 0
    func delayed(_ path: String) async throws -> (String, Data) {
      do { try await Task.sleep(nanoseconds: 60_000_000_000) } catch { cancelled += 1 }
      return ("image/png", png(true))
    }
    var release: CheckedContinuation<Void, Never>?
    var dropped = false
    show(map, "A") { _ in
      await withCheckedContinuation { release = $0 }
      dropped = Task.isCancelled
      return ("image/png", png(true))
    }
    await wait("A") { calls.count == 1 }
    let first = reader.content!.url
    show(map, "B") { _ in ("image/png", blue) }
    await wait("B") { loaded }
    release!.resume()
    await wait("late reply from A") { dropped }
    precondition(first != reader.content!.url)
    let snapshot = WKSnapshotConfiguration()
    snapshot.afterScreenUpdates = false
    await wait("blue pixel") {
      guard let image = try? await reader.content?.takeSnapshot(configuration: snapshot),
        let bytes = image.tiffRepresentation,
        let pixel = NSBitmapImageRep(data: bytes)?.colorAt(x: 40, y: 40)?.usingColorSpace(
          .deviceRGB)
      else { return false }
      return pixel.blueComponent > 0.9 && pixel.redComponent < 0.1
    }
    show("<img src='bad'><img src='html'><img src='svg'><img src='big'>", "B") { path in
      switch path {
      case "html": return ("text/html", blue)
      case "svg": return ("image/svg+xml", blue)
      case "big": return ("image/png", blue + Data(count: 32 * 1024 * 1024))
      default: throw URLError(.fileDoesNotExist)
      }
    }
    await wait("broken images") { loaded }
    let broken = await test("return [...document.images].every(i => i.complete && !i.naturalWidth)")
    precondition(broken && calls.count == 4)
    show(map, "stop", delayed)
    await wait("running") { calls.count == 1 }
    reader.content?.stopLoading()
    await wait("WebKit stopped the task") { cancelled == 1 }
    show((0..<9).map { "<img src='\($0).png'>" }.joined(), "B", delayed)
    await wait("six reads") { calls.count == 6 }
    show("<img src='a'><img src='b'><img src='c'>", "B", delayed)
    await wait("three reads") { cancelled == 7 && calls.count == 3 }
    window.close()
    reader.detach()
    await wait("closed") { cancelled == 10 }
  }
}
