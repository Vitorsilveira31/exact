import AppKit

/// A date and time without a zone in one field, which opens a calendar for its day.
final class MacDateTimePicker: MacTimePicker {
  override var kind: PickerValue.Kind { .dateTime }
  override var symbol: String { "calendar.badge.clock" }

  override func open(_ field: NSDatePicker) {
    field.datePickerElements = [.yearMonthDay, .hourMinute]
    field.presentsCalendarOverlay = true
  }
}
