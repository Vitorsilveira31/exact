import Foundation

/// What a field has selected, or the outcome of a request that cannot select in it.
enum FieldReading: Equatable {
  case holds(generation: UInt32, text: String, range: NSRange)
  case composing
  case unavailable
}

/// Answers a `setSelectionRange` that names an action with `then=`, once (LLP 1258.001 D3.3).
@MainActor enum SelectionResult {
  /// `post` returns false while the host cannot deliver the answer.
  static func answer(
    _ outcome: String, _ read: @escaping @MainActor () -> FieldReading,
    _ post: @escaping @MainActor (String) -> Bool
  ) {
    guard outcome == "selected" else { return deliver({ outcome }, post) }
    let selected = read()
    deliver(
      {
        let now = read()
        if case .holds(_, _, let range) = now, now == selected {
          return "selected \(range.location) \(NSMaxRange(range))"
        }
        return now == .composing ? "composing" : "unavailable"
      }, post)
  }

  /// The batch of commands ends first. The field is read again right before each attempt, so that
  /// an answer never speaks for a text or a selection that has gone.
  private static func deliver(
    _ value: @escaping @MainActor () -> String, _ post: @escaping @MainActor (String) -> Bool,
    after delay: DispatchTimeInterval = .milliseconds(0)
  ) {
    DispatchQueue.main.asyncAfter(deadline: .now() + delay) {
      if !post(value()) { deliver(value, post, after: .milliseconds(16)) }
    }
  }
}
