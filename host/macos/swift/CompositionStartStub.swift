import AppKit

struct MacCompositionStart {
  @inline(__always) func interrupt<T>(_ field: T) {}
  @inline(__always) func keep<T>(_ field: T, _ editor: NSTextView) {}
  @inline(__always) func begin<T>(
    _ field: T, _ editor: NSTextView, _ head: Int, _ tail: Int, _ generation: UInt32
  ) -> Bool { false }
}

extension NSTextField {
  @inline(__always) func changeEditable(_ editable: Bool) {
    if isEditable != editable { isEditable = editable }
  }
}
