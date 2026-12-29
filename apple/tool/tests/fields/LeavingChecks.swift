import UIKit

/// Observe the bar on presented frames, including the handoff to a new first responder.
@MainActor final class LeavingChecks: NSObject {
  private weak var host: SessionView?
  private var failures: [String] = []
  private var hides = 0
  private var hidden = false
  private var settledRise: CGFloat = 0
  private var frame: CheckedContinuation<Void, Never>?

  init(_ host: SessionView) {
    self.host = host
    super.init()
    let center = NotificationCenter.default
    center.addObserver(
      self, selector: #selector(hide), name: UIResponder.keyboardWillHideNotification, object: nil)
    center.addObserver(
      self, selector: #selector(didHide), name: UIResponder.keyboardDidHideNotification, object: nil
    )
    Task { await run() }
  }

  @objc private func hide() { hides += 1 }
  @objc private func didHide() { hidden = true }
  @objc private func tick() {
    let next = frame
    frame = nil
    next?.resume()
  }

  private func run() async {
    let link = CADisplayLink(target: self, selector: #selector(tick))
    link.add(to: .main, forMode: .common)
    defer {
      link.invalidate()
      let path = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
        .appendingPathComponent("leaving.json")
      try! JSONSerialization.data(withJSONObject: ["failures": failures]).write(
        to: path, options: .atomic)
    }
    do {
      if await inlineForm() { return }
      try await opened("one")
      let retired = view("one")
      try await remove("one")
      // UIKit can retain the retired editor while the window handles the next shortcut.
      withExtendedLifetime(retired) {
        host?.window?.sendEvent(ShortcutEvent())
      }
      try await watch("window keydown missed A after the field left") { _ in view("one") != nil }
      try await opened("one")
      try await replace("one", with: "two", pressing: "second")
      // The task brings the third field in the following revision.
      try await replace("two", with: "three", pressing: "third")
      try await replace("three", with: "four", pressing: "area")
      try await remove("four")
      press("second")
      try await opened("two")
      try await replace("two", with: "one", pressing: "first")
      try await leaveForm()
      try await opened("one")
      if let host, let field = view("one") {
        let id = UInt32(field.tag)
        holdLeavingField(host, false, [], [id])
        host.remove(id)
        if field.window == nil { failures.append("field detached before its host") }
        host.removeFromSuperview()
        if host.leavingField != nil || field.superview != nil {
          failures.append("detached host kept its departing field")
        }
      } else {
        failures.append("missing field for window removal")
      }
    } catch {
      failures.append(error.localizedDescription)
    }
  }

  private func inlineForm() async -> Bool {
    let end = CACurrentMediaTime() + 10
    while view("one") == nil && view("low") == nil && CACurrentMediaTime() < end {
      await withCheckedContinuation { frame = $0 }
    }
    guard let low = view("low") as? UITextField else { return false }
    guard let high = view("high"), let window = low.window,
      let form = view("form") as? UIScrollView,
      low.becomeFirstResponder()
    else {
      failures.append("could not focus last field")
      return true
    }
    let guide = window.rootViewController!.view.keyboardLayoutGuide
    func field() -> CGRect { low.convert(low.bounds, to: window) }
    while CACurrentMediaTime() < end {
      await withCheckedContinuation { frame = $0 }
      if guide.layoutFrame.height > 200 && field().maxY <= guide.layoutFrame.minY { break }
    }
    if guide.layoutFrame.height < 200 || field().maxY > guide.layoutFrame.minY {
      failures.append("last field \(field()) with docked keyboard \(guide.layoutFrame)")
    }
    guard high.becomeFirstResponder() else {
      failures.append("could not change fields")
      return true
    }
    let keys = CGRect(x: 0, y: 360, width: window.bounds.width - 50, height: 80)
    NotificationCenter.default.post(
      name: UIResponder.keyboardWillChangeFrameNotification, object: window.screen,
      userInfo: [
        UIResponder.keyboardFrameEndUserInfoKey: window.convert(
          keys, to: window.screen.coordinateSpace)
      ])
    form.contentOffset.y += field().midY - keys.midY
    guard keys.intersects(field()), low.becomeFirstResponder() else {
      failures.append("floating keyboard missed the last field \(field())")
      return true
    }
    // Refocusing the same insertion point need not send a selection change.
    form.contentOffset.y += field().midY - keys.midY
    low.delegate?.textFieldDidBeginEditing?(low)
    if let caret = low.selectedTextRange?.end {
      let rect = low.convert(low.caretRect(for: caret), to: window)
      if keys.intersects(rect) { failures.append("caret \(rect) inside floating keyboard \(keys)") }
    } else {
      failures.append("missing caret")
    }
    return true
  }

  /// UIKit reads the form at the moment its first field leaves the window.
  private func leaveForm() async throws {
    press("form")
    try await opened("person")
    let fields = ["off", "code", "on", "new"].map { view($0) as? UITextField }
    for field in fields { field?.text = "maple42" }
    // The focused field leaves last, so the name goes first.
    fields[3]?.becomeFirstResponder()
    let mark = LeavingMark()
    mark.read = { fields.map { $0?.text } }
    view("person")?.addSubview(mark)
    press("first")
    try await watch("the form stayed") { _ in view("person") == nil && mark.window == nil }
    if mark.seen != ["", "", "maple42", "maple42"] {
      failures.append("the form left with \(mark.seen)")
    }
  }

  private func view(_ name: String) -> UIView? {
    host?.views.values.first { $0.accessibilityIdentifier == name }
  }

  private func press(_ name: String) {
    hides = 0
    hidden = false
    (view(name) as? UIControl)?.sendActions(for: .touchUpInside)
  }

  private func watch(_ failure: String, until ready: (CGFloat) -> Bool) async throws {
    let end = CACurrentMediaTime() + 10
    while CACurrentMediaTime() < end {
      await withCheckedContinuation { frame = $0 }
      guard let bar = view("bar"), let window = bar.window,
        let layer = bar.layer.presentation(), let parent = layer.superlayer
      else { continue }
      let shown = parent.convert(layer.frame, to: window.layer.presentation())
      let rise = window.bounds.height - shown.maxY
      if ready(rise), host?.acknowledgement == nil,
        abs(shown.maxY - bar.convert(bar.bounds, to: window).maxY) < 1
      {
        settledRise = rise
        return
      }
    }
    throw NSError(domain: "LeavingChecks", code: 1, userInfo: [NSLocalizedDescriptionKey: failure])
  }

  private func opened(_ name: String) async throws {
    try await watch("\(name) opened no keyboard") { rise in
      rise > 200 && view(name)?.isFirstResponder == true
    }
  }

  private func remove(_ name: String) async throws {
    let field = view(name)
    var positions = Set<Int>()
    press("clear")
    try await watch("the keyboard or field stayed after removing \(name)") { rise in
      if rise > 40 && rise < settledRise - 20 { positions.insert(Int(rise)) }
      return hidden && rise < 40 && field?.window == nil
    }
    if hides != 1 { failures.append("\(name) hid the keyboard \(hides) times") }
    if positions.count < 3 { failures.append("the bar jumped down after \(name)") }
  }

  private func replace(_ old: String, with name: String, pressing button: String) async throws {
    let field = view(old)
    let start = settledRise
    var lowest = CGFloat.infinity
    press(button)
    try await watch("\(name) did not take focus from \(old)") { rise in
      lowest = min(lowest, rise)
      return view(name)?.isFirstResponder == true && field?.window == nil && rise > 200
    }
    if hides != 0 { failures.append("the keyboard hid between \(old) and \(name)") }
    if lowest < start - 60 { failures.append("the bar fell between \(old) and \(name)") }
  }
}

private final class LeavingMark: UIView {
  var read: () -> [String?] = { [] }
  var seen: [String?] = []
  override func willMove(toWindow window: UIWindow?) {
    if window == nil { seen = read() }
  }
}

private final class ShortcutEvent: UIPressesEvent {
  override var allPresses: Set<UIPress> { [ShortcutPress()] }
}

private final class ShortcutPress: UIPress {
  override var phase: UIPress.Phase { .began }
  override var responder: UIResponder? { nil }
  override var key: UIKey? { ShortcutKey() }
}

private final class ShortcutKey: UIKey {
  override var keyCode: UIKeyboardHIDUsage { .keyboardA }
  override var characters: String { "a" }
  override var charactersIgnoringModifiers: String { "a" }
  override var modifierFlags: UIKeyModifierFlags { [] }
}
