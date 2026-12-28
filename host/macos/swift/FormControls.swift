import AppKit

@MainActor @discardableResult func postMacControlValue(
  host: SessionView?, nodeId: UInt32, value: String, emitInput: Bool = true,
  emitChange: Bool = true
) -> Bool {
  guard let host, let session = host.session, let snapshot = host.snapshot,
    !snapshot.inert(nodeId), let node = snapshot.node(nodeId)
  else { return false }
  let target = ExactSceneTarget(
    revision: snapshot.header.revision, node: nodeId, generation: node.generation)
  let input =
    emitInput
    && postAppNativeEvent(
      session, target, SceneNativeEvent.controlinput.rawValue, value, snapshot)
  let change =
    emitChange
    && postAppNativeEventWithRequest(
      session, target, SceneNativeEvent.controlchange.rawValue,
      macTracksSelectPicks ? UInt64(node.kind) : 0, value, snapshot)
  // A slider that is still dragged has not been let go.
  if emitChange, input || change { activateNativeModules(host) }
  host.take()
  return input == emitInput && change == emitChange
}

extension Snapshot {
  func formChecked(_ id: UInt32, flags: UInt32) -> Bool {
    let authored: ExactSceneAuthored? = row(id, .authored)
    return flags & 1 != 0 || (authored?.state ?? 0) & macFormCheckedMask != 0
  }
}

@MainActor protocol MacFormControl: NSView {
  var nodeId: UInt32 { get }
  func resetForRecycle(newId: UInt32)
  func configure(
    _ host: SessionView, _ id: UInt32, _ snapshot: Snapshot, _ disabled: Bool, _ label: String,
    _ testId: String?
  )
}

class MacFormView: NSView, MacFormControl {
  private(set) var nodeId: UInt32
  private(set) weak var host: SessionView?
  let control: NSControl
  fileprivate var syncing = false
  private var lastAx: (String, String)?

  init(nodeId: UInt32, frame: NSRect, control: NSControl, action: Selector) {
    self.nodeId = nodeId
    self.control = control
    super.init(frame: frame)
    wantsLayer = true
    control.target = self
    control.action = action
    addSubview(control)
  }

  @available(*, unavailable)
  required init?(coder: NSCoder) { preconditionFailure("create form controls programmatically") }

  override var isFlipped: Bool { true }

  override func hitTest(_ point: NSPoint) -> NSView? {
    control.refusesFirstResponder ? nil : super.hitTest(point)
  }

  override func layout() {
    super.layout()
    let frame = controlFrame
    if control.frame != frame { control.frame = frame }
  }

  var controlFrame: NSRect { bounds }

  func resetForRecycle(newId: UInt32) {
    nodeId = newId
    lastAx = nil
  }

  func configure(
    _ host: SessionView, _ id: UInt32, _ snapshot: Snapshot, _ disabled: Bool, _ label: String,
    _ testId: String?
  ) {
    self.host = host
    syncing = true
    defer { syncing = false }
    let rtl = (snapshot.node(id)?.flags ?? 0) & SceneFlag.layoutRtl != 0
    let direction: NSUserInterfaceLayoutDirection = rtl ? .rightToLeft : .leftToRight
    if control.userInterfaceLayoutDirection != direction {
      control.userInterfaceLayoutDirection = direction
      // A switch on screen keeps its thumb at the old side until its next layout.
      control.needsLayout = true
    }
    applyValue(snapshot, id)
    if control.isEnabled == disabled { control.isEnabled = !disabled }
    let alpha: CGFloat = disabled ? 0.45 : 1.0
    if alphaValue != alpha { alphaValue = alpha }
    let tid = testId ?? ""
    guard lastAx?.0 != label || lastAx?.1 != tid else { return }
    if lastAx?.0 != label { control.setAccessibilityLabel(label) }
    if lastAx?.1 != tid {
      setAccessibilityIdentifier(tid)
      control.setAccessibilityIdentifier(tid)
    }
    lastAx = (label, tid)
  }

