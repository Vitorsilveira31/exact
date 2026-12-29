// Shared navigation policy and the standalone reader of both Apple hosts (LLP 1253.002).

import Foundation
import WebKit

#if canImport(UIKit)
  import UIKit
#elseif canImport(AppKit)
  import AppKit
#endif

public struct ExactWebViewPolicy: Sendable, Equatable {
  public let allowedOrigins: Set<String>
  public let allowHttpsOnly: Bool

  public init(allowedOrigins: Set<String>, allowHttpsOnly: Bool = true) {
    self.allowedOrigins = Set(allowedOrigins.map { $0.lowercased() })
    self.allowHttpsOnly = allowHttpsOnly
  }

  static func origin(_ url: URL, httpsOnly: Bool, preserveDefaultPort: Bool = false) -> String? {
    guard let scheme = url.scheme?.lowercased(), let host = url.host?.lowercased(),
      scheme == "https" || (!httpsOnly && scheme == "http"),
      url.user == nil, url.password == nil
    else { return nil }
    let origin = "\(scheme)://\(host)"
    guard let port = url.port, preserveDefaultPort || port != (scheme == "https" ? 443 : 80)
    else { return origin }
    return "\(origin):\(port)"
  }

  public func allows(url: URL) -> Bool {
    guard let origin = Self.origin(url, httpsOnly: allowHttpsOnly, preserveDefaultPort: true)
    else { return false }
    return allowedOrigins.contains(origin)
  }
}

@MainActor
func webConfiguration(
  scripts: Bool, base: WKWebViewConfiguration? = nil
) -> WKWebViewConfiguration {
  let config = base ?? WKWebViewConfiguration()
  config.defaultWebpagePreferences.allowsContentJavaScript = scripts
  config.websiteDataStore = .nonPersistent()
  return config
}

/// Navigation delegate gating every main-frame and redirect navigation against the allowlist
/// and optional async engine policy decision (`LLP 1253.002` D2, fail-closed on nil/error).
@MainActor
public class ExactWebViewNavigationGate: NSObject, WKNavigationDelegate {
  private let policy: ExactWebViewPolicy
  private(set) var detached = false
  #if READER_ILLUSTRATIONS
    var images: ReaderImages?
  #endif
  private var local = false
  /// The address of a local document with scripts. WebKit would treat a sandboxed about:blank
  /// as secure and give it more interfaces.
  fileprivate static let scripted = "exact:document"
  var terminated: (() -> Void)?
  #if os(iOS)
    weak var reader: ExactWebContentView?
    private var sizeObservation: NSKeyValueObservation?
    private var reportedHeight: Double?

    private func endDocument() {
      sizeObservation = nil
      reportedHeight = nil
      finished = false
      invalidateMeasurement()
    }

    private func scheduleMeasurement() {
      invalidateMeasurement()
      let stamp = probe
      Task { @MainActor [weak self] in
        guard let self, self.probe == stamp, let reader = self.reader else { return }
        self.measure(reader)
      }
    }

    private func followSize(_ reader: ExactWebContentView) {
      guard onContentHeight != nil, !detached else { return }
      // The scroll size signals completed reflow. Its points include zoom, so
      // read the document in CSS pixels through the same isolated world as on load.
      sizeObservation = reader.scrollView.observe(\.contentSize, options: [.old, .new]) {
        [weak self] _, change in
        guard change.oldValue != change.newValue else { return }
        MainActor.assumeIsolated { self?.scheduleMeasurement() }
      }
      scheduleMeasurement()
    }
  #endif
  private var initialRequest = true
  private var finished = false
  private var probe: UInt64 = 0

  convenience init(
    localPolicy: @escaping @MainActor () -> Bool, height: @escaping (Double) -> Void
  ) {
    self.init(
      policy: ExactWebViewPolicy(allowedOrigins: []), onContentHeight: height,
      asyncPolicyDecider: { _, _ in
        await Task.yield()
        return localPolicy()
      })
    local = true
  }

  private var onLoadCommit: ((String) -> Void)?
  private var onContentHeight: ((Double) -> Void)?
  private var asyncPolicyDecider: (@MainActor (URL, WKNavigationType) async -> Bool)?

  public init(
    policy: ExactWebViewPolicy,
    onLoadCommit: ((String) -> Void)? = nil,
    onContentHeight: ((Double) -> Void)? = nil,
    asyncPolicyDecider: (@MainActor (URL, WKNavigationType) async -> Bool)? = nil
  ) {
    self.policy = policy
    self.onLoadCommit = onLoadCommit
    self.onContentHeight = onContentHeight
    self.asyncPolicyDecider = asyncPolicyDecider
    super.init()
  }

