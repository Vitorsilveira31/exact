import UIKit

/// A picker of wall time that delivers when it is confirmed.
class SceneTimePicker: ScenePickerButton, UIPopoverPresentationControllerDelegate {
  private weak var sheet: UINavigationController?
  private weak var picker: UIDatePicker?
  private var target: NativeTarget?
  private var value: PickerValue?

  var kind: PickerValue.Kind { .time }
  var symbol: String { "clock" }
  /// The room below the picker.
  var space: CGFloat { 0 }

  /// Prepares the picker and returns the view that holds it.
  func content(_ picker: UIDatePicker, in panel: UINavigationController) -> UIView {
    picker.datePickerMode = .time
    picker.preferredDatePickerStyle = .wheels
    panel.popoverPresentationController?.adaptiveSheetPresentationController.detents = [.medium()]
    return picker
  }

  func apply(_ view: SessionView, _ id: UInt32) {
    guard let snapshot = view.snapshot else { return }
    if host == nil {
      configuration = .gray()
      addTarget(self, action: #selector(openTime), for: .primaryActionTriggered)
    }
    let time = PickerValue(
      kind, text: snapshot.text(id), bounds: snapshot.row(id, .formcontrol),
      locale: pickerLocale(snapshot, id))
    if let target, !stillOwns(target, in: view, at: id) || time != value { close() }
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
    panel.view.backgroundColor = .systemBackground
    page.view = content(picker, in: panel)
    page.title = accessibilityLabel
    page.edgesForExtendedLayout = []
    page.navigationItem.leftBarButtonItem = UIBarButtonItem(
      barButtonSystemItem: .cancel, target: self, action: #selector(finish))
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

  @objc private func finish(_ sender: UIBarButtonItem) {
    guard let sheet, sheet.presentingViewController != nil, !sheet.isBeingDismissed,
      let page = sheet.topViewController, let picker, var input = target
    else { return }
    if sender === page.navigationItem.leftBarButtonItem { return close() }
    guard sender === page.navigationItem.rightBarButtonItem else { return }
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
    target = nil
    if panel?.presentingViewController != nil { panel?.dismiss(animated: true) }
  }
}
