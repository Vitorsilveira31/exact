import AppKit

/// Inline predictions and Writing Tools, which finish or rewrite a person's sentence.
struct MacWritingSuggestions: Equatable {
  let off: Bool

  init(_ disabled: UInt32) { off = disabled & 8 != 0 }

  /// The fields of a window share an editor. AppKit resets only its Writing Tools for the next
  /// field, so each setting is compared by itself.
  @MainActor func apply(to editor: NSTextView) {
    guard #available(macOS 14.0, *) else { return }
    if (editor.inlinePredictionType == .no) != off {
      editor.inlinePredictionType = off ? .no : .default
    }
    if #available(macOS 15.0, *), (editor.writingToolsBehavior == .none) != off {
      editor.writingToolsBehavior = off ? .none : .default
    }
  }
}
