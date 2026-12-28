import UIKit

/// UIKit owns the pop-up indicator and menu transition. The scene owns the selection.
final class SceneSelect: UIButton {
  weak var host: SessionView?
  /// The page that shows the options, while it is on the navigation stack.
  weak var choices: UIViewController?
  fileprivate var faceDirection: UIUserInterfaceLayoutDirection?

  func removeOptions() {
    changesSelectionAsPrimaryAction = false
    showsMenuAsPrimaryAction = false
    menu = nil
    configurationUpdateHandler = nil
    configuration = nil
    faceDirection = nil
    setTitle(nil, for: .normal)
    accessibilityValue = nil
    removeTarget(self, action: nil, for: .primaryActionTriggered)
    retireChoices(self)
  }
}

typealias SelectOption = (
  label: String, line: String?, name: String?, value: String, disabled: Bool, group: UInt32?
)

private func pushesChoices(_: some UIView, _: UIButton, _: UInt32) -> Bool { false }
private func showChoices(
  _: some UIButton, _: inout UIButton.Configuration, _: [SelectOption], _: Int?
) {}
private func retireChoices(_: some UIButton) {}

extension Snapshot {
  /// The options in their order, each with the group that holds it.
  func selectOptions(_ id: UInt32) -> [SelectOption] {
    guard linksOptionGroups() else { return children(id).map { selectOption($0) } }
    return children(id).flatMap { child -> [SelectOption] in
      guard let kind = node(child)?.kind, kind != SceneKind.text.rawValue
      else { return [selectOption(child)] }
      return children(child).map { selectOption($0, in: child) }
    }
  }

  func selectIndex(_ id: UInt32, _ options: [SelectOption]) -> Int? {
    let bound: ExactSceneText? = row(id, .text)
    if bound != nil {
      let current = text(id)
      return options.firstIndex { $0.value.utf8.elementsEqual(current.utf8) }
    } else {
      return options.firstIndex { !$0.disabled }
    }
  }

  private func selectOption(_ id: UInt32, in group: UInt32? = nil) -> SelectOption {
    var (label, (value, name)) = (text(id), option(id))
    var line: String?
    if linksOptionLines(), let end = label.range(of: "\t\n") {
      line = String(label[end.upperBound...])
      label = String(label[..<end.lowerBound])
    }
    let off = SceneFlag.disabled | SceneFlag.authoredInert
    let flags = (node(id)?.flags ?? 0) | (group.flatMap { node($0) }?.flags ?? 0)
    return (label.isEmpty ? name ?? value : label, line, name, value, flags & off != 0, group)
  }
}

extension Snapshot {
  /// The actions of a group stand under its heading.
  fileprivate func sections(_ actions: [UIAction], _ options: [SelectOption]) -> [UIMenuElement] {
    guard linksOptionGroups() else { return actions }
    var (sections, start) = ([UIMenuElement](), 0)
    while start < options.count {
      guard let group = options[start].group else {
        sections.append(actions[start])
        start += 1
        continue
      }
      let end = options[start...].firstIndex { $0.group != group } ?? options.count
      let held = Array(actions[start..<end])
      sections.append(UIMenu(title: name(group), options: .displayInline, children: held))
      start = end
    }
    return sections
  }
}

extension UIMenu {
  /// The options under every heading.
  fileprivate var options: [UIMenuElement] {
    linksOptionGroups() ? children.flatMap { ($0 as? UIMenu)?.children ?? [$0] } : children
  }
}

func initialSelectPicks(_: SessionView.Type) -> [UInt32: (menu: UIMenu, ready: Bool)] { [:] }

// An empty take after the input turn covers both a quiet refusal and any deferred frames.
@MainActor func finishSelectPicks(_ host: SessionView) {
  for (id, pick) in host.selectPicks where pick.ready {
    host.selectPicks[id] = nil
    if (host.views[id] as? SceneSelect)?.menu === pick.menu { host.syncSelectFace(id) }
  }
}

