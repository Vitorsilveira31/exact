import UIKit

/// The fields with typing that the engine has not answered. A selection it chose is for an older
/// text. Read before a batch of commands, whose own edits do not count.
@MainActor func unsettledFields(_ host: SessionView) -> Set<UInt32> { Set(host.dirtyFields.keys) }

extension SessionView {
  // A plan that names an action with `then=` links the concrete overload.
  @inline(__always) fileprivate func answerSelection<T, U>(_: T, _: U, _: Set<UInt32>) {}

  func selectRange(_ batch: ArraySlice<(UInt32, UInt32)>, _ unsettled: Set<UInt32>) {
    let words = batch.suffix(7)
    guard words.lazy.map({ $0.0 }).elementsEqual(67...73) else { return }
    if let (kind, ticket) = batch.first, kind == 102 {
      answerSelection(ticket, words, unsettled)
    } else {
      _ = applyRange(words, unsettled)
    }
  }

  func applyRange(_ words: ArraySlice<(UInt32, UInt32)>, _ unsettled: Set<UInt32>) -> String {
    let i = words.startIndex
    let id = words[i].1
    guard words[i + 6].1 == 0, !unsettled.contains(id),
      snapshot?.header.revision == (UInt64(words[i + 2].1) | UInt64(words[i + 3].1) << 32),
      snapshot?.node(id)?.generation == words[i + 1].1,
      let field = views[id] as? any TextInputView, field.isFirstResponder
    else { return "unavailable" }
    guard field.markedTextRange == nil else { return "composing" }
    guard focusEditor(id) else { return "unavailable" }
    let text = field.textInputText as NSString
    func point(_ offset: UInt32) -> UITextPosition? {
      var n = min(Int(offset), text.length)
      if n > 0 && n < text.length && UTF16.isTrailSurrogate(text.character(at: n)) { n -= 1 }
      return field.position(from: field.beginningOfDocument, offset: n)
    }
    let end = words[i + 5].1
    guard let a = point(min(words[i + 4].1, end)), let b = point(end),
      let range = field.textRange(from: a, to: b)
    else { return "unavailable" }
    field.selectedTextRange = range
    return "selected"
  }
}
