import WebKit

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    guard let host = sessionView else { fatalError("Missing window") }
    func node(_ id: String) -> UInt32? { host.testIds.first { $0.value == id }?.key }
    func shows(_ expected: Int) {
      var now: Int?
      var waiting = false
      let deadline = Date().addingTimeInterval(15)
      while now != expected {
        if Date() > deadline { fatalError("picture \(expected), not \(now ?? -1)") }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.02))
        let reader = node("chapter").flatMap { host.views[$0] } as? ExactWebViewReader
        guard !waiting, let web = reader?.content else { continue }
        waiting = true
        web.evaluateJavaScript(
          "document.images[0]?.naturalWidth", in: nil, in: .world(name: "test")
        ) {
          now = (try? $0.get()) as? Int
          waiting = false
        }
      }
    }
    if macCoreOffMain != expectWorker { fatalError("worker") }
    shows(3)
    // Only the argument changes. The document has the same source.
    if !host.performAccessiblePress(node("next")!) { fatalError("next") }
    shows(5)
  }
}
