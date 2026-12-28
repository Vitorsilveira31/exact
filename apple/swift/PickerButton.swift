import UIKit

/// A system picker delivers to the field that opened it, even across intervening scene updates.
class ScenePickerButton: UIButton {
  weak var host: SessionView?

  func pickerLocale(_ snapshot: Snapshot, _ id: UInt32) -> Locale? {
    let rtl = (snapshot.node(id)?.flags ?? 0) & SceneFlag.layoutRtl != 0
    semanticContentAttribute = rtl ? .forceRightToLeft : .forceLeftToRight
    return languageTag(snapshot, id).map { Locale(identifier: $0) }
  }

  func alignPicker(_ picker: UIView) {
    picker.semanticContentAttribute = semanticContentAttribute
    // UIKit orders the days of the week by the layout trait.
    if #available(iOS 17, *) {
      picker.traitOverrides.layoutDirection =
        semanticContentAttribute == .forceRightToLeft ? .rightToLeft : .leftToRight
    }
  }

  func stillOwns(_ input: NativeTarget, in view: SessionView, at id: UInt32) -> Bool {
    guard host === view, input.target.node == id, let snapshot = view.snapshot else { return false }
    return !snapshot.inert(id) && snapshot.acceptsTarget(id, generation: input.target.generation)
  }

  func presentation() -> (UIViewController, NativeTarget)? {
    guard let host, let id = UInt32(exactly: tag), host.views[id] === self,
      isEnabled, let target = host.snapshot?.nativeTarget(id),
      stillOwns(target, in: host, at: id),
      let owner = sequence(first: next, next: { $0?.next }).compactMap({ $0 as? UIViewController })
        .first,
      owner.presentedViewController == nil, owner.view.window != nil
    else { return nil }
    return (owner, target)
  }

  func present(_ panel: UIViewController, from owner: UIViewController) {
    panel.popoverPresentationController?.sourceView = self
    panel.popoverPresentationController?.sourceRect = bounds
    owner.present(panel, animated: true)
  }

  func recipient(_ target: NativeTarget) -> SessionView? {
    let id = target.target.node
    guard let host, host.views[id] === self, isEnabled, window != nil,
      stillOwns(target, in: host, at: id)
    else { return nil }
    return host
  }

  @discardableResult func deliver(
    _ target: NativeTarget, _ payload: String,
    events: [SceneNativeEvent] = [.controlinput, .controlchange],
    completion: ((Bool) -> Void)? = nil
  ) -> Bool {
    guard let host = recipient(target) else { return false }
    // Queue the entire selection before either action can redraw.
    let runs = events.count { host.postNativeInput(target, $0, value: payload) }
    let chosen = events.contains(.controlchange)
    for turn in 0..<runs {
      host.runPosted(
        shown: true, activation: chosen, completion: turn == runs - 1 ? completion : nil)
    }
    return runs > 0
  }
}

@inline(__always) private func languageTag<T>(_: T, _: UInt32) -> String? { nil }
