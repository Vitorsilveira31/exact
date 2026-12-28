import UIKit

private let groups = CommandLine.arguments.contains("--groups")
func linksLiveOptions() -> Bool { groups || CommandLine.arguments.contains("--live") }
func linksOptionGroups() -> Bool { groups }
func linksOptionLines() -> Bool { groups }

final class Snapshot {
  var select = ExactSceneNode()
  var style = ExactSceneTextStyle()
  var insets: ExactSceneFieldInsets?
  var ink: ExactSceneTextColour?
  var face: ExactSceneButtonFace?
  var size: Float?
  var covered = false
  func inert(_ id: UInt32) -> Bool { covered }
  var bound = true
  var value = "p"
  var options: [UInt32] = [2, 3]
  var disabled: Set<UInt32> = [2]
  var authoredInert: Set<UInt32> = []
  var names: [UInt32: String] = [:]
  var values: [UInt32: String] = [2: "l", 3: "p"]
  var titles: [UInt32: String] = [2: "Landscape", 3: "Portrait", 4: "Square"]
  var grouped: [UInt32: [UInt32]] = [:]
  func children(_ id: UInt32) -> [UInt32] { grouped[id] ?? options }
  func name(_ id: UInt32) -> String { titles[id]! }
  func text(_ id: UInt32) -> String { id == 1 ? value : titles[id]! }
  func option(_ id: UInt32) -> (value: String, name: String?) {
    (values[id] ?? titles[id]!, names[id])
  }
  func font(_ id: UInt32) -> Float? { size }
  func node(_ id: UInt32) -> ExactSceneNode? {
    if id == 1 { return select }
    var option = ExactSceneNode()
    option.kind = (grouped[id] == nil ? SceneKind.text : .box).rawValue
    if disabled.contains(id) { option.flags = SceneFlag.disabled }
    if authoredInert.contains(id) { option.flags |= SceneFlag.authoredInert }
    return option
  }
  func row<T>(_ id: UInt32, _ table: SceneTable) -> T? {
    if table == .text && bound { return ExactSceneText() as? T }
    if table == .buttonface { return face as? T }
    if table == .fieldinsets { return insets as? T }
    if table == .textstyle { return style as? T }
    return table == .textcolour ? ink as? T : nil
  }
}

final class SessionView: UIView {
  var views: [UInt32: UIView] = [:]
  var snapshot: Snapshot?
  var choices: [String] = []
  var selectPicks = initialSelectPicks(SessionView.self)
  var held = false
  func take() {
    if !held { finishSelectPicks(self) }
  }
  var queued = true
  var posted: ((Bool) -> Void)?
  func deliverSelectValue(
    _ id: UInt32, _ value: String, completion: @escaping (Bool) -> Void
  ) -> Bool {
    precondition(id == 1)
    if !queued { return false }
    choices.append(value)
    posted = completion
    return true
  }
  func packedControlColour(_ light: UInt32, _ dark: UInt32) -> UIColor { .purple }
}