  public func detach() {
    #if os(iOS)
      sizeObservation = nil
      if reader?.scrollView.delegate === self { reader?.scrollView.delegate = nil }
      reader = nil
    #endif
    #if READER_ILLUSTRATIONS
      images?.close()
      images = nil
    #endif
    detached = true
    probe &+= 1
    onLoadCommit = nil
    onContentHeight = nil
    asyncPolicyDecider = nil
    terminated = nil
  }

  public func webViewWebContentProcessDidTerminate(_ webView: WKWebView) {
    #if os(iOS)
      endDocument()
    #endif
    terminated?()
  }

  public func webView(
    _ webView: WKWebView,
    decidePolicyFor navigationAction: WKNavigationAction
  ) async -> WKNavigationActionPolicy {
    let url = navigationAction.request.url
    let policy = await decision(
      url, navigationAction.navigationType, fromMain: navigationAction.sourceFrame.isMainFrame,
      toMain: navigationAction.targetFrame?.isMainFrame, current: webView.url)
    #if os(macOS)
      if policy == .allow, navigationAction.navigationType == .linkActivated,
        let place = fragment(url)?.dropFirst()
      {
        reveal(place.removingPercentEncoding ?? "", in: webView)
      }
    #endif
    return policy
  }

  private var documentAddress: String {
    #if READER_ILLUSTRATIONS
      if let images { return images.base.absoluteString }
    #endif
    return "about:blank"
  }

  /// An empty string denotes this document. Only a fragment may follow its address.
  final func fragment(_ url: URL?) -> Substring? {
    let blank = documentAddress
    guard let text = url?.absoluteString, text.hasPrefix(blank) else { return nil }
    let rest = text.dropFirst(blank.count)
    return rest.isEmpty || rest.first == "#" ? rest : nil
  }

  func decision(
    _ url: URL?, _ type: WKNavigationType, fromMain: Bool, toMain: Bool?, current: URL?
  ) async -> WKNavigationActionPolicy {
    guard let url, !detached else { return .cancel }
    // WebKit scrolls to a fragment. The same address without one would load an empty page.
    if local, type == .linkActivated, fromMain, toMain == true,
      fragment(current) != nil, fragment(url)?.isEmpty == false
    {
      return .allow
    }
    return await decision(url, type, mainFrame: toMain == true)
  }

  #if os(macOS)
    /// A frame as high as its document has nothing to scroll, so the page around it scrolls.
    private func reveal(_ place: String, in webView: WKWebView) {
      webView.callAsyncJavaScript(
        """
        if (document.scrollingElement.scrollHeight > innerHeight) return null;
        const target = document.getElementById(place) ?? document.getElementsByName(place)[0];
        if (target) return target.getBoundingClientRect().top;
        return /^(top)?$/i.test(place) ? 0 : null;
        """, arguments: ["place": place], in: nil, in: .world(name: "exact.webview.measure")
      ) { [weak webView] result in
        guard let webView, case .success(let value) = result, let top = value as? Double,
          let page = webView.enclosingScrollView?.documentVisibleRect
        else { return }
        webView.scrollToVisible(NSRect(x: 0, y: top, width: 1, height: page.height))
      }
    }
  #endif

  func decision(_ url: URL, _ type: WKNavigationType, mainFrame: Bool) async
    -> WKNavigationActionPolicy
  {
    guard !detached else { return .cancel }
    if local {
      guard initialRequest, mainFrame, type == .other,
        [documentAddress, Self.scripted].contains(url.absoluteString),
        let decider = asyncPolicyDecider
      else { return .cancel }
      initialRequest = false
      let allowed = await decider(url, type)
      return !detached && allowed ? .allow : .cancel
    }
    if !policy.allows(url: url) {
      return .cancel
    }
    if type == .linkActivated, let decider = asyncPolicyDecider {
      let allowed = await decider(url, type)
      return !detached && allowed ? .allow : .cancel
    }
    return .allow
  }

  public func webView(_ webView: WKWebView, didCommit navigation: WKNavigation!) {
    #if os(iOS)
      endDocument()
      reader?.resetViewport()
    #endif
    if let url = webView.url?.absoluteString {
      onLoadCommit?(url)
    }
  }

  public func webView(_ webView: WKWebView, didFinish navigation: WKNavigation!) {
    finished = true
    #if os(iOS)
      if let reader {
        followSize(reader)
        return
      }
    #endif
    measure(webView)
  }

  func invalidateMeasurement() {
    probe &+= 1
  }

