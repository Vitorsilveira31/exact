import AppKit

/// What offers an action on an element, in the order VoiceOver reads the actions.
enum ElementActionSource: Int { case named, swipe, reorder }

final class ElementAction: NSAccessibilityCustomAction {
  fileprivate(set) var source = ElementActionSource.named
  /// The button of a `named` action.
  var button: UInt32 = 0
  var generation: UInt32 = 0
}

@MainActor func elementActions(
  _ source: ElementActionSource, on element: NSAccessibilityProtocol
) -> [ElementAction] {
  (element.accessibilityCustomActions() ?? []).compactMap { $0 as? ElementAction }
    .filter { $0.source == source }
}

/// The only writer of an element's actions. One element can be in a swipe row, move a row and
/// name buttons, so a source replaces its own actions and keeps the others.
@MainActor func setElementActions(
  _ source: ElementActionSource, _ actions: [ElementAction], on element: NSAccessibilityProtocol
) {
  for action in actions { action.source = source }
  // An editor adds its own moves when it is read. They are no ElementAction and are not stored.
  let kept = (element.accessibilityCustomActions() ?? []).compactMap { $0 as? ElementAction }
    .filter { $0.source != source }
  let joined =
    kept.filter { $0.source.rawValue < source.rawValue } + actions
    + kept.filter { $0.source.rawValue > source.rawValue }
  element.setAccessibilityCustomActions(joined.isEmpty ? nil : joined)
}