extension SessionView {
  func syncSelectFace(_ id: UInt32) {
    guard let snapshot, let select = views[id] as? SceneSelect, let node = snapshot.node(id) else {
      return
    }
    select.isEnabled = node.flags & SceneFlag.disabled == 0
    if let pick = selectPicks[id], select.menu === pick.menu { return }
    let options = snapshot.selectOptions(id)
    let chosen = snapshot.selectIndex(id, options)
    let generation = node.generation
    let pushes = pushesChoices(self, select, id)
    let actions = (pushes ? [] : options).enumerated().map { index, option in
      UIAction(
        title: option.label, subtitle: option.line, attributes: option.disabled ? .disabled : [],
        state: index == chosen ? .on : .off
      ) { [weak self] action in
        guard !option.disabled, let self, let button = self.views[id] as? SceneSelect,
          button.isEnabled, let menu = button.menu
        else { return }
        // A menu can finish dismissing after a reorder or reuse.
        if !menu.options.contains(where: { ($0 as? UIAction)?.identifier == action.identifier }) {
          guard linksLiveOptions(), let live = self.snapshot,
            live.node(id)?.generation == generation,
            live.selectOptions(id).contains(where: {
              !$0.disabled && $0.value.utf8.elementsEqual(option.value.utf8)
            })
          else { return }
        }
        self.selectPicks[id] = (menu, false)
        let finish = { [weak self] (_: Bool) in
          guard let self, self.selectPicks[id]?.menu === menu else { return }
          self.selectPicks[id]?.ready = true
          self.take()
        }
        if self.snapshot?.inert(id) != false
          || !self.deliverSelectValue(id, option.value, completion: finish)
        {
          DispatchQueue.main.async { finish(false) }
        }
      }
    }
    select.semanticContentAttribute =
      node.flags & SceneFlag.layoutRtl != 0 ? .forceRightToLeft : .forceLeftToRight
    let direction = select.effectiveUserInterfaceLayoutDirection
    let style: ExactSceneTextStyle? = snapshot.row(id, .textstyle)
    let alignment = style?.alignment ?? 0
    let position: NSTextAlignment = alignment == 0 ? .natural : textAlignment(alignment - 1)
    switch position {
    case .left: select.contentHorizontalAlignment = .left
    case .right: select.contentHorizontalAlignment = .right
    case .center: select.contentHorizontalAlignment = .center
    default: select.contentHorizontalAlignment = .leading
    }

    var face = menuConfiguration(snapshot, id)
    if !actions.isEmpty { face.indicator = .popup }
    let edges: ExactSceneFieldInsets = snapshot.row(id, .fieldinsets) ?? .init()
    let rtl = direction == .rightToLeft
    face.contentInsets = NSDirectionalEdgeInsets(
      top: CGFloat(edges.top), leading: CGFloat(rtl ? edges.right : edges.left),
      bottom: CGFloat(edges.bottom), trailing: CGFloat(rtl ? edges.left : edges.right))
    face.titleLineBreakMode = .byTruncatingTail
    face.title = chosen.map { options[$0].label } ?? ""
    let ink: ExactSceneTextColour? = snapshot.row(id, .textcolour)
    face.baseForegroundColor = ink.map { packedControlColour($0.light, $0.dark) }
    if let size = snapshot.font(id) {
      let body = UIFont.preferredFont(forTextStyle: .body, compatibleWith: traitCollection)
      let font = body.withSize(CGFloat(size))
      face.titleTextAttributesTransformer = UIConfigurationTextAttributesTransformer { attributes in
        var result = attributes
        result.font = font
        return result
      }
    }
    select.removeTarget(select, action: nil, for: .primaryActionTriggered)
    if pushes { showChoices(select, &face, options, chosen) }
    // UIKit can retain the previous title and indicator positions across configuration updates.
    var handler: UIButton.ConfigurationUpdateHandler?
    if select.faceDirection != direction
      || select.configuration?.contentInsets != face.contentInsets
    {
      handler = select.configurationUpdateHandler
      select.configurationUpdateHandler = nil
      select.configuration = nil
      select.faceDirection = direction
    }
    // UIKit requires a valid action while automatic selection is on.
    if chosen == nil || pushes {
      select.changesSelectionAsPrimaryAction = false
      select.setTitle(face.title, for: .normal)
    }
    select.configuration = face
    select.showsMenuAsPrimaryAction = !actions.isEmpty
    select.menu = actions.isEmpty ? nil : UIMenu(children: snapshot.sections(actions, options))
    select.changesSelectionAsPrimaryAction = chosen != nil && !pushes
    // The button keeps copies of the actions, without their labels.
    for (action, option) in zip(select.menu?.options ?? [], options) {
      if let name = option.name { action.accessibilityLabel = name }
    }
    // Without a name UIKit gives the title of a pop-up button.
    select.accessibilityValue = chosen.flatMap {
      options[$0].name ?? (pushes ? options[$0].label : nil)
    }
    select.titleLabel?.textAlignment = position
    if let handler {
      select.configurationUpdateHandler = handler
      select.setNeedsUpdateConfiguration()
    }
  }
}
