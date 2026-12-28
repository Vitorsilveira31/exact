import AppKit
import WebKit

/// The texts between the app and a document with scripts, without the app.
@main
struct ReaderPosts {
  @MainActor static var heard: [String] = []
  @MainActor static var loads = 0

  @MainActor static func main() async {
    NSApplication.shared.setActivationPolicy(.prohibited)
    let reader = ExactWebViewReader(frame: NSRect(x: 0, y: 0, width: 200, height: 40))
    // The window never shows.
    let window = NSWindow(
      contentRect: reader.frame, styleMask: [], backing: .buffered, defer: true)
    window.contentView!.addSubview(reader)
    func show(_ html: String, scripts: Bool = true) {
      let receive: @MainActor (String?) -> Bool = {
        heard.append($0 ?? "closed")
        return true
      }
      reader.present(
        session: 1, node: 1, generation: 1, document: .max,
        source: "data:text/html;base64," + Data(html.utf8).base64EncodedString(), width: 200,
        policy: { true }, resized: { _, _ in true },
        loaded: {
          loads += 1
          return true
        },
        receive: scripts ? receive : nil,
        csp: "", rules: ##"[{"trigger":{"url-filter":".*"},"action":{"type":"block"}}]"##)
    }
    func expect(_ texts: [String]) async {
      for _ in 0..<800 where heard != texts {
        try? await Task.sleep(nanoseconds: 10_000_000)
      }
      guard heard == texts else { fatalError("expected \(texts), heard \(heard)") }
      heard.removeAll()
    }

    func loaded(_ count: Int) async {
      for _ in 0..<800 where loads != count {
        try? await Task.sleep(nanoseconds: 10_000_000)
      }
      guard loads == count else { fatalError("loaded \(loads) times, not \(count)") }
    }

    show(
      """
      <script>
        let count = 0;
        parent.postMessage("begun", "*");
        addEventListener("message", ({ data, source }) => {
          if (source === window) return;
          const acted = data === "later" && navigator.userActivation.isActive ? " as the user" : "";
          parent.postMessage(`${++count} ${data}${acted}`, "*");
        });
      </script>
      """)
    // The document has not loaded.
    reader.post("é")
    reader.post("two")
    await expect(["begun", "1 é", "2 two"])
    reader.post("")
    await expect(["3 "])
    // A hidden document still hears the app, and a post is no act of the user.
    try? await Task.sleep(nanoseconds: 5_500_000_000)
    reader.post("later")
    await expect(["4 later"])
    await loaded(1)
    reader.post("for the document before")
    reader.reload()
    reader.post("new")
    await expect(["begun", "1 new"])
    await loaded(2)
    let web = reader.subviews[0] as! WKWebView
    web.uiDelegate!.webViewDidClose!(web)
    reader.post("closed")
    await expect(["closed"])
    reader.reload()
    reader.post("back")
    await expect(["begun", "1 back"])
    show(
      """
      <a href="#there">There</a>
      <script>
        class Event {}
        document.links[0].click();
        parent.postMessage(location.hash, "*");
        close();
      </script>
      """)
    await expect(["#there", "closed"])

    show(
      """
      <script>
        const all = [];
        let quiet;
        addEventListener("message", ({ data, source }) => {
          if (source === window) return;
          all.push(data);
          clearTimeout(quiet);
          quiet = setTimeout(() => parent.postMessage(`${all.length}: ${all}`, "*"), 200);
        });
      </script>
      """)
    let posts = (0..<70).map(String.init)
    func listed(_ texts: [String]) -> [String] {
      ["\(texts.count): " + texts.joined(separator: ",")]
    }
    // 64 posts wait for a document that loads. One that hears the app gets all.
    posts.forEach(reader.post)
    await expect(listed(Array(posts.prefix(64))))
    posts.forEach(reader.post)
    await expect(listed(posts.prefix(64) + posts))

    show("<p>No scripts</p>", scripts: false)
    loads = 0
    reader.post("nobody")
    await loaded(1)
    let passive = reader.subviews[0]
    reader.reload()
    await loaded(2)
    precondition(reader.subviews[0] !== passive)
    reader.detach()
    reader.post("gone")
    reader.reload()
    await expect([])
    precondition(reader.subviews.isEmpty)
  }
}