@main @MainActor
struct Probe {
  static func main() {
    let host = SessionView()
    let scene = Snapshot()
    let button = SceneSelect(type: .system)
    host.snapshot = scene
    host.views[1] = button
    host.addSubview(button)
    button.frame = CGRect(x: 0, y: 0, width: 200, height: 50)
    func sync() {
      host.posted?(true)
      host.posted = nil
      host.syncSelectFace(1)
      button.layoutIfNeeded()
    }
    for (index, size) in [UIButton.Configuration.Size.mini, .small, .medium, .large, .large]
      .enumerated()
    {
      scene.face = ExactSceneButtonFace()
      scene.face?.control_size = UInt32(index + 1)
      sync()
      precondition(button.configuration?.buttonSize == size)
    }
    scene.face = nil
    sync()
    precondition(button.configuration?.buttonSize == UIButton.Configuration.plain().buttonSize)
    scene.style.alignment = SceneKernelTextAlign.right.rawValue + 1
    sync()
    precondition(button.currentTitle == "Portrait")
    precondition(button.configuration?.indicator == .popup, "use UIKit's pop-up indicator")
    precondition(button.configuration?.baseForegroundColor == nil)
    precondition(button.showsMenuAsPrimaryAction && button.changesSelectionAsPrimaryAction)
    let items = button.menu!.children.compactMap { $0 as? UIAction }
    precondition(items.count == 2 && items[0].attributes.contains(.disabled))
    precondition(items[1].state == .on && host.choices.isEmpty)
    button.sendAction(items[0])
    precondition(host.choices.isEmpty, "a disabled option cannot deliver a value")
    button.sendAction(items[1])
    precondition(host.choices == ["p"])
    precondition(button.titleLabel!.frame.minX > button.bounds.midX)
    precondition(button.titleLabel!.textAlignment == .right)
    let initialX = button.titleLabel!.frame.maxX
    var handlerCalls = 0
    var observedDirection: UIUserInterfaceLayoutDirection?
    var observedInsets: NSDirectionalEdgeInsets?
    button.configurationUpdateHandler = { current in
      let face = current.configuration
      precondition(face != nil)
      observedDirection = current.effectiveUserInterfaceLayoutDirection
      observedInsets = face?.contentInsets
      handlerCalls += 1
    }
    button.setNeedsUpdateConfiguration()
    button.layoutIfNeeded()
    handlerCalls = 0
    scene.insets = ExactSceneFieldInsets(node: 1, top: 3, right: 7, bottom: 5, left: 19)
    sync()
    precondition(
      handlerCalls > 0
        && observedInsets == NSDirectionalEdgeInsets(top: 3, leading: 19, bottom: 5, trailing: 7),
      "inset reset must preserve and rerun configurationUpdateHandler")
    precondition(abs(initialX - button.titleLabel!.frame.maxX - 7) <= 1)
    precondition(
      button.configuration?.contentInsets
        == NSDirectionalEdgeInsets(top: 3, leading: 19, bottom: 5, trailing: 7))
    // Accessibility can apply the direction before the face is updated.
    button.semanticContentAttribute = .forceRightToLeft
    scene.select.flags = SceneFlag.layoutRtl
    scene.style.alignment = SceneKernelTextAlign.left.rawValue + 1
    handlerCalls = 0
    sync()
    precondition(
      handlerCalls > 0 && observedDirection == .rightToLeft
        && observedInsets == NSDirectionalEdgeInsets(top: 3, leading: 7, bottom: 5, trailing: 19),
      "direction reset must preserve and rerun configurationUpdateHandler")
    precondition(button.effectiveUserInterfaceLayoutDirection == .rightToLeft)
    precondition(button.titleLabel!.frame.maxX < button.bounds.midX)
    precondition(button.titleLabel!.textAlignment == .left)
    precondition(
      button.configuration?.contentInsets
        == NSDirectionalEdgeInsets(top: 3, leading: 7, bottom: 5, trailing: 19))
    // Flip direction with equal horizontal insets so only faceDirection triggers the reset.
    let symmetric = NSDirectionalEdgeInsets(top: 3, leading: 11, bottom: 5, trailing: 11)
    scene.insets = ExactSceneFieldInsets(node: 1, top: 3, right: 11, bottom: 5, left: 11)
    scene.style.alignment = 0
    sync()
    precondition(button.configuration?.contentInsets == symmetric)
    precondition(button.titleLabel!.frame.minX > button.bounds.midX)
    scene.select.flags = 0
    handlerCalls = 0
    observedDirection = nil
    observedInsets = nil
    sync()
    precondition(
      handlerCalls > 0 && observedDirection == .leftToRight && observedInsets == symmetric,
      "direction-only reset must preserve and rerun configurationUpdateHandler")
    precondition(button.effectiveUserInterfaceLayoutDirection == .leftToRight)
    precondition(button.titleLabel!.frame.maxX < button.bounds.midX)
    precondition(button.configuration?.contentInsets == symmetric)
    scene.insets = nil
    scene.select.flags = SceneFlag.disabled
    scene.style.alignment = SceneKernelTextAlign.center.rawValue + 1
    scene.size = 23
    scene.ink = ExactSceneTextColour()
    sync()
    precondition(button.configuration?.contentInsets == .zero)
    precondition(!button.isEnabled && button.contentHorizontalAlignment == .center)
    precondition(button.titleLabel!.textAlignment == .center)
    precondition(button.configuration?.baseForegroundColor == .purple)
    precondition(button.titleLabel!.font.pointSize == 23)
    scene.value = "other"
    sync()
    precondition(button.currentTitle?.isEmpty != false && !button.changesSelectionAsPrimaryAction)
    scene.options = [2]
    scene.value = "l"
    sync()
    precondition(button.currentTitle == "Landscape")
    precondition((button.menu?.children.first as? UIAction)?.attributes.contains(.disabled) == true)
    scene.options = []
    sync()
    precondition(button.currentTitle?.isEmpty != false, "hide the unmatched value")
    scene.value = ""
    sync()
    precondition(button.menu == nil && !button.showsMenuAsPrimaryAction)
    precondition(!button.changesSelectionAsPrimaryAction)
    scene.select.flags = 0
    scene.style.alignment = 0
    scene.select.generation += 1
    scene.value = "p"
    scene.options = [3]
    scene.size = nil
    scene.ink = nil
    sync()
    precondition(button.isEnabled && button.currentTitle == "Portrait")
    precondition(button.contentHorizontalAlignment == .leading)
    precondition(button.configuration?.baseForegroundColor == nil)
    button.traitOverrides.preferredContentSizeCategory = .accessibilityExtraLarge
    button.bounds.size.width = 65
    sync()
    let expected = UIFont.preferredFont(forTextStyle: .body, compatibleWith: button.traitCollection)
    precondition(button.titleLabel!.font.pointSize == expected.pointSize)
    scene.size = 42
    sync()
    precondition(button.titleLabel!.font.pointSize == 42)
    precondition(button.titleLabel!.frame.maxX <= button.bounds.maxX)
    precondition(button.configuration?.titleLineBreakMode == .byTruncatingTail)
    button.sendAction(items[1])
    precondition(host.choices == ["p"], "ignore callbacks from the replaced menu")
    let retained = button.menu!.children.first as! UIAction
    precondition(button.configurationUpdateHandler != nil)
    button.accessibilityValue = "Tall"
    button.removeOptions()
    precondition(button.accessibilityValue == nil, "a reused select kept the name of an option")
    button.sendAction(retained)
    precondition(button.menu == nil && !button.changesSelectionAsPrimaryAction)
    precondition(
      button.configuration == nil && button.configurationUpdateHandler == nil
        && button.currentTitle == nil)
    precondition(host.choices == ["p"])

    scene.value = ""
    scene.options = [2, 3]
    scene.disabled = []
    scene.values[3] = ""
    sync()
    let empty = button.menu!.children[1] as! UIAction
    precondition(button.currentTitle == "Portrait" && empty.state == .on)
    button.sendAction(empty)
    precondition(host.choices == ["p", ""])
    scene.values[3] = nil
    sync()
    precondition(button.currentTitle?.isEmpty != false, "no match for the empty value")
    scene.bound = false
    sync()
    precondition(button.currentTitle == "Landscape")
    scene.disabled = [2]
    sync()
    precondition(button.currentTitle == "Portrait", "skip the disabled first option")
    button.sendAction(button.menu!.children[1] as! UIAction)
    precondition(host.choices == ["p", "", "Portrait"])
    scene.disabled = [2, 3]
    sync()
    precondition(button.currentTitle?.isEmpty != false, "all options are disabled")
    scene.bound = true
    scene.disabled = []
    scene.values[3] = ""
    scene.titles[3] = ""
    sync()
    precondition(button.menu?.children.count == 2)
    button.sendAction(button.menu!.children[1] as! UIAction)
    precondition(host.choices == ["p", "", "Portrait", ""])

    scene.value = "p"
    scene.options = [2]
    sync()
    precondition(button.currentTitle?.isEmpty != false)
    scene.titles[3] = "Portrait"
    scene.values[3] = "p"
    scene.options = [2, 3, 4]
    scene.values[4] = "square"
    sync()
    precondition(button.currentTitle == "Portrait")
    let open = button.menu!.children.compactMap { $0 as? UIAction }
    scene.options = [4, 2]
    sync()
    precondition(button.currentTitle?.isEmpty != false)
    let count = host.choices.count
    button.sendAction(open[1])
    precondition(host.choices.count == count, "the option was removed")
    scene.disabled.insert(4)
    sync()
    button.sendAction(open[2])
    precondition(host.choices.count == count, "the option is now disabled")
    scene.disabled.remove(4)
    sync()
    button.sendAction(open[2])
    if linksLiveOptions() {
      precondition(host.choices.last == "square", "the option moved to the first position")
    } else {
      precondition(host.choices.count == count, "a fixed menu ignores replaced actions")
    }
    button.sendAction(button.menu!.children[1] as! UIAction)
    precondition(host.choices.last == "l")
    scene.options = [2, 3]
    scene.disabled = []
    scene.titles[3] = "Portrait"
    sync()
    let available = button.menu!.children[1] as! UIAction
    precondition(!available.attributes.contains(.disabled))
    scene.authoredInert = [3]
    sync()
    let sent = host.choices.count
    precondition((button.menu!.children[1] as! UIAction).attributes.contains(.disabled))
    button.sendAction(available)
    button.sendAction(button.menu!.children[1] as! UIAction)
    precondition(host.choices.count == sent, "an inert option delivered a value")
    scene.authoredInert = []

    scene.titles[3] = "Port."
    scene.names = [2: "Wide", 3: "Tall"]
    scene.values[2] = nil
    sync()
    let named = button.menu!.children.map { $0 as! UIAction }
    precondition(named.map(\.title) == ["Landscape", "Port."])
    precondition(named.map(\.accessibilityLabel) == ["Wide", "Tall"])
    precondition(button.currentTitle == "Port." && button.accessibilityValue == "Tall")
    button.sendAction(named[0])
    precondition(host.choices.last == "Landscape")
    button.sendAction(button.menu!.children[1] as! UIAction)
    precondition(host.choices.last == "p")
    scene.titles[3] = ""
    sync()
    precondition((button.menu!.children[1] as! UIAction).title == "Tall")
    scene.names = [:]
    sync()
    precondition(button.accessibilityValue == nil)

    let decomposed = "\u{304b}\u{3099}"
    scene.titles[3] = "Portrait"
    scene.values = [2: "\u{304c}", 3: decomposed]
    scene.value = decomposed
    sync()
    let selected = button.menu!.children[1] as! UIAction
    precondition(button.currentTitle == "Portrait" && selected.state == .on)
    button.sendAction(selected)
    precondition(host.choices.last!.utf8.elementsEqual(decomposed.utf8))
    controlledSelection()
    if groups { groupedOptions() }
    if CommandLine.arguments.contains("--live") { wheelOptions() }
  }

