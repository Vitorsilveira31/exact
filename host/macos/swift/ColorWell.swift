import AppKit

private final class MacColorWell: NSColorWell {
  override var canBecomeKeyView: Bool { isMacTabStop || super.canBecomeKeyView }

  override func activate(_ exclusive: Bool) {
    if !isActive { (superview as? SceneColorWellView)?.opened() }
    super.activate(exclusive)
  }

  /// AppKit also calls this when the colour panel closes or another well takes it.
  override func deactivate() {
    let open = isActive
    super.deactivate()
    if open { (superview as? SceneColorWellView)?.closed() }
  }
}

/// The system's colour well with its colour panel.
final class SceneColorWellView: MacFormView {
  private let well: NSColorWell = MacColorWell(frame: .zero)
  private var choice = ColorChoice()

  init(nodeId: UInt32, frame: NSRect = .zero) {
    if #available(macOS 14, *) { well.supportsAlpha = false }
    super.init(nodeId: nodeId, frame: frame, control: well, action: #selector(picked))
  }

  override func resetForRecycle(newId: UInt32) {
    abandon()
    choice = ColorChoice()
    super.resetForRecycle(newId: newId)
  }

  override func viewDidMoveToWindow() {
    super.viewDidMoveToWindow()
    if window == nil { abandon() }
  }

  /// The app took the control away. That is no choice of the person, so `change` does not run.
  private func abandon() {
    _ = choice.close()
    well.deactivate()
  }

  override func configure(
    _ host: SessionView, _ id: UInt32, _ snapshot: Snapshot, _ disabled: Bool, _ label: String,
    _ testId: String?
  ) {
    super.configure(host, id, snapshot, disabled, label, testId)
    if disabled || snapshot.inert(id) { abandon() }
    let alpha = ColorChoice.supportsAlpha(snapshot.row(id, .formcontrol))
    if choice.alpha != alpha { choice = ColorChoice(alpha: alpha) }
    if #available(macOS 14, *) { well.supportsAlpha = alpha }
    show(choice.take(snapshot.text(id)))
  }

  private func show(_ color: CGColor?) {
    if let color = color.flatMap(NSColor.init(cgColor:)) { well.color = color }
  }

  fileprivate func opened() {
    if #unavailable(macOS 14) { NSColorPanel.shared.showsAlpha = choice.alpha }
    choice.open()
  }

  fileprivate func closed() {
    guard let text = choice.close() else { return }
    postMacControlValue(host: host, nodeId: nodeId, value: text, emitInput: false)
    settle()
  }

  /// An action can keep the old colour.
  private func settle() {
    guard let host, host.views[nodeId] === self, !well.isActive, let snapshot = host.snapshot
    else { return }
    guard macEditsSettled(host, includingModules: false) else {
      // Core on a worker has not answered yet.
      return DispatchQueue.main.asyncAfter(deadline: .now() + 0.05) { [weak self] in
        self?.settle()
      }
    }
    show(choice.settle(snapshot.text(nodeId)))
  }

  @objc private func picked() {
    guard control.isEnabled, !control.refusesFirstResponder,
      let text = choice.pick(well.color.cgColor)
    else { return }
    send(text, commit: false)
    // AppKit can set a colour without opening the panel, as a drop of a colour does.
    if !well.isActive { closed() }
  }
}
