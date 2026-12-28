import UIKit

@MainActor private let pendingShare = NSObject()

@MainActor var shareKey: UnsafeRawPointer {
  UnsafeRawPointer(Unmanaged.passUnretained(pendingShare).toOpaque())
}

extension ScreenController {
  @objc fileprivate func shareSceneActivated(_ note: Notification) {
    NotificationCenter.default.removeObserver(self, name: note.name, object: note.object)
    receiveSharedText(self, foreground: true)
  }
}

extension SessionView {
  fileprivate var canReceiveShare: Bool {
    guard session != nil, !awaitingShareAcknowledgement(self) else { return false }
    guard let failure else { return true }
    // Retry a failed share without dismissing a diagnostic from an unrelated operation.
    return objc_getAssociatedObject(failure, shareKey) != nil
  }

  @inline(__always) func presentShare(_ value: String, _ file: URL) -> ShareDelivery {
    guard canReceiveShare, let scene = window?.windowScene, scene.activationState != .background
    else { return .retry }
    let delivery = openShare(self, sharePrefix + value, file)
    guard let failure else { return delivery }
    objc_setAssociatedObject(failure, shareKey, true, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    return .retry
  }
}

enum ShareDelivery { case retry, remove, claimed }

func shareEncoded(_ text: some StringProtocol) -> String? {
  text.addingPercentEncoding(
    withAllowedCharacters: CharacterSet(
      charactersIn: "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._~"))
}

/// Query.swift replaces this in an app that also takes an address or a title.
@inline(__always) func shareValue(_ text: some StringProtocol) -> String? {
  shareEncoded(text)
}

/// Claim.swift supplies these overloads when removal waits for the provider.
@inline(__always) private func awaitingShareAcknowledgement<T>(_: T) -> Bool { false }

@MainActor @inline(__always) private func openShare<T>(
  _ view: SessionView, _ location: String, _ file: T
) -> ShareDelivery {
  view.open(location)
  return .remove
}

@MainActor @discardableResult
func receiveSharedText(_ screen: ScreenController, foreground: Bool) -> Task<Void, Never>? {
  // Only an early foreground entry needs a marker on the controller until its first layout.
  guard foreground || objc_getAssociatedObject(screen, shareKey) != nil else { return nil }
  guard let view = screen.soleSession else {
    objc_setAssociatedObject(screen, shareKey, true, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    return nil
  }
  objc_setAssociatedObject(screen, shareKey, nil, .OBJC_ASSOCIATION_ASSIGN)
  guard view.canReceiveShare, let scene = view.window?.windowScene else { return nil }
  // UIKit can still report the background state during sceneWillEnterForeground.
  if scene.activationState == .background {
    let center = NotificationCenter.default
    center.removeObserver(screen, name: UIScene.didActivateNotification, object: scene)
    center.addObserver(
      screen, selector: #selector(ScreenController.shareSceneActivated(_:)),
      name: UIScene.didActivateNotification, object: scene)
    return nil
  }
  return Task.detached { [weak view] in
    do {
      try await ShareInbox.shared(shareGroup).deliver { text, file in
        guard let value = shareValue(text) else { return false }
        return await view?.presentShare(value, file) == .remove
      }
    } catch {
      NSLog("Cannot deliver shared text. Check the App Group and reopen the app.")
    }
  }
}