  func measure(_ webView: WKWebView, attempt: Int = 0) {
    invalidateMeasurement()
    let stamp = probe
    guard finished, !detached, onContentHeight != nil else { return }
    let world = WKContentWorld.world(name: "exact.webview.measure")
    var viewportWidth = webView.bounds.width
    #if os(macOS)
      if #available(macOS 26.0, *) {
        let edges = webView.obscuredContentInsets
        viewportWidth -= edges.left + edges.right
      }
      let zoom = 1.0
    #else
      let edges = webView.scrollView.adjustedContentInset
      viewportWidth -= edges.left + edges.right
      // A `viewport` of the document can lay it out at another width.
      let zoom = webView.scrollView.zoomScale
    #endif
    // The root scroll height includes the current viewport, so it cannot report a shrink.
    let expression =
      local
      ? """
      (() => {
        if (Math.abs(innerWidth * \(zoom) - \(viewportWidth)) >= \(max(1, zoom))) return null;
        const body = document.body;
        if (!body) return 0;
        const html = document.documentElement;
        const margin = node => parseFloat(getComputedStyle(node).marginBottom) || 0;
        const box = body.getBoundingClientRect();
        let bottom = box.top + Math.max(box.height, body.clientTop + body.scrollHeight)
          + margin(body);
        // The root encloses floats and collapsed margins. A viewport-sized
        // root would keep the previous frame height when text reflows.
        const style = html.computedStyleMap?.();
        if (style && String(style.get("height")) === "auto"
            && !parseFloat(style.get("min-height"))) {
          bottom = Math.max(bottom, html.getBoundingClientRect().bottom + margin(html));
        }
        // A body made entirely of out-of-flow elements can have no box height.
        if (!box.height) {
          for (const child of body.children) {
            bottom = Math.max(bottom, child.getBoundingClientRect().bottom);
          }
        }
        return Math.max(1, Math.ceil((scrollY + bottom) * \(zoom)));
      })()
      """
      : "Math.max(document.documentElement?.scrollHeight || 0, document.body?.scrollHeight || 0)"
    let receive: @MainActor @Sendable (Result<Any, Error>) -> Void = {
      [weak self, weak webView] result in
      guard case .success(let value) = result else { return }
      // WebKit can run the script before applying the new viewport. A hidden
      // window may not deliver a resize event. Retry only the current width.
      if value is NSNull, attempt < 8 {
        Task { @MainActor [weak self, weak webView] in
          try? await Task.sleep(nanoseconds: 1_000_000 << attempt)
          guard let self, let webView, self.probe == stamp, !self.detached else { return }
          self.measure(webView, attempt: attempt + 1)
        }
        return
      }
      guard let num = value as? NSNumber else { return }
      let height = num.doubleValue
      guard height.isFinite, height > 0 else { return }
      Task { @MainActor [weak self] in
        guard let self, self.probe == stamp, !self.detached else { return }
        #if os(iOS)
          guard self.reportedHeight != height else { return }
          self.reportedHeight = height
        #endif
        self.onContentHeight?(height)
      }
    }
    #if os(iOS)
      if reader != nil, reportedHeight == nil, webView.window != nil {
        let first = """
          if (!document.hidden) await new Promise(requestAnimationFrame);
          return \(expression);
          """
        webView.callAsyncJavaScript(first, arguments: [:], in: nil, in: world) { result in
          receive(result.map { $0 as Any })
        }
        return
      }
    #endif
    webView.evaluateJavaScript(expression, in: nil, in: world, completionHandler: receive)
  }
}

#if os(iOS)
  extension ExactWebViewNavigationGate: UIScrollViewDelegate {
    // A page can switch viewport-fit without changing the frame or safe area.
    public func scrollViewDidChangeAdjustedContentInset(_ scrollView: UIScrollView) {
      reader?.setNeedsLayout()
    }
  }

  /// A page whose viewport follows the safe area.
  final class ExactWebContentView: WKWebView {
    /// WebKit lays out a page without a `viewport` as on a desktop, and enlarges the text of wide
    /// lines. A document of the app has the width of its frame. It can set both itself.
    static let head = """
      <meta name="viewport" content="width=device-width, initial-scale=1, user-scalable=no">\
      <style>html { -webkit-text-size-adjust: 100% }</style>
      """

    private var viewportSize: CGSize?

    func resetViewport() {
      viewportSize = nil
      setNeedsLayout()
    }

    override func didMoveToWindow() {
      super.didMoveToWindow()
      resetViewport()
    }

    override func layoutSubviews() {
      super.layoutSubviews()
      guard window != nil, !bounds.isEmpty else { return }
      updateViewport(safeAreaInsets)
    }

    func updateViewport(_ local: UIEdgeInsets) {
      // WebKit opts out of scroll adjustment for viewport-fit=cover.
      // Leave those edges to the page's CSS safe-area environment.
      let cover = scrollView.contentInsetAdjustmentBehavior == .never
      let current = cover ? .zero : local
      if #available(iOS 26.0, *), obscuredContentInsets != current {
        obscuredContentInsets = current
      }
      if #available(iOS 15.5, *) {
        updateViewportRange(current, reset: cover || viewportSize != bounds.size)
        viewportSize = cover ? nil : bounds.size
      }
    }
  }
