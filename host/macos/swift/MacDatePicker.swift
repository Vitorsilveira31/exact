import AppKit

/// AppKit's date field always shows a date, so a button stands in for it while there is none.
@MainActor func macDateView(_ old: NSView?, _ id: UInt32, _ scene: Snapshot) -> NSView {
  let value = PickerValue(.day, text: scene.text(id), bounds: scene.row(id, .formcontrol))
  let view: NSView =
    value.valid
    ? old as? MacDatePicker ?? MacDatePicker(frame: .zero)
    : old as? MacDayButton ?? MacDayButton(frame: .zero)
  if view !== old, let old, old.window?.firstResponder === old {
    // The focus stays on the input once the new view is in its place. Until then the window
    // has it, or the session view in a key window.
    RunLoop.main.perform(inModes: [.common]) { [weak view] in
      MainActor.assumeIsolated {
        guard let view, let window = view.window,
          window.firstResponder === window || window.firstResponder is SessionView
        else { return }
        window.makeFirstResponder(view)
      }
    }
  }
  return view
}

final class MacDayButton: MacTimePicker {
  override var kind: PickerValue.Kind { .day }
  override var symbol: String { "calendar" }

  override func open(_ field: NSDatePicker) {
    field.datePickerStyle = .clockAndCalendar
    field.datePickerElements = .yearMonthDay
  }
}

@MainActor
final class MacDatePicker: NSDatePicker {
  private(set) var nodeId: UInt32 = 0
  private var generation: UInt32 = 0
  private weak var host: SessionView?
  private var applying = false

  override func hitTest(_ point: NSPoint) -> NSView? {
    refusesFirstResponder ? nil : super.hitTest(point)
  }

  func resetForRecycle(newId: UInt32) {
    host = nil
    nodeId = newId
  }

  func configure(
    _ view: SessionView, _ id: UInt32, _ snapshot: Snapshot, _ disabled: Bool, _ label: String,
    _ testId: String?
  ) {
    guard let node = snapshot.node(id) else { return }
    applying = true
    defer { applying = false }
    let value = PickerValue(
      .day, text: snapshot.text(id), bounds: snapshot.row(id, .formcontrol))
    if host == nil || timeZone != value.calendar.timeZone {
      minDate = nil
      maxDate = nil
      datePickerStyle = .textFieldAndStepper
      datePickerElements = .yearMonthDay
      presentsCalendarOverlay = true
      calendar = value.calendar
      timeZone = value.calendar.timeZone
      target = self
      action = #selector(changed)
    }
    host = view
    nodeId = id
    generation = node.generation
    setAccessibilityLabel(label)
    setAccessibilityIdentifier(testId ?? "")
    isEnabled = !disabled && !value.emptyRange
    if minDate != value.lower || maxDate != value.upper {
      minDate = nil
      maxDate = value.upper
      minDate = value.lower
    }
    if dateValue != value.chosen { dateValue = value.chosen }
  }

  @objc private func changed() {
    guard !applying, isEnabled, let host, host.views[nodeId] === self,
      let snapshot = host.snapshot, !snapshot.inert(nodeId),
      snapshot.acceptsTarget(nodeId, generation: generation),
      let value = PickerValue.display(
        dateValue, .day, zone: timeZone ?? .current)
    else { return }
    postMacControlValue(host: host, nodeId: nodeId, value: value)
  }
}
