import UIKit

func isWheelSelect(_ view: UIView) -> Bool { view is WheelSelect }

/// UIKit exposes the component as one adjustable accessibility element.
final class WheelSelect: UIPickerView, UIPickerViewDataSource, UIPickerViewAccessibilityDelegate {
  private weak var host: SessionView?
  private var generation: UInt32 = 0
  private var options: [SelectOption] = []
  private var blank = false
  private var disabled = false

  // The scene treats a select as a menu button. Leave the enabled column to UIKit.
  // A disabled picker must speak its own value because the column stays adjustable.
  override var isAccessibilityElement: Bool {
    get { disabled }
    set {}
  }

  override var accessibilityTraits: UIAccessibilityTraits {
    get { disabled ? .notEnabled : [] }
    set {}
  }

  @available(iOS 17.0, *)
  override var automationElements: [Any]? {
    get { disabled ? [] : super.automationElements }
    set {}
  }

  func removeOptions() {
    host = nil
    delegate = nil
    dataSource = nil
    options = []
    disabled = false
    accessibilityValue = nil
  }

  func apply(_ host: SessionView, _ id: UInt32) {
    guard let scene = host.snapshot, let node = scene.node(id) else { return }
    self.host = host
    generation = node.generation
    let off = node.flags & SceneFlag.disabled != 0
    let next = scene.selectOptions(id)
    let index = scene.selectIndex(id, next)
    // A wheel always centers a row. An unmatched value needs a blank one.
    let reload =
      dataSource == nil || disabled != off || blank != (index == nil)
      || !options.elementsEqual(next) {
        $0.label == $1.label && $0.name == $1.name && $0.disabled == $1.disabled
      }
    disabled = off
    accessibilityValue = off ? index.map { next[$0].name ?? next[$0].label } : nil
    options = next
    blank = index == nil
    if dataSource == nil {
      dataSource = self
      delegate = self
    }
    if reload { reloadAllComponents() }
    let row = index ?? 0
    if reload || selectedRow(inComponent: 0) != row {
      selectRow(row, inComponent: 0, animated: false)
    }
  }

  func numberOfComponents(in pickerView: UIPickerView) -> Int { 1 }

  func pickerView(_ pickerView: UIPickerView, numberOfRowsInComponent component: Int) -> Int {
    options.count + (blank ? 1 : 0)
  }

  func pickerView(_ pickerView: UIPickerView, accessibilityLabelForComponent component: Int)
    -> String?
  {
    accessibilityLabel
  }

  func pickerView(
    _ pickerView: UIPickerView, viewForRow row: Int, forComponent component: Int,
    reusing view: UIView?
  ) -> UIView {
    let label = view as? UILabel ?? UILabel()
    let index = row - (blank ? 1 : 0)
    let option = options.indices.contains(index) ? options[index] : nil
    label.textAlignment = .center
    label.text = option?.label
    label.accessibilityLabel = option?.name ?? option?.label
    label.textColor = disabled || option?.disabled == true ? .tertiaryLabel : .label
    return label
  }

  func pickerView(_ pickerView: UIPickerView, didSelectRow row: Int, inComponent component: Int) {
    let id = UInt32(tag)
    guard let host, host.views[id] === self, let scene = host.snapshot,
      let node = scene.node(id), node.generation == generation, row == selectedRow(inComponent: 0)
    else { return }
    let index = row - (blank ? 1 : 0)
    let chosen = scene.selectIndex(id, options)
    guard !scene.inert(id), node.flags & SceneFlag.disabled == 0, options.indices.contains(index),
      index != chosen
    else { return apply(host, id) }
    // A single VoiceOver increment must be able to cross a disabled row.
    let step = index < (chosen ?? -1) ? -1 : 1
    var target = index
    while options.indices.contains(target) && options[target].disabled { target += step }
    guard options.indices.contains(target) else { return apply(host, id) }
    let sent = generation
    let restore = { [weak self, weak host] (_: Bool) in
      guard let self, let host, host.views[id] === self, self.generation == sent else { return }
      self.apply(host, id)
    }
    if !host.deliverSelectValue(id, options[target].value, completion: restore) { restore(false) }
  }
}