  private func applyValue(_ snapshot: Snapshot, _ id: UInt32) {
    if let select = self as? SceneSelectView {
      if host?.selectPicks.contains(id) == false { select.updateChoices(snapshot) }
      return
    }
    let row: ExactSceneFormControl? = snapshot.row(id, .formcontrol)
    let flags = row?.flags ?? 0
    if let range = self as? MacRangeControl {
      range.updateBounds(flags & 4 != 0 ? row : nil)
      return speakMacRange(self, snapshot)
    }
    let checked = snapshot.formChecked(id, flags: flags)
    if let box = self as? SceneCheckboxView {
      box.updateState(checked, mixed: flags & 2 != 0)
    } else if let view = self as? SceneSwitchView {
      let state: NSControl.StateValue = checked ? .on : .off
      if view.toggle.state != state { view.toggle.state = state }
    }
  }

  func send(_ value: String, commit: Bool = true) {
    guard !syncing else { return }
    postMacControlValue(host: host, nodeId: nodeId, value: value, emitChange: commit)
  }
}

@MainActor private func macHeading(_ title: String) -> NSMenuItem {
  if title.isEmpty { return .separator() }
  if #available(macOS 14, *) { return .sectionHeader(title: title) }
  let item = NSMenuItem(title: title, action: nil, keyEquivalent: "")
  item.isEnabled = false
  return item
}

extension NSMenuItem {
  fileprivate func explain(_ line: String) {
    if #available(macOS 14.4, *) {
      subtitle = line
    } else {
      toolTip = line
      setAccessibilityLabel("\(title), \(line)")
    }
  }
}

let macSelectSamples = MainActor.assumeIsolated {
  (UInt32(1)...5).map { raw in
    let popup = NSPopUpButton()
    popup.addItem(withTitle: "Sample")
    popup.controlSize = macControlSize(raw)
    let font = NSFont.systemFont(ofSize: NSFont.systemFontSize(for: popup.controlSize))
    popup.font = font
    let label = (popup.title as NSString).size(withAttributes: [.font: font])
    let fit = popup.fittingSize
    return MacControlSample(
      inset: fit.width - ceil(label.width), height: fit.height, font: font.pointSize)
  }
}

class SceneSelectView: MacFormView {
  let popup = MacSelectButton(frame: .zero, pullsDown: false)
  private var opening: UInt64 = 0
  struct Choice: Equatable {
    let title: String, value: String
    let name: String?
    let enabled: Bool
    var line = ""
    /// The heading of a group, or without a title the end of one.
    var heading = false

    func hasValue(_ key: String) -> Bool { !heading && value.utf8.elementsEqual(key.utf8) }

    static func == (lhs: Choice, rhs: Choice) -> Bool {
      lhs.enabled == rhs.enabled && lhs.heading == rhs.heading
        && macSameUTF8(lhs.title, rhs.title) && macSameUTF8(lhs.value, rhs.value)
        && macSameUTF8(lhs.line, rhs.line)
    }
  }

  /// One for each item of the menu.
  private var choices: [Choice] = []