  static func wheelOptions() {
    let host = SessionView()
    let scene = Snapshot()
    host.snapshot = scene
    let wheel = WheelSelect(frame: CGRect(x: 0, y: 0, width: 300, height: 216))
    host.views[1] = wheel
    wheel.tag = 1
    func turn(_ row: Int) {
      wheel.selectRow(row, inComponent: 0, animated: false)
      wheel.pickerView(wheel, didSelectRow: row, inComponent: 0)
    }
    scene.options = [3, 2, 4]
    scene.values[4] = "s"
    wheel.apply(host, 1)
    // On mount the host applies the menu traits after configuring the wheel.
    wheel.isAccessibilityElement = true
    wheel.accessibilityTraits = .button
    wheel.automationElements = []
    precondition(!wheel.isAccessibilityElement && wheel.automationElements == nil)
    func firstColour() -> UIColor {
      wheel.layoutIfNeeded()
      let label = wheel.view(forRow: 0, forComponent: 0) as! UILabel
      return label.textColor
    }
    scene.select.flags = SceneFlag.disabled
    wheel.apply(host, 1)
    precondition(firstColour() == .tertiaryLabel)
    precondition(wheel.isAccessibilityElement && wheel.accessibilityTraits.contains(.notEnabled))
    precondition(wheel.accessibilityValue == "Portrait")
    turn(2)
    precondition(host.choices.isEmpty && wheel.selectedRow(inComponent: 0) == 0)
    scene.select.flags = 0
    wheel.apply(host, 1)
    precondition(firstColour() == .label && !wheel.isAccessibilityElement)
    turn(1)
    precondition(host.choices == ["s"], "skip the disabled option")
    host.posted?(true)
    precondition(wheel.selectedRow(inComponent: 0) == 0, "the action kept the old value")
    scene.value = "absent"
    wheel.apply(host, 1)
    precondition(wheel.numberOfRows(inComponent: 0) == 4, "include the blank selection")
    turn(1)
    precondition(host.choices == ["s", "p"])
    scene.select.generation += 1
    turn(3)
    precondition(host.choices == ["s", "p"], "ignore the old wheel")
    wheel.removeOptions()
    precondition(wheel.dataSource == nil && wheel.delegate == nil)
  }

