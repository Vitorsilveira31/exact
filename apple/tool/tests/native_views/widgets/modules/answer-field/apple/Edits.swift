import ExactAppModules

final class AnswerFieldModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [AnswerField.tag: AnswerField.factory { _, events in AnswerField(events: events) }]
  }
}

struct Edits {
  private var previous: String?
  private var request = 0.0
  private var pending = [String]()

  mutating func sent(_ text: String) {
    // A handler can skip edits. Keep only a short burst of possible echoes.
    if pending.count == 32 { pending.removeFirst() }
    pending.append(text)
  }

  mutating func accept(_ value: String, request: Double) -> Bool {
    if self.request == request {
      // Style changes can carry the old value while the user is typing.
      guard value != previous else { return false }
      // Typing and deleting a character can produce the same value twice.
      if let index = pending.firstIndex(of: value) {
        previous = value
        pending.removeFirst(index + 1)
        return false
      }
    }
    self.request = request
    previous = value
    pending.removeAll()
    return true
  }

  mutating func endEditing() -> String? {
    pending.removeAll()
    return previous
  }
}
