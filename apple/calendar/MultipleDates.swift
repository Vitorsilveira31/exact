import UIKit

final class SceneMultipleDates: UICalendarView, UICalendarSelectionMultiDateDelegate {
  private weak var host: SessionView?
  private var generation: UInt32?
  private var limits: PickerValue?
  private var emptyRange = false

  private var sceneAlpha: CGFloat = 1

  override var alpha: CGFloat {
    get { super.alpha }
    set {
      sceneAlpha = newValue
      super.alpha = isUserInteractionEnabled ? newValue : newValue * 0.45
    }
  }

  // The applier enables each node that is neither disabled nor inert, also without a day to pick.
  override var isUserInteractionEnabled: Bool {
    get { super.isUserInteractionEnabled }
    set {
      let before = super.isUserInteractionEnabled
      super.isUserInteractionEnabled = newValue && !emptyRange
      if before != super.isUserInteractionEnabled { alpha = sceneAlpha }
    }
  }

  // Only an enabled calendar exposes the month controls and individual days.
  override var isAccessibilityElement: Bool {
    get { !isUserInteractionEnabled }
    set {}
  }

  override var accessibilityTraits: UIAccessibilityTraits {
    get { isUserInteractionEnabled ? [] : .notEnabled }
    set {}
  }

  @available(iOS 17.0, *)
  override var automationElements: [Any]? {
    get { isUserInteractionEnabled ? super.automationElements : [] }
    set {}
  }

  @objc nonisolated private func zoneChanged() {
    Task { @MainActor [weak self] in
      guard let self, let host, let id = UInt32(exactly: tag), host.views[id] === self else {
        return
      }
      apply(host, id)
    }
  }

  func apply(_ view: SessionView, _ id: UInt32) {
    guard let scene = view.snapshot, let node = scene.node(id) else { return }
    let bounds: ExactSceneFormControl? = scene.row(id, .formcontrol)
    let value = PickerValue(.day, text: "", bounds: bounds)
    let fresh = host !== view || generation != node.generation
    if host == nil {
      NotificationCenter.default.addObserver(
        self, selector: #selector(zoneChanged), name: .NSSystemTimeZoneDidChange, object: nil)
    }
    host = view
    generation = node.generation
    let days = value.availableDays
    emptyRange = days == nil
    isUserInteractionEnabled = node.flags & SceneFlag.disabled == 0 && !scene.inert(id)
    guard let range = days else {
      selectionBehavior = nil
      limits = nil
      return
    }
    let reset =
      fresh || availableDateRange != range || limits?.calendar.timeZone != value.calendar.timeZone
      || limits?.dayStep != value.dayStep || limits?.dayBase != value.dayBase
    var page: DateComponents?
    if reset {
      if !fresh, limits != nil {
        let shown = visibleDateComponents
        let month = DateComponents(year: shown.year, month: shown.month)
        if let start = value.calendar.date(from: month) {
          page = value.calendar.dateComponents(
            [.year, .month], from: min(max(start, range.start), range.end))
        }
      }
      selectionBehavior = nil
      calendar = value.dayGrid
      timeZone = value.calendar.timeZone
      availableDateRange = range
      limits = value
      selectionBehavior = UICalendarSelectionMultiDate(delegate: self)
    }
    guard let selection = selectionBehavior as? UICalendarSelectionMultiDate else { return }
    let keys = Set(scene.text(id).split(separator: ",").map(String.init))
    if !reset && keys == Set(selection.selectedDates.compactMap(value.selectedDay)) { return }
    let chosen = keys.sorted().compactMap { key -> DateComponents? in
      let day = PickerValue(.day, text: key, bounds: bounds)
      guard day.valid else { return nil }
      let parts = value.calendar.dateComponents([.year, .month, .day], from: day.chosen)
      return value.selectedDay(parts) == key ? parts : nil
    }
    if reset {
      visibleDateComponents =
        page ?? chosen.first
        ?? value.calendar.dateComponents([.year, .month, .day], from: value.lower ?? value.chosen)
    }
    selection.setSelectedDates(chosen, animated: false)
  }

  func multiDateSelection(
    _ selection: UICalendarSelectionMultiDate, canSelectDate day: DateComponents
  ) -> Bool {
    limits?.selectedDay(day) != nil
  }

  func multiDateSelection(
    _ selection: UICalendarSelectionMultiDate, didSelectDate day: DateComponents
  ) {
    send(selection)
  }

  func multiDateSelection(
    _ selection: UICalendarSelectionMultiDate, didDeselectDate day: DateComponents
  ) {
    send(selection)
  }

  private func send(_ selection: UICalendarSelectionMultiDate) {
    guard selectionBehavior === selection, let limits, let host, let id = UInt32(exactly: tag),
      host.views[id] === self, window != nil, isUserInteractionEnabled,
      let scene = host.snapshot, !scene.inert(id), let target = scene.nativeTarget(id),
      target.target.generation == generation
    else { return }
    let keys = selection.selectedDates.compactMap(limits.selectedDay)
    guard keys.count == selection.selectedDates.count else { return apply(host, id) }
    let text = keys.sorted().joined(separator: ",")
    let runs = [SceneNativeEvent.controlinput, .controlchange].count {
      host.postNativeInput(target, $0, value: text)
    }
    // A handler can reject a tap without publishing a new revision.
    let restore = { [weak self, weak host, weak selection] (_: Bool) in
      guard let self, let host, let selection, self.selectionBehavior === selection,
        host.views[id] === self
      else { return }
      self.apply(host, id)
    }
    guard runs > 0 else { return restore(false) }
    for turn in 1...runs {
      host.runPosted(shown: true, activation: true, completion: turn == runs ? restore : nil)
    }
  }
}
