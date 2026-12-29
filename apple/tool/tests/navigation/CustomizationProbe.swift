import UIKit

@main
@MainActor
struct CustomizationProbe {
  static func main() {
    guard #available(iOS 18.0, *), UIDevice.current.userInterfaceIdiom == .pad else {
      fatalError("requires iPadOS 18")
    }
    let update = CommandLine.arguments.last == "v2"
    if CommandLine.arguments.contains("editor") {
      UIApplicationMain(
        CommandLine.argc, CommandLine.unsafeArgv, nil, NSStringFromClass(Launch.self))
      return
    }
    mount(UIViewController(), update: update, check: true)
  }

  @available(iOS 18.0, *)
  static func mount(_ owner: UIViewController, update: Bool, check: Bool) {
    let session = SessionView(frame: CGRect(x: 0, y: 0, width: 834, height: 1194))
    owner.view.addSubview(session)
    session.owner = owner
    let scene = Snapshot()
    session.snapshot = scene
    let keys =
      update
      ? ["library", "new", "history", "stats", "search"]
      : ["library", "history", "stats", "search"]
    let labels =
      update
      ? ["Bibliothèque", "Nouveau", "Historique", "Données", "Chercher"]
      : ["Library", "History", "Stats", "Search"]
    let nodes = keys.indices.map { UInt32($0 + (update ? 30 : 3)) }
    scene.all = [1, 10, 2] + nodes
    scene.parents = [1: -1, 10: 1, 2: 1]
    scene.kids = [1: [10, 2], 2: nodes]
    scene.tabBarRow = ExactSceneTabBar(
      node: 2, outlet: 10, selected_index: 0, hidden: 0, accessory: 0,
      item_count: UInt32(nodes.count), adaptive: 1)
    for (index, node) in nodes.enumerated() {
      let key = keys[index]
      scene.parents[node] = 2
      scene.itemRows[node] = ExactSceneTabBarItem(
        node: node, bar: 2, ordinal: UInt32(index), flags: index == 0 ? 1 : key == "search" ? 4 : 0)
      let placement =
        key == "library"
        ? "fixed"
        : key == "stats" ? "optional\thideable" : key == "history" ? "default  hideable" : ""
      scene.sideTexts.texts[UInt64(node)] = [
        labels[index], "star", "", "workspace", key, placement,
      ]
      .map { "\($0.utf8.count):\($0)" }.joined()
    }
    session.syncTabBarHost()
    guard check else { return }
    let bar = owner.children.compactMap { $0 as? UITabBarController }.first!
    precondition(bar.mode == .tabSidebar && bar.customizationIdentifier == "workspace")
    let reserved = UISearchTab { _ in UIViewController() }.identifier
    precondition(bar.tabs.last is UISearchTab && bar.tabs.last?.identifier == reserved)
    for (index, key) in keys.dropLast().enumerated() {
      let tab = bar.tabs[index]
      precondition(tab.identifier == "exact.destination.\(key)" && tab.identifier != reserved)
      precondition(
        tab.allowsHiding == (key == "history" || key == "stats") && !tab.isHiddenByDefault)
      precondition(
        tab.preferredPlacement
          == (key == "library" ? .fixed : key == "stats" ? .optional : .default))
    }
    let stats = bar.tabs[keys.firstIndex(of: "stats")!]
    let history = bar.tabs[keys.firstIndex(of: "history")!]
    precondition(TabBarHost.attached(to: session)!.authoredItems(in: bar) == nil, "authored order")
    placeTabs(bar, scene.tabBarRow!)
    precondition(stats.preferredPlacement == .optional, "sidebar")
    history.isHidden = true
    let a = keys.firstIndex(of: "stats")!
    let b = keys.firstIndex(of: "history")!
    let moved = nodes[a] + 100
    scene.kids[2]![b] = moved
    scene.kids[2]![a] = nodes[b]
    scene.parents[moved] = 2
    scene.itemRows[moved] = ExactSceneTabBarItem(node: moved, bar: 2, ordinal: UInt32(b), flags: 0)
    scene.sideTexts.texts[UInt64(moved)] = scene.sideTexts.texts[UInt64(nodes[a])]
    scene.itemRows[nodes[b]]!.ordinal = UInt32(a)
    session.syncTabBarHost()
    precondition(bar.tabs[b] === stats && bar.tabs[a] === history && history.isHidden)
    precondition(bar.tabs.first?.preferredPlacement == .fixed)
    let first = UInt64(nodes[0])
    let second = UInt64(moved)
    let library = bar.tabs[0]
    let original = scene.sideTexts.texts[second]!
    scene.sideTexts.texts[second] = scene.sideTexts.texts[first]
    scene.sideTexts.texts[first] = original
    session.syncTabBarHost()
    precondition(bar.tabs[0] === stats && bar.tabs[b] === library, "swapped keys")
    func change(_ placement: String) {
      scene.sideTexts.texts[first] = ["Stats", "star", "", "workspace", "stats", placement]
        .map { "\($0.utf8.count):\($0)" }.joined()
      session.syncTabBarHost()
      precondition(bar.tabs[0] === stats)
    }
    change("default hidden-by-default")
    precondition(
      stats.preferredPlacement == .default && stats.isHiddenByDefault && stats.allowsHiding,
      "hidden")
    change("fixed")
    precondition(
      stats.preferredPlacement == .fixed && !stats.isHiddenByDefault && !stats.allowsHiding, "fixed"
    )
    let search = nodes.last!
    scene.itemRows[search]!.ordinal = 0
    scene.itemRows[nodes[0]]!.ordinal = UInt32(nodes.count - 1)
    scene.sideTexts.texts[UInt64(search)] = "6:Search4:star0:9:workspace0:0:"
    session.syncTabBarHost()
    precondition(
      bar.tabs.first?.identifier == reserved && bar.customizationIdentifier == "workspace")
    print("CUSTOMIZATION_PASSED")
  }
}

final class Launch: UIResponder, UIApplicationDelegate {
  func application(
    _ application: UIApplication, configurationForConnecting connectingSceneSession: UISceneSession,
    options: UIScene.ConnectionOptions
  ) -> UISceneConfiguration {
    let config = UISceneConfiguration(name: nil, sessionRole: connectingSceneSession.role)
    config.delegateClass = Scene.self
    return config
  }
}
final class Scene: UIResponder, UIWindowSceneDelegate {
  var window: UIWindow?
  func scene(
    _ scene: UIScene, willConnectTo session: UISceneSession,
    options connectionOptions: UIScene.ConnectionOptions
  ) {
    let window = UIWindow(windowScene: scene as! UIWindowScene)
    self.window = window
    window.rootViewController = Owner()
    window.makeKeyAndVisible()
  }
}
final class Owner: UIViewController {
  override func viewDidLoad() {
    super.viewDidLoad()
    view.backgroundColor = .systemBackground
    if #available(iOS 18.0, *) {
      CustomizationProbe.mount(self, update: CommandLine.arguments.contains("v2"), check: false)
    }
  }
}
