import AppKit
import WebKit

/// A reader that controls of the app cover at its edges (`scroll-padding`, LLP 1253.002 D6).
@MainActor
final class EdgeReader: EdgeReaderBase {
  /// The covered part from each edge of the frame, in points. It includes the safe area there.
  var covered = NSEdgeInsets() {
    didSet { if !NSEdgeInsetsEqual(covered, oldValue) { needsLayout = true } }
  }

  override var viewportInsets: NSEdgeInsets {
    let safe = safeAreaInsets
    return NSEdgeInsets(
      top: max(safe.top, covered.top), left: max(safe.left, covered.left),
      bottom: max(safe.bottom, covered.bottom), right: max(safe.right, covered.right))
  }

  private lazy var world = WKContentWorld.world(name: "exact.webview.edges")
  private var loading: NSKeyValueObservation?
  private var padding = NSEdgeInsets()

  override func didAddSubview(_ subview: NSView) {
    super.didAddSubview(subview)
    guard #unavailable(macOS 26.0), let web = subview as? WKWebView else { return }
    // The web view joins the frame before it starts loading the document.
    loading = web.observe(\.isLoading, options: .new) { [weak self] web, change in
      guard change.newValue == false else { return }
      MainActor.assumeIsolated {
        guard let self, self.content === web else { return }
        self.loading = nil
        self.pad(web)
      }
    }
  }

  override func detach() {
    loading = nil
    padding = NSEdgeInsets()
    super.detach()
  }

  override func layout() {
    super.layout()
    if #unavailable(macOS 26.0), loading == nil, let content { pad(content) }
  }

  /// WebKit before macOS 26 takes no covered edges, so the document gets the room as padding.
  private func pad(_ web: WKWebView) {
    var next = covered
    if header > 0 { next.top = 0 }
    guard !NSEdgeInsetsEqual(next, padding) else { return }
    padding = next
    let edges = [next.top, next.right, next.bottom, next.left]
    web.callAsyncJavaScript(
      """
      if (typeof globalThis.clearEdges === "function") globalThis.clearEdges();
      if (!edges.some(Boolean)) return;
      const root = document.documentElement, style = document.createElement("style");
      const apply = () => {
        style.remove();
        const own = getComputedStyle(root);
        style.textContent = "html{" + ["top", "right", "bottom", "left"].map((side, i) =>
          `padding-${side}:${parseFloat(own.getPropertyValue("padding-" + side)) + edges[i]}px`
          + `!important;scroll-padding-${side}:${edges[i]}px`).join(";") + "}";
        root.append(style);
      };
      globalThis.clearEdges = () => {
        delete globalThis.clearEdges;
        removeEventListener("resize", apply);
        style.remove();
      };
      addEventListener("resize", apply);
      apply();
      """, arguments: ["edges": edges], in: nil, in: world)
  }
}
