import AppKit

@MainActor
final class SurfaceReader {
  fileprivate var text: NSString?
  fileprivate var rows = ExactWorldRows()
  fileprivate var starts = [0]
  fileprivate var observations: [NSKeyValueObservation] = []
}

extension SurfaceView {
  func observeReader() {
    let workspace = NSWorkspace.shared
    reader.observations = [\NSWorkspace.isVoiceOverEnabled, \.isSwitchControlEnabled].map { key in
      workspace.observe(key) { [weak self] _, _ in
        Task { @MainActor in self?.readerChanged() }
      }
    }
    readerChanged()
  }

  private func readerChanged() {
    let active = NSWorkspace.shared.isVoiceOverEnabled || NSWorkspace.shared.isSwitchControlEnabled
    if let handle { exact_world_read(handle, active) }
    if !active, reader.text != nil { describe("", ExactWorldRows()) }
  }

  func describe(_ text: String, _ rows: ExactWorldRows) {
    let moved =
      (reader.rows.selected, reader.rows.selected_len) != (rows.selected, rows.selected_len)
    reader.rows = rows
    reader.text = rows.height > 0 ? text as NSString : nil
    reader.starts = [0]
    if reader.text != nil {
      for (i, unit) in text.utf16.enumerated() where unit == 10 { reader.starts.append(i + 1) }
    }
    setAccessibilityValue(text)
    NSAccessibility.post(element: self, notification: .valueChanged)
    if moved, reader.text != nil {
      NSAccessibility.post(element: self, notification: .selectedTextChanged)
    }
  }

  override func isAccessibilityElement() -> Bool {
    let value = accessibilityValue() as? String
    return reader.text != nil || [accessibilityLabel(), value].contains { $0?.isEmpty == false }
  }
  override func accessibilityRole() -> NSAccessibility.Role? {
    reader.text == nil ? .image : .staticText
  }
  override func accessibilityNumberOfCharacters() -> Int { reader.text?.length ?? 0 }
  override func accessibilityVisibleCharacterRange() -> NSRange {
    NSRange(location: 0, length: accessibilityNumberOfCharacters())
  }
  override func accessibilitySelectedTextRange() -> NSRange {
    guard reader.text != nil, reader.rows.selected >= 0 else {
      return NSRange(location: NSNotFound, length: 0)
    }
    return NSRange(location: reader.rows.selected, length: reader.rows.selected_len)
  }
  override func accessibilitySelectedText() -> String? {
    accessibilityString(for: accessibilitySelectedTextRange())
  }
  override func accessibilityInsertionPointLineNumber() -> Int {
    accessibilityLine(for: accessibilitySelectedTextRange().location)
  }
  override func accessibilityLine(for index: Int) -> Int {
    guard let text = reader.text, index <= text.length else { return NSNotFound }
    return reader.starts.lastIndex { $0 <= index } ?? NSNotFound
  }
  override func accessibilityRange(forLine line: Int) -> NSRange {
    guard let text = reader.text, reader.starts.indices.contains(line) else {
      return NSRange(location: NSNotFound, length: 0)
    }
    let end = line + 1 < reader.starts.count ? reader.starts[line + 1] : text.length
    return NSRange(location: reader.starts[line], length: end - reader.starts[line])
  }
  private func containsText(_ range: NSRange) -> Bool {
    guard let text = reader.text, range.location >= 0, range.location <= text.length else {
      return false
    }
    return range.length >= 0 && range.length <= text.length - range.location
  }
  override func accessibilityString(for range: NSRange) -> String? {
    containsText(range) ? reader.text?.substring(with: range) : nil
  }
  override func accessibilityFrame(for range: NSRange) -> NSRect {
    guard containsText(range) else { return .zero }
    let first = accessibilityLine(for: range.location)
    let last = accessibilityLine(for: max(range.location, range.upperBound - 1))
    let height = CGFloat(reader.rows.height)
    let rows = NSRect(
      x: 0, y: CGFloat(reader.rows.top) + CGFloat(first) * height, width: bounds.width,
      height: CGFloat(last - first + 1) * height)
    return NSAccessibility.screenRect(fromView: self, rect: rows.intersection(bounds))
  }
}
