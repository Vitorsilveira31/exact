import WebKit

/// Where a document is in its frame: `scrollTop=` says where it opens, and `scroll=` hears where
/// the person takes it (LLP 1253.002 D8). An isolated world scrolls and listens, so the document
/// needs no script.
@MainActor
final class ReaderPlace: NSObject, WKScriptMessageHandler {
  private weak var reader: ExactWebViewReader?
  private let start: () -> CGPoint
  private let report: ((String) -> Bool)?
  private let world = WKContentWorld.world(name: "exact.webview.place")
  private var begun = false
  private var retry: Task<Void, Never>?

  init(
    _ reader: ExactWebViewReader?, start: @escaping () -> CGPoint,
    report: ((String) -> Bool)?
  ) {
    self.reader = reader
    self.start = start
    self.report = report
  }

  /// The document has its layout once its height is known.
  func begin() {
    guard !begun, let web = reader?.content else { return }
    begun = true
    let start = start()
    guard report != nil || start != .zero else { return }
    web.configuration.userContentController.add(self, contentWorld: world, name: "place")
    web.callAsyncJavaScript(
      """
      const { place } = webkit.messageHandlers;
      let known = `${left} ${top}`;
      const tell = () => {
        const now = `${scrollX} ${scrollY}`;
        if (now !== known) place.postMessage(known = now);
      };
      // A person who has scrolled already keeps their place.
      if (!scrollX && !scrollY) scrollTo({ left, top, behavior: "instant" });
      if (hears) {
        addEventListener("scroll", tell, { passive: true });
        tell();
      }
      """, arguments: ["left": start.x, "top": start.y, "hears": report != nil], in: nil, in: world)
  }

  func userContentController(
    _ controller: WKUserContentController, didReceive message: WKScriptMessage
  ) {
    // The document before can still report when another one has its frame.
    guard let place = message.body as? String, let report, let web = message.webView,
      web === reader?.content
    else { return }
    retry?.cancel()
    retry = nil
    guard !report(place) else { return }
    // A busy app hears the last place.
    retry = Task { [weak self, weak web] in
      while !Task.isCancelled {
        do { try await Task.sleep(nanoseconds: 1_000_000) } catch { return }
        guard let self, let web, web === self.reader?.content, !report(place) else { return }
      }
    }
  }
}
