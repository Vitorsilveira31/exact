import AppKit
import SwiftUI

final class UndoHost: NSHostingView<UndoControl> {
  var held = false
  override var acceptsFirstResponder: Bool { rootView.state.fire != nil }
  override var canBecomeKeyView: Bool { acceptsFirstResponder }
  override var focusRingMaskBounds: NSRect { bounds }

  override func drawFocusRingMask() {
    NSBezierPath(roundedRect: bounds, xRadius: 6, yRadius: 6).fill()
  }

  override func resignFirstResponder() -> Bool {
    held = false
    return super.resignFirstResponder()
  }

  private func plainSpace(_ event: NSEvent) -> Bool {
    event.charactersIgnoringModifiers == " "
      && event.modifierFlags.intersection(.deviceIndependentFlagsMask).isEmpty
  }

  override func keyDown(with event: NSEvent) {
    guard plainSpace(event) else {
      super.keyDown(with: event)
      return
    }
    if !event.isARepeat { held = acceptsFirstResponder }
    if held { rootView.state.fire?() }
  }

  override func keyUp(with event: NSEvent) {
    if event.charactersIgnoringModifiers == " " { held = false }
    if !plainSpace(event) { super.keyUp(with: event) }
  }
}

@MainActor func makeHost(_ state: ActionState) -> UndoHost {
  let host = UndoHost(rootView: UndoControl(state: state))
  host.focusRingType = .exterior
  return host
}
