import UIKit

@MainActor func dateConfiguration(_ title: String?) -> UIButton.Configuration {
  var face = UIButton.Configuration.gray()
  face.title = title
  face.image = title == nil ? UIImage(systemName: "calendar") : nil
  return face
}

/// Keep an empty field distinct from the month the calendar opens on.
final class SceneDatePicker: ScenePickerButton, UICalendarSelectionSingleDateDelegate,
  UIPopoverPresentationControllerDelegate
{
  private weak var popover: UIViewController?
  private weak var selection: UICalendarSelectionSingleDate?
  private var target: NativeTarget?
  private var value: PickerValue?

  func apply(_ view: SessionView, _ id: UInt32) {
    guard let snapshot = view.snapshot else { return }
    if host == nil {
      addTarget(self, action: #selector(openCalendar), for: .primaryActionTriggered)
    }
    let day = PickerValue(
      .day, text: snapshot.text(id), bounds: snapshot.row(id, .formcontrol),
      locale: pickerLocale(snapshot, id))
    if let target, !stillOwns(target, in: view, at: id) || day != value {
      close()
    }
    host = view
    value = day
    accessibilityLabel = snapshot.name(id)
    updateFace(snapshot, id)
  }

  private func updateFace(_ snapshot: Snapshot, _ id: UInt32) {
    guard let value else { return }
    let title = value.title
    accessibilityValue = title
    // UIKit can draw the popover source separately from the page that fades it.
    if let ink: ExactSceneTextColour = snapshot.row(id, .textcolour),
      (traitCollection.userInterfaceStyle == .dark ? ink.dark : ink.light) & 255 == 0
    {
      configuration = .plain()
      return
    }
    configuration = dateConfiguration(title)
  }

  override func traitCollectionDidChange(_ previous: UITraitCollection?) {
    super.traitCollectionDidChange(previous)
    if traitCollection.hasDifferentColorAppearance(comparedTo: previous),
      let snapshot = host?.snapshot, let id = UInt32(exactly: tag)
    {
      updateFace(snapshot, id)
    }
  }

  override func didMoveToWindow() {
    super.didMoveToWindow()
    if window == nil { close() }
  }

  override var isUserInteractionEnabled: Bool {
    didSet { if !isUserInteractionEnabled { close() } }
  }

  override var isEnabled: Bool {
    didSet { if !isEnabled { close() } }
  }

  @objc private func openCalendar() {
    guard popover == nil, let value, let range = value.availableDays,
      let (owner, input) = presentation()
    else { return }
    let days = UICalendarView()
    let calendar = value.dayGrid
    if let locale = calendar.locale { days.locale = locale }
    alignPicker(days)
    days.calendar = calendar
    days.timeZone = value.calendar.timeZone
    days.backgroundColor = .clear
    days.availableDateRange = range
    let components = value.calendar.dateComponents([.year, .month, .day], from: value.chosen)
    days.visibleDateComponents = components
    let delegate = dateSuggestions(self, days, input.target.node, value)
    let choice = UICalendarSelectionSingleDate(delegate: delegate ?? self)
    days.selectionBehavior = choice
    if value.dayStep == 1 || value.selectedDay(components) != nil {
      choice.selectedDate = value.valid ? components : nil
    }
    let panel = UIViewController()
    panel.view = days
    panel.modalPresentationStyle = .popover
    panel.preferredContentSize = days.intrinsicContentSize
    panel.presentationController?.delegate = self
    // A phone in landscape has no room for a month above or below the field.
    panel.popoverPresentationController?.canOverlapSourceViewRect = true
    popover = panel
    selection = choice
    target = input
    // The keyboard would cover part of the month. The end of editing can change or lock this field.
    window?.endEditing(true)
    guard popover === panel else { return }
    present(panel, from: owner)
  }

  /// Keeps the calendar beside its field on a phone, where UIKit would show a sheet.
  func adaptivePresentationStyle(
    for _: UIPresentationController, traitCollection _: UITraitCollection
  ) -> UIModalPresentationStyle { .none }

  func presentationControllerDidDismiss(_ presentationController: UIPresentationController) {
    if presentationController.presentedViewController === popover { close() }
  }

  private func close() {
    let panel = popover
    endDateSuggestions(self)
    popover = nil
    target = nil
    selection = nil
    if panel?.presentingViewController != nil { panel?.dismiss(animated: true) }
  }

  func dateSelection(_ selection: UICalendarSelectionSingleDate, canSelectDate day: DateComponents?)
    -> Bool
  {
    guard let day, let value else { return false }
    return value.selectedDay(day) != nil
  }

  func dateSelection(_ selection: UICalendarSelectionSingleDate, didSelectDate day: DateComponents?)
  {
    guard self.selection === selection, let popover,
      popover.presentingViewController != nil, !popover.isBeingDismissed, var input = target,
      let snapshot = host?.snapshot
    else { return }
    close()
    input.target.revision = snapshot.header.revision
    if let day, let text = value?.selectedDay(day) { deliver(input, text) }
  }
}

private func dateSuggestions<T>(
  _: T, _: UICalendarView, _: UInt32, _: PickerValue
) -> UICalendarSelectionSingleDateDelegate? { nil }
private func endDateSuggestions<T>(_: T) {}
