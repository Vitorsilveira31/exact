import ExactAppModules
import UIKit

final class TextPasteModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [TextPaste.tag: TextPaste.factory { _, events in TextPaste(events: events) }]
  }
}

private final class TextPaste: LocalTextPaste_TextPaste {
  private let control: UIPasteControl
  private let target = PasteTarget()
  override var view: UIView { control }

  override init(events: ExactNativeEvents) {
    let configuration = UIPasteControl.Configuration()
    configuration.displayMode = .labelOnly
    control = UIPasteControl(configuration: configuration)
    super.init(events: events)
    target.accept = { [weak self] value in try? self?.emitPasted(value) }
    control.target = target
  }

  override func destroy() {
    control.target = nil
    target.cancel()
  }
}
