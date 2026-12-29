import UIKit

typealias PresentationMount = (node: UInt32, generation: UInt32)

@MainActor func nativeViewOwner(_ host: SessionView, _ node: UInt32) -> UIViewController? {
  host.presentationOwner(node, starting: false, containing: true)
}

extension SessionView {
  func presentationOrigin(_ node: UInt32, _ generation: UInt32) -> (Bool) -> UIViewController? {
    var path: [PresentationMount] = []
    var at = Int64(node)
    while let scene = snapshot, let id = UInt32(exactly: at), let row = scene.node(id) {
      path.append((id, row.generation))
      if entryByNode[id] != nil { break }
      at = scene.parent(id)
      if at < 0 { addPageBehindDialog(self, &path) }
    }
    guard path.first?.generation == generation, let root = path.last else { return { _ in nil } }

    // The pending state can replace the button and its row. Once the picker
    // starts, losing the selected mount must retire it, even on the same page.
    var bound: PresentationMount?
    weak var owner: UIViewController?
    return { [weak self] starting in
      guard let self, let scene = self.snapshot else { return nil }
      func live(_ mount: PresentationMount) -> Bool {
        scene.node(mount.node)?.generation == mount.generation
      }
      if starting && bound == nil {
        // Authored `inert` gates input, and this press was accepted. A native bar
        // covers the header it draws. Only a cover of the route refuses.
        guard live(root), !exact_snapshot_navigation_covered(scene.raw, root.node),
          dialogsSettled(self)
        else { return nil }
        // The press can also open a dialog over its own screen, or close the one it was in.
        let closed = path.lastIndex { isClosedDialog(self, $0.node) } ?? -1
        let left = path[(closed + 1)...]
        bound = frontDialog(self, outside: left) ?? left.first(where: live)
        owner = bound.flatMap { self.presentationOwner($0.node, starting: true) }
      }
      guard let owner, let bound, live(bound),
        self.presentationOwner(bound.node, starting: starting) === owner
      else { return nil }
      return owner
    }
  }

  fileprivate func presentationOwner(
    _ node: UInt32, starting: Bool, containing: Bool = false
  ) -> UIViewController? {
    var at = Int64(node)
    while let id = UInt32(exactly: at) {
      if let resolve = dialogPresentationOwner(self, id, starting, containing: containing) {
        return resolve()
      }
      if let entry = entryByNode[id] {
        return routePresentationOwner(self, entry, starting, requireTop: !containing)
      }
      guard let snapshot else { return nil }
      at = snapshot.parent(id)
    }
    return sequence(first: self as UIResponder, next: \.next).first { $0 is UIViewController }
      as? UIViewController
  }
}

@MainActor func dialogWait(_: some UIView) -> (() async -> Void)? { nil }
@MainActor private func dialogsSettled(_: some UIView) -> Bool { true }
@MainActor private func frontDialog(_: some UIView, outside _: ArraySlice<PresentationMount>)
  -> PresentationMount?
{ nil }
@MainActor private func isClosedDialog(_: some UIView, _: UInt32) -> Bool { false }
@MainActor private func addPageBehindDialog(_: some UIView, _: inout [PresentationMount]) {}
@MainActor private func dialogPresentationOwner(
  _: some UIView, _: UInt32, _: Bool, containing: Bool
)
  -> (() -> UIViewController?)?
{ nil }
@MainActor private func routePresentationOwner(
  _: some UIView, _: ExactSceneEntry, _: Bool, requireTop _: Bool
) -> UIViewController? { nil }
