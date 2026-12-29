import UIKit

struct ExactSceneEntry {
  let node: UInt32
  let page: UIViewController
}
@MainActor func routePresentationOwner(
  _: SessionView, _ entry: ExactSceneEntry, _: Bool, requireTop: Bool
) -> UIViewController? {
  if requireTop, let nav = entry.page.navigationController, nav.topViewController !== entry.page {
    return nil
  }
  return entry.page
}

struct Snapshot {
  var entries: [ExactSceneEntry] = []
  var generations: [UInt32: UInt32] = [1: 1, 2: 1, 3: 1, 4: 1]
  func node<T: BinaryInteger>(_ id: T) -> (node: UInt32, generation: UInt32)? {
    guard let id = UInt32(exactly: id), let generation = generations[id] else { return nil }
    return (id, generation)
  }
  func parent(_ id: UInt32) -> Int64 { id == 1 ? -1 : Int64(id) - 1 }
  var inertNodes: Set<UInt32> = []
  var covered: Set<UInt32> = []
  var raw: Snapshot { self }
  func path(_ id: UInt32) -> [UInt32] { Array(sequence(first: id) { $0 > 1 ? $0 - 1 : nil }) }
  // The owner must not ask this. The answer includes the state the press committed.
  func inert(_ id: UInt32) -> Bool { !inertNodes.union(covered).isDisjoint(with: path(id)) }
}
func exact_snapshot_navigation_covered(_ scene: Snapshot, _ id: UInt32) -> Bool {
  !scene.covered.isDisjoint(with: scene.path(id))
}

final class SessionView: UIView {
  var snapshot: Snapshot? = Snapshot()
  var entryByNode: [UInt32: ExactSceneEntry] = [:]
  var acknowledgement: Int?
  let dialogues = DialogHost()
  func project(_ controller: UIViewController) { projectNativeNavigationItem(self, controller) }
}
@inline(__always) private func projectNativeNavigationItem<T: UIView>(_: T, _: UIViewController) {}

let modalRetryLimit = 40
let modalRetryDelay = 0.01
@MainActor final class DialogHost {
  final class Banner: UIView {}
  final class Panel: UIViewController {
    var presenter: UIViewController?
    override var presentingViewController: UIViewController? { presenter }
  }
  var controllers: [UInt32: UIViewController] = [:]
  var settled = true
  var front: UIViewController?
  func row(_ id: UInt32) -> UInt32? { controllers[id] == nil ? nil : id }
  func owner() -> UIViewController? { front }
  func isRetiring(_: UIViewController) -> Bool { false }
  func bannerOwner(_: Banner, starting _: Bool) -> UIViewController? { nil }
}

class Observer: ExactModule, ExactNavigationItemObserver {
  var calls = 0
  var closed = false
  var onUpdate: (() -> Void)?
  override func destroy() { closed = true }
  func updateNavigationItem(for controller: UIViewController) {
    precondition(!closed)
    calls += 1
    controller.navigationItem.prompt = "seen"
    onUpdate?()
  }
}
final class Second: Observer {}

