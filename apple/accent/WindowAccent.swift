import UIKit

private let accentFollowsDial =
  Bundle.main.object(forInfoDictionaryKey: "ExactAccentFollowsDial") as? Bool == true

/// Gives the window the accent that the app's root has now. An alert, a menu and a tab bar take
/// their tint from the window.
@MainActor func refreshWindowAccent(_ host: SessionView, _ changed: Set<UInt32>) {
  guard accentFollowsDial, let window = host.window, let root = host.mountedRoots.first,
    changed.contains(root),
    let scope: ExactSceneColourScope = host.snapshot?.row(root, .colourscope),
    scope.accent == SceneScopeAccent.rgba.rawValue
  else { return }
  window.tintColor = host.packedControlColour(scope.light, scope.dark)
}
