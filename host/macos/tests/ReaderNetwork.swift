import AppKit
import WebKit

/// A document with scripts asks a server on this machine in each way of `roads`.
@main
struct ReaderNetwork {
  @MainActor static func main() async {
    NSApplication.shared.setActivationPolicy(.prohibited)
    let reader = ExactWebViewReader(frame: NSRect(x: 0, y: 0, width: 200, height: 40))
    // The window never shows.
    let window = NSWindow(
      contentRect: reader.frame, styleMask: [], backing: .buffered, defer: true)
    window.contentView!.addSubview(reader)
    func wait(_ done: () -> Bool) async -> Bool {
      for _ in 0..<3000 where !done() { try? await Task.sleep(nanoseconds: 10_000_000) }
      return done()
    }

    let closed = Server()
    let open = Server()
    var said: String?
    reader.present(
      session: 1, node: 1, generation: 1, document: .max,
      source: "data:text/html;base64," + Data(document(closed.ports).utf8).base64EncodedString(),
      width: 200, policy: { true }, resized: { _, _ in true },
      receive: {
        said = $0
        return true
      },
      csp: CommandLine.arguments[1], rules: CommandLine.arguments[2])
    guard await wait({ said != nil }) else { fatalError("the document did not run") }
    // A secure context has more interfaces, and some of them reach the network.
    guard said == "secure context: false" else { fatalError(said!) }

    // The same document, later and without the reader, reaches every port.
    let plain = WKWebView(frame: reader.frame)
    window.contentView!.addSubview(plain)
    plain.loadHTMLString(document(open.ports), baseURL: nil)
    guard await wait({ open.arrived() == roads }) else { fatalError("only \(open.arrived())") }
    guard closed.arrived().isEmpty else { fatalError("reached by \(closed.arrived())") }
  }
}