  static func groupedOptions() {
    let host = SessionView()
    let button = SceneSelect(type: .system)
    let scene = Snapshot()
    scene.value = "listening"
    scene.options = [10, 2, 11, 12]
    scene.grouped = [10: [3, 4], 11: [5, 6], 12: []]
    scene.disabled = []
    scene.titles = [
      2: "None", 3: "Basic\nCards", 4: "Cloze", 5: "Listening\t\nAudio on front",
      6: "Listening\t\nTranscript on front", 10: "Installed", 11: "Suggested", 12: "Empty",
    ]
    scene.values = [2: "", 3: "basic", 4: "cloze", 5: "listening", 6: "reading"]
    host.snapshot = scene
    host.views[1] = button
    host.syncSelectFace(1)
    func sections() -> [UIMenu] { button.menu!.children.compactMap { $0 as? UIMenu } }
    func action(_ section: Int, _ row: Int) -> UIAction {
      sections()[section].children[row] as! UIAction
    }
    func settle() {
      host.posted?(true)
      host.posted = nil
      host.syncSelectFace(1)
    }
    precondition(sections().map(\.title) == ["Installed", "Suggested"])
    precondition(sections().allSatisfy { $0.options.contains(.displayInline) })
    precondition((button.menu!.children[1] as! UIAction).title == "None")
    let broken = action(0, 0)
    precondition(broken.title == "Basic\nCards" && broken.subtitle == nil, "one text stays whole")
    precondition(button.menu!.selectedElements.map(\.title) == ["Listening"])
    precondition(button.currentTitle == "Listening", "the closed control shows the first text")
    precondition(button.configuration?.subtitle == nil)
    precondition(
      sections()[1].children.map { ($0 as! UIAction).subtitle }
        == ["Audio on front", "Transcript on front"])
    button.sendAction(action(1, 1))
    precondition(host.choices == ["reading"], "a choice sends the value of its own option")
    scene.value = "reading"
    settle()
    precondition(action(1, 1).state == .on && action(1, 0).state == .off)

    let open = action(0, 1)
    scene.titles[10] = "Yours"
    scene.grouped = [10: [3], 11: [4, 5, 6], 12: [2]]
    scene.options = [10, 11, 12]
    settle()
    precondition(sections().map(\.title) == ["Yours", "Suggested", "Empty"])
    button.sendAction(open)
    precondition(host.choices.last == "cloze", "the option moved to another group")
    scene.value = "cloze"
    settle()
    precondition(button.currentTitle == "Cloze" && action(1, 0).state == .on)
    scene.disabled = [11]
    settle()
    precondition(sections()[1].children.allSatisfy { ($0 as! UIAction).attributes == .disabled })
    let sent = host.choices.count
    button.sendAction(action(1, 0))
    precondition(host.choices.count == sent, "a disabled group sent a choice")
  }

