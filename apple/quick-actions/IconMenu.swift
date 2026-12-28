/// The buttons and links that a window lists in the menu of the app's icon (LLP 1133.023 D1).
@MainActor private final class IconMenu: NSObject {
  private struct Row: Equatable {
    let title: String
    let subtitle: String?
    let symbol: String?
    let location: String?
    let button: Bool
    /// Another button has this title, so the subtitle tells them apart.
    var shared = false

    private var names: [String] { [title, "\(title)\n\(subtitle ?? "")"] }

    var item: UIApplicationShortcutItem {
      var info = [String: NSSecureCoding]()
      info["url"] = location as NSString?
      if button { info["button"] = names[shared ? 1 : 0] as NSString }
      return UIApplicationShortcutItem(
        type: button ? "exact.button" : "exact.link", localizedTitle: title,
        localizedSubtitle: subtitle, icon: symbol.map { .init(systemImageName: symbolName($0)) },
        userInfo: info)
    }

    func takes(_ held: Held) -> Bool {
      button && location == held.location && names.contains(held.button)
    }
  }

  /// A button that was chosen before it could take the press. Ids last one run, so its name and
  /// its address find it.
  struct Held {
    let button: String
    let location: String?

    init?(_ item: UIApplicationShortcutItem) {
      guard let button = item.userInfo?["button"] as? String else { return nil }
      self.button = button
      location = item.userInfo?["url"] as? String
    }
  }

  private static let key = unsafeBitCast(IconMenu.self, to: UnsafeRawPointer.self)
  private weak var screen: ScreenController?
  private var placed = Set<UInt32>()
  /// The address at which each button first took a press. A later page changes the address.
  private var locations = [UInt32: (generation: UInt32, url: String)]()
  private var rows = [(id: UInt32, row: Row)]()
  private var published: [Row]?
  fileprivate var held: Held?

