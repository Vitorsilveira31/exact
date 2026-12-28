import UIKit
import WebKit

/// Opens a document in the artifact sheet. It asks a server on this machine in each way of `roads`.
/// The same document in a plain web view reaches the server in each of them. Then other documents
/// send texts to the app.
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
    Task { @MainActor in
      let failure = await Self.failure(root)
      print(failure.map { "ARTIFACT_SHEET_FAILED \($0)" } ?? "ARTIFACT_SHEET_PASSED")
      fflush(stdout)
      exit(failure == nil ? 0 : 1)
    }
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
    let bridge = ExactSduiSessionBridge(sessionId: 1, envelopeDigest: 1, viewportHeight: 800)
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

  @MainActor static func events(_ root: UIViewController) async -> String? {
    let bridge = ExactSduiSessionBridge(sessionId: 1, envelopeDigest: 1, viewportHeight: 800)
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
    _ = try? await pendulum.evaluateJavaScript("document.getElementById('btn-event').click()")
    guard await wait({ !presses.isEmpty }) else { return "the app heard nothing" }

    var sent: [String] = []
    guard await open(sender, { sent.append($0) }) != nil else { return "no second sheet" }
    guard await wait({ sent.last == "end" }) else {
      return "no end after \(sent.map { $0.prefix(12) })"
    }
    let others = sent.filter { $0 != "burst" }
    if others != [String(repeating: "a", count: 4096), "end"] {
      return "heard \(others.map { $0.prefix(12) })"
    }
    // A slow machine can spread them over two seconds, or hear the first text in theirs.
    let burst = sent.count - others.count
    guard 63...128 ~= burst else { return "heard \(burst) texts at once" }

    // The app holds the first web view, so its document goes on after its sheet has closed.
    func ticks(_ text: String) -> String {
      "<script>setInterval(() => exactArtifactBridge.postMessage('\(text)'), 50)</script>"
    }
    var first: [String] = []
    var second: [String] = []
    let closed = await open(ticks("first"), { first.append($0) })
    guard await wait({ !first.isEmpty }) else { return "the first sheet is silent" }
    guard await open(ticks("second"), { second.append($0) }) != nil else { return "no third sheet" }
    let before = first.count
    guard await wait({ second.count > 10 }) else { return "the next sheet is silent" }
    withExtendedLifetime(closed) {}
    if first.count > before { return "a closed sheet still speaks" }
    if Set(second) != ["second"] { return "the next sheet hears \(Set(second))" }

    bridge.dismissArtifactSheet()
    guard await wait({ root.presentedViewController == nil }) else { return "a sheet stays open" }

    // One sheet opens over another on its way in. The older one disappears later and leaves it open.
    var third = 0
    bridge.presentArtifactSheet(from: root, artifactId: "x", html: "")
    bridge.presentArtifactSheet(from: root, artifactId: "x", html: "")
    bridge.presentArtifactSheet(from: root, artifactId: "x", html: ticks("third")) { _ in
      third += 1
    }
    guard await wait({ root.presentedViewController?.isBeingPresented == false && third > 0 })
    else { return "a sheet over another closes" }
    let early = third
    guard await wait({ third > early + 20 }) else { return "a sheet over another closes" }
    // The app dismisses the sheet itself, as a person does with a swipe.
    let told = exact_sdui_dismiss_artifact_sheet_calls
    root.dismiss(animated: true)
    guard await wait({ exact_sdui_dismiss_artifact_sheet_calls > told })
    else { return "the host library keeps the sheet" }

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

  /// Sends what the app may hear and what it must not.
  static let sender = #"""
    <meta http-equiv="Content-Security-Policy" content="frame-src 'none'">
    <body><script>
      const send = text => exactArtifactBridge.postMessage(text);
      const child = `
        for (const road of [
          () => exactArtifactBridge, () => webkit.messageHandlers.exactArtifactBridge,
          () => parent.exactArtifactBridge,
        ]) { try { road().postMessage("child") } catch {} }
        try { parent.dispatchEvent(new CustomEvent("exactArtifactBridge", { detail: "child" })) }
        catch {}`;
      for (const attributes of [
        { srcdoc: `<script>${child}<\/script>` }, { src: `javascript:${child}` },
      ]) document.body.append(Object.assign(document.createElement("iframe"), attributes));
      send("a".repeat(4096));
      send("a".repeat(4097));
      send("é".repeat(2049));
      send({ action: "object" });
      // Each address opens a new window, where the listener counts from the start.
      function burst(windows) {
        for (let i = 0; i < 100; i += 1) exactArtifactBridge.postMessage("burst");
        if (windows > 0) {
          const next = `<script>${burst}; burst(${windows - 1})<\/script>`;
          location.href = "javascript:" + JSON.stringify(next);
          return;
        }
        setTimeout(() => {
          document.open();
          document.write('<script>exactArtifactBridge.postMessage("end")<\/script>');
          document.close();
        }, 1100);
      }
      setTimeout(burst, 1100, 3);
    </script>
    """#
}
