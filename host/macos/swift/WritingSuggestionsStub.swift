import AppKit

struct MacWritingSuggestions: Equatable {
  @inline(__always) init(_ disabled: UInt32) {}
  @inline(__always) func apply(to editor: NSTextView) {}
}
