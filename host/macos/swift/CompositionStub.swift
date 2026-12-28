import AppKit

struct MacComposition {
  var active: Bool { false }
  @inline(__always) func focus(_ field: any MacTextDraft, _ editor: NSTextView?) {}
  @inline(__always) func stop() {}
  @inline(__always) func interrupt() {}
  @inline(__always) func take() -> (() -> Void)? { nil }
}

extension NSTextField {
  @inline(__always) func changeEditable(_ editable: Bool) {
    if isEditable != editable { isEditable = editable }
  }
}

extension SessionView {
  @inline(__always) func deliverMarked(_: any MacTextDraft, _: UInt32, _: String) -> Bool {
    false
  }
}
