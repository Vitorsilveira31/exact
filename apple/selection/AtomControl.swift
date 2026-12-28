import UIKit

/// The press on a pill (LLP 1045.000 D7). The text below draws the pill.
final class AtomControl: SceneControlBase {
  private var pill: PressedPill?

  override init(frame: CGRect) {
    super.init(frame: frame)
    isAccessibilityElement = true
    addTarget(self, action: #selector(pressed), for: .touchUpInside)
  }

  required init?(coder: NSCoder) { nil }

  /// Puts a control over each pill of a text. A pill that stays keeps its control, and with it a
  /// press that has begun.
  static func lay(_ pills: [PressedPill], over text: UIView) {
    var held = text.subviews.compactMap { $0 as? AtomControl }
    for pill in pills {
      let at = held.firstIndex { $0.pill?.source == pill.source }
      let control = at.map { held.remove(at: $0) } ?? AtomControl(frame: pill.frame)
      control.pill = pill
      if control.frame != pill.frame { control.frame = pill.frame }
      control.accessibilityLabel = pill.name
      control.accessibilityTraits = pill.press.link ? .link : .button
      if control.superview == nil { text.addSubview(control) }
    }
    for control in held { control.removeFromSuperview() }
  }

  /// The controls of a text in the order of its pills.
  fileprivate static func ordered(_ text: UIView?) -> [AtomControl] {
    (text?.subviews ?? []).compactMap { $0 as? AtomControl }
      .sorted { ($0.pill?.order ?? 0) < ($1.pill?.order ?? 0) }
  }

  @objc private func pressed(_: UIControl, event: UIEvent?) {
    guard let pill, let host = pill.host,
      let target = host.snapshot?.nativeTarget(pill.press.node)
    else { return }
    let held = event?.modifierFlags ?? []
    let flags: [UIKeyModifierFlags] = [.shift, .control, .alternate, .command]
    let keys = flags.enumerated().reduce(0) {
      $0 | (held.contains($1.element) ? 1 << $1.offset : 0)
    }
    if host.postNativeInput(target, .atompress, value: pill.press.event(pill.source, keys)) {
      host.runPosted(shown: true, activation: true)
    }
  }

  override func accessibilityActivate() -> Bool {
    sendActions(for: .touchUpInside)
    return true
  }
}

func isAtomControl(_ view: UIView) -> Bool { view is AtomControl }

/// Whether a text can hold pills, whose controls need a label that lets touches through to them.
@MainActor func holdsAtomControls(_ scene: Snapshot, _ id: UInt32) -> Bool {
  exact_snapshot_row(scene.raw, SceneTable.markdownruns.rawValue, UInt64(id)) != nil
}

/// Lays the controls over a label's pills. The answer is their frames.
@MainActor func layAtoms(_ label: InlineLabel, _ text: NSAttributedString) -> [CGRect] {
  lazy var layout = SelectionLayout(label, text)
  let pills = pressedPills(text) { range in
    guard layout.shows(range.location) else { return nil }
    return layout.rectangles(range).first?.intersection(label.bounds)
  }
  AtomControl.lay(pills, over: label)
  return pills.map(\.frame)
}

/// The pills of a text or field as elements for assistive technology.
@MainActor func atomElements(_ host: SessionView, _ id: UInt32) -> [Any]? {
  let pills = AtomControl.ordered(host.views[id])
  return pills.isEmpty ? nil : pills
}

extension UITextView {
  func frame(ofPillAt offset: Int) -> CGRect? {
    let inset = textContainerInset
    return textLayoutManager?.frame(ofPillAt: offset)?.offsetBy(dx: inset.left, dy: inset.top)
  }
}
