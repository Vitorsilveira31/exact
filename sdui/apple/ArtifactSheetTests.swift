import UIKit
import WebKit

/// Counts in place of the host library's function, because that library does not tell whether it
/// still keeps a sheet.
private var dismissals = 0
// swift-format-ignore: AlwaysUseLowerCamelCase
func exact_sdui_dismiss_artifact_sheet(_ host: OpaquePointer) -> Int32 {
  dismissals += 1
  return 0
}

/// Opens a document in the artifact sheet. It asks a server on this machine in each way of `roads`.
/// The same document in a plain web view reaches the server in each of them. Then other documents
/// send texts to the app. Launched with `taps`, it waits for the taps of `ArtifactSheetTaps.swift`.
@main
final class ArtifactSheetTests: UIResponder, UIApplicationDelegate, UIWindowSceneDelegate {
  var window: UIWindow?

  func application(
    _ application: UIApplication, configurationForConnecting session: UISceneSession,
    options: UIScene.ConnectionOptions
  ) -> UISceneConfiguration {
    let configuration = UISceneConfiguration(name: nil, sessionRole: session.role)
    configuration.delegateClass = Self.self
    return configuration
  }

  func scene(
    _ scene: UIScene, willConnectTo session: UISceneSession, options: UIScene.ConnectionOptions
  ) {
    let window = UIWindow(windowScene: scene as! UIWindowScene)
    let root = UIViewController()
    window.rootViewController = root
    window.makeKeyAndVisible()
    self.window = window
    if CommandLine.arguments.contains("taps") { return taps(root) }
    Task { @MainActor in
      let failure = await Self.failure(root)
      print(failure.map { "ARTIFACT_SHEET_FAILED \($0)" } ?? "ARTIFACT_SHEET_PASSED")
      fflush(stdout)
      exit(failure == nil ? 0 : 1)
    }
  }

  /// Two clicks reach this document for each tap, the second from the label. It shows how many events
  /// the app has heard.
  func taps(_ root: UIViewController) {
    let bridge = Self.bridge("tap")
    var heard = 0
    bridge.presentArtifactSheet(
      from: root, artifactId: "taps",
      html: """
        <meta name="viewport" content="width=device-width">
        <label>Send<input type="checkbox"></label><p>heard 0</p>
        <script>addEventListener("click", () => {
          exactArtifactBridge.postMessage('{"action":"tap","payload":{}}');
        })</script>
        """
    ) { [weak root] _ in
      heard += 1
      (root?.presentedViewController?.view as? WKWebView)?.evaluateJavaScript(
        "document.querySelector('p').textContent = 'heard \(heard)'")
      withExtendedLifetime(bridge) {}
    }
  }

  static func bridge(_ actions: String...) -> ExactSduiSessionBridge {
    let bridge = ExactSduiSessionBridge(sessionId: 1, envelopeDigest: 1, viewportHeight: 800)
    for action in actions { _ = bridge.registerAction(action) }
    return bridge
  }

  @MainActor static func failure(_ root: UIViewController) async -> String? {
    if let failure = await network(root) { return failure }
    return await events(root)
  }

  @MainActor static func wait(_ done: () -> Bool) async -> Bool {
    for _ in 0..<3000 where !done() { try? await Task.sleep(nanoseconds: 10_000_000) }
    return done()
  }

  @MainActor static func network(_ root: UIViewController) async -> String? {
    let closed = Server()
    let open = Server()
    let bridge = bridge()
    bridge.presentArtifactSheet(
      from: root, artifactId: "network", html: document(closed.ports))
    guard let sheet = root.presentedViewController?.view as? WKWebView else {
      return "no web view in the sheet"
    }
    guard await wait({ sheet.title?.isEmpty == false }) else {
      return "the document did not run"
    }
    // A secure context has more interfaces, and some of them reach the network.
    guard sheet.title == "secure context: false" else { return sheet.title! }

    // The same document, later and without the sheet, reaches every port.
    let plain = WKWebView(frame: CGRect(x: 0, y: 0, width: 200, height: 200))
    root.view.addSubview(plain)
    plain.loadHTMLString(document(open.ports), baseURL: nil)
    guard await wait({ open.arrived() == roads }) else { return "only \(open.arrived())" }
    let reached = closed.arrived()
    plain.removeFromSuperview()
    bridge.dismissArtifactSheet()
    return reached.isEmpty ? nil : "reached by " + reached.joined(separator: ", ")
  }

