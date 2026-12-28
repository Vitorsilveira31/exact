import Foundation

/// A block stacks the two captions. An explicit row puts them in one title.
func menuLabels(_ snapshot: Snapshot, _ child: UInt32, fallback: String, hidden: (UInt32) -> Bool)
  -> (title: String, subtitle: String?)
{
  var texts: [String] = []
  for id in snapshot.children(child) {
    guard snapshot.node(id)?.kind == SceneKind.text.rawValue, !hidden(id) else { continue }
    let value = snapshot.text(id).trimmingCharacters(in: .whitespacesAndNewlines)
    if !value.isEmpty { texts.append(value) }
  }
  let face: ExactSceneButtonFace? = snapshot.row(child, .buttonface)
  if texts.count == 2, (face?.flags ?? 0) & 256 == 0 { return (texts[0], texts[1]) }
  return (texts.isEmpty ? fallback : texts.joined(separator: " "), nil)
}

/// The accessible name of a row without a label of its own.
func menuName(_ parts: String?...) -> String {
  parts.compactMap { $0 }.filter { !$0.isEmpty }.joined(separator: " ")
}