#endif

#if canImport(UIKit)
  private typealias ViewportInsets = UIEdgeInsets
#else
  private typealias ViewportInsets = NSEdgeInsets
#endif

@available(macOS 13.0, iOS 15.5, *)
extension WKWebView {
  fileprivate func updateViewportRange(_ current: ViewportInsets, reset: Bool) {
    func extend(_ prior: ViewportInsets, _ pick: (CGFloat, CGFloat) -> CGFloat) -> ViewportInsets {
      guard !reset else { return current }
      return ViewportInsets(
        top: pick(prior.top, current.top), left: pick(prior.left, current.left),
        bottom: pick(prior.bottom, current.bottom), right: pick(prior.right, current.right))
    }
    let low = extend(minimumViewportInset, min)
    let high = extend(maximumViewportInset, max)
    #if canImport(UIKit)
      if low == minimumViewportInset && high == maximumViewportInset { return }
    #else
      if NSEdgeInsetsEqual(low, minimumViewportInset)
        && NSEdgeInsetsEqual(high, maximumViewportInset)
      {
        return
      }
    #endif
    setMinimumViewportInset(low, maximumViewportInset: high)
  }
}

// An iOS app compiles the reader only for an `iframe` of its own.
#if os(macOS) || DOCUMENT_READER
  /// Only the host's isolated world can reach the native message handler.
  /// A new document gets its own controller, listener and pending deliveries.
  @MainActor
  private final class LocalReaderEvents: NSObject, WKScriptMessageHandler,
    WKScriptMessageHandlerWithReply, WKUIDelegate
  {
    private weak var view: WKWebView?
    private let world = WKContentWorld.world(name: "exact.webview.reader")
    private let receive: @MainActor (String?) -> Bool
    private var waiting: [String?] = []
    private var retry: Task<Void, Never>?
    private var closed = false

    /// Texts of the app. The document asks for them once its own listeners are in place.
    private var posts: [String] = []
    private var listens = false
    private var asked: (@MainActor @Sendable (Any?, String?) -> Void)?

    init(receive: @escaping @MainActor (String?) -> Bool) {
      self.receive = receive
    }

    func attach(_ view: WKWebView) {
      self.view = view
      view.uiDelegate = self
      view.allowsLinkPreview = false
      let controller = view.configuration.userContentController
      controller.add(self, contentWorld: world, name: "reader")
      controller.addScriptMessageHandler(self, contentWorld: world, name: "posts")
      // A script that the host evaluates would count as an act of the user. A reply does not.
      let listener = """
        (() => {
          const { reader: channel, posts } = window.webkit.messageHandlers;
          addEventListener("DOMContentLoaded", async () => {
            try {
              for (;;) {
                for (const data of await posts.postMessage(null)) {
                  dispatchEvent(new MessageEvent("message", { data }));
                }
              }
            } catch {}
          });
          let start = performance.now(), count = 0;
          addEventListener("exactclose", () => channel.postMessage(null));
          addEventListener("message", event => {
            if (!event.isTrusted || event.source !== window ||
                typeof event.data !== "string" || event.data.length > 4096) return;
            const now = performance.now();
            if (now - start >= 1000) { start = now; count = 0; }
            if (++count <= 64) channel.postMessage(event.data);
          });
        })();
        """
      controller.addUserScript(
        WKUserScript(
          source: listener, injectionTime: .atDocumentStart, forMainFrameOnly: true, in: world))
      // WebKit ignores `close()` once the page has a history, such as after a link to a fragment.
      // The texts that the document sent before arrive first.
      controller.addUserScript(
        WKUserScript(
          source: """
            window.close = ((later, send, event) => () => { later(send, 0, event) })(
              setTimeout, dispatchEvent.bind(window), new Event("exactclose"));
            """,
          injectionTime: .atDocumentStart, forMainFrameOnly: true))
    }

    func detach() {
      retry?.cancel()
      retry = nil
      waiting.removeAll()
      endPosts()
      view?.configuration.userContentController.removeScriptMessageHandler(
        forName: "posts", contentWorld: world)
      view?.configuration.userContentController.removeScriptMessageHandler(
        forName: "reader", contentWorld: world)
      view?.uiDelegate = nil
      view = nil
    }

    func userContentController(
      _ userContentController: WKUserContentController, didReceive message: WKScriptMessage
    ) {
      guard let view, message.webView === view, message.frameInfo.isMainFrame, !closed
      else { return }
      if message.body is NSNull { return webViewDidClose(view) }
      guard let value = message.body as? String, value.utf8.count <= 4096, waiting.count < 64
      else { return }
      post(value)
    }

    func userContentController(
      _ userContentController: WKUserContentController, didReceive message: WKScriptMessage,
      replyHandler: @escaping @MainActor @Sendable (Any?, String?) -> Void
    ) {
      guard let view, message.webView === view, message.frameInfo.isMainFrame, !closed
      else { return replyHandler(nil, "closed") }
      listens = true
      asked?(nil, "closed")
      asked = replyHandler
      answer()
    }

    func send(_ text: String) {
      guard !closed, listens || posts.count < 64 else { return }
      posts.append(text)
      answer()
    }

    /// WebKit wants an answer to each request, also to one of a document that is done.
    private func endPosts() {
      posts.removeAll()
      asked?(nil, "closed")
      asked = nil
    }

    private func answer() {
      guard !posts.isEmpty, let reply = asked else { return }
      asked = nil
      reply(posts, nil)
      posts.removeAll()
    }

    func webViewDidClose(_ webView: WKWebView) {
      guard view === webView, !closed else { return }
      closed = true
      endPosts()
      post(nil)
    }

    private func post(_ value: String?) {
      if retry != nil {
        waiting.append(value)
        return
      }
      guard !receive(value), view != nil else { return }
      waiting.append(value)
      retry = Task { @MainActor [weak self] in
        while !Task.isCancelled {
          do { try await Task.sleep(nanoseconds: 1_000_000) } catch { return }
          guard let self, self.view != nil, !self.waiting.isEmpty else { return }
          if self.receive(self.waiting[0]) && !self.waiting.isEmpty { self.waiting.removeFirst() }
          if self.waiting.isEmpty {
            self.retry = nil
            return
          }
        }
      }
    }
  }

  @MainActor
  func localReaderRules(_ rules: String) async throws -> WKContentRuleList? {
    let list = try await WKContentRuleListStore.default().compileContentRuleList(
      forIdentifier: "exact.webview.reader", encodedContentRuleList: rules)
    return Task.isCancelled ? nil : list
  }

  @MainActor
  func localReaderView(
    scripts: Bool, list: WKContentRuleList, base: WKWebViewConfiguration? = nil
  ) -> WKWebView {
    let config = webConfiguration(scripts: scripts, base: base)
    config.preferences.javaScriptCanOpenWindowsAutomatically = false
    // WebKit would suspend a hidden document after a few seconds, and it would not hear the app.
    if scripts, #available(macOS 14.0, iOS 17.0, *) {
      config.preferences.inactiveSchedulingPolicy = .throttle
    }
    config.mediaTypesRequiringUserActionForPlayback = .all
    config.userContentController.add(list)
    if scripts {
      // Neither the rules nor a content policy cover WebRTC.
      config.userContentController.addUserScript(
        WKUserScript(
          source: "delete window.RTCPeerConnection", injectionTime: .atDocumentStart,
          forMainFrameOnly: false))
    }
    #if os(iOS)
      // The desktop mode of an iPad lays out for a wider window.
      config.defaultWebpagePreferences.preferredContentMode = .mobile
      let view = ExactWebContentView(frame: .zero, configuration: config)
      // A document that fits its frame leaves the drag to the page around it.
      view.scrollView.alwaysBounceVertical = false
    #else
      let view = WKWebView(frame: .zero, configuration: config)
    #endif
    // A preview would load the address of a link.
    view.allowsLinkPreview = false
    return view
  }

  #if os(iOS)
    typealias ExactReaderBase = UIView
  #else
    typealias ExactReaderBase = NSView
  #endif

  /// A single local document. The host resolves its declaration in the live session.
  @MainActor
  class ExactWebViewReader: ExactReaderBase {
    nonisolated static func decode(_ source: String) -> String? {
      guard let comma = source.firstIndex(of: ",") else { return nil }
      let header = source[..<comma].lowercased()
      let encoded = source[source.index(after: comma)...]
      switch header {
      case "data:text/html", "data:text/html;charset=utf-8":
        return String(encoded).removingPercentEncoding
      case "data:text/html;base64", "data:text/html;charset=utf-8;base64":
        guard let bytes = Data(base64Encoded: String(encoded)) else { return nil }
        return String(data: bytes, encoding: .utf8)
      default:
        return nil
      }
    }

    private struct Document: Equatable {
      let session: UInt64
      let node: UInt32
      let generation: UInt32
      let resource: UInt32
      let source: String

      static func == (lhs: Document, rhs: Document) -> Bool {
        lhs.session == rhs.session && lhs.node == rhs.node
          && lhs.generation == rhs.generation && lhs.resource == rhs.resource
          && lhs.source.utf8.elementsEqual(rhs.source.utf8)
      }
    }

    #if READER_ILLUSTRATIONS
      var illustrations: (() -> ReaderImages)?
    #endif
    private var current: Document?
    private var width: Float = 0
    private var height: Float?
    private var gate: ExactWebViewNavigationGate?
    private(set) var content: WKWebView?
    private var events: LocalReaderEvents?
    #if os(iOS)
      private var refusal: UILabel?
    #else
      private var refusal: NSTextField?
    #endif
    private var again: (@MainActor () -> Void)?

    /// Give the scripts of the current document a text of the app.
    func post(_ text: String) { events?.send(text) }

    /// Start the current document again.
    func reload() { again?() }

    #if os(iOS)
      private var opening: Task<Void, Never>?
      private var ended = -TimeInterval.infinity

      /// iOS ends the process of a page to get memory back. The document then opens again, unless
      /// it brings its process down itself.
      private func restart(_ resized: @escaping @MainActor (Float, Float) -> Bool) {
        let now = ProcessInfo.processInfo.systemUptime
        if now - ended > 10 {
          reload()
        } else {
          content?.removeFromSuperview()
          content = nil
          refuse(resized)
        }
        ended = now
      }

      /// Show the system's Find bar over the document.
      func openFind() {
        guard opening == nil else { return }
        opening = Task { [weak self] in
          defer { if !Task.isCancelled { self?.opening = nil } }
          // The action that opens Find can show the document too.
          while self?.isLoading == true {
            do { try await Task.sleep(nanoseconds: 20_000_000) } catch { return }
          }
          guard let content = self?.content else { return }
          content.isFindInteractionEnabled = true
          content.findInteraction?.presentFindNavigator(showingReplace: false)
        }
      }
    #else
      /// `FindReader` searches the document.
      func openFind() {}
    #endif

    /// Whether the current document is still on its way into `content`.
    var isLoading: Bool { content?.isLoading ?? (pending != nil) }

    #if os(macOS)
      /// The height that a subclass takes above the document.
      var header: CGFloat = 0 { didSet { needsLayout = true } }
    #endif

    // A full engine queue can defer a height. Only retry the latest measurement
    // of the same document, even if its replacement has the same dimensions.
    private var retry: Task<Void, Never>?

    private func report(_ next: Float, _ send: @escaping @MainActor (Float, Float) -> Bool) {
      height = next
      let measuredWidth = width
      deliver { send(measuredWidth, next) }
    }

    private func deliver(_ send: @escaping @MainActor () -> Bool) {
      retry?.cancel()
      retry = nil
      guard !send() else { return }
      retry = Task { @MainActor [weak self] in
        while !Task.isCancelled {
          do { try await Task.sleep(nanoseconds: 1_000_000) } catch { return }
          if Task.isCancelled { return }
          if send() {
            if !Task.isCancelled { self?.retry = nil }
            return
          }
        }
      }
    }

    #if os(macOS)
      /// The process of the document ended. The app hears it once, or the frame says it. The app
      /// can still `reload` the document.
      private func lose(
        _ resized: @escaping @MainActor (Float, Float) -> Bool, _ lost: (@MainActor () -> Bool)?
      ) {
        let (key, again) = (current, again)
        detach()
        (current, self.again) = (key, again)
        if let lost { deliver(lost) } else { refuse(resized) }
      }
    #endif

    private func measureRefusal(
      _ label: ExactReaderBase, _ resized: @escaping @MainActor (Float, Float) -> Bool
    ) {
      // A width change can arrive mid-apply. Publish on the next turn and
      // discard the measurement if another document took this frame.
      Task { @MainActor [weak self, weak label] in
        guard let self, let label, self.refusal === label, self.width > 0 else { return }
        let room = CGSize(width: CGFloat(self.width), height: .greatestFiniteMagnitude)
        #if os(iOS)
          let size = label.sizeThatFits(room)
        #else
          guard let cell = self.refusal?.cell else { return }
          let size = cell.cellSize(forBounds: CGRect(origin: .zero, size: room))
        #endif
        let next = Float(ceil(size.height))
        guard next.isFinite, next > 0, next != self.height else { return }
        self.report(next, resized)
      }
    }

    private func refuse(_ resized: @escaping @MainActor (Float, Float) -> Bool) {
      gate?.detach()
      events?.detach()
      events = nil
      let text = "Unable to display this document. Use a local HTML file or UTF-8 HTML data."
      #if os(iOS)
        let label = UILabel()
        (label.text, label.numberOfLines) = (text, 0)
        label.autoresizingMask = [.flexibleWidth, .flexibleHeight]
      #else
        let label = NSTextField(wrappingLabelWithString: text)
        label.autoresizingMask = [.width, .height]
      #endif
      label.frame = bounds
      refusal = label
      addSubview(label)
      measureRefusal(label, resized)
    }

    private var pending: Task<Void, Never>?
    private var measureAfterLayout = false

    private func releaseUnparented() {
      guard superview == nil else { return }
      // Reparenting briefly removes a live frame within the same apply turn.
      Task { @MainActor [weak self] in
        guard let self, self.superview == nil else { return }
        self.detach()
      }
    }

    private func fit(_ content: WKWebView, _ frame: CGRect) {
      if content.frame != frame { content.frame = frame }
    }

    private func finishLayout(_ content: WKWebView) {
      guard measureAfterLayout else { return }
      measureAfterLayout = false
      gate?.measure(content)
    }

    #if os(iOS)
      override func didMoveToSuperview() {
        super.didMoveToSuperview()
        releaseUnparented()
      }

      override func layoutSubviews() {
        super.layoutSubviews()
        guard let content else { return }
        fit(content, bounds)
        finishLayout(content)
      }
    #else
      override func viewDidMoveToSuperview() {
        super.viewDidMoveToSuperview()
        releaseUnparented()
      }

      private var safeAreaObservation: NSKeyValueObservation?
      private var viewportSize: CGSize?

      override func viewDidMoveToWindow() {
        super.viewDidMoveToWindow()
        viewportSize = nil
        if window != nil { needsLayout = true }
      }

      /// Find occupies a frame inside the safe area. Only WebKit needs the edges under controls.
      var viewportInsets: NSEdgeInsets { safeAreaInsets }

      private func updateViewport(_ web: WKWebView) {
        guard window != nil, !bounds.isEmpty else { return }
        var current = viewportInsets
        if header > 0 { current.top = 0 }
        if #available(macOS 26.0, *) {
          let old = web.obscuredContentInsets
          if !NSEdgeInsetsEqual(old, current) {
            web.obscuredContentInsets = current
            if old.left + old.right != current.left + current.right {
              if let retry {
                retry.cancel()
                self.retry = nil
                height = nil
              }
              measureAfterLayout = true
            }
          }
        }
        // WebKit owns the range used by large and small CSS viewport units.
        // A new document, window or allocation starts at its own current edges.
        if #available(macOS 13.0, *) {
          web.updateViewportRange(current, reset: viewportSize != bounds.size)
          viewportSize = bounds.size
        }
      }

      override func layout() {
        super.layout()
        guard let content else { return }
        var frame = bounds
        if header > 0 { frame.size.height -= safeAreaInsets.top + header }
        fit(content, frame)
        updateViewport(content)
        finishLayout(content)
      }
    #endif

    func detach() {
      retry?.cancel()
      retry = nil
      #if os(iOS)
        opening?.cancel()
        opening = nil
        ended = -TimeInterval.infinity
      #else
        safeAreaObservation = nil
        viewportSize = nil
      #endif
      measureAfterLayout = false
      pending?.cancel()
      pending = nil
      current = nil
      again = nil
      height = nil
      gate?.detach()
      events?.detach()
      events = nil
      content?.stopLoading()
      refusal?.removeFromSuperview()
      refusal = nil
      content?.removeFromSuperview()
      content = nil
      gate = nil
    }

    func present(
      session: UInt64, node: UInt32, generation: UInt32, document: UInt32, source: String,
      width: Float,
      policy: @escaping @MainActor () -> Bool,
      resized: @escaping @MainActor (Float, Float) -> Bool,
      loaded: (@MainActor () -> Bool)? = nil, lost: (@MainActor () -> Bool)? = nil,
      receive: (@MainActor (String?) -> Bool)? = nil,
      makeGate:
        @escaping @MainActor (@escaping @MainActor () -> Bool, @escaping (Double) -> Void) ->
        ExactWebViewNavigationGate = ExactWebViewNavigationGate.init(localPolicy:height:),
      prepared: (@MainActor (Bool, String) -> WKWebView?)? = nil,
      csp: String, rules: String
    ) {
      let key = Document(
        session: session, node: node, generation: generation, resource: document, source: source)
      guard current != key else {
        if self.width != width {
          self.width = width
          // A document that lost its process has no height, and its report may still wait.
          guard gate != nil || refusal != nil else { return }
          retry?.cancel()
          height = nil
          if let refusal {
            measureRefusal(refusal, resized)
            return
          }
          gate?.invalidateMeasurement()
          measureAfterLayout = true
          #if os(iOS)
            setNeedsLayout()
          #else
            needsLayout = true
          #endif
        }
        return
      }
      detach()
      self.width = width
      current = key
      again = { [weak self] in
        guard let self else { return }
        let width = self.width
        self.detach()
        self.present(
          session: session, node: node, generation: generation, document: document,
          source: source, width: width, policy: policy, resized: resized, loaded: loaded,
          lost: lost, receive: receive, makeGate: makeGate, prepared: prepared, csp: csp,
          rules: rules)
      }
      var firstLoad = loaded
      let gate = makeGate(policy) { [weak self] measured in
        guard let self, self.current == key, self.width > 0, policy() else { return }
        let next = Float(measured)
        guard next.isFinite, next != self.height else { return }
        // A refusal can size its label too. Only a measured document completes a load.
        var sentSize = false
        self.report(next) { [weak self] width, height in
          if !sentSize {
            guard resized(width, height) else { return false }
            sentSize = true
          }
          guard let notify = firstLoad, let self, self.current == key, policy() else { return true }
          guard notify() else { return false }
          firstLoad = nil
          return true
        }
      }
      #if READER_ILLUSTRATIONS
        gate.images = illustrations?()
        let illustrated = gate.images != nil
        let csp = gate.images?.policy ?? csp
      #endif
      self.gate = gate
      if let receive {
        events = LocalReaderEvents { [weak self] message in
          guard let self, self.gate === gate, policy() else { return true }
          return receive(message)
        }
      }
      pending = Task { @MainActor [weak self] in
        defer { if self?.gate === gate { self?.pending = nil } }
        // Only a literal file declaration has a resource at this index. Never resolve
        // a path from the guest, even when a computed source looks like a file URL.
        let url = Bundle.main.url(
          forResource: String(document), withExtension: "html", subdirectory: "WebViews")
        let body = await Task.detached {
          if let url { return try? String(contentsOf: url, encoding: .utf8) }
          #if READER_ILLUSTRATIONS
            let source =
              illustrated ? String(source.drop(while: { $0 != "\n" }).dropFirst()) : source
          #endif
          return ExactWebViewReader.decode(source)
        }.value
        guard !Task.isCancelled, self?.gate === gate, policy() else { return }
        guard let body else {
          self?.refuse(resized)
          return
        }
        do {
          let candidate: WKWebView?
          #if READER_ILLUSTRATIONS
            var prepared = prepared
            if let images = gate.images {
              let view = try await images.view()
              prepared = { _, _ in view }
            }
          #endif
          if let prepared = prepared?(receive != nil, rules) {
            candidate = prepared
          } else {
            candidate = try await localReaderRules(rules).map {
              localReaderView(scripts: receive != nil, list: $0)
            }
          }
          guard let self, !Task.isCancelled, self.gate === gate, policy() else { return }
          guard let view = candidate else {
            self.refuse(resized)
            return
          }
          view.frame = self.bounds
          view.navigationDelegate = gate
          if let events = self.events {
            events.attach(view)
            gate.terminated = { [weak self, weak view] in
              guard let self, let view, self.content === view else { return }
              self.events?.webViewDidClose(view)
              if self.content === view {
                view.removeFromSuperview()
                self.content = nil
                self.refuse(resized)
              }
            }
          }
          self.content = view
          self.addSubview(view)
          #if os(iOS)
            gate.reader = view as? ExactWebContentView
            view.scrollView.delegate = gate
            if receive == nil { gate.terminated = { [weak self] in self?.restart(resized) } }
          #else
            if receive == nil {
              gate.terminated = { [weak self, weak view] in
                guard let self, let view, self.content === view else { return }
                self.lose(resized, lost)
              }
            }
            self.safeAreaObservation = self.observe(\.safeAreaInsets) { [weak view] reader, _ in
              MainActor.assumeIsolated {
                guard let view, reader.window != nil else { return }
                // A surrounding clip can scroll past unchanged edges.
                if #available(macOS 26.0, *),
                  NSEdgeInsetsEqual(view.obscuredContentInsets, reader.viewportInsets)
                {
                  return
                }
                reader.needsLayout = true
              }
            }
            self.updateViewport(view)
          #endif
          guard receive != nil else {
            var head = "<meta http-equiv=\"Content-Security-Policy\" content=\"\(csp)\">"
            #if os(iOS)
              head += ExactWebContentView.head
            #endif
            #if READER_ILLUSTRATIONS
              view.loadHTMLString("<!doctype html>" + head + body, baseURL: gate.images?.base)
            #else
              view.loadHTMLString("<!doctype html>" + head + body, baseURL: nil)
            #endif
            return
          }
          // WebKit runs no script of the host in the first window of a child frame whose own
          // load is refused. In a sandbox the document cannot reach into any child frame.
          let address = URL(string: ExactWebViewNavigationGate.scripted)!
          let headers = [
            "Content-Type": "text/html; charset=utf-8",
            "Content-Security-Policy": "sandbox allow-scripts; " + csp,
          ]
          view.loadSimulatedRequest(
            URLRequest(url: address),
            response: HTTPURLResponse(
              url: address, statusCode: 200, httpVersion: nil, headerFields: headers)!,
            responseData: Data(("<!doctype html>" + body).utf8))
        } catch {
          // No guest bytes enter WebKit when the content blocker is unavailable.
          if let self, self.gate === gate { self.refuse(resized) }
        }
      }
    }
  }
#endif