@main @MainActor struct Run {
  /// The nodes are 4 in 3 in 2 in 1.
  static func dialogs() async {
    let page = UIViewController()
    let host = SessionView()
    page.view = host
    let panel = DialogHost.Panel()
    host.dialogues.controllers = [3: panel]
    func open(_ shown: Bool) {
      panel.presenter = shown ? page : nil
      host.dialogues.front = shown ? panel : page
    }
    open(false)
    let opens = host.presentationOrigin(2, 1)
    open(true)
    precondition(nativeViewOwner(host, 4) === panel, "attached a child behind its dialog")
    precondition(nativeViewOwner(host, 2) === page, "moved a page's child into the front dialog")
    precondition(opens(true) === panel, "left the question under the dialog of the same press")
    let inside = host.presentationOrigin(4, 1)
    let closes = host.presentationOrigin(4, 1)
    precondition(inside(true) === panel, "missed the dialog of the button")
    host.snapshot?.generations[4] = 2
    precondition(inside(false) == nil, "kept the question of a replaced button in a dialog")
    host.snapshot?.generations[4] = 1
    open(false)
    precondition(nativeViewOwner(host, 4) == nil, "moved a closed dialog's child onto the page")
    precondition(opens(false) == nil, "a closed dialog kept its question")
    precondition(closes(true) === page, "refused a press that closed its own dialog")
    precondition(closes(false) === page, "retired the question with the closed dialog")

    // This dialog is outside every page, over the page of node 2.
    open(true)
    let sheet = UIViewController()
    let entry = ExactSceneEntry(node: 2, page: sheet)
    host.snapshot?.entries = [entry]
    host.dialogues.controllers = [4: panel]
    host.entryByNode[2] = nil
    let above = host.presentationOrigin(4, 1)
    let covered = host.presentationOrigin(4, 1)
    host.entryByNode[2] = entry
    open(false)
    precondition(above(true) === sheet, "missed the page behind the closed dialog")
    host.snapshot?.covered = [2]
    precondition(covered(true) == nil, "presented from a page that the press covered")
    host.snapshot?.covered = []

    host.acknowledgement = 1
    let early = host.presentationOrigin(4, 1)
    await dialogWait(host)?()
    precondition(early(true) == nil, "presented before the command of the press ran")
    var ready = false
    // The host takes the revision with the command one turn after an acknowledgement.
    let waiting = Task { @MainActor in
      host.acknowledgement = nil
      DispatchQueue.main.async { host.acknowledgement = 1 }
      await dialogWait(host)?()
      ready = true
    }
    for step in 0..<3 {
      try? await Task.sleep(for: .milliseconds(25))
      precondition(!ready, "did not wait for step \(step)")
      if step == 0 { (host.acknowledgement, host.dialogues.settled) = (nil, false) }
      if step == 1 { (host.acknowledgement, host.dialogues.settled) = (1, true) }
    }
    host.acknowledgement = nil
    await waiting.value
    precondition(early(true) === sheet, "refused after the dialog settled")
  }

  static func main() async {
    await dialogs()
    let page = UIViewController()
    let source = SessionView()
    page.view = source
    precondition(source.presentationOrigin(3, 1)(true) === page, "missed the hosting controller")
    source.entryByNode[2] = ExactSceneEntry(node: 2, page: page)
    let nav = UINavigationController(rootViewController: page)
    nav.pushViewController(UIViewController(), animated: false)
    precondition(nativeViewOwner(source, 3) === page, "lost a covered page's child")
    precondition(source.presentationOrigin(3, 1)(true) == nil, "presented from a covered page")
    nav.popViewController(animated: false)
    precondition(source.presentationOrigin(3, 2)(true) == nil, "accepted a stale press")
    let tapped = source.presentationOrigin(3, 1)
    let hidden = source.presentationOrigin(3, 1)
    source.snapshot?.inertNodes = [3]
    precondition(tapped(true) === page, "refused a press that made its own screen inert")
    source.snapshot?.inertNodes = []
    source.snapshot?.covered = [3]
    precondition(source.presentationOrigin(4, 1)(true) === page, "refused a native bar button")
    source.snapshot?.covered = [2]
    precondition(hidden(true) == nil, "presented from a covered route")
    precondition(tapped(false) === page, "a later cover retired the picker")
    source.snapshot?.covered = []
    let resolve = source.presentationOrigin(3, 1)
    let delayed = source.presentationOrigin(3, 1)
    source.snapshot?.generations[3] = 2
    precondition(resolve(true) === page, "replacement button lost the picker")
    source.snapshot?.generations[3] = nil
    precondition(resolve(false) === page, "pinned the replacement button")
    source.snapshot?.generations[2] = 2
    precondition(resolve(false) == nil, "changed drafts after presentation")
    precondition(delayed(true) == nil, "fell back above the route root")

    let a = SessionView()
    let b = SessionView()
    let first = UIViewController()
    let second = UIViewController()
    a.project(first)
    precondition(AppModuleHost.attached(to: a) == nil)
    let host = AppModuleHost.owned(by: a)
    _ = host.module(ExactModule.self)
    let other = AppModuleHost.owned(by: b).module(Observer.self) as! Observer
    a.project(first)
    precondition(first.navigationItem.prompt == nil && other.calls == 0)
    let observer = host.module(Observer.self) as! Observer
    a.project(first)
    precondition(first.navigationItem.prompt == "seen" && observer.calls == 1 && other.calls == 0)
    let next = host.module(Second.self) as! Second
    observer.onUpdate = { AppModuleHost.detach(from: a) }
    next.onUpdate = observer.onUpdate
    a.project(first)
    precondition(observer.calls + next.calls == 2 && observer.closed && next.closed)
    a.project(first)
    precondition(AppModuleHost.attached(to: a) == nil)
    b.project(second)
    precondition(second.navigationItem.prompt == "seen" && other.calls == 1 && !other.closed)
    AppModuleHost.detach(from: b)
    precondition(other.closed)
  }
}
