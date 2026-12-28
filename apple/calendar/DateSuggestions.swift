import UIKit

/// Only the open calendar needs a projection of the enabled options.
@MainActor
private final class DateSuggestions: NSObject, UICalendarViewDelegate,
  UICalendarSelectionSingleDateDelegate
{
  static let key = unsafeBitCast(DateSuggestions.self, to: UnsafeRawPointer.self)
  weak var picker: SceneDatePicker?
  weak var days: UICalendarView?
  let field: UInt32
  let value: PickerValue
  private var list: UInt32?
  private var marked = Set<String>()
  private var restricted = false

  init(_ picker: SceneDatePicker, _ days: UICalendarView, _ field: UInt32, _ value: PickerValue) {
    self.picker = picker
    self.days = days
    self.field = field
    self.value = value
  }

  func refresh(_ scene: Snapshot, changed: Set<UInt32>? = nil) {
    guard let days else { return }
    if let changed, let list, scene.node(list) != nil, !changed.contains(field),
      !changed.contains(list), !changed.contains(where: { scene.parent($0) == Int64(list) })
    {
      return
    }
    let before = marked
    let limited = restricted
    let control: ExactSceneFormControl? = scene.row(field, .formcontrol)
    restricted = (control?.flags ?? 0) & 32 != 0
    list = scene.suggestionList(for: field)
    let options = list.map { scene.inert($0) ? [] : scene.children($0) } ?? []
    marked = Set(
      options.compactMap { id in
        guard let row = scene.node(id),
          row.flags & (SceneFlag.disabled | SceneFlag.authoredInert) == 0
        else { return nil }
        return scene.option(id).value
      })
    guard changed != nil else { return }
    let updates = before.symmetricDifference(marked).compactMap { key -> DateComponents? in
      let date = PickerValue(.day, text: key, bounds: nil)
      guard date.valid, days.availableDateRange.contains(date.chosen) else { return nil }
      return value.calendar.dateComponents([.year, .month, .day], from: date.chosen)
    }
    if limited != restricted {
      // UIKit caches the availability of unmarked days until the selection is reattached.
      let month = days.visibleDateComponents
      let selection = days.selectionBehavior
      days.selectionBehavior = nil
      days.selectionBehavior = selection
      days.setVisibleDateComponents(month, animated: false)
    } else if restricted && !updates.isEmpty {
      days.selectionBehavior?.updateSelectableDates()
    }
    if !updates.isEmpty { days.reloadDecorations(forDateComponents: updates, animated: false) }
  }

  private func contains(_ day: DateComponents) -> Bool {
    value.selectedDay(day).map(marked.contains) == true
  }

  func calendarView(_ calendarView: UICalendarView, decorationFor day: DateComponents)
    -> UICalendarView.Decoration?
  {
    contains(day) ? .default() : nil
  }

  func dateSelection(_ selection: UICalendarSelectionSingleDate, canSelectDate day: DateComponents?)
    -> Bool
  {
    guard let day, value.selectedDay(day) != nil else { return false }
    return !restricted || contains(day)
  }

  func dateSelection(_ selection: UICalendarSelectionSingleDate, didSelectDate day: DateComponents?)
  {
    guard dateSelection(selection, canSelectDate: day) else { return }
    picker?.dateSelection(selection, didSelectDate: day)
  }
}

@MainActor func dateSuggestions(
  _ picker: SceneDatePicker, _ days: UICalendarView, _ id: UInt32, _ value: PickerValue
) -> UICalendarSelectionSingleDateDelegate? {
  guard let host = picker.host, let scene = host.snapshot, !suggestion(scene, id).isEmpty else {
    return nil
  }
  let delegate = DateSuggestions(picker, days, id, value)
  objc_setAssociatedObject(host, DateSuggestions.key, delegate, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  delegate.refresh(scene)
  days.delegate = delegate
  return delegate
}

@MainActor func refreshDateSuggestions(
  _ host: SessionView, _ scene: Snapshot, _ changed: @autoclosure () -> Set<UInt32>
) {
  guard let delegate = objc_getAssociatedObject(host, DateSuggestions.key) as? DateSuggestions
  else { return }
  guard delegate.days != nil else {
    objc_setAssociatedObject(host, DateSuggestions.key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    return
  }
  delegate.refresh(scene, changed: changed())
}

@MainActor func endDateSuggestions(_ picker: SceneDatePicker) {
  guard let host = picker.host,
    let active = objc_getAssociatedObject(host, DateSuggestions.key) as? DateSuggestions,
    active.picker === picker
  else { return }
  objc_setAssociatedObject(host, DateSuggestions.key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
}
