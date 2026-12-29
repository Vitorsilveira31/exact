import UIKit
import WebKit

struct Node {
  let node: UInt32
  let generation: UInt32 = 1
}

struct Snapshot {
  func selectionActions(after: UInt32) -> [(button: Node, flags: UInt32)] {
    [(Node(node: 2), 0), (Node(node: 3), 0)]
  }
  func runs(_ n: Node) -> Bool { n.node == 2 }
  func name(_ id: UInt32) -> String { id == 2 ? "Mark Read" : "Save" }
  func nativeTarget(_ id: UInt32) -> UInt32? { id }
  func node(_ id: UInt32) -> Node? { Node(node: id) }
  func inert(_: UInt32) -> Bool { false }
}

enum Kind { case activate }

final class SessionView: UIView {
  var views: [UInt32: UIView] = [:]
  var snapshot: Snapshot? = Snapshot()
  var answers: [String] = []
  func nativeInput(_ id: UInt32, _ kind: Kind, value: String) {
    precondition(id == 2)
    answers.append(value)
  }
}

@main struct SelectionProbe {
  @MainActor static func main() throws {
    let host = SessionView()
    let reader = ExactWebViewReader(frame: CGRect(x: 0, y: 0, width: 360, height: 300))
    host.views[1] = reader
    host.addSubview(reader)
    let window = UIWindow(frame: reader.bounds)
    let root = UIViewController()
    window.rootViewController = root
    root.view.addSubview(host)
    window.makeKeyAndVisible()
    func wait(_ ready: () -> Bool) {
      let end = Date(timeIntervalSinceNow: 20)
      while !ready() {
        precondition(Date() < end)
        RunLoop.main.run(mode: .default, before: Date(timeIntervalSinceNow: 0.05))
      }
    }
    let phrase = "<p>あの<b>本</b>を読む。</p>"
    func load(_ prefix: String) -> ExactWebContentView {
      var loaded = false
      let html = prefix + phrase + phrase + "<script>window.getSelection = () => null</script>"
      reader.present(
        session: 1, node: 1, generation: 1, document: 1,
        source: "data:text/html," + html, width: 360, policy: { true }, resized: { _, _ in true },
        loaded: {
          loaded = true
          return true
        }, csp: "script-src 'none'",
        rules: #"[{"trigger":{"url-filter":".*"},"action":{"type":"block"}}]"#)
      wait { loaded }
      return reader.content as! ExactWebContentView
    }
    func select(_ web: WKWebView, _ index: Int) {
      var done = false
      web.evaluateJavaScript(
        """
        var r = document.createRange();
        r.selectNodeContents(document.querySelectorAll('p')[\(index)]);
        getSelection().removeAllRanges();
        getSelection().addRange(r);
        """, in: nil, in: .defaultClient
      ) { result in
        if case .failure(let e) = result { fatalError("\(e)") }
        done = true
      }
      wait { done }
    }
    func rects(_ answer: String) -> [Double] {
      answer.prefix { $0 != "\n" }.split(separator: " ").dropFirst(5).map { Double($0)! }
    }
    let old = load("")
    select(old, 0)
    let menu = old.readerActions()
    precondition(
      menu.map(\.title) == ["Mark Read", "Save"] && menu[1].attributes.contains(.disabled))
    select(old, 1)
    let sender = UIButton()
    sender.sendAction(menu[0])
    wait { host.answers.count == 1 }
    precondition(host.answers[0].hasPrefix("selection 7 14 none change "))
    precondition(host.answers[0].hasSuffix("\nあの本を読む。"))
    precondition(rects(host.answers[0]).count == 4)
    old.becomeFirstResponder()
    old.copy(nil)
    let next = load("<ruby>漢字<rt>かんじ</rt></ruby>")
    sender.sendAction(menu[0])
    select(next, 0)
    sender.sendAction(next.readerActions()[0])
    wait { host.answers.count == 2 }
    precondition(host.answers[1].hasPrefix("selection 5 12 none change "))
    let vertical = load("<p style='writing-mode:vertical-rl;height:4em'>あの<b>本</b>を読む。</p>")
    select(vertical, 0)
    sender.sendAction(vertical.readerActions()[0])
    wait { host.answers.count == 3 }
    let columns = rects(host.answers[2])
    precondition(columns.count == 8 && columns[4] + columns[6] <= columns[0], host.answers[2])
    print("passed", host.answers)
  }
}
