import ObjectiveC
import UIKit
import WatchConnectivity

@MainActor final class PhoneState {
  let link: PhoneLink
  private let views = NSHashTable<SessionView>.weakObjects()

  init(app: String, names: [String], receive: [String]) {
    link = PhoneLink(app: app, send: names, receive: receive)
  }

  func follow(_ view: SessionView) {
    views.add(view)
    link.receive = { [weak self] states in
      let message = Array(states.flatMap { [$0.key, $0.value] }.joined(separator: "\0").utf8)
      for view in self?.views.allObjects ?? [] {
        guard let session = view.session else { continue }
        if exact_session_receive_state(session, message, message.count) {
          view.take()
        } else {
          NSLog("watch.sync was refused: %@", view.sessionError())
        }
      }
    }
  }
}

@MainActor func retainPhoneState(_ state: PhoneState, by app: UIApplicationDelegate) {
  let key = unsafeBitCast(PhoneState.self, to: UnsafeRawPointer.self)
  objc_setAssociatedObject(app, key, state, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
}

@MainActor func followWatchState(_ view: SessionView) {
  // The view opens its session later in this launch turn.
  DispatchQueue.main.async {
    let key = unsafeBitCast(PhoneState.self, to: UnsafeRawPointer.self)
    guard let delegate = UIApplication.shared.delegate,
      let state = objc_getAssociatedObject(delegate, key) as? PhoneState
    else { return }
    state.follow(view)
  }
}

@_cdecl("exact_watch_state_saved")
func exactWatchStateSaved() {
  DispatchQueue.main.async {
    guard WCSession.isSupported() else { return }
    (WCSession.default.delegate as? PhoneLink)?.send()
  }
}