  /// Stands in for the listener that hears a person's click, and then for the click itself.
  @MainActor static func tap(_ view: WKWebView, _ click: String) async {
    _ = try? await view.evaluateJavaScript(
      "webkit.messageHandlers.exactArtifactBridge.postMessage(performance.now())",
      contentWorld: .world(name: "exact-sdui-artifact"))
    _ = try? await view.evaluateJavaScript(click)
  }

  /// Taps a document of `ticks` as often as it sends.
  @MainActor static func keepTapping(_ view: WKWebView?) async {
    guard let view, await wait({ view.title == "ticks" }) else { return }
    _ = try? await view.evaluateJavaScript(
      """
      setInterval(
        () => webkit.messageHandlers.exactArtifactBridge.postMessage(performance.now()), 50)
      """, contentWorld: .world(name: "exact-sdui-artifact"))
  }

  static func event(_ action: String) -> String { #"{"action":"\#(action)","payload":{}}"# }

  static func ticks(_ action: String) -> String {
    """
    <title>ticks</title>
    <script>setInterval(() => exactArtifactBridge.postMessage('\(event(action))'), 50)</script>
    """
  }

  @MainActor static func events(_ root: UIViewController) async -> String? {
    let bridge = bridge(
      "artifact_checkpoint", "early", "child", "fits", "é", "late", "old", "end", "first", "second",
      "third")
    /// Opens a document once no other sheet is up, and keeps its web view.
    func open(_ html: String, _ hear: @escaping (String) -> Void) async -> WKWebView? {
      bridge.dismissArtifactSheet()
      guard await wait({ root.presentedViewController == nil }) else { return nil }
      bridge.presentArtifactSheet(from: root, artifactId: "x", html: html, onWidgetEvent: hear)
      return root.presentedViewController?.view as? WKWebView
    }

    let demo = try! String(contentsOf: Bundle.main.url(forResource: "demo", withExtension: "html")!)
    var presses: [String] = []
    guard let pendulum = await open(demo, { presses.append($0) }) else { return "no sheet" }
    guard await wait({ pendulum.title == "Orbital Pendulum Artifact" && !pendulum.isLoading })
    else { return "the demo did not load" }
    // The first click is a script's, and the third has no tap of its own.
    let click = "document.getElementById('btn-event').click()"
    _ = try? await pendulum.evaluateJavaScript(click)
    await tap(pendulum, "\(click); \(click)")
    guard await wait({ !presses.isEmpty }) else { return "the app heard nothing" }

    var sent: [String] = []
    guard let sender = await open(sender, { sent.append($0) }) else { return "no second sheet" }
    for step in ["sizes()", "old()", "burst()", "end()"] {
      guard await wait({ sender.title == step }) else { return "no step \(step)" }
      await tap(sender, step)
    }
    guard await wait({ sent.last == event("end") }), sent.count == 2, sent[0].utf8.count == 4096
    else { return "heard \(sent.map { $0.prefix(30) })" }

    // The app holds the first web view, so its document goes on after its sheet has closed.
    var first: [String] = []
    var second: [String] = []
    let closed = await open(ticks("first"), { first.append($0) })
    await keepTapping(closed)
    guard await wait({ !first.isEmpty }) else { return "the first sheet is silent" }
    let next = await open(ticks("second"), { second.append($0) })
    let before = first.count
    await keepTapping(next)
    guard await wait({ second.count > 10 }) else { return "the next sheet is silent" }
    withExtendedLifetime(closed) {}
    if first.count > before { return "a closed sheet still speaks" }
    if Set(second) != [event("second")] { return "the next sheet hears \(Set(second))" }

    bridge.dismissArtifactSheet()
    guard await wait({ root.presentedViewController == nil }) else { return "a sheet stays open" }

    // One sheet opens over another on its way in. The older one disappears later and leaves it open.
    var third = 0
    bridge.presentArtifactSheet(from: root, artifactId: "x", html: "")
    bridge.presentArtifactSheet(from: root, artifactId: "x", html: "")
    bridge.presentArtifactSheet(from: root, artifactId: "x", html: ticks("third")) { _ in
      third += 1
    }
    var top: WKWebView? { root.presentedViewController?.view as? WKWebView }
    guard
      await wait({
        root.presentedViewController?.isBeingPresented == false && top?.title == "ticks"
      })
    else { return "a sheet over another closes" }
    await keepTapping(top)
    guard await wait({ third > 0 }) else { return "a sheet over another closes" }
    let early = third
    guard await wait({ third > early + 20 }) else { return "a sheet over another closes" }
    // The app dismisses the sheet itself, as a person does with a swipe.
    let told = dismissals
    root.dismiss(animated: true)
    guard await wait({ dismissals > told }) else { return "the host library keeps the sheet" }

    guard let covered = await open(ticks("x"), { _ in }) else { return "no fourth sheet" }
    guard await wait({ root.presentedViewController?.isBeingPresented == false }) else {
      return "the fourth sheet does not settle"
    }
    let alert = UIAlertController(title: "Alert", message: nil, preferredStyle: .alert)
    await withCheckedContinuation { shown in
      root.presentedViewController?.present(alert, animated: true) { shown.resume() }
    }
    bridge.dismissArtifactSheet()
    guard await wait({ root.presentedViewController == nil && covered.window == nil }) else {
      return "an alert keeps the sheet open"
    }
    let once = presses.count == 1 && presses[0].contains(#""action":"artifact_checkpoint""#)
    return once ? nil : "the demo sent \(presses)"
  }

  /// Sends what the app may hear and what it must not. Its title is what the test calls at the next
  /// tap.
  static let sender = #"""
    <meta http-equiv="Content-Security-Policy" content="frame-src 'none'">
    <body><script>
      function send(text) { exactArtifactBridge.postMessage(text); }
      function emit(action, fill) { send(JSON.stringify({ action, payload: { fill } })); }
      function next(step, delay) { setTimeout(() => { document.title = step; }, delay); }
      const child = `
        const text = '{"action":"child","payload":{}}';
        setInterval(() => {
          for (const road of [
            () => exactArtifactBridge, () => webkit.messageHandlers.exactArtifactBridge,
            () => parent.exactArtifactBridge,
          ]) { try { road().postMessage(text) } catch {} }
          try { parent.dispatchEvent(new CustomEvent("exactArtifactBridge", { detail: text })) }
          catch {}
        }, 20)`;
      for (const attributes of [
        { srcdoc: `<script>${child}<\/script>` }, { src: `javascript:${child}` },
      ]) document.body.append(Object.assign(document.createElement("iframe"), attributes));
      emit("early");
      next("sizes()", 1100);

      function sizes() {
        const room = 4096 - JSON.stringify({ action: "fits", payload: { fill: "" } }).length;
        emit("fits", "a".repeat(room + 1));
        emit("é", "é".repeat(room / 2 + 2));
        send({ action: "early", payload: {} });
        send("early");
        emit("unregistered");
        // The children have this time.
        setTimeout(() => { emit("fits", "a".repeat(room)); emit("early"); }, 500);
        next("old()", 1600);
      }
      function old() {
        setTimeout(emit, 5500, "old");
        next("burst()", 5600);
      }
      function end() { emit("end"); }
      function burst() {
        for (let i = 0; i < 100; i += 1) send("burst");
        // The address opens a new window, where the listener counts from the start.
        const page = `<script>${send} ${emit} ${end} (${late})()<\/script>`;
        location.href = "javascript:" + JSON.stringify(page);
      }
      function late() {
        emit("late");
        setTimeout(() => {
          document.open();
          document.write(`<title>end()</title><script>${send} ${emit} ${end}<\/script>`);
          document.close();
        }, 1100);
      }
    </script>
    """#
}
