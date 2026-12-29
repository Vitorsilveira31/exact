import AppKit

let macPriorityMask: UInt32 = 0
func macApplyPriority(_: NSToolbarItem, _: UInt32) {}
let macHeaderDefaultFlag: UInt32 = 0
let macSegmentFlag: UInt32 = 0
enum SceneFlag {
  static let disabled: UInt32 = 1
  static let authoredInert: UInt32 = 2
}
struct Node {
  var generation: UInt32 = 1
  var flags: UInt32 = 1024
}
struct ExactSceneTarget {
  let revision: UInt64
  let node: UInt32
  let generation: UInt32
}
protocol MacFormControl {}
final class Snapshot {
  var selector = Node()
  var selected = "a"
  var header = ExactSceneTarget(revision: 1, node: 13, generation: 1)
  func children(_ id: UInt32) -> [UInt32] { [14, 15] }
  func option(_ id: UInt32) -> (value: String, name: String) { (text(id), "") }
  func text(_ id: UInt32) -> String { id == 14 ? "a" : id == 15 ? "b" : selected }
  func node(_ id: UInt32) -> Node? { selector }
  func name(_ id: UInt32) -> String { "Choices" }
  func acceptsTarget(_ id: UInt32, generation: UInt32) -> Bool {
    id == 13 && generation == selector.generation
  }
  func showsOutsideStack(_ id: UInt32) -> Bool { true }
}
final class SessionView {
  let snapshot: Snapshot? = Snapshot()
  var session: SessionView? { self }
  var choices: [String] = []
  var toolbarHostStorage: AnyObject?
  let testIds: [UInt32: String] = [:]
  var routeRoots: SessionView { self }
  let backAllowed = false
  @MainActor lazy var window = NSWindow(
    contentRect: NSRect(x: 0, y: 0, width: 400, height: 200), styleMask: [.titled],
    backing: .buffered, defer: false)
  func take() {}
}
@MainActor func postAppText(
  _ host: SessionView, _ target: ExactSceneTarget, _ value: String, _ scene: Snapshot
) -> Bool {
  host.choices.append("\(target.generation)/\(value)")
  return true
}
@MainActor func activateNativeModules(_ host: SessionView) {}
@MainActor func macInputWindow(_ host: SessionView) -> NSWindow? { host.window }
func macAdvisoryTitle(_ scene: Snapshot, _ id: UInt32) -> String? { nil }
func snapshotContextMenuTarget(_ scene: Snapshot, _ id: UInt32) -> Int? { nil }
func macSidebarItems(_ owner: MacToolbarHost) -> [NSToolbarItem.Identifier]? { nil }
func macSidebarDivider(_ owner: MacToolbarHost, _ id: NSToolbarItem.Identifier) -> NSToolbarItem? {
  nil
}

@MainActor func checkScopes() {
  _ = NSApplication.shared
  let host = SessionView()
  let snapshot = host.snapshot!
  let owner = MacToolbarHost.of(host)
  host.window.toolbar = owner.toolbar
  func apply(_ whole: Bool = false) -> MacSearchScopes {
    let updated = owner.actions.update(
      whole: whole, candidates: whole ? [13] : [], changed: [13], removed: [],
      reordered: false, refreshAll: false, roots: [13], parent: { _ in -1 },
      children: snapshot.children
    ) { id in
      let row = snapshot.selector
      let node = snapshot.selector
      let title = "a b"
      let display = "Choice"
      let symbol = ""
      let enabled = true
      let scopes = row.flags & 1024 != 0
      // Project the selector.
      return MacToolbarHost.Action(route: 1, ordinal: 0, item: item)
    }
    if updated { owner.sync(items: owner.actions.values.map(\.item), showBack: false) }
    return owner.toolbar.items.first!.view as! MacSearchScopes
  }
  let first = apply(true)
  snapshot.selector.generation += 1
  precondition(apply() !== first, "replacement with unchanged selection")
  snapshot.selected = "b"
  let selected = apply()
  precondition(selected.selectedSegment == 1, "value-only update")
  snapshot.selector.generation += 1
  snapshot.selected = "a"
  let next = apply()
  precondition(next.selectedSegment == 0 && next !== selected, "replacement")
  precondition(first.label(forSegment: 0) == next.label(forSegment: 0))
  host.window.contentView!.addSubview(next)
  next.selectedSegment = 1
  _ = next.sendAction(next.action, to: next.target)
  precondition(host.choices == ["3/b"])
}
MainActor.assumeIsolated { checkScopes() }
