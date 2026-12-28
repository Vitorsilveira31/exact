import Accessibility

/// The lists that `aria-details` names (LLP 1114.008).
extension Snapshot {
  /// Each term and its description. A term that shows no text, or has no description, gives none.
  func accessDetails(_ id: UInt32) -> [AXCustomContent] {
    let items = stringBytes {
      exact_snapshot_side_text(raw, SceneTable.accessdetails.rawValue, UInt64(id), $0)
    }
    return items.split(separator: " ").compactMap { item in
      let sides = item.split(separator: ":").map { side in
        side.split(separator: ",").compactMap { UInt32($0) }.map(shownText)
          .filter { !$0.isEmpty }.joined(separator: ", ")
      }
      guard sides.count == 2, !sides[0].isEmpty, !sides[1].isEmpty else { return nil }
      return AXCustomContent(label: sides[0], value: sides[1])
    }
  }

  /// Whether the element names a list that is on the page. Its terms can all be hidden for now.
  func offersDetails(_ id: UInt32) -> Bool {
    (row(id, .accessdetails) as ExactSceneAccessDetails?) != nil
  }

  private func shownText(_ id: UInt32) -> String {
    var at = Int64(id)
    while let node = UInt32(exactly: at) {
      if displayNone(node) { return "" }
      at = parent(node)
    }
    var (texts, pending) = ([String](), [id])
    while let node = pending.popLast() {
      if displayNone(node) { continue }
      let whole =
        self.node(node)?.kind == SceneKind.text.rawValue
        || (row(node, .label) as ExactSceneLabel?) != nil
      if whole {
        texts.append(name(node))
      } else {
        pending.append(contentsOf: children(node).reversed())
      }
    }
    return texts.filter { !$0.isEmpty }.joined(separator: " ")
  }
}

/// VoiceOver holds the details it is reading out, so a host leaves equal ones in place.
func sameAccessDetails(_ held: [AXCustomContent]?, _ next: [AXCustomContent]) -> Bool {
  (held ?? []).elementsEqual(next) { $0.label == $1.label && $0.value == $1.value }
}
