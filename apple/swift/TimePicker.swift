import UIKit

/// A wheel of wall time. A combined date and time keeps its draft until Done.
class SceneTimePicker: ScenePickerButton, UIPopoverPresentationControllerDelegate {
  private weak var sheet: UINavigationController?
  private weak var picker: UIDatePicker?
  private var target: NativeTarget?
  private var value: PickerValue?
  private var reported: String?
  private var pending = false

  var kind: PickerValue.Kind { .time }
  var symbol: String { "clock" }
  /// The room below the picker.
  var space: CGFloat { 0 }

  /// Prepares the picker and returns the view that holds it.
  func content(_ picker: UIDatePicker, in panel: UINavigationController) -> UIView {
    picker.datePickerMode = .time
    picker.preferredDatePickerStyle = .wheels
    picker.addTarget(self, action: #selector(changed), for: .valueChanged)
    return picker
  }

  func apply(_ view: SessionView, _ id: UInt32) {
    guard let snapshot = view.snapshot else { return }
    if host == nil {
      configuration = .gray()
      addTarget(self, action: #selector(openTime), for: .primaryActionTriggered)
    }
    let text = snapshot.text(id)
    let time = PickerValue(
      kind, text: text, bounds: snapshot.row(id, .formcontrol),
      locale: pickerLocale(snapshot, id))
    if let target {
      let echo =
        reported == text && time.lower == value?.lower
        && time.upper == value?.upper && time.minuteStep == value?.minuteStep
        && time.locale == value?.locale
      if !stillOwns(target, in: view, at: id) || (time != value && !echo) { close() }
    }
    host = view
    value = time
    configuration?.title = time.title
    configuration?.image = time.valid ? nil : UIImage(systemName: symbol)
    accessibilityLabel = snapshot.name(id)
    accessibilityValue = configuration?.title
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

  @objc private func openTime() {
    guard sheet == nil, let value, !value.emptyRange, let (owner, input) = presentation()
    else { return }
    let picker = UIDatePicker()
    let page = UIViewController()
    let panel = UINavigationController(rootViewController: page)
    panel.modalPresentationStyle = .popover
    picker.locale = value.locale
    alignPicker(picker)
    picker.calendar = value.calendar
    picker.timeZone = value.calendar.timeZone
    picker.minuteInterval = value.minuteStep
    picker.minimumDate = value.lower
    picker.maximumDate = value.upper
    picker.setDate(value.chosen, animated: false)
    panel.view.backgroundColor = kind == .time ? .clear : .systemBackground
    page.view = content(picker, in: panel)
    page.title = accessibilityLabel
    page.edgesForExtendedLayout = []
    if kind == .dateTime {
      page.navigationItem.leftBarButtonItem = UIBarButtonItem(
        barButtonSystemItem: .cancel, target: self, action: #selector(finish))
    } else {
      window?.endEditing(true)
      guard let host, stillOwns(input, in: host, at: UInt32(clamping: tag)),
        isEnabled, isUserInteractionEnabled, self.value == value
      else { return }
    }
    page.navigationItem.rightBarButtonItem = UIBarButtonItem(
      barButtonSystemItem: .done, target: self, action: #selector(finish))
    let size = picker.sizeThatFits(.zero)
    panel.preferredContentSize = CGSize(width: size.width, height: size.height + space)
    panel.presentationController?.delegate = self
    present(panel, from: owner)
    guard panel.presentingViewController != nil else { return }
    sheet = panel
    self.picker = picker
    target = input
  }

  func adaptivePresentationStyle(
    for _: UIPresentationController, traitCollection _: UITraitCollection
  ) -> UIModalPresentationStyle {
    kind == .time ? .none : .automatic
  }

  @objc private func changed(_ sender: UIDatePicker) {
    guard sender === picker, let sheet, sheet.presentingViewController != nil,
      !sheet.isBeingDismissed, var input = target, let snapshot = host?.snapshot,
      let text = PickerValue.display(sender.date, .time)
    else { return }
    guard recipient(input) != nil else { return close() }
    // Coalesce callbacks for a turn while its actions run. If the app keeps the old
    // minute, the next turn can offer the same minute again.
    let published = snapshot.text(input.target.node)
    if text == (reported ?? published) && (pending || text == published) { return }
    reported = text
    pending = true
    input.target.revision = snapshot.header.revision
    let sent = deliver(input, text) { [weak self, weak sender] _ in
      guard let self, self.picker === sender, self.reported == text else { return }
      self.pending = false
    }
    if !sent { pending = false }
  }

  @objc private func finish(_ sender: UIBarButtonItem) {
    guard let sheet, sheet.presentingViewController != nil, !sheet.isBeingDismissed,
      let page = sheet.topViewController, let picker, var input = target
    else { return }
    if sender === page.navigationItem.leftBarButtonItem { return close() }
    guard sender === page.navigationItem.rightBarButtonItem else { return }
    if kind == .time {
      changed(picker)
      return close()
    }
    close()
    guard let snapshot = host?.snapshot, let text = PickerValue.display(picker.date, kind)
    else { return }
    // Keep the opening session and mount across unrelated redraws.
    input.target.revision = snapshot.header.revision
    deliver(input, text)
  }

  func presentationControllerDidDismiss(_ presentationController: UIPresentationController) {
    if presentationController.presentedViewController === sheet { close() }
  }

  private func close() {
    let panel = sheet
    sheet = nil
    reported = nil
    pending = false
    target = nil
    if panel?.presentingViewController != nil { panel?.dismiss(animated: true) }
  }
}
