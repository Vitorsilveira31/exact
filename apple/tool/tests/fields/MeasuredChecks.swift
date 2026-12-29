import UIKit

/// Compares the ranges and scroll offsets that an action reads with UIKit's own.
@MainActor final class MeasuredChecks {
  private weak var host: SessionView?
  private var failures: [String] = []
  private var log: [String] = []
  private var steps: [(name: String, run: () -> Bool)] = []
  private var attempts = 0

  init(_ host: SessionView) {
    self.host = host
    plan()
    DispatchQueue.main.asyncAfter(deadline: .now() + 0.5) { self.next() }
  }

  private func view(_ name: String) -> UIView {
    host?.views.values.first { $0.accessibilityIdentifier == name } ?? UIView()
  }

  private var field: UITextField { view("line") as? UITextField ?? UITextField() }

  private func text(_ name: String) -> String { (view(name) as? UILabel)?.text ?? "" }

  /// A press can end a composition, and a scroll leaves it alone.
  private func press(_ name: String) {
    if name == "nudge" {
      (view(name) as? UIScrollView)?.contentOffset.y += 10
    }
    (view(name) as? UIControl)?.sendActions(for: .touchUpInside)
  }

  /// UIKit's rectangle of the first line of a range, with the room that a line height adds.
  private func system(_ input: UIView & UITextInput, _ start: Int, _ length: Int) -> CGRect {
    guard let from = input.position(from: input.beginningOfDocument, offset: start),
      let to = input.position(from: from, offset: length),
      let range = input.textRange(from: from, to: to)
    else { return .null }
    return input.convert(input.firstRect(for: range), to: host)
  }

  /// Presses a button and hands its answer over when the app shows it.
  private func ask(_ name: String, _ button: String, _ check: @escaping (CGRect?) -> String?) {
    var asked = false
    steps.append(
      (
        name,
        {
          if !asked {
            asked = true
            if button != "nudge" { self.press("clear") }
            self.press(button)
            return false
          }
          let answer = self.text("box")
          guard answer != "" else { return false }
          let parts = answer.split(separator: " ").compactMap { Double($0) }
          let box =
            parts.count == 4
            ? CGRect(x: parts[0], y: parts[1], width: parts[2], height: parts[3]) : nil
          self.log.append("\(name): \(answer)")
          if let failure = check(box) { self.failures.append("\(name): \(answer), \(failure)") }
          return true
        }
      ))
  }

  private func act(_ name: String, _ run: @escaping () -> Void, until: @escaping () -> Bool) {
    var ran = false
    steps.append(
      (
        name,
        {
          if !ran {
            ran = true
            run()
          }
          return until()
        }
      ))
  }

  private func inLine(_ box: CGRect?, _ line: CGRect) -> String? {
    guard let box, abs(box.minX - line.minX) <= 1, abs(box.width - line.width) <= 1,
      box.minY >= line.minY - 1, box.maxY <= line.maxY + 1, box.height > 8
    else { return "UIKit says \(line)" }
    return nil
  }

  private func plan() {
    var idle = CGRect.null
    ask("idle", "two") {
      idle = $0 ?? .null
      return self.inLine($0, self.system(self.field, 0, 2))
    }
    act(
      "focus", { self.field.becomeFirstResponder() },
      until: { self.field.isFirstResponder })
    ask("edited", "two") { box in
      guard let box, abs(box.minX - idle.minX) <= 1, abs(box.minY - idle.minY) <= 1,
        abs(box.width - idle.width) <= 1, abs(box.height - idle.height) <= 1
      else { return "the idle field said \(idle)" }
      return nil
    }
    ask("caret", "caret") { box in
      let end = self.system(self.field, 0, 3).maxX
      return box?.width == 0 && abs((box?.minX ?? 0) - end) <= 1 ? nil : "the text ends at \(end)"
    }
    ask("past", "past") { $0 == nil ? nil : "the text has three characters" }
    act(
      "marked",
      {
        self.press("clear")
        self.field.selectAll(nil)
        self.field.setMarkedText("にほんご", selectedRange: NSRange(location: 4, length: 0))
      }, until: { self.field.markedTextRange != nil && self.text("box") == "" })
    ask("marked", "nudge") { box in
      if self.field.markedTextRange == nil { return "the composition ended" }
      return self.inLine(box, self.system(self.field, 0, 2))
    }
    act("end", { self.field.unmarkText() }, until: { self.field.markedTextRange == nil })
    ask("lines", "lines") { box in
      guard let area = self.view("note") as? UITextView, let box else { return "no answer" }
      let first = self.system(area, 1, 2)
      let second = self.system(area, 4, 2)
      let whole = first.union(second)
      self.log.append("UIKit: \(first) \(second)")
      guard abs(box.minX - whole.minX) <= 1, abs(box.maxX - whole.maxX) <= 1,
        box.minY >= whole.minY - 1, box.maxY <= whole.maxY + 1, box.height > 24
      else { return "UIKit says \(first) and \(second)" }
      return nil
    }
    ask("secret", "hidden") { $0 == nil ? nil : "a password has no ranges" }
    for (offset, answer) in [
      (0.0, "0 100 300 true"), (60, "60 100 300 true"), (200, "200 100 300 false"),
    ] {
      act(
        "scroller \(answer)",
        { (self.view("s") as? UIScrollView)?.contentOffset.y = offset },
        until: {
          self.press("check")
          return self.text("more") == answer
        })
    }
    steps.append(
      (
        "number keyboards",
        {
          var minusAction: Selector?
          for name in ["balance", "price", "change", "count", "readonly", "computed"] {
            guard let field = self.view(name) as? UITextField, field.becomeFirstResponder() else {
              self.failures.append("could not focus \(name)")
              continue
            }
            if field.keyboardType != (name == "count" ? .numberPad : .decimalPad) {
              self.failures.append("\(name) keyboard \(field.keyboardType.rawValue)")
            }
            let items = (field.inputAccessoryView as? UIToolbar)?.items
            let minus = items?.first { $0.title == "−" }
            if (minus != nil) != (name == "balance" || name == "change") {
              self.failures.append("wrong sign key for \(name)")
            }
            if name == "change" {
              let phone = field.traitCollection.userInterfaceIdiom == .phone
              if items?.compactMap(\.action).count != (phone ? 2 : 1) {
                self.failures.append("wrong submit key")
              }
            }
            if let minus, let action = minus.action {
              minusAction = action
              UIApplication.shared.sendAction(action, to: minus.target, from: minus, for: nil)
              if field.text != "-" { self.failures.append("minus did not edit \(name)") }
            } else if let minusAction, name == "readonly" || name == "computed" {
              // A toolbar action can arrive after the field becomes read-only.
              let before = field.text
              UIApplication.shared.sendAction(minusAction, to: field, from: nil, for: nil)
              if field.text != before { self.failures.append("minus edited \(name)") }
            }
          }
          return true
        }
      ))
  }

  private func next() {
    guard let step = steps.first else { return report() }
    if host?.acknowledgement == nil, step.run() {
      steps.removeFirst()
      attempts = 0
    } else {
      attempts += 1
      if attempts > 100 {
        failures.append("\(step.name) did not come: \(text("box")), \(text("more"))")
        return report()
      }
    }
    DispatchQueue.main.asyncAfter(deadline: .now() + 0.05) { self.next() }
  }

  private func report() {
    let path = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
      .appendingPathComponent("measured.json")
    try! JSONSerialization.data(withJSONObject: ["failures": failures, "log": log]).write(
      to: path, options: .atomic)
  }
}
