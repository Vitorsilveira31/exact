let macKeyboardNavigation = false
func macPostEdit(_: any MacTextDraft, _: SessionView, _: String) -> Bool? { nil }
extension NSWindow {
  func moveFocus(from view: NSView, backward: Bool, _ host: SessionView?) {}
}

final class MacFieldSelection {
  var onChange: (() -> Void)?
  func selectionChanged() { onChange?() }
  func focus(_ host: SessionView?, _ id: UInt32, _ field: NSView, _ editor: NSTextView?) {}
  func edited() { selectionChanged() }
  func refresh() {}
  func reset() {}
}

func macTextChanged<T>(_: T) {}
func macPromptReturn(_ host: SessionView?, _ id: UInt32, _ editor: NSTextView) -> Bool { false }
func confirmFromField(_: SessionView?, _: UInt32, _: NSTextView) -> Bool { false }
func smoothMacCell(_ field: NSView?) {}
func smoothMacEditor(_ field: NSView?, _ editor: NSText?) {}
@MainActor func macPlaceholderLabel() -> NSTextField { MacPlaceholderLabel(labelWithString: "") }
