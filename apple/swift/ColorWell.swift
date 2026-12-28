import UIKit

/// The system's colour well and colour picker. `UIColorWell` does not say when its picker closes,
/// and `change` waits for that, so the well is only the face of this button.
final class SceneColorWell: ScenePickerButton, UIColorPickerViewControllerDelegate,
  UIAdaptivePresentationControllerDelegate
{
  private let well = UIColorWell()
  private weak var picker: UIColorPickerViewController?
  private var target: NativeTarget?
  private var identity: (node: UInt32, generation: UInt32) = (0, 0)
  private var choice = ColorChoice()

  func apply(_ view: SessionView, _ id: UInt32) {
    guard let snapshot = view.snapshot, let node = snapshot.node(id) else { return }
    if host == nil {
      well.supportsAlpha = false
      well.isUserInteractionEnabled = false
      well.accessibilityElementsHidden = true
      addSubview(well)
      addTarget(self, action: #selector(openPicker), for: .primaryActionTriggered)
    }
    if let target, !stillOwns(target, in: view, at: id) { close() }
    host = view
    let alpha = ColorChoice.supportsAlpha(snapshot.row(id, .formcontrol))
    if identity != (id, node.generation) || alpha != choice.alpha {
      choice = ColorChoice(alpha: alpha)
      well.supportsAlpha = alpha
    }
    identity = (id, node.generation)
    accessibilityLabel = snapshot.name(id)
    show(choice.take(snapshot.text(id)))
  }

  private func show(_ color: CGColor?) {
    if let color {
      well.selectedColor = UIColor(cgColor: color)
      picker?.selectedColor = UIColor(cgColor: color)
    }
    accessibilityValue = well.selectedColor?.accessibilityName
  }

  override func layoutSubviews() {
    super.layoutSubviews()
    well.frame = bounds
  }

  override func didMoveToWindow() {
    super.didMoveToWindow()
    if window == nil { close() }
  }

  override var isUserInteractionEnabled: Bool {
    didSet { if !isUserInteractionEnabled { close() } }
  }

  override var isEnabled: Bool {
    didSet {
      well.isEnabled = isEnabled
      if !isEnabled { close() }
    }
  }

  @objc private func openPicker() {
    guard picker == nil, let (owner, input) = presentation() else { return }
    let panel = UIColorPickerViewController()
    panel.supportsAlpha = choice.alpha
    panel.selectedColor = UIColor(cgColor: ColorChoice.color(choice.current, alpha: choice.alpha))
    panel.title = accessibilityLabel
    panel.delegate = self
    panel.modalPresentationStyle = .popover
    panel.presentationController?.delegate = self
    picker = panel
    target = input
    choice.open()
    // The keyboard would cover the picker. The end of editing can change or lock this field.
    window?.endEditing(true)
    guard picker === panel else { return }
    present(panel, from: owner)
  }

  func colorPickerViewController(
    _ panel: UIColorPickerViewController, didSelect color: UIColor, continuously _: Bool
  ) {
    guard panel === picker, let text = choice.pick(color.cgColor) else { return }
    well.selectedColor = color
    accessibilityValue = color.accessibilityName
    send(.controlinput, text)
  }

  func colorPickerViewControllerDidFinish(_ panel: UIColorPickerViewController) { finish(panel) }

  /// A touch beside the picker can close it without a word to its delegate.
  func presentationControllerDidDismiss(_ presentationController: UIPresentationController) {
    finish(presentationController.presentedViewController)
  }

  private func finish(_ panel: UIViewController) {
    guard panel === picker else { return }
    if let text = choice.close() { send(.controlchange, text) }
    picker = nil
    target = nil
  }

  private func close() {
    let panel = picker
    picker = nil
    target = nil
    _ = choice.close()
    if panel?.presentingViewController != nil { panel?.dismiss(animated: true) }
  }

  private func send(_ kind: SceneNativeEvent, _ text: String) {
    let sent = identity
    guard let host, host.views[sent.node] === self, isEnabled, let target,
      stillOwns(target, in: host, at: sent.node), let now = host.snapshot?.nativeTarget(sent.node)
    else { return }
    let chosen = kind == .controlchange
    guard host.postNativeInput(now, kind, value: text) else { return chosen ? settle() : () }
    host.runPosted(shown: true, activation: chosen) { [weak self] _ in
      // An action can keep the old colour.
      if chosen, let self, self.identity == sent, self.picker == nil { self.settle() }
    }
  }

  private func settle() {
    if let text = host?.snapshot?.text(identity.node) { show(choice.settle(text)) }
  }
}
