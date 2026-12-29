import UIKit

struct ExactSceneEntry { let node: UInt32 }
struct ExactSceneClipRect {}
struct ExactSceneAuthored {
  static let displayNone: UInt32 = 1
  let node, state: UInt32
}
struct Revision {
  let header = ExactSceneHeader()
  let roles: [ExactSceneAuthored] = []
  let removals: [(table: UInt32, key: UInt64)] = []
}
enum SceneRole { case none }
extension Snapshot {
  var entries: [ExactSceneEntry] { [] }
  func displayNone(_: UInt32) -> Bool { false }
  func role(_: UInt32) -> SceneRole { .none }
}
extension SessionView {
  var entryByNode: [UInt32: ExactSceneEntry] { [:] }
  var acknowledgement: Bool? { nil }
  func take() {}
  func postNativeInput(
    _: NativeTarget, _: SceneNativeEvent, value: String, reportError: Bool
  ) -> Bool { false }
}
func exact_session_run(_: UnsafeMutableRawPointer) -> Bool { true }
func exact_snapshot_navigation_covered(_: UnsafeMutableRawPointer, _: UInt32) -> Bool { false }
func embedsControllers(_: NativeMount.Type) -> Bool { true }
@MainActor func exactAppModule(_ tag: String) -> (ExactModule.Type, String)? {
  (Panels.self, tag)
}

private final class Panels: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    ["panel": ExactNativeFactory(for: Panels.self) { _, _, events in Panel(events: events) }]
  }
}

private final class Panel: ExactNativeInstance {
  let child = Child()
  override var viewController: UIViewController? { child }
}

private final class Child: UIViewController {
  weak var box: UIView?
  var readyAtLoad = false
  var additions = 0
  var appearances = 0
  override func didMove(toParent parent: UIViewController?) {
    super.didMove(toParent: parent)
    if parent != nil { additions += 1 }
  }
  override func viewDidLoad() {
    super.viewDidLoad()
    readyAtLoad =
      box?.window != nil && box?.bounds.isEmpty == false && !view.bounds.isEmpty
      && parent?.viewIfLoaded?.window === box?.window
  }
  override func viewDidAppear(_ animated: Bool) {
    super.viewDidAppear(animated)
    appearances += 1
  }
}

@main
final class Probe: UIResponder, UIApplicationDelegate {}

final class SceneDelegate: UIResponder, UIWindowSceneDelegate {
  var window: UIWindow?
  func scene(
    _ scene: UIScene, willConnectTo session: UISceneSession, options: UIScene.ConnectionOptions
  ) {
    let window = UIWindow(windowScene: scene as! UIWindowScene)
    self.window = window
    let page = UIViewController()
    let host = SessionView(frame: window.bounds)
    page.view = host
    window.rootViewController = page
    window.makeKeyAndVisible()
    Task { await run(host, page) }
  }

  private func run(_ host: SessionView, _ page: UIViewController) async {
    let scene = host.snapshot!
    let dialogs = host.dialogues
    var failures: [String] = []
    let frame = CGRect(x: 0, y: 0, width: 240, height: 160)
    func mount(_ id: UInt32) -> (SceneNativeViewContainer, Child) {
      let box = SceneNativeViewContainer()
      host.views[id] = box
      try! box.configure(nodeId: id, payload: "panel", sessionView: host, accepted: true)
      let child = (box.instance as! Panel).child
      if child.isViewLoaded || child.parent != nil { failures.append("configured early \(id)") }
      child.box = box
      return (box, child)
    }
    func check(_ id: UInt32, _ owner: UIViewController) async {
      let box = host.views[id] as! SceneNativeViewContainer
      let child = (box.instance as! Panel).child
      _ = await waitUntil {
        child.appearances > 0 && child.additions > 0 && owner.transitionCoordinator == nil
      }
      if !child.readyAtLoad || child.viewIfLoaded?.frame != box.bounds {
        failures.append("loaded before placement \(id)")
      }
      if child.parent !== owner || child.additions != 1 || child.appearances != 1 {
        failures.append(
          "child \(id) added \(child.additions) times, appeared \(child.appearances) times, correct owner \(child.parent === owner)"
        )
      }
    }

    let (box, child) = mount(5)
    host.addSubview(box)
    if child.isViewLoaded { failures.append("loaded at zero size") }
    box.frame = frame
    await check(5, page)

    // A replacement on a covered page must wait for the page to return.
    let cover = UIViewController()
    cover.modalPresentationStyle = .fullScreen
    page.present(cover, animated: false)
    if !(await waitUntil { host.window == nil }) { failures.append("page stayed in the window") }
    let (late, replacement) = mount(6)
    late.frame = frame
    host.addSubview(late)
    late.layoutIfNeeded()
    if replacement.isViewLoaded { failures.append("loaded behind a cover") }
    cover.dismiss(animated: false)
    await check(6, page)

    for id: UInt32 in [1, 2, 3, 4] {
      scene.all.append(id)
      scene.nodes[id] = ExactSceneNode(
        node: id, generation: 1, kind: SceneKind.box.rawValue, flags: 0, width: 240, height: 160)
      scene.dialogs[id] = ExactSceneDialog(
        node: id, kind: id <= 2 ? 1 : 3, commanded: 1, closedby: id == 3 ? 0 : 1)
      scene.parents[id + 10] = Int64(id)
      let root = UIView(frame: frame)
      host.views[id] = root
      let (box, _) = mount(id + 10)
      box.frame = frame
      root.addSubview(box)
    }
    scene.paint[3] = ExactScenePaint(background_light: 255)
    dialogs.refresh(replaced: [])
    dialogs.show(3, animated: false)
    await check(13, dialogs.controllers[3]!)
    dialogs.close(3)
    dialogs.show(1, animated: true)
    dialogs.show(2, animated: false)
    if dialogs.controllers[1]?.isBeingPresented != true
      || dialogs.controllers[2]?.presentingViewController != nil
    {
      failures.append("second sheet did not wait")
    }
    await check(11, dialogs.controllers[1]!)
    await check(12, dialogs.controllers[2]!)
    dialogs.show(4, animated: false)
    await check(14, dialogs.controllers[4]!)
    host.disposeAllNativeViews()
    let report = try! JSONEncoder().encode(["failures": failures])
    try! report.write(
      to: URL.documentsDirectory.appending(path: "dialog-children.json"), options: .atomic)
  }
}
