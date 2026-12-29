import UIKit

@available(iOS 26.0, *)
private final class DisplayCorner: UIView {
  let readers = NSHashTable<CornerReader>.weakObjects()
  private(set) var radius: CGFloat?

  override func layoutSubviews() {
    super.layoutSubviews()
    let corners: [UIRectCorner] = [.topLeft, .topRight, .bottomLeft, .bottomRight]
    let next = corners.map { effectiveRadius(corner: $0) }.max()
    guard next != radius else { return }
    radius = next
    for reader in readers.allObjects { reader.host?.scheduleViewportUpdate() }
  }
}

// Follow a session across windows even when its size and safe area stay the same.
@available(iOS 26.0, *)
private final class CornerReader: UIView {
  weak var probe: DisplayCorner?
  weak var host: SessionView?

  override func didMoveToWindow() {
    super.didMoveToWindow()
    if let probe {
      probe.readers.remove(self)
      if probe.readers.allObjects.isEmpty { probe.removeFromSuperview() }
      self.probe = nil
    }
    if window != nil { host?.scheduleViewportUpdate() }
  }
}

@MainActor func disposeDisplayCorner(_ host: SessionView) {
  guard #available(iOS 26.0, *) else { return }
  host.subviews.first { $0 is CornerReader }?.removeFromSuperview()
}

@MainActor func reportDisplayCorner(_ host: SessionView, _ session: UnsafeMutableRawPointer)
  -> Int32
{
  guard #available(iOS 26.0, *), let window = host.window else { return 0 }
  let probe: DisplayCorner
  if let existing = window.subviews.first(where: { $0 is DisplayCorner }) as? DisplayCorner {
    probe = existing
  } else {
    probe = DisplayCorner(frame: window.bounds)
    probe.isHidden = true
    probe.autoresizingMask = [.flexibleWidth, .flexibleHeight]
    probe.cornerConfiguration = .corners(radius: .containerConcentric())
    window.addSubview(probe)
    probe.setNeedsLayout()
  }
  probe.layoutIfNeeded()
  let reader: CornerReader
  if let existing = host.subviews.first(where: { $0 is CornerReader }) as? CornerReader {
    reader = existing
  } else {
    reader = CornerReader()
    reader.isHidden = true
    host.addSubview(reader)
    reader.host = host
  }
  reader.probe = probe
  probe.readers.add(reader)
  guard let radius = probe.radius else { return 0 }
  return exact_session_display_corner(session, Float(radius))
}
