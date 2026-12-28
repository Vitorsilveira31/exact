import UIKit

/// The rows of text that a surface shows, one element for each. None for a picture.
@MainActor
final class SurfaceReader {
  fileprivate var rows: [UIAccessibilityElement]?
  /// Those that VoiceOver stops at.
  fileprivate var read: [UIAccessibilityElement] = []
}

extension SurfaceView {
  func observeReader() {
    for name in [
      UIAccessibility.voiceOverStatusDidChangeNotification,
      UIAccessibility.switchControlStatusDidChangeNotification,
    ] {
      NotificationCenter.default.addObserver(
        self, selector: #selector(readerChanged), name: name, object: nil)
    }
    readerChanged()
  }

  @objc private func readerChanged() {
    let active = UIAccessibility.isVoiceOverRunning || UIAccessibility.isSwitchControlRunning
    if let handle { exact_world_read(handle, active) }
    if !active, reader.rows != nil { describe("", ExactWorldRows()) }
  }

  func describe(_ text: String, _ rows: ExactWorldRows) {
    guard rows.height > 0 else {
      if reader.rows != nil {
        reader.rows = nil
        reader.read = []
        accessibilityContainerType = .none
        UIAccessibility.post(notification: .layoutChanged, argument: nil)
      }
      accessibilityValue = text
      return
    }
    accessibilityValue = nil
    let height = CGFloat(rows.height)
    var elements = reader.rows ?? []
    var (read, start) = ([UIAccessibilityElement](), 0)
    for (row, line) in text.split(separator: "\n", omittingEmptySubsequences: false).enumerated() {
      if row == elements.count {
        elements.append(UIAccessibilityElement(accessibilityContainer: self))
      }
      // A row keeps its element, so that VoiceOver stays in it when its text changes.
      let element = elements[row]
      let end = start + line.utf16.count
      let marked =
        rows.selected >= 0 && rows.selected <= end
        && rows.selected + max(rows.selected_len, 1) > start
      element.accessibilityLabel = String(line)
      element.accessibilityTraits = marked ? [.staticText, .selected] : .staticText
      element.accessibilityFrameInContainerSpace = CGRect(
        x: 0, y: CGFloat(rows.top) + CGFloat(row) * height, width: bounds.width, height: height
      ).intersection(bounds)
      if marked || !line.isEmpty { read.append(element) }
      start = end + 1
    }
    accessibilityContainerType = .semanticGroup
    let others = read != reader.read
    (reader.rows, reader.read) = (elements, read)
    if others { UIAccessibility.post(notification: .layoutChanged, argument: nil) }
  }

  /// Whether there is something to read here. An element hides what is inside it from VoiceOver,
  /// so a canvas with children is none.
  var isSpoken: Bool {
    subviews.isEmpty
      && (reader.rows != nil
        || [accessibilityLabel, accessibilityValue].contains { $0?.isEmpty == false })
  }
  override var isAccessibilityElement: Bool {
    get { isSpoken && reader.rows == nil }
    set {}
  }
  override var accessibilityElements: [Any]? {
    get {
      guard isSpoken, reader.rows != nil else { return super.accessibilityElements }
      return reader.read
    }
    set {}
  }
}