  init(nodeId: UInt32, frame: NSRect = .zero) {
    popup.autoenablesItems = false
    super.init(nodeId: nodeId, frame: frame, control: popup, action: #selector(selectionChanged))
  }

  override func resetForRecycle(newId: UInt32) {
    super.resetForRecycle(newId: newId)
    choices.removeAll(keepingCapacity: true)
    popup.removeAllItems()
  }

  private func option(_ id: UInt32, _ snapshot: Snapshot, _ off: Bool = false) -> Choice? {
    guard let node = snapshot.node(id) else { return nil }
    var (title, (value, name), line) = (snapshot.text(id), snapshot.option(id), "")
    if macosHasOptionLines, let end = title.range(of: "\t\n") {
      line = String(title[end.upperBound...])
      title = String(title[..<end.lowerBound])
    }
    return Choice(
      title: title.isEmpty ? name ?? "" : title, value: value, name: name,
      enabled: !off && node.flags & (SceneFlag.disabled | SceneFlag.authoredInert) == 0, line: line)
  }

  func menuChoices(_ snapshot: Snapshot) -> [Choice] {
    let ids = snapshot.children(nodeId)
    guard macosHasOptionGroups else { return ids.compactMap { option($0, snapshot) } }
    var (list, grouped) = ([Choice](), false)
    func heading(_ title: String) {
      list.append(Choice(title: title, value: "", name: nil, enabled: false, heading: true))
    }
    for id in ids {
      guard let node = snapshot.node(id) else { continue }
      if node.kind == SceneKind.text.rawValue {
        if grouped { heading("") }
        grouped = false
        if let choice = option(id, snapshot) { list.append(choice) }
        continue
      }
      let off = node.flags & (SceneFlag.disabled | SceneFlag.authoredInert) != 0
      let held = snapshot.children(id).compactMap { option($0, snapshot, off) }
      guard !held.isEmpty else { continue }
      heading(snapshot.name(id))
      list.append(contentsOf: held)
      grouped = true
    }
    return list
  }

  func updateChoices(_ snapshot: Snapshot) {
    let next = menuChoices(snapshot)
    let unchanged =
      next.count == choices.count
      && zip(next, choices).allSatisfy { $0 == $1 && macSameUTF8($0.name ?? "", $1.name ?? "") }
    if !unchanged {
      choices = next
      popup.removeAllItems()
      for choice in choices {
        if macosHasOptionGroups, choice.heading {
          popup.menu?.addItem(macHeading(choice.title))
          continue
        }
        // NSPopUpButton.addItem(withTitle:) merges equal titles, shifting later indices.
        let item = NSMenuItem(title: choice.title, action: nil, keyEquivalent: "")
        item.isEnabled = choice.enabled
        if macosHasOptionLines, !choice.line.isEmpty { item.explain(choice.line) }
        if let name = choice.name { item.setAccessibilityLabel(name) }
        popup.menu?.addItem(item)
      }
    }
    let value = snapshot.text(nodeId)
    // An empty value is bound when the select has a text row.
    let row: ExactSceneText? = value.isEmpty ? snapshot.row(nodeId, .text) : nil
    let unbound = value.isEmpty && row == nil
    let index = choices.firstIndex { unbound ? $0.enabled : $0.hasValue(value) } ?? -1
    if popup.indexOfSelectedItem != index { popup.selectItem(at: index) }
  }

  func accepts(_: Choice) -> Bool { true }

  func present() -> Bool {
    guard let host, host.isWindowKey, !popup.refusesFirstResponder, popup.isEnabled,
      let menu = popup.menu,
      let generation = host.snapshot?.node(nodeId)?.generation, !choices.isEmpty
    else { return false }
    let id = nodeId
    opening &+= 1
    let ticket = opening
    return presentMacMenu(
      host, menu, in: self, at: NSPoint(x: 0, y: bounds.maxY), selected: popup.selectedItem,
      style: { _ in (false, true) }
    ) { [weak self, weak host] item in
      guard let self, ticket == self.opening, let item, item.isEnabled, let host, host.isWindowKey,
        !host.retired, host.views[id] === self, let snapshot = host.snapshot,
        snapshot.node(id)?.generation == generation, !snapshot.inert(id), self.popup.isEnabled,
        let index = self.popup.itemArray.firstIndex(where: { $0 === item }),
        self.choices.indices.contains(index), self.choices[index].enabled
      else { return }
      self.popup.selectItem(at: index)
      self.selectionChanged()
    }
  }

  func selectValueFromScript(_ value: String) -> Bool {
    guard popup.isEnabled, !popup.refusesFirstResponder,
      let index = choices.firstIndex(where: { $0.enabled && $0.hasValue(value) })
    else { return false }
    popup.selectItem(at: index)
    selectionChanged()
    return true
  }

  @objc private func selectionChanged() {
    let index = popup.indexOfSelectedItem
    guard popup.isEnabled, !popup.refusesFirstResponder, choices.indices.contains(index),
      choices[index].enabled,
      accepts(choices[index])
    else { return }
    host?.selectPicks.insert(nodeId)
    send(choices[index].value)
  }
}

@MainActor func macGroupTabStop(_ control: NSControl) -> Bool {
  guard MacKeyGroups.enabled, macHasTabRanks, let form = control.superview as? MacFormView,
    let host = form.host, let scene = host.snapshot
  else { return false }
  return host.keyGroups.asked(form.nodeId, scene) == true
}

final class MacCheckbox: NSButton {
  override var canBecomeKeyView: Bool { isMacTabStop || super.canBecomeKeyView }
}

final class MacSwitch: NSSwitch {
  override var canBecomeKeyView: Bool { isMacTabStop || super.canBecomeKeyView }
}

/// A session reads this before it starts, because Core can run where no view can be made.
let macSwitchSize = MainActor.assumeIsolated { NSSwitch().intrinsicContentSize }

@_cdecl("exact_uikit_switch_metrics")
func exactSwitchMetrics(_ out: UnsafeMutablePointer<ExactSceneMetrics>) {
  out.pointee.width = Float(macSwitchSize.width)
  out.pointee.height = Float(macSwitchSize.height)
}

final class MacSlider: NSSlider {
  override func mouseDown(with event: NSEvent) {
    guard let range = target as? SceneRangeView else { return super.mouseDown(with: event) }
    range.trackDrag { super.mouseDown(with: event) }
  }

