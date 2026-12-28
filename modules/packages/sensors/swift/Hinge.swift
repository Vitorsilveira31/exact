import ExactAppModules
import ExactModules
import UIKit

final class ExactSensorsModule: ExactModule {
  private var stops: [ObjectIdentifier: () -> Void] = [:]

  func hingeChanges(context call: CallContext) -> AsyncStream<HingeState> {
    let (stream, output) = AsyncStream<HingeState>.makeStream(bufferingPolicy: .bufferingNewest(1))
    guard #available(iOS 27.1, *), let view = try? context.hingeView(call) else {
      output.yield(HingeState(angle: nil, status: .none))
      output.finish()
      return stream
    }
    let observation = Observation(view, output)
    let id = ObjectIdentifier(observation)
    stops[id] = {
      output.finish()
      observation.stop()
    }
    output.onTermination = { [weak self] _ in
      Task { @MainActor in self?.stops.removeValue(forKey: id)?() }
    }
    return stream
  }

  override func destroy() {
    for stop in stops.values { stop() }
    stops.removeAll()
  }
}

@available(iOS 27.1, *)
@MainActor private final class Observation: UIView {
  private let interaction: UIHingeInteraction

  init(_ view: UIView, _ output: AsyncStream<HingeState>.Continuation) {
    interaction = UIHingeInteraction { interaction, update in
      // UIKit sends a final nil hinge when we disable the interaction.
      guard interaction.isEnabled else { return }
      guard let hinge = update.hinge else {
        output.yield(HingeState(angle: nil, status: .none))
        return
      }
      let status: HingeStatus
      switch hinge.status {
      case .closed: status = .closed
      case .fullyOpen: status = .fullyOpen
      case .partiallyOpen: status = .partiallyOpen
      default: status = .unknown
      }
      output.yield(HingeState(angle: hinge.angle * 180 / .pi, status: status))
    }
    super.init(frame: .zero)
    let center = NotificationCenter.default
    for name in [UIScene.didEnterBackgroundNotification, UIScene.willEnterForegroundNotification] {
      center.addObserver(self, selector: #selector(visibility), name: name, object: nil)
    }
    interaction.isEnabled = false
    view.addSubview(self)
    view.addInteraction(interaction)
  }

  required init?(coder: NSCoder) { nil }

  override func didMoveToWindow() {
    super.didMoveToWindow()
    switch window?.windowScene?.activationState {
    case .foregroundActive, .foregroundInactive: interaction.isEnabled = true
    default: interaction.isEnabled = false
    }
  }

  @objc private func visibility(_ change: Notification) {
    guard let scene = change.object as? UIScene, window?.windowScene === scene else { return }
    interaction.isEnabled = change.name == UIScene.willEnterForegroundNotification
  }

  func stop() {
    NotificationCenter.default.removeObserver(self)
    removeFromSuperview()
    interaction.view?.removeInteraction(interaction)
  }
}
