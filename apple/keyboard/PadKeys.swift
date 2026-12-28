import GameController

/// Hears the buttons of every game controller. A game that reads the same controller keeps its own.
extension PadKeys {
  nonisolated static let names = PadInputs.names

  // Every window hears one handler for each button. A small controller has no extended profile, so
  // this reads the buttons that it has.
  private static func listen(_ controller: GCController) {
    let key = unsafeBitCast(PadKeys.self, to: UnsafeRawPointer.self)
    guard objc_getAssociatedObject(controller, key) == nil else { return }
    objc_setAssociatedObject(controller, key, true, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    for (name, input) in PadInputs.buttons(controller) {
      input.pressedChangedHandler = handler(
        ObjectIdentifier(controller), name, input.pressedChangedHandler)
    }
  }
}
