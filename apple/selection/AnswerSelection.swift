import UIKit

extension SessionView {
  // The parameters are concrete so that this overload outranks the stub of FieldRangeUIKit.
  func answerSelection(
    _ ticket: UInt32, _ words: ArraySlice<(UInt32, UInt32)>, _ unsettled: Set<UInt32>
  ) {
    let id = words[words.startIndex].1
    let read = { @MainActor [weak self] () -> FieldReading in
      // For the field that has the focus, `focusEditor` only checks that it can keep it.
      guard let self, let generation = self.snapshot?.node(id)?.generation,
        let field = self.views[id] as? any TextInputView, field.isFirstResponder,
        self.focusEditor(id), !isCovered(field), let range = field.textInputSelection
      else { return .unavailable }
      guard field.markedTextRange == nil else { return .composing }
      return .holds(generation: generation, text: field.textInputText, range: range)
    }
    // A field that cannot answer keeps its selection.
    let outcome = read() == .unavailable ? "unavailable" : applyRange(words, unsettled)
    SelectionResult.answer(outcome, read) { [weak self] value in
      guard let self, self.session != nil else { return true }
      guard let scene = self.snapshot, let root = scene.order.first,
        let target = scene.nativeTarget(root)
      else { return false }
      return self.nativeInput(
        target, .revealend, request: UInt64(ticket), value: value, reportError: false)
    }
  }
}

/// Whether a sheet or an alert is over the field's page. UIKit leaves the focus where it was. A
/// popover leaves the page in use, and an active search is a controller of its own page.
@MainActor private func isCovered(_ field: UIView) -> Bool {
  let responders = sequence(first: field as UIResponder, next: \.next)
  guard let page = responders.lazy.compactMap({ $0 as? UIViewController }).first
  else { return false }
  return sequence(first: page, next: \.presentedViewController).dropFirst().contains {
    !$0.isBeingDismissed && $0.modalPresentationStyle != .popover && !($0 is UISearchController)
  }
}