  override var canBecomeKeyView: Bool { isMacTabStop || super.canBecomeKeyView }
}

final class SceneCheckboxView: MacFormView {
  let button: NSButton = MacCheckbox(checkboxWithTitle: "", target: nil, action: nil)

  init(nodeId: UInt32, frame: NSRect = .zero) {
    super.init(nodeId: nodeId, frame: frame, control: button, action: #selector(toggled))
  }

  override func resetForRecycle(newId: UInt32) {
    super.resetForRecycle(newId: newId)
    button.state = .off
  }

  func updateState(_ checked: Bool, mixed: Bool) {
    // AppKit otherwise cycles from off to mixed on the first click.
    if button.allowsMixedState != mixed { button.allowsMixedState = mixed }
    let next: NSControl.StateValue = mixed ? .mixed : (checked ? .on : .off)
    if button.state != next { button.state = next }
  }

  @objc func toggled() { send(String(button.state == .on)) }
}

final class SceneSwitchView: MacFormView {
  let toggle: NSSwitch = MacSwitch(frame: .zero)

  init(nodeId: UInt32, frame: NSRect = .zero) {
    super.init(nodeId: nodeId, frame: frame, control: toggle, action: #selector(toggled))
  }

  override var controlFrame: NSRect {
    let size = toggle.intrinsicContentSize
    return NSRect(
      x: (bounds.width - size.width) * 0.5, y: (bounds.height - size.height) * 0.5,
      width: size.width, height: size.height)
  }

  override func resetForRecycle(newId: UInt32) {
    super.resetForRecycle(newId: newId)
    toggle.state = .off
  }

  @objc func toggled() { send(String(toggle.state == .on)) }
}

@MainActor protocol MacRangeControl: MacFormView {
  /// Follows the scene's row, or restores the defaults for reuse.
  func updateBounds(_ row: ExactSceneFormControl?)
}

extension MacRangeControl {
  // Let the engine snap the original value to the authored step before narrowing to Float.
  func setValueFromScript(_ value: String) -> Bool {
    guard !control.refusesFirstResponder,
      let parsed = Double(value.trimmingCharacters(in: .whitespaces)), parsed.isFinite
    else { return false }
    send(String(parsed))
    return true
  }
}

final class SceneRangeView: MacFormView, MacRangeControl {
  let slider: NSSlider = MacSlider(frame: .zero)
  private var dragStart: Float?
  private var lastValue: Float = 0

