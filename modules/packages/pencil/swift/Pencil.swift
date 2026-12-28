import ExactAppModules
import UIKit

final class ExactPencilModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [Listener.tag: Listener.factory { _, events in Listener(events: events) }]
  }
}

private final class Listener: ExactPencil_PencilInteraction {
  private let anchor = PencilAnchor()
  override var view: ExactNativeView { anchor }

  override init(events: ExactNativeEvents) {
    super.init(events: events)
    anchor.listener = self
    anchor.interaction.delegate = anchor
    anchor.addInteraction(anchor.interaction)
  }

  override func destroy() {
    anchor.listener = nil
    anchor.interaction.delegate = nil
    anchor.removeInteraction(anchor.interaction)
  }
}

final class PencilAnchor: UIView, UIPencilInteractionDelegate {
  let interaction = UIPencilInteraction()
  fileprivate weak var listener: Listener?

  override func point(inside point: CGPoint, with event: UIEvent?) -> Bool { false }

  func pencilInteractionDidTap(_ interaction: UIPencilInteraction) {
    doubleTap(UIPencilInteraction.preferredTapAction)
  }

  @available(iOS 17.5, *)
  func pencilInteraction(
    _ interaction: UIPencilInteraction, didReceiveTap tap: UIPencilInteraction.Tap
  ) {
    doubleTap(UIPencilInteraction.preferredTapAction)
  }

  @available(iOS 17.5, *)
  func pencilInteraction(
    _ interaction: UIPencilInteraction, didReceiveSqueeze squeeze: UIPencilInteraction.Squeeze
  ) {
    squeezed(squeeze.phase, UIPencilInteraction.preferredSqueezeAction)
  }

  func doubleTap(_ preference: UIPencilPreferredAction) {
    try? listener?.emitDoubleTap(PencilGesture(phase: .ended, preferredAction: action(preference)))
  }

  @available(iOS 17.5, *)
  func squeezed(_ phase: UIPencilInteraction.Phase, _ preference: UIPencilPreferredAction) {
    let value: PencilPhase
    switch phase {
    case .began: value = .began
    case .changed: value = .changed
    case .ended: value = .ended
    case .cancelled: value = .cancelled
    @unknown default: return
    }
    try? listener?.emitSqueeze(PencilGesture(phase: value, preferredAction: action(preference)))
  }

  private func action(_ preference: UIPencilPreferredAction) -> PencilAction {
    switch preference {
    case .ignore: .ignore
    case .switchEraser: .switchEraser
    case .switchPrevious: .switchPrevious
    case .showColorPalette: .showColorPalette
    case .showInkAttributes: .showInkAttributes
    case .showContextualPalette: .showContextualPalette
    case .runSystemShortcut: .runSystemShortcut
    @unknown default: .ignore
    }
  }
}