  static func of(_ screen: ScreenController) -> IconMenu {
    if let menu = objc_getAssociatedObject(screen, key) as? IconMenu { return menu }
    let menu = IconMenu()
    menu.screen = screen
    objc_setAssociatedObject(screen, key, menu, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    let center = NotificationCenter.default
    center.addObserver(
      menu, selector: #selector(activated), name: UIScene.didActivateNotification, object: nil)
    center.addObserver(
      menu, selector: #selector(left), name: UIScene.didEnterBackgroundNotification, object: nil)
    return menu
  }

  /// All windows share one icon. The last active window with rows supplies its menu.
  private var suppliesIcon: Bool {
    let app = UIApplication.shared.delegate
    let menu = app.flatMap { objc_getAssociatedObject($0, Self.key) } as? IconMenu
    return menu === self || menu?.screen == nil
  }

  private func concerns(_ note: Notification) -> Bool {
    let delegate = (note.object as? UIScene)?.delegate as? SceneDelegate
    return screen != nil && delegate?.window?.rootViewController === screen
  }

  @objc private func activated(_ note: Notification) {
    if concerns(note), !rows.isEmpty, !suppliesIcon { publish() }
  }

  /// The page can still be loading at launch, so the rows of the last run stay until now.
  @objc private func left(_ note: Notification) {
    guard concerns(note) else { return }
    held = nil
    if published == nil, suppliesIcon { publish() }
  }

  private func publish() {
    if let app = UIApplication.shared.delegate {
      objc_setAssociatedObject(app, Self.key, self, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    }
    published = rows.map(\.row)
    // The system shows no more than four.
    UIApplication.shared.shortcutItems = rows.prefix(4).map(\.row.item)
  }

  func update(_ host: SessionView, _ scene: Snapshot, _ revision: Revision, whole: Bool) {
    let found = whole ? Set(scene.all) : placed.union(revision.menu_commands.map(\.node))
    if !found.isEmpty || !rows.isEmpty {
      placed = found.filter { spec(scene, $0)?.icon == true }
      locations = locations.filter { placed.contains($0.key) }
      rows = read(host, scene)
      if suppliesIcon, published.map({ $0 != rows.map(\.row) }) ?? !rows.isEmpty { publish() }
    }
    guard held != nil else { return }
    DispatchQueue.main.async { [weak self] in self?.press() }
  }

  private func read(_ host: SessionView, _ scene: Snapshot) -> [(id: UInt32, row: Row)] {
    var rows = [(id: UInt32, row: Row)]()
    for id in placed.sorted(by: { (scene.place($0) ?? .max) < (scene.place($1) ?? .max) }) {
      guard let row = row(host, scene, id) else { continue }
      // A page can be open twice. The one on top takes the press.
      if let old = rows.firstIndex(where: {
        ($0.row.title, $0.row.subtitle, $0.row.button) == (row.title, row.subtitle, row.button)
      }) {
        rows[old] = (id, row)
      } else {
        rows.append((id, row))
      }
    }
    let titles = Dictionary(grouping: rows.map(\.row).filter(\.button), by: \.title)
    for index in rows.indices {
      rows[index].row.shared = titles[rows[index].row.title, default: []].count > 1
    }
    return rows
  }

  private func row(_ host: SessionView, _ scene: Snapshot, _ id: UInt32) -> Row? {
    let path = Array(sequence(first: id) { UInt32(exactly: scene.parent($0)) })
    let state = SceneFlag.pressable | SceneFlag.disabled
    guard let node = scene.node(id), node.flags & state == SceneFlag.pressable,
      !path.contains(where: {
        scene.displayNone($0) || (scene.node($0)?.flags ?? 0) & SceneFlag.authoredInert != 0
      })
    else { return nil }
    var texts = [String]()
    var symbol: String?
    func visit(_ parent: UInt32) {
      for part in scene.children(parent) where !scene.displayNone(part) {
        if symbol == nil { symbol = iconRowSymbol(host, scene, part) }
        guard scene.node(part)?.kind == SceneKind.text.rawValue else {
          visit(part)
          continue
        }
        let text = scene.text(part).trimmingCharacters(in: .whitespacesAndNewlines)
        if !text.isEmpty { texts.append(text) }
      }
    }
    visit(id)
    let label = spec(scene, id)?.label ?? ""
    let title = label.isEmpty ? texts.first ?? scene.name(id) : label
    guard !title.isEmpty else { return nil }
    let subtitle = texts.dropFirst().first
    if let href = iconRowLink(host, scene, id) {
      return Row(title: title, subtitle: subtitle, symbol: symbol, location: href, button: false)
    }
    var location: String?
    if let session = host.session, path.contains(where: { iconRowPage(host, $0) }) {
      if locations[id]?.generation != node.generation {
        locations[id] = nil
        if scene.acceptsTarget(id, generation: node.generation) {
          locations[id] = (node.generation, stringBytes { exact_session_url(session, $0) })
        }
      }
      // A page that was never in front lies beneath the one at which the app opened.
      location = locations[id]?.url ?? "/"
    }
    return Row(title: title, subtitle: subtitle, symbol: symbol, location: location, button: true)
  }

  /// The placement, the shortcuts and the title follow one another, each after its length in bytes.
  private func spec(_ scene: Snapshot, _ id: UInt32) -> (icon: Bool, label: String)? {
    guard let _: ExactSceneMenuCommand = scene.row(id, .menucommand) else { return nil }
    let table = SceneTable.menucommand.rawValue
    let text = stringBytes { exact_snapshot_side_text(scene.raw, table, UInt64(id), $0) }
    var rest = Array(text.utf8)[...]
    let parts = (0..<3).map { _ in
      let digits = rest.prefix { $0 != 58 }
      let count = Int(String(decoding: digits, as: UTF8.self)) ?? 0
      let part = rest.dropFirst(digits.count + 1).prefix(count)
      rest = rest[part.endIndex...]
      return String(decoding: part, as: UTF8.self)
    }
    var place = parts[0]
    if let start = place.range(of: "menu("), let end = place.firstIndex(of: ")") {
      place.removeSubrange(start.lowerBound...end)
    }
    return (
      place.split(whereSeparator: \.isWhitespace).contains("dock"),
      parts[2].trimmingCharacters(in: .whitespacesAndNewlines)
    )
  }

  func press() {
    guard let held, let host = screen?.soleSession, let scene = host.snapshot else { return }
    let ids = rows.filter { $0.row.takes(held) }.map(\.id)
    guard ids.count == 1, let id = ids.first, let node = scene.node(id),
      scene.acceptsTarget(id, generation: node.generation)
    else { return }
    self.held = nil
    host.dispatchPress(id, generation: node.generation, snapshot: scene)
  }
}

@MainActor private func updateIconMenu(
  _ host: SessionView, _ revision: Revision, _ whole: Bool
) {
  let chain = sequence(first: host as UIResponder, next: \.next)
  guard let scene = host.snapshot,
    let screen = chain.first(where: { $0 is ScreenController }) as? ScreenController
  else { return }
  IconMenu.of(screen).update(host, scene, revision, whole: whole)
}

@MainActor func holdIconRow(_ screen: ScreenController, _ item: UIApplicationShortcutItem) {
  IconMenu.of(screen).held = .init(item)
}

/// Whether the item needs no address: its button took the press, or waits where it stands.
@MainActor func pressIconRow(
  _ screen: ScreenController, _ item: UIApplicationShortcutItem
) -> Bool {
  holdIconRow(screen, item)
  let menu = IconMenu.of(screen)
  guard menu.held != nil else { return false }
  menu.press()
  return menu.held == nil || item.userInfo?["url"] == nil
}