  init(nodeId: UInt32, frame: NSRect = .zero) {
    slider.isContinuous = true
    super.init(nodeId: nodeId, frame: frame, control: slider, action: #selector(sliderChanged))
  }

  // Ignoring the cell alone promotes its value indicator into the parent.
  override func accessibilityChildren() -> [Any]? {
    slider.cell?.isAccessibilityElement() == false ? [] : super.accessibilityChildren()
  }

  override func resetForRecycle(newId: UInt32) {
    super.resetForRecycle(newId: newId)
    dragStart = nil
    updateBounds(nil)
  }

  func updateBounds(_ row: ExactSceneFormControl?) {
    let lower = Double(row?.min ?? 0)
    let upper = max(lower, Double(row?.max ?? 100))
    if slider.minValue != lower { slider.minValue = lower }
    if slider.maxValue != upper { slider.maxValue = upper }
    // AppKit uses this increment for accessibility and arrow keys. Zero selects its default.
    let step = Double(row?.step ?? 0)
    let inc = step.isFinite && step > 0 ? step : 0
    if slider.altIncrementValue != inc { slider.altIncrementValue = inc }
    markMacSlider(self, row)
    guard dragStart == nil else { return }
    let val = min(upper, max(lower, Double(row?.value ?? 50)))
    lastValue = Float(val)
    if slider.doubleValue != val { slider.doubleValue = val }
    fillMacSlider(slider, row)
  }

  func trackDrag(_ track: () -> Void) {
    dragStart = lastValue
    track()
    guard let start = dragStart else { return }
    dragStart = nil
    if start != lastValue {
      postMacControlValue(host: host, nodeId: nodeId, value: String(lastValue), emitInput: false)
    }
  }

  @objc private func sliderChanged() {
    guard !syncing, !slider.refusesFirstResponder else { return }
    var next = slider.floatValue
    if let row: ExactSceneFormControl = host?.snapshot?.row(nodeId, .formcontrol), row.step > 0 {
      next = RangeSteps(row).snapped(next)
    }
    if let limits = sliderLimits(host?.snapshot, nodeId) {
      next = limits.min > limits.max ? lastValue : min(limits.max, max(limits.min, next))
    }
    slider.doubleValue = Double(next)
    guard next != lastValue else { return }
    lastValue = next
    send(String(next), commit: dragStart == nil)
    speakMacRange(self, host?.snapshot)
  }
}

@MainActor func macFormControlNodeId(_ view: NSView) -> UInt32? {
  (view as? MacFormControl)?.nodeId
}

@MainActor func macFocusTargetView(_ view: NSView) -> NSView {
  (view as? MacFormView)?.control ?? (view as? NSScrollView)?.documentView ?? view
}

@MainActor func resetRecycledMacFormControl(_ view: NSView, newId: UInt32) {
  (view as? MacFormControl)?.resetForRecycle(newId: newId)
}

@MainActor func scriptMacSelectControl(_ view: NSView, _ value: String) -> Bool {
  (view as? SceneSelectView)?.selectValueFromScript(value) ?? false
}

@MainActor func scriptMacToggleControl(_ view: NSView) -> Bool {
  guard (view as? MacFormView)?.control.refusesFirstResponder == false else { return false }
  if let box = view as? SceneCheckboxView {
    box.button.state = box.button.state == .on ? .off : .on
    box.toggled()
  } else if let view = view as? SceneSwitchView {
    view.toggle.state = view.toggle.state == .on ? .off : .on
    view.toggled()
  } else {
    return false
  }
  return true
}

@MainActor func scriptMacRangeControl(_ view: NSView, _ value: String) -> Bool {
  (view as? MacRangeControl)?.setValueFromScript(value) ?? false
}

@MainActor func configureMacFormControlView(
  _ view: NSView, _ id: UInt32, _ node: ExactSceneNode, _ snapshot: Snapshot, _ host: SessionView,
  _ disabled: Bool, _ inert: Bool, _ testId: String?
) -> Bool {
  guard isFormControlSceneKind(node.kind), let form = view as? MacFormControl else { return false }
  if let control = macFocusTargetView(view) as? NSControl {
    if control.isEnabled == disabled || control.refusesFirstResponder != inert {
      host.keyViewLoopDirty = true
    }
    control.setMacInert(inert)
  }
  form.configure(host, id, snapshot, disabled, snapshot.name(id), testId)
  return true
}
