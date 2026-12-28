import AppKit

/// AppKit's buttons have no spinner of their own. This one turns where the cell draws its image.
private final class MacButtonSpinner: NSProgressIndicator {
  private weak var buttonCell: NSButtonCell?

  init(_ cell: NSButtonCell) {
    super.init(frame: .zero)
    buttonCell = cell
    style = .spinning
    setAccessibilityElement(false)
    startAnimation(nil)
  }

  required init?(coder: NSCoder) { nil }

  /// The largest one that fits a push button is the small one.
  func fit(_ size: NSControl.ControlSize) -> NSImage {
    controlSize = size == .mini || size == .small ? .mini : .small
    sizeToFit()
    return NSImage(size: frame.size)
  }

  func place() {
    guard let buttonCell, let superview else { return }
    let room = buttonCell.imageRect(forBounds: superview.bounds)
    setFrameOrigin(
      NSPoint(x: room.midX - frame.width / 2, y: room.midY - frame.height / 2))
  }

  override func resize(withOldSuperviewSize oldSize: NSSize) { place() }
  override func hitTest(_ point: NSPoint) -> NSView? { nil }
}

/// The room for the spinner that `source` stands for. Any other source removes the spinner.
@MainActor func macButtonSpinner(_ face: MacButtonFace, _ source: String) -> NSImage? {
  let shown = face.subviews.first as? MacButtonSpinner
  let control = face.superview as? SceneControlView
  guard let words = spinnerWords(source) else {
    if let shown {
      shown.removeFromSuperview()
      control?.setAccessibilityValue(nil)
    }
    return nil
  }
  let spinner = shown ?? MacButtonSpinner(face.cell)
  if shown == nil { face.addSubview(spinner) }
  spinner.appearance = titleAppearance(face)
  control?.setAccessibilityValue(spokenProgress(words))
  return spinner.fit(face.cell.controlSize)
}

@MainActor func hasMacButtonSpinner(_ face: MacButtonFace?) -> Bool {
  face?.subviews.first is MacButtonSpinner
}

/// AppKit writes a dark title on a bezel with a relative luminance above one half.
@MainActor private func titleAppearance(_ face: MacButtonFace) -> NSAppearance? {
  let cell = face.cell
  guard face.faceSpec.bezel == .accent, cell.isBordered, cell.isEnabled else { return nil }
  let own = cell.representedObject as? [UInt32]
  let fill = own.map { macCaptionColor($0[0], $0[1]) } ?? .controlAccentColor
  var light = false
  face.effectiveAppearance.performAsCurrentDrawingAppearance {
    let gray = CGColorSpace(name: CGColorSpace.linearGray).flatMap(NSColorSpace.init(cgColorSpace:))
    light = gray.flatMap(fill.usingColorSpace).map { $0.whiteComponent > 0.5 } ?? false
  }
  return NSAppearance(named: light ? .aqua : .darkAqua)
}

@MainActor func placeMacButtonSpinner(_ face: MacButtonFace) {
  (face.subviews.first as? MacButtonSpinner)?.place()
}

@MainActor func isMacToolbarSpinner(_ symbol: String?) -> Bool {
  symbol.flatMap(spinnerWords) != nil
}

/// A toolbar item shows its image without its title, and so its spinner.
@MainActor func showMacToolbarSpinner(_ symbol: String?, in button: NSButton) {
  guard let words = symbol.flatMap(spinnerWords), let cell = button.cell as? NSButtonCell else {
    return
  }
  let spinner = MacButtonSpinner(cell)
  button.image = spinner.fit(.regular)
  button.imagePosition = .imageOnly
  button.addSubview(spinner)
  spinner.place()
  button.setAccessibilityLabel(button.title)
  button.setAccessibilityValue(spokenProgress(words))
}

/// AppKit's own words, "busy indicator", where the app gives none.
@MainActor private func spokenProgress(_ words: String) -> String? {
  words.isEmpty ? NSAccessibility.Role.busyIndicator.description(with: nil) : words
}
