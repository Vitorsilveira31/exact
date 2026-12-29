import UIKit

private func coveredArrangementRoots(_: some UIView) -> Set<UInt32>? { nil }
@inline(__always) private func hiddenSidebarRoots(_: some UIView) -> Set<UInt32>? { nil }

extension Snapshot {
  @MainActor func inCommandPresentation(_ host: SessionView?, _ id: UInt32) -> Bool {
    let path = sequence(first: id) { UInt32(exactly: self.parent($0)) }
    #if ALERTS
      let dialogs = host?.dialogues
      let dialog = path.first { dialogs?.row($0) != nil }
      if dialogs?.hearsShortcuts(dialog) == false { return false }
    #else
      let dialog: UInt32? = nil
    #endif
    // UIKit shows a dialog or banner outside the pane that declares it.
    guard let host else { return true }
    let local = path.lazy.prefix { $0 != dialog }
    if let hidden = hiddenSidebarRoots(host), local.contains(where: hidden.contains) {
      return false
    }
    guard let covered = coveredArrangementRoots(host) else { return true }
    return !local.contains(where: covered.contains)
  }

  @MainActor func commandTarget(
    _ host: SessionView?, _ id: UInt32, generation: UInt32
  ) -> ExactSceneNode? {
    guard let node = node(id),
      node.flags & (SceneFlag.pressable | SceneFlag.disabled) == SceneFlag.pressable,
      acceptsTarget(id, generation: generation), inCommandPresentation(host, id)
    else { return nil }
    return node
  }
}
