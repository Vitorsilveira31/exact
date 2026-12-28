import AppKit

extension SessionView {
  func postShareAnswer(_ ticket: UInt64, _ result: String) -> Bool {
    guard !retired else { return true }
    guard let session, let scene = snapshot, let root = scene.order.first,
      let node = scene.node(root)
    else { return false }
    let target = ExactSceneTarget(
      revision: scene.header.revision, node: root, generation: node.generation)
    guard
      postAppNativeEventWithRequest(
        session, target, SceneNativeEvent.shareend.rawValue,
        ticket, result, scene)
    else { return false }
    take()
    return true
  }
}

/// Both AppKit delegates are weak. A composer can outlive the picker that opened it.
@MainActor final class MacShareResults {
  var pending: [UInt64: MacShareService] = [:]

  func observe(_ host: SessionView, _ ticket: UInt64?, _ picker: NSSharingServicePicker)
    -> NSSharingServicePickerDelegate?
  {
    guard let ticket else { return nil }
    let observer = MacShareService(host, ticket, picker)
    pending[ticket] = observer
    return observer
  }

  func refuse(_ host: SessionView, _ ticket: UInt64?) {
    if let ticket { ShareAnswer(host, ticket).finish("failed") }
  }
}

@MainActor
final class MacShareService: NSObject, @MainActor NSSharingServicePickerDelegate,
  @MainActor NSSharingServiceDelegate
{
  private weak var sharing: MacShare?
  private weak var picker: NSSharingServicePicker?
  private let answer: ShareAnswer
  private let ticket: UInt64
  private var service: NSSharingService?

  init(_ host: SessionView, _ ticket: UInt64, _ picker: NSSharingServicePicker) {
    sharing = host.sharing
    self.picker = picker
    self.ticket = ticket
    answer = ShareAnswer(host, ticket)
  }

  func sharingServicePicker(
    _ sender: AppKit.NSSharingServicePicker, didChoose choice: NSSharingService?
  ) {
    guard sender === picker, sender === sharing?.picker else { return }
    sharing?.sharingServicePicker(sender, didChoose: choice)
    guard let choice else { return finish("cancelled") }
    service = choice
    if choice.delegate == nil { choice.delegate = self }
  }

  func sharingServicePicker(
    _ sender: AppKit.NSSharingServicePicker, delegateFor choice: NSSharingService
  )
    -> NSSharingServiceDelegate?
  {
    guard sender === picker else { return nil }
    service = choice
    return self
  }

  func sharingService(_ sender: NSSharingService, didShareItems _: [Any]) {
    if sender === service { finish("completed") }
  }

  func sharingService(_ sender: NSSharingService, didFailToShareItems _: [Any], error: Error) {
    guard sender === service else { return }
    finish((error as? CocoaError)?.code == .userCancelled ? "cancelled" : "failed")
  }

  private func finish(_ result: String) {
    picker = nil
    service = nil
    sharing?.results.pending[ticket] = nil
    answer.finish(result)
  }
}
