import ExactAppModules
import UIKit

final class InkModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [Pad.tag: Pad.factory { _, events in Pad(events: events) }]
  }
}

private final class Pad: LocalInk_InkPad {
  private let surface = InkSurface()
  override var view: UIView { surface }

  override func update(_ props: Props) {
    surface.show(props.prompt)
  }

  override func perform(_ command: Command) throws {
    switch command {
    case .undo: surface.sheet?.undoStroke()
    case .clear: surface.sheet?.clear()
    }
  }

  override func destroy() {
    surface.retire()
  }
}