  static func controlledSelection() {
    let host = SessionView()
    let button = SceneSelect(type: .system)
    let scene = Snapshot()
    scene.value = "apple"
    scene.options = [2, 3, 4]
    scene.disabled = []
    scene.titles = [2: "Apple", 3: "Pear", 4: "Other"]
    scene.values = [2: "apple", 3: "pear", 4: "other"]
    host.snapshot = scene
    host.views[1] = button
    host.syncSelectFace(1)
    func pick(_ title: String) {
      host.posted = nil
      let actions = button.menu!.children.compactMap { $0 as? UIAction }
      button.sendAction(actions.first { $0.title == title }!)
    }
    func check(_ title: String, _ choices: [String]) {
      let checked = button.menu!.selectedElements.map(\.title)
      precondition(
        button.currentTitle == title && checked == [title],
        "expected \(title), got \(button.currentTitle ?? "-"), checked \(checked)")
      precondition(host.choices == choices)
    }
    func waitForRestore(_ title: String) {
      precondition(host.posted == nil)
      let limit = Date(timeIntervalSinceNow: 5)
      while !host.selectPicks.isEmpty && Date() < limit {
        _ = RunLoop.main.run(mode: .default, before: limit)
      }
      precondition(button.currentTitle == title)
    }
    pick("Other")
    host.posted?(false)
    check("Apple", ["other"])
    pick("Other")
    scene.covered = true
    button.isUserInteractionEnabled = false
    host.posted?(true)
    check("Apple", ["other", "other"])
    precondition(button.isEnabled, "reconciliation dimmed a covered select")
    pick("Pear")
    waitForRestore("Apple")
    check("Apple", ["other", "other"])
    scene.covered = false
    button.isUserInteractionEnabled = true
    // A push or sheet resize can take a second layout before the pick's frame.
    // During a field revision even the first take is blocked.
    var titles = [String]()
    let watch = button.observe(\.menu) { b, _ in titles.append(b.currentTitle ?? "-") }
    pick("Pear")
    for held in [false, true] {
      host.held = held
      if held { host.posted!(false) }
      titles.append(button.currentTitle!)
      host.take()
      host.syncSelectFace(1)
      titles.append(button.currentTitle!)
    }
    scene.value = "pear"
    host.syncSelectFace(1)
    host.held = false
    host.take()
    titles.append(button.currentTitle!)
    watch.invalidate()
    precondition(titles.allSatisfy { $0 == "Pear" }, "accepted title history: \(titles)")
    check("Pear", ["other", "other", "pear"])
    host.held = true
    pick("Other")
    host.posted!(false)
    precondition(button.currentTitle == "Other")
    host.held = false
    host.take()
    check("Pear", ["other", "other", "pear", "other"])
    pick("Other")
    button.removeOptions()
    scene.titles[2] = "Granny Smith"
    host.syncSelectFace(1)
    let replacement = button.menu
    host.posted!(true)
    precondition(button.menu === replacement)
    host.queued = false
    pick("Other")
    waitForRestore("Pear")
    check("Pear", ["other", "other", "pear", "other", "other"])
  }
}
