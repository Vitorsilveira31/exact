@MainActor func hearPads(_ screen: ScreenController) {
  let pads = PadKeys(
    inactive: UIScene.willDeactivateNotification,
    belongs: { [weak screen] in ($0 as? UIScene) === screen?.shortcutWindow?.windowScene }
  ) { [weak screen] name in
    guard let (host, scene, node) = screen?.padTarget(name) else { return nil }

    guard node.flags & (SceneFlag.fieldKey | SceneFlag.keyCapture) != 0 else {
      host.dispatchPress(node.node, generation: node.generation, snapshot: scene)
      return nil
    }
    return PadKeys.hold(name, host, node)
  }
  screen.keepPads(pads)
}

extension SessionView {
  fileprivate func sendPadKey(_ id: UInt32, _ value: String) -> Bool {
    guard let target = snapshot?.nativeTarget(id) else { return false }
    return nativeInput(target, .key, value: value)
  }
}
