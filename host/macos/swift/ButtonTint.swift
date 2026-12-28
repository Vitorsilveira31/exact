/// The app's own accent, from the design's `AccentColor`.
private let appAccent: (light: UInt32, dark: UInt32)? = {
  guard let value = Bundle.main.object(forInfoDictionaryKey: "ExactAccentColor") else { return nil }
  guard let pair = value as? [UInt32], pair.count == 2 else {
    preconditionFailure("Rebuild the app with a light and dark ExactAccentColor pair")
  }
  return (pair[0], pair[1])
}()

/// AppKit draws the pressed bezel and picks a dark or a light caption from `bezelColor`.
/// `applyAccent` has already taken the tint from a disabled button.
@MainActor func tintMacButton(_ face: MacButtonFace, _ snapshot: Snapshot, _ id: UInt32) {
  let cell = face.cell
  guard face.faceSpec.bezel == .accent, cell.isBordered, cell.isEnabled else {
    cell.representedObject = nil
    return
  }
  // The cell keeps the pair that it shows. Without one it has the system's accent.
  let pair = macButtonAccent(snapshot, id).map { [$0.light, $0.dark] }
  guard pair != cell.representedObject as? [UInt32] else { return }
  cell.representedObject = pair
  let button = NSButton()
  button.cell = cell
  button.bezelColor = pair.map { macCaptionColor($0[0], $0[1]) } ?? .controlAccentColor
  face.invalidateDisplay()
}
