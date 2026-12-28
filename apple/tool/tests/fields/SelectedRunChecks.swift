import UIKit

/// Touches and reads a selectable paragraph in an app without a command inside a paragraph.
@MainActor final class SelectedRunChecks {
  private weak var host: SessionView?
  private var failures: [String] = []

  init(_ host: SessionView) {
    self.host = host
    wait({ self.label("presses").text == "0" }) { self.start() }
  }

  private func view(_ name: String) -> UIView {
    host?.views.values.first { $0.accessibilityIdentifier == name } ?? UIView()
  }

  private func label(_ name: String) -> UILabel { view(name) as? UILabel ?? UILabel() }

  private func start() {
    select("Run later")
    (view("tap") as? UIControl)?.sendActions(for: .touchUpInside)
    wait({ self.label("presses").text == "1" }) {
      if self.view("selected").alpha > 0.95 { self.failures.append("no change of the look") }
      self.select("Run now")
      let path = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
        .appendingPathComponent("selected-runs.json")
      try! JSONSerialization.data(withJSONObject: ["failures": self.failures]).write(
        to: path, options: .atomic)
    }
  }

  /// A finger on a word and on an element reaches the reader, which reads the words alone. A word
  /// joiner stands for each sign of the padding, so that offsets into the text stay equal.
  private func select(_ words: String) {
    let text = label("selected")
    for x in [CGFloat(4), 42] {
      let hit = host?.window?.hitTest(text.convert(CGPoint(x: x, y: 8), to: nil), with: nil)
      if !(hit is UITextInput) {
        failures.append("\(words): a finger at \(x) reaches \(String(describing: hit))")
      }
    }
    guard let reader = text.subviews.first(where: { $0 is UITextInput }) as? UITextInput else {
      return failures.append("\(words): no reader")
    }
    _ = (reader as? UITextInteractionDelegate)?.interactionShouldBegin?(
      UITextInteraction(for: .nonEditable), at: CGPoint(x: 4, y: 8))
    let read = reader.textRange(from: reader.beginningOfDocument, to: reader.endOfDocument)
      .flatMap(reader.text)?.replacingOccurrences(of: "\u{2060}", with: "")
    if read != words { failures.append("\(words): the system reads \(read ?? "nothing")") }
  }

  private func wait(
    _ ready: @escaping () -> Bool, _ attempts: Int = 80, _ next: @escaping () -> Void
  ) {
    DispatchQueue.main.asyncAfter(deadline: .now() + 0.05) {
      if attempts == 0 || self.host?.acknowledgement == nil && ready() { return next() }
      self.wait(ready, attempts - 1, next)
    }
  }
}
