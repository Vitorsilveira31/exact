import ExactAppModules
import Foundation

final class ReviewModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [ReviewUndo.tag: ReviewUndo.factory { _, events in ReviewUndo(events: events) }]
  }
}

// Removing a target while a group is open can leave an empty Undo item.
// Give each offer its own target so delayed cleanup cannot remove a newer offer.
@MainActor
private final class Offer: NSObject {
  weak var manager: UndoManager?

  init(_ manager: UndoManager) {
    self.manager = manager
  }

  func withdraw() {
    guard let manager else { return }
    if manager.groupingLevel == 0 {
      manager.removeAllActions(withTarget: self)
    } else {
      NotificationCenter.default.addObserver(
        self, selector: #selector(closed), name: .NSUndoManagerDidCloseUndoGroup, object: manager)
    }
  }

  @objc private func closed(_ note: Notification) {
    guard let manager, manager.groupingLevel == 0 else { return }
    NotificationCenter.default.removeObserver(self)
    manager.removeAllActions(withTarget: self)
  }
}

final class ReviewUndo: LocalReview_ReviewUndo {
  private lazy var button = ReviewButton()
  private var offer: Offer?
  private var current: Props?
  #if os(macOS)
    override var keyView: ExactNativeView? { button.isEnabled ? button : nil }
  #endif
  override var view: ExactNativeView { button }

  override init(events: ExactNativeEvents) {
    super.init(events: events)
    button.owner = self
  }

  override func update(_ props: Props) {
    if props.token != current?.token || props.actionName != current?.actionName { withdraw() }
    current = props
    button.labelAction(props.actionName)
    attach()
  }

  private func withdraw() {
    offer?.withdraw()
    offer = nil
  }

  func attach() {
    let next = button.window?.undoManager
    if next !== offer?.manager { withdraw() }
    guard let props = current, props.available else {
      button.isEnabled = false
      withdraw()
      return
    }
    button.isEnabled = true
    guard let next, offer == nil else { return }
    // Registering during Undo would put Grade on the Redo stack.
    if next.isUndoing || next.isRedoing {
      DispatchQueue.main.async { [weak self] in self?.attach() }
      return
    }
    let target = Offer(next)
    offer = target
    next.registerUndo(withTarget: target) { [weak self] _ in
      MainActor.assumeIsolated {
        guard let self, self.offer === target else { return }
        self.offer = nil
        self.attach()
        self.request(props.token)
      }
    }
    next.setActionName(props.actionName)
  }

  func request(_ token: String) {
    guard let current, current.available, current.token == token,
      button.window != nil
    else { return }
    try? emitRequested(token)
  }

  @objc func press() {
    if let current { request(current.token) }
  }

  override func destroy() {
    current = nil
    button.owner = nil
    withdraw()
  }
}
