import AppKit

final class MacControlLabel: SceneBoxView {
  private var pressed = false
  override var keepsPress: Bool { true }

  override func hitTest(_ point: NSPoint) -> NSView? {
    if let hit = super.hitTest(point), !isMacGlyphTextView(hit) { return hit }
    guard !isHidden, !isInert, !isDisabled, !pointerEventsNone,
      bounds.contains(convert(point, from: superview))
    else { return nil }
    return self
  }

  override func mouseDown(with event: NSEvent) {
    pressed = acceptsPointerPress(at: event.locationInWindow)
  }

  override func mouseUp(with event: NSEvent) {
    defer { super.mouseUp(with: event) }
    let beganHere = pressed
    pressed = false
    guard beganHere, acceptsPointerPress(at: event.locationInWindow) else { return }
    var pending = subviews
    while let child = pending.popLast() {
      if child.isHidden { continue }
      if let form = child as? MacFormView {
        guard form.control.isEnabled, !form.control.refusesFirstResponder else { return }
        if form.control is NSSlider {
          window?.makeFirstResponder(form.control)
        } else {
          form.control.performClick(nil)
        }
        return
      }
      if let button = child as? NSButton & MacFormControl {
        if button.isEnabled && !button.refusesFirstResponder { button.performClick(nil) }
        return
      }
      if let field = child as? NSControl, field is NSDatePicker || field is NSTextField {
        if field.isEnabled && !field.refusesFirstResponder { window?.makeFirstResponder(field) }
        return
      }
      if let editor = child as? NSTextView {
        guard editor.isEditable else { continue }
        window?.makeFirstResponder(editor)
        return
      }
      pending += child.subviews
    }
  }
}
