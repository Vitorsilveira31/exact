import UIKit

extension SessionView {
  func observeStatusArgument(
    _ observation: String?, _ text: String,
    _ attributes: [NSAttributedString.Key: Any]
  ) -> NSAttributedString {
    if let observation { NSLog("Exact status %@ post %@", observation, text) }
    return NSAttributedString(string: text, attributes: attributes)
  }

  func observeStatusProjection(_ observation: String) {
    func labels(_ rows: [[String: Any]]) -> [String] {
      rows.flatMap { row in
        [row["label"] as? String].compactMap { $0 }
          + labels(row["children"] as? [[String: Any]] ?? [])
      }
    }
    let order = labels(accessTree(self))
    if let bytes = try? JSONEncoder().encode(order), let text = String(data: bytes, encoding: .utf8)
    {
      NSLog("Exact status %@ voiceover %@", observation, text)
    }
    if let snapshot,
      let control = views.first(where: { id, view in
        view is SceneButton && snapshot.children(id).contains { snapshot.text($0) == "Count item" }
      })?.value as? SceneButton
    {
      let tint = control.tintColor.resolvedColor(with: control.traitCollection)
      precondition(
        tint == UIColor(red: 0, green: 0, blue: 1, alpha: 1), "Count item lost its accent")
      NSLog(
        "Exact status %@ mounted-gate %d %d", observation, control.isEnabled ? 1 : 0,
        control.isUserInteractionEnabled ? 1 : 0)
    }
  }
}
