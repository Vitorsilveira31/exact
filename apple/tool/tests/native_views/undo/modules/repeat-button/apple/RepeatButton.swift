import ExactAppModules
import SwiftUI

final class RepeatButtonModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [RepeatButton.tag: RepeatButton.factory { _, events in RepeatButton(events: events) }]
  }
}

final class RepeatButton: LocalRepeatButton_RepeatButton {
  private let state = ActionState()
  private lazy var host = makeHost(state)
  override var view: ExactNativeView { host }

  #if os(macOS)
    override var keyView: ExactNativeView? {
      state.fire == nil ? nil : host
    }
  #endif

  override func update(_ props: Props) {
    state.title = props.title
    #if os(macOS)
      if !props.enabled { host.held = false }
    #endif
    state.fire = props.enabled ? { [weak self] in try? self?.emitFired() } : nil
  }

  override func destroy() {
    state.fire = nil
  }
}

@MainActor final class ActionState: ObservableObject {
  @Published var title = ""
  @Published var fire: (() -> Void)?
}

struct UndoControl: View {
  @ObservedObject var state: ActionState
  var body: some View {
    let button = Button(state.title) { state.fire?() }
    if #available(iOS 17, macOS 14, *) {
      button.buttonRepeatBehavior(.enabled).disabled(state.fire == nil)
    } else {
      button.disabled(state.fire == nil)
    }
  }
}
